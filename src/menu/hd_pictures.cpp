#include "menu/hd_pictures.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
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
bool ScriptRuns()
{
    for (const auto& folder : ToolFolders()) {
        const auto lock = folder / "lock";
#if REX_PLATFORM_WIN32
        const HANDLE file = CreateFileW(lock.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0,
                                        nullptr);
        if (file == INVALID_HANDLE_VALUE) continue;
        OVERLAPPED start{};
        const bool free = LockFileEx(file, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &start);
        const bool locked = !free && GetLastError() == ERROR_LOCK_VIOLATION;
        CloseHandle(file);
#else
        const int file = open(lock.c_str(), O_RDONLY);
        if (file < 0) continue;
        const bool locked = flock(file, LOCK_EX | LOCK_NB) != 0;
        close(file);
#endif
        if (locked) return true;
    }
    return false;
}

#if REX_PLATFORM_WIN32

// Ends the programs that run from our own tools' folders. On a friend's PC an upscaler went on after the game had ended, and held its folder.
void EndLeftOvers()
{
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
    const std::wstring test = L" -c \"import sys,ssl,zipfile;"
                              L"sys.exit(0 if sys.version_info>=(3,9) and sys.maxsize>2**32 and sys.platform=='win32' else 9)\"";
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
    if (code) Remember(python.from + (code == 9 ? ": too old, or 32-bit" : ": ended with " + std::to_string(code)));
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
        if (!last || last->state != HdProgress::kFailed)
            last = HdProgress{HdProgress::kFailed, 0, 0, "It stopped early. Try again: it goes on where it was."};
        if (program.Code() != kOtherPython) return Tell(std::move(*last));
    }
    if (last) return Tell(std::move(*last));
    Fail(HdProgress::kNoPython, "", "see above");
}

#else
void EndLeftOvers() {}
#endif

void Forget()
{
    Work& work = TheWork();
    const std::lock_guard lock(work.mutex);
    work.notes.clear();
}

}  // namespace

constexpr const char* kStopped = "stopped.txt";  // in the pictures' folder: the player stopped it, so it doesn't start by itself
std::filesystem::path PicturesFolder() { return rex::system::ModState::ResolveModsRoot() / "hd-menus"; }
std::atomic<bool> g_left_out{false}, g_by_itself{false};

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
            StartHdPictures();
            return;
        }
    }
    const auto old = std::ranges::find_if(folders, [](const auto& each) { return each.parent_path().filename() == PicturesFolder().filename(); });
    if (old == folders.end()) return;
    const HdPictures found = FindHdPictures();
    if (found != HdPictures::kOld && found != HdPictures::kSome) return;
    if (found == HdPictures::kOld) {
        folders.erase(old);
        g_left_out = true;
    }
    const bool start = may_start && !std::filesystem::exists(PicturesFolder() / kStopped, error);
    REXLOG_INFO("[hd] {}{}", found == HdPictures::kOld ? "the pictures are from an older version; the game's own ones show" : "some of the pictures are there",
                start ? ", and the rest starts" : "");
    if (!start) return;
    g_by_itself = true;
    StartHdPictures();
}

bool MayShowHdProgress() { return g_left_out || g_by_itself; }

HdFiles HdFilesHere() { return OurHdFiles(rex::system::ModState::ResolveModsRoot(), rex::filesystem::GetExecutableFolder()); }

bool OldPicturesLeftOut() { return g_left_out; }

HdPictures FindHdPictures()
{
    const auto folder = PicturesFolder();
    std::error_code error;
    if (!std::filesystem::is_directory(folder / "textures", error)) return HdPictures::kNone;
    std::string version = ReadFile(folder / "version.txt");
    while (!version.empty() && (version.back() == '\n' || version.back() == '\r')) version.pop_back();
    if (version != kVersion) return version.empty() && std::filesystem::exists(folder / "made.txt", error) ? HdPictures::kNone : HdPictures::kOld;
    return std::filesystem::exists(folder / "unfinished.txt", error) ? HdPictures::kSome : HdPictures::kReady;
}

void StartHdPictures()
{
    // Whoever makes them now wants to keep them
    std::error_code gone;
    if (!TheWork().running) std::filesystem::remove(DeleteLater(), gone);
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
            if (only.Another() || ScriptRuns()) {
                REXLOG_WARN("[hd] not deleted: the script runs");
                Tell({HdProgress::kFailed, 0, 0, only.Another() ? "Another copy of the game is making them. Close that one first."
                                                               : "They're being made just now, in another window. Close that one first. Nothing was deleted."});
                work.running = false;
                return;
            }
            EndLeftOvers();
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
    std::string report = "HD pictures, report\n";
    {
        Work& work = TheWork();
        const std::lock_guard lock(work.mutex);
        const HdProgress& now = work.progress;
        constexpr const char* kStates[] = {"not running", "running", "done", "failed", "no Python"};
        report += std::string("State: ") + kStates[now.state];
        if (now.total) report += ", " + std::to_string(now.done) + " of " + std::to_string(now.total) + " finished";
        if (now.state == HdProgress::kBusy) report += ", last news " + std::to_string(now.silent) + " seconds ago";
        report += "\n";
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
    return report + (newest.empty() ? std::string("There's no log yet.\n") : "\nThe log, newest line first:\n" + ShortLog(ReadFile(newest)));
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
