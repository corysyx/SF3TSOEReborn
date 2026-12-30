#include "menu/hd_pictures.h"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

#include <rex/filesystem.h>
#include <rex/logging/macros.h>
#include <rex/platform.h>
#include <rex/system/mod_state.h>

#if REX_PLATFORM_WIN32
#include <windows.h>
#endif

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

#if REX_PLATFORM_WIN32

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
        const bool held = AssignProcessToJobObject(job, process);
        if (held) ResumeThread(made.hThread);
        else TerminateProcess(process, 1);
        CloseHandle(made.hThread);
        return held;
    }
    bool Ended(DWORD wait) const { return WaitForSingleObject(process, wait) != WAIT_TIMEOUT; }
    void End() const { TerminateJobObject(job, 1); }
    DWORD Code() const
    {
        DWORD code = 1;
        GetExitCodeProcess(process, &code);
        return code;
    }
};

// Ends the work and says why, on screen and in the log.
void Fail(HdProgress::State state, std::string text, const std::string& details)
{
    REXLOG_WARN("[hd] {} ({})", text.empty() ? "no Python" : text, details);
    Tell({state, 0, 0, std::move(text)});
}

// "python" can be the Microsoft Store's stand-in, which only says that there is none.
std::wstring FindPython(const std::filesystem::path& folder)
{
    for (const wchar_t* name : {L"py -3", L"python"}) {
        Program program;
        const std::string shown(name, name + std::char_traits<wchar_t>::length(name));
        if (!program.Start(std::wstring(name) + L" -c \"\"", folder)) REXLOG_INFO("[hd] {}: couldn't be started, {}", shown, GetLastError());
        else if (!program.Ended(60000)) REXLOG_WARN("[hd] {}: no answer in a minute", shown);
        else if (program.Code() == 0) return name;
        else REXLOG_INFO("[hd] {}: ended with {}", shown, program.Code());
    }
    return {};
}

void Run()
{
    Work& work = TheWork();
    const auto folder = rex::filesystem::GetExecutableFolder();
    const auto script = folder / "scripts" / "hd_menus.py", file = folder / "data" / "hd-pictures.txt";
    std::error_code error;
    // Two copies of the game would write the same files.
    const std::unique_ptr<void, decltype(&CloseHandle)> only(CreateMutexW(nullptr, FALSE, L"Local\\sf3tsoereborn-hd-pictures"), &CloseHandle);
    if (only && GetLastError() == ERROR_ALREADY_EXISTS) return Fail(HdProgress::kFailed, "Another copy of the game is making them already.", "mutex");
    if (!std::filesystem::exists(script, error))
        return Fail(HdProgress::kFailed, "The folder scripts is missing next to the game. Run Setup.bat again.", script.string());
    const std::wstring python = FindPython(folder);
    if (python.empty()) return Fail(HdProgress::kNoPython, "", "see above");
    std::filesystem::create_directories(file.parent_path(), error);
    std::filesystem::remove(file, error);

    Program program;
    if (!program.Start(python + L" \"" + script.wstring() + L"\" --progress \"" + file.wstring() + L"\"", folder))
        return Fail(HdProgress::kFailed, "It couldn't be started. Start the game again.", "error " + std::to_string(GetLastError()));
    bool ended = false;
    while (!ended) {
        ended = program.Ended(400);
        if (work.stop) {
            program.End();
            return Tell({});
        }
        if (auto progress = ReadProgress(ReadFile(file)); progress && progress->state != HdProgress::kDone) Tell(std::move(*progress));
    }
    auto last = ReadProgress(ReadFile(file));
    if (program.Code() == 0 && last && last->state == HdProgress::kDone) {
        REXLOG_INFO("[hd] the pictures are ready");
        return Tell(std::move(*last));
    }
    REXLOG_WARN("[hd] making the pictures ended with {}: {}", program.Code(), last ? last->text : "");
    if (!last || last->state != HdProgress::kFailed) last = HdProgress{HdProgress::kFailed, 0, 0, "It stopped early. Try again: it goes on where it was."};
    Tell(std::move(*last));
}

#endif

}  // namespace

constexpr const char* kStopped = "stopped.txt";  // in the pictures' folder: the player stopped it, so it doesn't start by itself
std::filesystem::path PicturesFolder() { return rex::system::ModState::ResolveModsRoot() / "hd-menus"; }
std::atomic<bool> g_left_out{false};

void LeaveOutOldPictures(std::vector<std::filesystem::path>& folders, bool may_start)
{
    const auto old = std::ranges::find_if(folders, [](const auto& each) { return each.parent_path().filename() == PicturesFolder().filename(); });
    if (old == folders.end() || FindHdPictures() != HdPictures::kOld) return;
    folders.erase(old);
    g_left_out = true;
    std::error_code error;
    const bool start = may_start && !std::filesystem::exists(PicturesFolder() / kStopped, error);
    REXLOG_INFO("[hd] the pictures are from an older version; the game's own ones show{}", start ? ", and the update starts" : "");
    if (start) StartHdPictures();
}

bool OldPicturesLeftOut() { return g_left_out; }

HdPictures FindHdPictures()
{
    const auto folder = PicturesFolder();
    std::error_code error;
    if (!std::filesystem::is_directory(folder / "textures", error)) return HdPictures::kNone;
    std::string version = ReadFile(folder / "version.txt");
    while (!version.empty() && (version.back() == '\n' || version.back() == '\r')) version.pop_back();
    return version == kVersion ? HdPictures::kReady : HdPictures::kOld;
}

void StartHdPictures()
{
#if REX_PLATFORM_WIN32
    Work& work = TheWork();
    if (work.running.exchange(true)) return;
    work.stop = false;
    std::error_code none;
    std::filesystem::remove(PicturesFolder() / kStopped, none);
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
    Tell({HdProgress::kBusy, 0, 0, "Removing them", true});
    std::thread([&work, again] {
        // Only what the script made: nothing of the game's own files is in these two.
        bool gone = true;
        for (const auto& folder : {PicturesFolder(), rex::filesystem::GetExecutableFolder() / "tools" / "hd-menus"}) {
            std::error_code error;
            std::filesystem::remove_all(folder, error);
            if (!error) continue;
            gone = false;
            REXLOG_WARN("[hd] {} couldn't be removed: {}", folder.string(), error.message());
        }
        if (!gone) {
            Tell({HdProgress::kFailed, 0, 0, "Some of the pictures are in use. Untick them, restart the game and try again."});
        } else if (!again) {
            REXLOG_INFO("[hd] the pictures were removed");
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

void OpenPythonPage()
{
#if REX_PLATFORM_WIN32
    std::wstring command = L"explorer.exe \"https://www.python.org/downloads/\"";
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION made{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &made)) return;
    CloseHandle(made.hThread);
    CloseHandle(made.hProcess);
#endif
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
