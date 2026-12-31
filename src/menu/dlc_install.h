// Installing add-ons from the Extras page of the Esc menu, while the game runs on. dlc_files.h does the work.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "menu/dlc_files.h"

namespace sf3tsoereborn::menu {

// The game's data folder. As the game starts, and before anything else here.
void SetDlcFolder(const std::filesystem::path& data);

struct DlcWork {
    enum State { kNothing, kPicking, kLooking, kInstalling, kDone } state = kNothing;
    size_t done = 0, total = 0;
    std::vector<DlcResult> results;
    std::string problem;
    int round = 0;  // goes up when something was installed
    bool stage = false;  // it's about the old stages, not DLC
};
DlcWork DlcProgress();
void InstallDlcFromDownloads();
void InstallDlcFromPickedFolder();  // asks which one, in Windows' own window
void MakeStagesFromPickedFolder();  // old_stages.h; the same, for the folder of the player's Double Impact disc: all of them

}  // namespace sf3tsoereborn::menu
