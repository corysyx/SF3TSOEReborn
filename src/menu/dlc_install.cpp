#include "menu/dlc_install.h"

#include <atomic>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

#include <rex/cvar.h>
#include <rex/logging/macros.h>
#include <rex/platform.h>

#include "menu/old_music.h"
#include "menu/old_stages.h"
#include "menu/old_stages_here.h"

#if REX_PLATFORM_WIN32
#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>
#include <shobjidl.h>
#ifdef _MSC_VER
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uuid.lib")
#endif
#endif

namespace sf3tsoereborn::menu {
namespace {

namespace fs = std::filesystem;

struct Work {
    std::mutex mutex;
    DlcWork now;
    fs::path data;
    bool running = false;
    std::atomic<bool> stop{false};        // the songs: the player doesn't want them after all
    std::atomic<size_t> songs{0};         // how many are there
    std::atomic<bool> songs_changed{false};
};
// Never taken down: its thread may still be at it when the game closes
Work& TheWork()
{
    static Work* const work = new Work;
    return *work;
}

template <typename Change>
void Tell(Change change)
{
    Work& work = TheWork();
    const std::lock_guard lock(work.mutex);
    change(work.now);
}

#if REX_PLATFORM_WIN32

struct OnThisThread {  // Windows' own windows need this
    const bool ready = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
    ~OnThisThread()
    {
        if (ready) CoUninitialize();
    }
};

fs::path Downloads()
{
    wchar_t* path = nullptr;
    fs::path folder;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &path))) folder = path;
    CoTaskMemFree(path);
    return folder;
}

// Nothing when the player closed the window without picking one.
std::optional<fs::path> AskFolder(HWND above, const wchar_t* title)
{
    const OnThisThread windows;
    IFileOpenDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) return {};
    std::optional<fs::path> picked;
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->SetTitle(title);
    IShellItem* item = nullptr;
    if (SUCCEEDED(dialog->Show(above)) && SUCCEEDED(dialog->GetResult(&item))) {
        wchar_t* path = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) picked = path;
        CoTaskMemFree(path);
        item->Release();
    }
    dialog->Release();
    return picked;
}

#else

fs::path Downloads()
{
    const char* home = std::getenv("HOME");
    return home ? fs::path(home) / "Downloads" : fs::path();
}

#endif

void Install(const fs::path& folder)
{
    fs::path data;
    Tell([&](DlcWork& now) {
        now.state = DlcWork::kLooking;
        data = TheWork().data;
    });
    const auto packages = FindDlc(folder);
    Tell([&](DlcWork& now) {
        now.state = DlcWork::kInstalling;
        now.total = packages.size();
    });
    for (const auto& package : packages) {
        DlcResult result = InstallDlc(package, data);
        const char* const what = result.kind == DlcResult::kInstalled ? "installed" : result.kind == DlcResult::kThere ? "there already" : "failed";
        REXLOG_INFO("[add-ons] {}: {} {}", result.title, what, result.why);
        Tell([&](DlcWork& now) {
            ++now.done;
            if (result.kind == DlcResult::kInstalled) ++now.round;
            now.results.push_back(std::move(result));
        });
    }
    Tell([&](DlcWork& now) {
        now.state = DlcWork::kDone;
        if (packages.empty()) now.problem = "No DLC for this game was found there. If yours is in a zip file, unzip it first.";
    });
}

// The songs that the music packs don't have, from the same disc (old_music.h). All or none.
std::string MakeSongs(const fs::path& folder, const fs::path& data)
{
    Work& work = TheWork();
    work.stop = false;
    Tell([](DlcWork& now) {
        now.state = DlcWork::kLooking;
        now.stage = now.songs = true;
        now.done = now.total = 0;
    });
    const auto track = FindDisc(folder);
    if (!track) return "No Double Impact disc in that folder. It needs the big file, Track 3, taken out of the zip.";
    const std::string problem = AddOldMusic([&](std::string_view path) { return FromDisc(*track, path); }, data, [&](size_t done, size_t all) {
        Tell([&](DlcWork& now) {
            now.state = DlcWork::kInstalling;
            now.done = done, now.total = all;
        });
        return !work.stop;
    });
    const size_t here = OldMusicHere(data).size();
    if (problem.empty()) work.songs_changed = true;
    work.songs = here;
    REXLOG_INFO("[music] making the old songs: {}; {} are there", problem.empty() ? "done" : problem, here);
    return problem;
}

void MakeStages(const fs::path& folder, bool stages, bool songs)
{
    fs::path data;
    Tell([&](DlcWork& now) {
        now.state = DlcWork::kLooking;
        now.stage = true;
        data = TheWork().data;
    });
    std::string problem, songs_problem;
    if (stages) {
        problem = AddStages(folder, data, [](size_t done, size_t all) {
            Tell([&](DlcWork& now) {
                now.state = DlcWork::kInstalling;
                now.done = done, now.total = all;
            });
            return true;
        });
        LookForOldStages(data);
        REXLOG_INFO("[stages] making them: {}", problem.empty() ? "done" : problem);
    }
    // Without a disc there it's said once, by the stages
    if (songs && (!stages || FindDisc(folder))) songs_problem = MakeSongs(folder, data);
    Tell([&](DlcWork& now) {
        now.state = DlcWork::kDone;
        now.songs = songs && !stages;
        now.problem = problem;
        now.songs_problem = songs_problem;
        if (stages && problem.empty()) ++now.round;
    });
}

// Runs `work` on a thread of its own, one at a time.
template <typename Do>
void Start(DlcWork::State state, Do work)
{
    Work& all = TheWork();
    {
        const std::lock_guard lock(all.mutex);
        if (all.running) return;
        all.running = true;
        const int round = all.now.round;
        all.now = {};
        all.now.state = state;
        all.now.round = round;
    }
    std::thread([work = std::move(work), &all] {
        try {
            work();
        } catch (const std::exception& problem) {
            REXLOG_WARN("[add-ons] installing stopped: {}", problem.what());
            Tell([](DlcWork& now) {
                now.state = DlcWork::kDone;
                now.problem = "It stopped early. Try again.";
            });
        }
        const std::lock_guard lock(all.mutex);
        all.running = false;
    }).detach();
}

}  // namespace

void SetDlcFolder(const fs::path& data)
{
    Work& work = TheWork();
    const std::lock_guard lock(work.mutex);
    work.data = fs::absolute(data);
    work.songs = OldMusicHere(work.data).size();
}

DlcWork DlcProgress()
{
    Work& work = TheWork();
    const std::lock_guard lock(work.mutex);
    return work.now;
}

void InstallDlcFromDownloads()
{
    Start(DlcWork::kLooking, [] { Install(Downloads()); });
}

void InstallDlcFromPickedFolder()
{
#if REX_PLATFORM_WIN32
    const HWND game = GetForegroundWindow();  // the player has just clicked in it
    Start(DlcWork::kPicking, [game] {
        if (const auto folder = AskFolder(game, L"Pick the folder that your DLC is in")) Install(*folder);
        else Tell([](DlcWork& now) { now.state = DlcWork::kNothing; });
    });
#else
    InstallDlcFromDownloads();
#endif
}

namespace {

void MakeFromPickedFolder(bool stages)
{
#if REX_PLATFORM_WIN32
    const HWND game = GetForegroundWindow();
    Start(DlcWork::kPicking, [game, stages] {
        Tell([&](DlcWork& now) { now.stage = true, now.songs = !stages; });
        if (const auto folder = AskFolder(game, L"Pick the folder with your Double Impact disc (Track 3)")) MakeStages(*folder, stages, true);
        else Tell([](DlcWork& now) { now.state = DlcWork::kNothing; });
    });
#else
    Start(DlcWork::kLooking, [stages] { MakeStages(Downloads(), stages, true); });
#endif
}

}  // namespace

void MakeStagesFromPickedFolder() { MakeFromPickedFolder(true); }

void MakeOlderStagesAgain()
{
    if (!OldStagesStill()) return;
    Start(DlcWork::kLooking, [] {
        fs::path data;
        Tell([&](DlcWork& now) {
            now.stage = true;
            data = TheWork().data;
        });
        auto disc = DiscOfLastTime(data);
        if (!disc) disc = FindDisc(Downloads());
        if (!disc) {
            REXLOG_INFO("[stages] the disc isn't where it was, so the older stages stay as they are until they're made again from the Extras page");
            Tell([](DlcWork& now) { now.state = DlcWork::kNothing, now.stage = false; });
            return;
        }
        if (!FirstTry(data, *disc)) {
            REXLOG_INFO("[stages] some stages are still older ones: making them again from this disc was tried before. The Extras page can do it");
            Tell([](DlcWork& now) { now.state = DlcWork::kNothing, now.stage = false; });
            return;
        }
        REXLOG_INFO("[stages] older stages are made again by themselves, from a disc that's still here");
        MakeStages(*disc, true, false);
    });
}
void MakeSongsFromPickedFolder() { MakeFromPickedFolder(false); }

void StopMakingSongs() { TheWork().stop = true; }

void RemoveOldSongs()
{
    // Some hundred files: not on the thread that draws
    Start(DlcWork::kLooking, [] {
        Work& work = TheWork();
        fs::path data;
        Tell([&](DlcWork& now) {
            now.stage = now.songs = true;
            data = work.data;
        });
        const bool gone = DropOldMusic(data);
        work.songs = OldMusicHere(data).size();
        if (gone) work.songs_changed = true;
        REXLOG_INFO("[music] the old songs: {}", gone ? "go as the game starts the next time" : "couldn't be deleted");
        Tell([&](DlcWork& now) {
            now.state = DlcWork::kDone;
            now.songs_problem = gone ? "" : "They couldn't be deleted. Restart the game and try again.";
        });
    });
}

size_t OldSongsHere() { return TheWork().songs; }
bool OldSongsChanged() { return TheWork().songs_changed; }

}  // namespace sf3tsoereborn::menu
