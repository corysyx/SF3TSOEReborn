// The HD pictures, for the Extras page of the Esc menu: downloads the upscaler and makes the pictures from the player's own files, by
// running scripts/hd_menus.py out of sight. The pictures themselves can't be offered as a download: they're the game's art.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::menu {

struct HdProgress {
    enum State { kNothing, kBusy, kDone, kFailed, kNoPython } state = kNothing;
    int done = 0, total = 0;
    std::string text;
    bool removing = false;  // while busy: taking them away, which can't be stopped
};

// What the script writes: state, done, total and text, a line each. Nothing for anything else.
std::optional<HdProgress> ReadProgress(std::string_view file);

// What's there: nothing, pictures from an older version of the script, or all of them. Looks at the disk, so not for each frame.
enum class HdPictures { kNone, kOld, kReady };
HdPictures FindHdPictures();

void StartHdPictures();
void StopHdPictures();  // what's made stays, and the button goes on from there
HdProgress HdPicturesProgress();
// Takes away the pictures, the upscaler and what was kept for it. With `again` they're downloaded and made anew after that.
void RemoveHdPictures(bool again);

// As the game starts, with the folders that it takes pictures from: pictures from an older version of the script are left out, as they
// show in the wrong places, and brought up to date meanwhile. Not when the player stopped that, or `may_start` is false.
void LeaveOutOldPictures(std::vector<std::filesystem::path>& folders, bool may_start);
bool OldPicturesLeftOut();

void OpenPythonPage();  // the engine's LaunchWebBrowser isn't in the ready-made toolkit

}  // namespace sf3tsoereborn::menu
