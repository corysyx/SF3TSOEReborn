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

// The same with numbers, of a pictures' folder (mods/hd-menus). "Ready" is only said when every picture that was made is still there: a folder
// with the right version and nothing in it once counted as ready, and then nothing was ever made.
struct HdState {
    HdPictures kind = HdPictures::kNone;
    size_t on_disk = 0;         // pictures of ours that are there
    size_t gone = 0;            // made once (made.txt), but no longer there
    size_t others = 0;          // pictures that the engine takes and that aren't ours
    int left = -1, total = -1;  // still to make, and of how many (unfinished.txt); -1: not known
    std::string version;        // of the script that made them; empty: none
    bool stopped = false;       // the player pressed Stop: stopped.txt
};
HdState HdPicturesIn(const std::filesystem::path& folder, std::string_view version_now);
HdState HdPicturesState();  // of this PC
// For the menu: "412 of your pictures are finished and show after a restart. 158 are still to make."
std::string HdStateWords(const HdState& state);

// Work that starts by itself with the game has to get somewhere. After kHdTries starts in a row without one new picture it waits for the
// player: making them shares the graphics card with the game, and should that ever end the game, it would do so at every start.
constexpr int kHdTries = 3;
struct HdTries {
    size_t pictures = 0;  // that were there at the last start
    int tries = 0;        // starts since a new one came
};
HdTries ReadHdTries(std::string_view file);
std::string WriteHdTries(const HdTries& tries);
bool MayStartByItself(HdTries& tries, size_t pictures_now);  // counts this start

// Why nothing runs though pictures are missing, for the corner of the screen: else the game would just show its own, without a word.
enum class HdWaits { kNo, kOld, kStopped, kGaveUp };
const char* HdWaitingNote(HdWaits why);

// From the script's running.txt ("game 1234" or "window 1234"): the number of a script that a game started. When no game is at it any more,
// that one was left behind, and holds the lock that keeps everything else out.
std::optional<uint32_t> ScriptOfAGame(std::string_view running);

// The first five lines of the report: which state this PC is in. The rest of a report is cut off by chat programs, or not read.
struct HdReportFacts {
    std::string game_version, tool_version;
    std::string graphics;  // how the game draws: Vulkan or Direct3D 12
    std::string cards;     // the PC's graphics cards
    HdState pictures;
    bool on = true;        // the tick in the menu
    bool shown = true;     // the engine was given the folder as the game started
    std::string now;       // what the menu shows: "running, last news 3 seconds ago"
    std::string_view log;  // the script's
    long long log_age = -1;  // seconds since it was written; -1: there's none
};
std::string HdReportHead(const HdReportFacts& facts);

void StartHdPictures(bool by_itself = false);
void StopHdPictures();  // what's made stays, and the button goes on from there
bool MayShowHdProgress();  // in the corner: it started by itself with the game, or would have
std::string HdIdleNote();  // for there, when nothing runs: why not, or nothing
bool HdGaveUp();           // it didn't start by itself this time, as the last starts brought no new picture
HdProgress HdPicturesProgress();
// Deletes HdFilesHere(). What the game or another program still has open goes as the game starts next time. With `again` they're downloaded and
// made anew after that.
void RemoveHdPictures(bool again);

// As the game starts, with the folders that it takes pictures from: pictures from an older version of the script are left out, as they
// show in the wrong places, and brought up to date meanwhile. Unfinished ones are gone on with. Not when the player stopped that, or
// `may_start` is false. Also deletes what couldn't be deleted last time.
void LeaveOutOldPictures(std::vector<std::filesystem::path>& folders, bool may_start);
bool OldPicturesLeftOut();

// As the game starts: the folders that the engine takes pictures from, after LeaveOutOldPictures. Writes HdShownLine() to the log.
void PicturesGiven(const std::vector<std::filesystem::path>& folders);
// What the engine did with them in this session, as far as we can see it: "Vulkan, 570 found, 34 shown in this session, 0 failed".
// Empty when there are no pictures.
std::string HdShownLine();

// To send to a friend: what happened last, without the player's name, folders or addresses. scripts/hd_menus.py leaves those out of its log.
std::string HdReport();

void InstallPython();       // with Windows' own installer, winget, and then StartHdPictures
void OpenUpscalerPage();    // starts the browser's download
void OpenPythonPage();  // the engine's LaunchWebBrowser isn't in the ready-made toolkit

}  // namespace sf3tsoereborn::menu
