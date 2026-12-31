// The HD pictures, for the Extras page of the Esc menu: downloads the upscaler and makes the pictures from the player's own files, by
// running scripts/hd_menus.py out of sight. The pictures themselves can't be offered as a download: they're the game's art.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::menu {

struct HdProgress {
    enum State { kNothing, kBusy, kDone, kFailed, kNoPython } state = kNothing;
    int done = 0, total = 0;  // pictures
    std::string text;
    bool removing = false;  // while busy: taking them away, which can't be stopped
    std::string help = {};  // when it failed: "python" or "upscaler", for a button that opens the page to get it from
    float part = -1;        // of all the work, 0 to 1: large pictures take far longer. -1: not known
    int silent = 0;         // seconds since the script last wrote anything
};

// What the script writes: state, done, total, text, help and the part in thousandths, a line each. The last two may be missing.
// Nothing for anything else.
std::optional<HdProgress> ReadProgress(std::string_view file);

// The Python in Play.bat, which Setup.bat has built the game with: the first text in quotes that ends in .exe
std::string PythonFromPlayBat(std::string_view file);

// The script's log, short enough to send and with the last lines first, as chat programs cut off the end: its last 30 lines, the newest at the
// top, and then what it says about the PC.
std::string ShortLog(std::string_view log);

// What the script has made: the pictures, the upscaler and its Python packages. Never anything else that's in the same folders, and no links.
struct HdFiles {
    std::vector<std::filesystem::path> files, folders;  // the folders go only if they're empty then
    size_t pictures = 0;
    uint64_t bytes = 0;
};
HdFiles OurHdFiles(const std::filesystem::path& mods, const std::filesystem::path& game);
size_t DeleteHdFiles(const HdFiles& ours, std::string* first_problem);  // how many are still there, as something has them open
// For later, when some were in use: a line for each file that's still there, with its size and time. And of the files there now those that are in
// such a list and still the same, as a new picture has the name of the old one.
std::string ListHdFiles(const HdFiles& ours);
HdFiles ListedHdFiles(const HdFiles& now, std::string_view list);
HdFiles HdFilesHere();  // on this PC. Looks at thousands of files, so once and not for each frame

// What's there: nothing, pictures from an older version of the script, some of them, or all. Looks at the disk, so not for each frame.
enum class HdPictures { kNone, kOld, kSome, kReady };
HdPictures FindHdPictures();

void StartHdPictures();
void StopHdPictures();  // what's made stays, and the button goes on from there
bool MayShowHdProgress();  // in the corner: it started by itself with the game
HdProgress HdPicturesProgress();
// Deletes HdFilesHere(). What the game or another program still has open goes as the game starts next time. With `again` they're downloaded and
// made anew after that.
void RemoveHdPictures(bool again);

// As the game starts, with the folders that it takes pictures from: pictures from an older version of the script are left out, as they
// show in the wrong places, and brought up to date meanwhile. Unfinished ones are gone on with. Not when the player stopped that, or
// `may_start` is false. Also deletes what couldn't be deleted last time.
void LeaveOutOldPictures(std::vector<std::filesystem::path>& folders, bool may_start);
bool OldPicturesLeftOut();

// To send to a friend: what happened last, without the player's name, folders or addresses. scripts/hd_menus.py leaves those out of its log.
std::string HdReport();

void InstallPython();       // with Windows' own installer, winget, and then StartHdPictures
void OpenUpscalerPage();    // starts the browser's download
void OpenPythonPage();  // the engine's LaunchWebBrowser isn't in the ready-made toolkit

}  // namespace sf3tsoereborn::menu
