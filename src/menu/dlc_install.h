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
    bool stage = false;  // it's about the old stages or the old songs, not DLC
    bool songs = false;  // and it's at the songs now, or only made those
    std::string songs_problem;  // as `problem`, for the songs
};
DlcWork DlcProgress();
void InstallDlcFromDownloads();
void InstallDlcFromPickedFolder();  // asks which one, in Windows' own window
// old_stages.h and old_music.h; the same, for the folder of the player's Double Impact disc: all the stages, and then the songs that the music packs
// don't have. A problem with the songs leaves the stages as they are, and the other way round.
void MakeStagesFromPickedFolder();
// As the game starts: stages that were made by an older version and lack something now are made again by themselves, if the disc is still where
// it was the last time, or in the player's Downloads. Otherwise they stay as they are, and the Extras page says what to do.
void MakeOlderStagesAgain();
void MakeSongsFromPickedFolder();  // only the songs, for who has the stages
void StopMakingSongs();            // nothing is changed then
void RemoveOldSongs();
size_t OldSongsHere();             // how many are made and whole
bool OldSongsChanged();            // since the game started: it knows them after a restart

}  // namespace sf3tsoereborn::menu
