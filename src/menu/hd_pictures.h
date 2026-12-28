// The HD pictures, for the Extras page of the Esc menu: downloads the upscaler and makes the pictures from the player's own files, by
// running scripts/hd_menus.py out of sight. The pictures themselves can't be offered as a download: they're the game's art.
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace sf3tsoereborn::menu {

struct HdProgress {
    enum State { kNothing, kBusy, kDone, kFailed, kNoPython } state = kNothing;
    int done = 0, total = 0;
    std::string text;
};

// What the script writes: state, done, total and text, a line each. Nothing for anything else.
std::optional<HdProgress> ReadProgress(std::string_view file);

// What's there: nothing, pictures from an older version of the script, or all of them. Looks at the disk, so not for each frame.
enum class HdPictures { kNone, kOld, kReady };
HdPictures FindHdPictures();

void StartHdPictures();
void StopHdPictures();  // what's made stays, and the next start goes on from there
HdProgress HdPicturesProgress();

void OpenPythonPage();  // the engine's LaunchWebBrowser isn't in the ready-made toolkit

}  // namespace sf3tsoereborn::menu
