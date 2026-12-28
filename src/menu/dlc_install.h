// Installing add-ons from the Extras page of the Esc menu, while the game runs on. dlc_files.h does the work.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "menu/dlc_files.h"

namespace sf3tsoereborn::menu {

// The game's data folder. As the game starts, and before anything else here.
void SetDlcFolder(const std::filesystem::path& data);
// The songs of the pack that the setting music_pack asks for, as a folder on top of the game's files; empty for the game's own.
std::filesystem::path ChosenMusic(const std::filesystem::path& game_files);

struct DlcWork {
    enum State { kNothing, kPicking, kLooking, kInstalling, kDone } state = kNothing;
    size_t done = 0, total = 0;
    std::vector<DlcResult> results;
    std::string problem;
    int round = 0;  // goes up when something was installed
};
DlcWork DlcProgress();
void InstallDlcFromDownloads();
void InstallDlcFromPickedFolder();  // asks which one, in Windows' own window

}  // namespace sf3tsoereborn::menu
