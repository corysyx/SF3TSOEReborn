#include "menu/hd_pictures.h"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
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

// As in HD-Menus.bat. "python" can be the Microsoft Store's stand-in, which only says that there is none.
std::wstring FindPython(const std::filesystem::path& folder)
{
    for (const wchar_t* name : {L"py -3", L"python"}) {
        Program program;
        if (program.Start(std::wstring(name) + L" -c \"\"", folder) && program.Ended(20000) && program.Code() == 0) return name;
    }
    return {};
}

void Run()
{
    Work& work = TheWork();
    const auto folder = rex::filesystem::GetExecutableFolder();
    const auto script = folder / "scripts" / "hd_menus.py", file = folder / "data" / "hd-pictures.txt";
    std::error_code error;
    if (!std::filesystem::exists(script, error))
        return Tell({HdProgress::kFailed, 0, 0, "The folder scripts is missing next to the game. Run Setup.bat again."});
    const std::wstring python = FindPython(folder);
    if (python.empty()) return Tell({HdProgress::kNoPython, 0, 0, ""});
    std::filesystem::create_directories(file.parent_path(), error);
    std::filesystem::remove(file, error);

    Program program;
    if (!program.Start(python + L" \"" + script.wstring() + L"\" --progress \"" + file.wstring() + L"\"", folder))
        return Tell({HdProgress::kFailed, 0, 0, "It couldn't be started."});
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

HdPictures FindHdPictures()
{
    const auto folder = rex::system::ModState::ResolveModsRoot() / "hd-menus";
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
    Tell({HdProgress::kBusy, 0, 0, "Starting"});
    std::thread([&work] {
        Run();
        work.running = false;
    }).detach();
#else
    Tell({HdProgress::kFailed, 0, 0, "Run scripts/hd_menus.py with Python."});
#endif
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

void StopHdPictures() { TheWork().stop = true; }

HdProgress HdPicturesProgress()
{
    Work& work = TheWork();
    const std::lock_guard lock(work.mutex);
    return work.progress;
}

}  // namespace sf3tsoereborn::menu
