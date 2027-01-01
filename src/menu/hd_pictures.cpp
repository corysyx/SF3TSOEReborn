#include "menu/hd_pictures.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging/macros.h>
#include <rex/platform.h>
#include <rex/system/mod_state.h>

#include "graphics_card.h"
#include "online/link_wire.h"
#include "video/large_pictures_pool.h"

#if REX_PLATFORM_WIN32
#include <windows.h>
#include <tlhelp32.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

REXCVAR_DEFINE_STRING(hd_pictures_way, "auto", "Video", "How the HD pictures are made: auto tries how fast the graphics card is, quick, or best")
    .allowed({"auto", "quick", "best"});

namespace sf3tsoereborn::menu {
namespace {

constexpr std::string_view kVersion = "3";  // VERSION in scripts/hd_menus.py

std::string ReadFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

struct Work {
    std::mutex mutex;
    HdProgress progress;
    std::string notes;  // for the report: what happened before the script had a log
    std::atomic<bool> running = false, stop = false;
};
// Never taken down: its thread may still be at it when the game closes
Work& TheWork()
{
    static Work* const work = new Work;
    return *work;
}

void Tell(HdProgress progress)
{
    Work& work = TheWork();
    const std::lock_guard lock(work.mutex);
    work.progress = std::move(progress);
}

void Remember(const std::string& line)
{
    REXLOG_INFO("[hd] {}", line);
    Work& work = TheWork();
    const std::lock_guard lock(work.mutex);
    work.notes += line + "\n";
}

// Where the script keeps the upscaler; the second one is for when Windows doesn't let it write in the first.
[[maybe_unused]] std::vector<std::filesystem::path> ToolFolders()
{
    const auto folder = rex::filesystem::GetExecutableFolder();
    return {folder / "tools" / "hd-menus", folder / "data" / "hd-tools"};
}

// One copy of the game at a time: two would write or delete the same files. Held for as long as this lives.
class OnlyOne {
public:
    OnlyOne()
    {
#if REX_PLATFORM_WIN32
        handle_ = CreateMutexW(nullptr, FALSE, L"Local\\sf3tsoereborn-hd-pictures");
        another_ = handle_ && GetLastError() == ERROR_ALREADY_EXISTS;
#endif
    }
    ~OnlyOne()
    {
#if REX_PLATFORM_WIN32
        if (handle_) CloseHandle(handle_);
#endif
    }
    OnlyOne(const OnlyOne&) = delete;
    OnlyOne& operator=(const OnlyOne&) = delete;
    bool Another() const { return another_; }

private:
#if REX_PLATFORM_WIN32
    HANDLE handle_ = nullptr;
#endif
    bool another_ = false;
};

// Does the script run, also when somebody started it by hand? It keeps the first byte of this file locked: one_at_a_time().
bool ScriptRunsIn(const std::filesystem::path& folder)
{
    const auto lock = folder / "lock";
#if REX_PLATFORM_WIN32
    const HANDLE file = CreateFileW(lock.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    OVERLAPPED start{};
    const bool free = LockFileEx(file, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &start);
    const bool locked = !free && GetLastError() == ERROR_LOCK_VIOLATION;
    CloseHandle(file);
#else
    const int file = open(lock.c_str(), O_RDONLY);
    if (file < 0) return false;
    const bool locked = flock(file, LOCK_EX | LOCK_NB) != 0;
    close(file);
#endif
    return locked;
}

bool ScriptRuns()
{
    for (const auto& folder : ToolFolders()) {
        if (ScriptRunsIn(folder)) return true;
    }
    return false;
}

#if REX_PLATFORM_WIN32

// A script that an earlier game started and that didn't end with it keeps the lock, so that nothing could be made or deleted until the PC was
// restarted. Only for whoever holds OnlyOne: then no other copy of the game is at it, and the script is nobody's.
//
// The number in the file can be an old one that another program has by now, perhaps another Python of the player's. So: only with the lock of the
// same folder held, and only a program that already ran when the file was written.
bool RanBefore(HANDLE process, const std::filesystem::path& file)
{
    FILETIME started{}, ended{}, kernel{}, user{};
    WIN32_FILE_ATTRIBUTE_DATA about{};
    return GetProcessTimes(process, &started, &ended, &kernel, &user) && GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &about) &&
           CompareFileTime(&started, &about.ftLastWriteTime) <= 0;
}

void EndLeftOverScript()
{
    for (const auto& folder : ToolFolders()) {
        if (!ScriptRunsIn(folder)) continue;
        const auto number = ScriptOfAGame(ReadFile(folder / "running.txt"));
        if (!number || *number == GetCurrentProcessId()) continue;
        const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, *number);
        if (!process) continue;
        std::vector<wchar_t> path(32768);
        DWORD length = static_cast<DWORD>(path.size());
        if (QueryFullProcessImageNameW(process, 0, path.data(), &length)) {
            std::wstring name = std::filesystem::path(path.data()).filename().wstring();
            std::ranges::transform(name, name.begin(), [](wchar_t letter) { return letter < 128 ? wchar_t(std::tolower(int(letter))) : letter; });
            if (name.starts_with(L"python") && RanBefore(process, folder / "running.txt")) {
                TerminateProcess(process, 1);
                const bool ended = WaitForSingleObject(process, 3000) == WAIT_OBJECT_0;
                Remember(ended ? "a script from an earlier game still ran, and was ended" : "a script from an earlier game still runs and can't be ended");
            }
        }
        CloseHandle(process);
    }
}

// Ends the programs that run from our own tools' folders. On a friend's PC an upscaler went on after the game had ended, and held its folder.
void EndLeftOvers()
{
    EndLeftOverScript();
    const HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (list == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W each{};
    each.dwSize = sizeof each;
    for (BOOL more = Process32FirstW(list, &each); more; more = Process32NextW(list, &each)) {
        const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, each.th32ProcessID);
        if (!process) continue;
        std::vector<wchar_t> path(32768);
        DWORD length = static_cast<DWORD>(path.size());
        if (QueryFullProcessImageNameW(process, 0, path.data(), &length)) {
            for (const auto& folder : ToolFolders()) {
                const std::wstring start = folder.wstring() + L"\\";
                const int size = int(start.size());
                if (length <= start.size() || CompareStringOrdinal(path.data(), size, start.c_str(), size, TRUE) != CSTR_EQUAL) continue;
                TerminateProcess(process, 1);
                const bool ended = WaitForSingleObject(process, 3000) == WAIT_OBJECT_0;
                Remember(ended ? "an upscaler from before still ran, and was ended" : "an upscaler from before still runs and can't be ended");
            }
        }
        CloseHandle(process);
    }
    CloseHandle(list);
}

// Runs a command without a window. When the game ends, Windows ends it too, and what it has started.
struct Program {
    HANDLE job = nullptr, process = nullptr;
    ~Program()
    {
        if (process) CloseHandle(process);
        if (job) CloseHandle(job);
    }
    bool Start(std::wstring command, const std::filesystem::path& folder)
    {
        job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits)) return false;
        STARTUPINFOW start{};
        start.cb = sizeof start;
        PROCESS_INFORMATION made{};
        if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS,
                            nullptr, folder.c_str(), &start, &made))
            return false;
        process = made.hProcess;
        // Without it the script still ends by itself when the game does: --game.
        if (!AssignProcessToJobObject(job, process)) Remember("no job object, error " + std::to_string(GetLastError()));
        ResumeThread(made.hThread);
        CloseHandle(made.hThread);
        return true;
    }
    bool Ended(DWORD wait) const { return WaitForSingleObject(process, wait) != WAIT_TIMEOUT; }
    void End() const
    {
        TerminateJobObject(job, 1);
        TerminateProcess(process, 1);
    }
    DWORD Code() const
    {
        DWORD code = 1;
        GetExitCodeProcess(process, &code);
        return code;
    }
};

constexpr DWORD kOtherPython = 3;  // OTHER_PYTHON in the script: this one can't have the packages

// Ends the work and says why, on screen and in the log.
void Fail(HdProgress::State state, std::string text, const std::string& details)
{
    REXLOG_WARN("[hd] {} ({})", text.empty() ? "no Python" : text, details);
    Tell({state, 0, 0, std::move(text)});
}

std::wstring Wide(const std::string& text)
{
    for (const UINT page : {UINT(CP_UTF8), UINT(CP_ACP)}) {  // Python wrote Play.bat in one of these, by its version
        const int size = MultiByteToWideChar(page, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
        if (size <= 0) continue;
        std::wstring wide(size_t(size), L'\0');
        MultiByteToWideChar(page, 0, text.data(), int(text.size()), wide.data(), size);
        return wide;
    }
    return {};
}

struct Python {
    std::wstring command;
    std::string from;
};

// All places where one may be, the most likely first. The game's PATH can be older than the Python.
std::vector<Python> PlacesOfPython(const std::filesystem::path& folder)
{
    std::vector<Python> places;
    const auto add = [&places](const std::filesystem::path& file, const char* from) {
        std::error_code error;
        if (!file.empty() && std::filesystem::exists(std::filesystem::symlink_status(file, error)))
            places.push_back({L"\"" + file.wstring() + L"\"", from});
    };
    add(Wide(PythonFromPlayBat(ReadFile(folder / "Play.bat"))), "the Python in Play.bat");
    places.push_back({L"py -3", "py -3"});
    places.push_back({L"python", "python"});
    for (const HKEY root : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) {
        HKEY key = nullptr;
        if (RegOpenKeyExW(root, L"Software\\Python\\PythonCore", 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS) continue;
        wchar_t name[256];
        for (DWORD i = 0, size = 256; RegEnumKeyExW(key, i, name, &size, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; ++i, size = 256) {
            wchar_t file[1024] = L"";
            DWORD bytes = sizeof file;
            const std::wstring below = std::wstring(name) + L"\\InstallPath";
            if (RegGetValueW(key, below.c_str(), L"ExecutablePath", RRF_RT_REG_SZ, nullptr, file, &bytes) == ERROR_SUCCESS)
                add(file, "a Python in the registry");
        }
        RegCloseKey(key);
    }
    for (const auto& [variable, below] : {std::pair{L"LOCALAPPDATA", L"Programs\\Python"}, {L"ProgramFiles", L""}, {L"SystemDrive", L"\\"}}) {
        wchar_t value[1024] = L"";
        const DWORD length = GetEnvironmentVariableW(variable, value, 1024);
        if (!length || length >= 1024) continue;
        std::error_code error;
        for (std::filesystem::directory_iterator each(std::filesystem::path(value) / below, error), end; !error && each != end; each.increment(error))
            if (each->path().filename().wstring().starts_with(L"Python3")) add(each->path() / "python.exe", "a Python in a usual folder");
    }
    return places;
}

// Does it run, and is it one for this? "python" can be the Microsoft Store's stand-in, which only says that there is none.
bool Fits(const Python& python, const std::filesystem::path& folder)
{
    Program program;
    // 8: Windows gives a Python from the Microsoft Store its own copy of the folders under AppData to write in. With the game in such a folder,
    // everything that the script made would land where the game never looks.
    const std::wstring test = L" -c \"import sys,os,ssl,zipfile;h=(os.getcwd()+os.sep).lower();"
                              L"a=[os.environ.get(k,'').lower().rstrip(os.sep)+os.sep for k in('LOCALAPPDATA','APPDATA')];"
                              L"s='windowsapps' in (sys.executable+sys.base_prefix).lower() and any(len(x)>3 and h.startswith(x) for x in a);"
                              L"sys.exit(8 if s else 0 if sys.version_info>=(3,9) and sys.maxsize>2**32 and sys.platform=='win32' else 9)\"";
    if (!program.Start(python.command + test, folder)) {
        Remember(python.from + ": couldn't be started, " + std::to_string(GetLastError()));
        return false;
    }
    if (!program.Ended(60000)) {
        program.End();
        Remember(python.from + ": no answer in a minute");
        return false;
    }
    const DWORD code = program.Code();
    if (code)
        Remember(python.from + (code == 9   ? ": too old, or 32-bit"
                                : code == 8 ? ": it's the Microsoft Store's, which can't write where the game is, in a folder under AppData"
                                            : ": ended with " + std::to_string(code)));
    return code == 0;
}

void Run()
{
    Work& work = TheWork();
    const auto folder = rex::filesystem::GetExecutableFolder();
    const auto script = folder / "scripts" / "hd_menus.py", file = folder / "data" / "hd-pictures.txt";
    std::error_code error;
    // Two copies of the game would write the same files.
    const OnlyOne only;
    if (only.Another()) return Fail(HdProgress::kFailed, "Another copy of the game is making them already.", "mutex");
    if (!std::filesystem::exists(script, error))
        return Fail(HdProgress::kFailed, "The folder scripts is missing next to the game. Run Setup.bat again.", script.string());
    EndLeftOvers();
    std::filesystem::create_directories(file.parent_path(), error);
    std::wstring about = L" --memory " + std::to_wstring(GraphicsMemory()) + L" --game " + std::to_wstring(GetCurrentProcessId());
    const std::string way = REXCVAR_GET(hd_pictures_way);
    if (way == "quick") about += L" --quick";
    if (way == "best") about += L" --best";
    std::optional<HdProgress> last;
    for (const Python& python : PlacesOfPython(folder)) {
        if (work.stop) return Tell({});
        if (!Fits(python, folder)) continue;
        Remember(python.from + ": used");
        std::filesystem::remove(file, error);
        Program program;
        if (!program.Start(python.command + L" \"" + script.wstring() + L"\" --progress \"" + file.wstring() + L"\"" + about, folder)) {
            Remember("the script couldn't be started, " + std::to_string(GetLastError()));
            continue;
        }
        bool ended = false;
        std::string seen;
        auto news = std::chrono::steady_clock::now();
        while (!ended) {
            ended = program.Ended(400);
            if (work.stop) {
                program.End();
                EndLeftOvers();
                return Tell({});
            }
            std::string now = ReadFile(file);
            auto progress = ReadProgress(now);
            if (!progress) continue;  // it's being written just now
            if (now != seen) {
                seen = std::move(now);
                news = std::chrono::steady_clock::now();
            }
            progress->silent = int(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - news).count());
            if (progress->state == HdProgress::kBusy) Tell(std::move(*progress));
        }
        last = ReadProgress(ReadFile(file));
        if (program.Code() == 0 && last && last->state == HdProgress::kDone) {
            REXLOG_INFO("[hd] the pictures are ready");
            return Tell(std::move(*last));
        }
        Remember("it ended with " + std::to_string(program.Code()) + ": " + (last ? last->text : "nothing"));
        if (!last)  // not one word of it arrived
            last = HdProgress{HdProgress::kFailed, 0, 0, "Python ran, but nothing that it wrote is in the game's folder. Press Copy report and send it."};
        else if (last->state != HdProgress::kFailed)
            last = HdProgress{HdProgress::kFailed, 0, 0, "It stopped early. Try again: it goes on where it was."};
        if (program.Code() != kOtherPython) return Tell(std::move(*last));
    }
    if (last) return Tell(std::move(*last));
    Fail(HdProgress::kNoPython, "", "see above");
}

#else
void EndLeftOvers() {}
#endif

// A player who has them made wants to see them. Switched off once, as the first version's were in wrong places, they'd stay off for good, and
// "Done. They show after a restart" would never come true.
void SwitchOn()
{
    using rex::system::ModState;
    const auto mods = ModState::ResolveModsRoot();
    auto list = ModState::Load(mods);  // as the file has it: a folder that isn't there just now would be left out
    bool changed = false;
    for (auto& mod : list)
        if (mod.id == "hd-menus" && !mod.enabled) mod.enabled = changed = true;
    if (changed && ModState::Save(mods, list)) Remember("they were switched off in the menu, and are switched on again");
}

bool SwitchedOn()
{
    for (const auto& mod : rex::system::ModState::Load(rex::system::ModState::ResolveModsRoot()))
        if (mod.id == "hd-menus") return mod.enabled;
    return true;
}

void Forget()
{
    Work& work = TheWork();
    const std::lock_guard lock(work.mutex);
    work.notes.clear();
}

}  // namespace

constexpr const char* kStopped = "stopped.txt";  // in the pictures' folder: the player stopped it, so it doesn't start by itself
std::filesystem::path PicturesFolder() { return rex::system::ModState::ResolveModsRoot() / "hd-menus"; }
std::atomic<bool> g_left_out{false}, g_by_itself{false}, g_shown{false};
std::atomic<HdWaits> g_waits{HdWaits::kNo};
// How many pictures there were at the last start that the game made by itself, and how many such starts brought none: MayStartByItself()
std::filesystem::path TriesFile() { return rex::filesystem::GetExecutableFolder() / "data" / "hd-tries.txt"; }

// What couldn't be deleted, as something had it open, goes when the game starts next time. In it: "again" to make them anew after that, or "once",
// and then ListHdFiles().
std::filesystem::path DeleteLater() { return rex::filesystem::GetExecutableFolder() / "data" / "hd-delete.txt"; }

// Returns how many files are still there.
size_t DeleteThem(const HdFiles& ours)
{
    std::string problem;
    const size_t left = DeleteHdFiles(ours, &problem);
    if (left) Remember(std::to_string(left) + " of " + std::to_string(ours.files.size()) + " files couldn't be deleted. The first: " + problem);
    else REXLOG_INFO("[hd] {} files deleted", ours.files.size());
    // Somebody's own pictures in the folder keep it there. The list then says that none are ours.
    std::error_code error;
    if (!left && std::filesystem::exists(PicturesFolder() / "made.txt", error) && !HdFilesHere().pictures)
        std::ofstream(PicturesFolder() / "made.txt", std::ios::trunc);
    return left;
}

void LeaveOutOldPictures(std::vector<std::filesystem::path>& folders, bool may_start)
{
    std::error_code error;
    if (std::filesystem::exists(DeleteLater(), error)) {
        bool again = false;
        if (const OnlyOne only; !only.Another() && !ScriptRuns()) {  // else it stays for another time
            const std::string list = ReadFile(DeleteLater());
            again = list.starts_with("again");
            std::filesystem::remove(DeleteLater(), error);  // only once: it mustn't happen each time when a file can never go
            DeleteThem(ListedHdFiles(HdFilesHere(), list));
        }
        if (FindHdPictures() == HdPictures::kNone) std::erase_if(folders, [](const auto& each) { return each == PicturesFolder() / "textures"; });
        if (again && may_start) {
            g_by_itself = true;
            StartHdPictures(true);
            return;
        }
    }
    const auto old = std::ranges::find_if(folders, [](const auto& each) { return each.parent_path().filename() == PicturesFolder().filename(); });
    if (old == folders.end()) return;
    g_shown = true;
    const HdState have = HdPicturesState();
    const HdPictures found = have.kind;
    REXLOG_INFO("[hd] pictures: {} made and found, {} gone, {} still to make, version {}{}", have.on_disk, have.gone, have.left,
                have.version.empty() ? "none" : have.version, have.stopped ? ", stopped by the player" : "");
    if (found != HdPictures::kOld && found != HdPictures::kSome) return;
    if (found == HdPictures::kOld) {
        folders.erase(old);
        g_left_out = true;
        g_shown = false;
    }
    HdWaits waits = HdWaits::kNo;
    if (have.stopped) {
        waits = found == HdPictures::kOld ? HdWaits::kOld : HdWaits::kStopped;
    } else if (may_start) {
        HdTries tries = ReadHdTries(ReadFile(TriesFile()));
        if (!MayStartByItself(tries, have.on_disk)) waits = HdWaits::kGaveUp;
        std::filesystem::create_directories(TriesFile().parent_path(), error);
        std::ofstream(TriesFile(), std::ios::binary | std::ios::trunc) << WriteHdTries(tries);
    }
    const bool start = may_start && waits == HdWaits::kNo;
    if (may_start) g_waits = waits;  // else another copy of the game is at it
    REXLOG_INFO("[hd] {}{}", found == HdPictures::kOld ? "the pictures are from an older version; the game's own ones show" : "some of the pictures are there",
                start                           ? ", and the rest starts"
                : waits == HdWaits::kGaveUp ? ". The rest doesn't start by itself: the last starts didn't bring one new picture"
                : have.stopped              ? ". The rest doesn't start by itself: the player stopped it"
                                            : "");
    if (!start) return;
    g_by_itself = true;
    StartHdPictures(true);
}

bool MayShowHdProgress() { return g_left_out || g_by_itself || g_waits.load() != HdWaits::kNo; }

bool HdGaveUp() { return g_waits.load() == HdWaits::kGaveUp; }

std::string HdIdleNote()
{
    if (const HdWaits waits = g_waits; waits != HdWaits::kNo) return HdWaitingNote(waits);
    return g_left_out ? HdWaitingNote(HdWaits::kOld) : "";
}

namespace {
std::mutex g_given_mutex;
video::PicturesThere g_there;
std::string g_why_not;  // the engine wasn't given them
bool g_given = false;
}  // namespace

void PicturesGiven(const std::vector<std::filesystem::path>& folders)
{
    video::PicturesThere there = video::LookAtPictures(folders);
    std::string why_not;
    if (!there.found) {
        there = video::LookAtPictures({PicturesFolder() / "textures"});
        why_not = g_left_out ? "from an older version, being made again" : "switched off";
    }
    {
        const std::lock_guard lock(g_given_mutex);
        g_there = there;
        g_why_not = why_not;
        g_given = true;
    }
    if (there.found)
        REXLOG_INFO("[hd] pictures: {}; {} are over 2 MB, the largest {} MB", HdShownLine(), there.over_2mb, (there.largest + (1 << 20) - 1) >> 20);
}

std::string HdShownLine()
{
    const std::lock_guard lock(g_given_mutex);
    if (!g_given || !g_there.found) return {};
    return video::PicturesLine(video::DrawsWithVulkan(), g_why_not, g_there, video::PicturesShownNow());
}

HdFiles HdFilesHere() { return OurHdFiles(rex::system::ModState::ResolveModsRoot(), rex::filesystem::GetExecutableFolder()); }

bool OldPicturesLeftOut() { return g_left_out; }

HdState HdPicturesState() { return HdPicturesIn(PicturesFolder(), kVersion); }

HdPictures FindHdPictures() { return HdPicturesState().kind; }

namespace {
// How the game draws: the setting, and which of the two is in the program. Both can be, and the engine doesn't say which way it took, so this only
// says what is there.
std::string Graphics()
{
    std::string text = "setting " + rex::cvar::GetFlagByName("gpu_backend");
#if REX_PLATFORM_WIN32
    const bool vulkan = GetModuleHandleW(L"vulkan-1.dll"), direct = GetModuleHandleW(L"d3d12.dll");
    text += vulkan && direct ? ", loaded: Vulkan and Direct3D 12" : vulkan ? ", loaded: Vulkan" : direct ? ", loaded: Direct3D 12" : "";
#endif
    return text;
}
}  // namespace

void StartHdPictures(bool by_itself)
{
    // Whoever makes them now wants to keep them
    std::error_code gone;
    if (!TheWork().running) std::filesystem::remove(DeleteLater(), gone);
    if (!by_itself && !TheWork().running) {  // the player's own press counts anew, and says that they're wanted
        std::filesystem::remove(TriesFile(), gone);
        g_waits = HdWaits::kNo;
        SwitchOn();
    }
#if REX_PLATFORM_WIN32
    Work& work = TheWork();
    if (work.running.exchange(true)) return;
    work.stop = false;
    std::error_code none;
    std::filesystem::remove(PicturesFolder() / kStopped, none);
    Forget();
    Tell({HdProgress::kBusy, 0, 0, "Starting"});
    std::thread([&work] {
        Run();
        work.running = false;
    }).detach();
#else
    Tell({HdProgress::kFailed, 0, 0, "Run scripts/hd_menus.py with Python."});
#endif
}

void RemoveHdPictures(bool again)
{
    Work& work = TheWork();
    if (work.running.exchange(true)) return;
    work.stop = false;
    Forget();
    Tell({HdProgress::kBusy, 0, 0, "Deleting them", true});
    std::thread([&work, again] {
        size_t left = 0;
        const HdFiles ours = HdFilesHere();
        {
            const OnlyOne only;
            if (!only.Another()) EndLeftOvers();  // also a script that an earlier game left behind: it would keep this button from ever working
            if (only.Another() || ScriptRuns()) {
                REXLOG_WARN("[hd] not deleted: the script runs");
                Tell({HdProgress::kFailed, 0, 0,
                      only.Another() ? "Another copy of the game is making them. Close that one first."
                                     : "They're being made just now, in another window. Close that one first. If there's none, one from before still "
                                       "runs out of sight: restart the PC, then try again. Nothing was deleted."});
                work.running = false;
                return;
            }
            std::error_code none;
            std::filesystem::remove(TriesFile(), none);
            g_waits = HdWaits::kNo;
            if (again) SwitchOn();
            // Written down before: should the game be closed in the middle, the rest goes at the next start.
            std::ofstream(DeleteLater(), std::ios::binary) << (again ? "again\n" : "once\n") << ListHdFiles(ours);
            left = DeleteThem(ours);
        }
        std::error_code error;
        if (!left) std::filesystem::remove(DeleteLater(), error);
        if (left) {
            Tell({HdProgress::kFailed, 0, 0, std::to_string(left) + " files are in use by another program just now. They go when the game starts next time" +
                                                 (again ? ", and then the pictures are made again." : ".")});
        } else if (!again) {
            Tell({});
        } else {
#if REX_PLATFORM_WIN32
            Tell({HdProgress::kBusy, 0, 0, "Starting"});
            Run();
#else
            Tell({HdProgress::kFailed, 0, 0, "Run scripts/hd_menus.py with Python."});
#endif
        }
        work.running = false;
    }).detach();
}

namespace {
void OpenPage([[maybe_unused]] std::wstring address)
{
#if REX_PLATFORM_WIN32
    std::wstring command = L"explorer.exe \"" + address + L"\"";
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION made{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &made)) return;
    CloseHandle(made.hThread);
    CloseHandle(made.hProcess);
#endif
}
}  // namespace

void OpenPythonPage() { OpenPage(L"https://www.python.org/downloads/windows/"); }

void OpenUpscalerPage()
{
    OpenPage(L"https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesrgan-ncnn-vulkan-20220424-windows.zip");
}

void InstallPython()
{
#if REX_PLATFORM_WIN32
    Work& work = TheWork();
    if (work.running.exchange(true)) return;
    work.stop = false;
    std::error_code error;
    std::filesystem::remove(DeleteLater(), error);
    Forget();
    Tell({HdProgress::kBusy, 0, 0, "Installing Python"});
    std::thread([&work] {
        {
            Program program;
            if (!program.Start(L"winget install --id Python.Python.3.13 -e --source winget --scope user --silent --accept-source-agreements "
                               L"--accept-package-agreements", rex::filesystem::GetExecutableFolder()))
                Remember("winget couldn't be started, " + std::to_string(GetLastError()));
            else {
                while (!work.stop && !program.Ended(400)) {}
                if (work.stop) program.End();
                else Remember("winget ended with " + std::to_string(program.Code()));
            }
        }
        if (work.stop) Tell({});
        else Run();  // says so when there's still none
        work.running = false;
    }).detach();
#endif
}

std::string HdReport()
{
    std::string report, state;
    {
        Work& work = TheWork();
        const std::lock_guard lock(work.mutex);
        const HdProgress& now = work.progress;
        constexpr const char* kStates[] = {"not running", "running", "done", "failed", "no Python"};
        state = kStates[now.state];
        if (now.total) state += ", " + std::to_string(now.done) + " of " + std::to_string(now.total) + " finished";
        if (now.state == HdProgress::kBusy) state += ", last news " + std::to_string(now.silent) + " seconds ago";
        if (!now.text.empty()) report += "Shown: " + now.text + "\n";
        report += work.notes;
    }
    // The script writes the second one when it can't write the first.
    const auto folder = rex::filesystem::GetExecutableFolder();
    std::filesystem::path newest;
    std::filesystem::file_time_type when{};
    for (const auto& log : {folder / "logs" / "hd-menus.log", folder / "data" / "hd-menus.log"}) {
        std::error_code error;
        const auto written = std::filesystem::last_write_time(log, error);
        if (error || (!newest.empty() && written < when)) continue;
        newest = log;
        when = written;
    }
    const std::string log = newest.empty() ? std::string() : ReadFile(newest);
    HdReportFacts facts;
    facts.game_version = std::to_string(online::kOnlineVersion) + " of " __DATE__;
    facts.tool_version = kVersion;
    facts.graphics = Graphics();
    facts.cards = GraphicsCards();
    facts.pictures = HdPicturesState();
    facts.on = SwitchedOn();
    facts.shown = g_shown;
    facts.now = state;
    facts.log = log;
    if (!newest.empty())
        facts.log_age = std::chrono::duration_cast<std::chrono::seconds>(std::filesystem::file_time_type::clock::now() - when).count();
    const std::string shown = HdShownLine();
    return "HD pictures, report\n" + HdReportHead(facts) + (shown.empty() ? "" : "In the game: " + shown + "\n") + report +
           (newest.empty() ? std::string("There's no log yet.\n") : "\nThe log, newest line first:\n" + ShortLog(log));
}

void StopHdPictures()
{
    TheWork().stop = true;
    std::ofstream out(PicturesFolder() / kStopped);
    out << "The player stopped making the pictures. The button in the Esc menu goes on.\n";
    out.close();
    if (!out) REXLOG_WARN("[hd] {} couldn't be written; the update starts by itself again next time", kStopped);
}

HdProgress HdPicturesProgress()
{
    Work& work = TheWork();
    const std::lock_guard lock(work.mutex);
    return work.progress;
}

}  // namespace sf3tsoereborn::menu
