// Shows what moves on an old stage in the running game: moving.bin (old_stage_moving_file.h) is read beside the game, and the parts that change are written
// over the dots of the game's own tiles. Also changes the whole stage for another place between two rounds. Pictures only: nothing of it is in what the game keeps for a match online, so two players may see different things.
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

#include "menu/old_stage_file.h"

namespace sf3tsoereborn::menu {

// All of these but the last are for the game's own thread. Those that return a bool say whether another place is shown from now on, with a far speed of its own.

// The files of a stage are asked for: an old one, or (nothing) one of the game's own. Returns at once; threads of their own do the reading.
// `by_round`: the folders of the places in round 1, 2, and from 3 on; empty when it's this one in all of them. Round 1 is always `folder`.
void LoadMoving(const std::filesystem::path& folder, const OldStageFiles& files, const std::vector<std::filesystem::path>& by_round);
void NothingMoves();
// The game is about to make its tiles from the file that's in its memory. That gets round 1's place again if it was changed and not loaded anew.
void BeforeTiles(uint8_t* base);
// The game has made its tiles from the files that were last asked for
void TilesAreMade(const uint8_t* base);
// It lets go of one of its pictures, by its number, or of all (0). Before it does.
void PictureGoes(uint32_t number);
// The stage is drawn, while the fight goes on or while it's paused
bool StageIsDrawn(uint8_t* base);
// The screen is dark and both pictures are put back to where a round begins
bool RoundBegins(uint8_t* base);

// The stage's file of pictures as the game has it in its memory, all of the room that's set aside for it. Empty when there's none.
std::span<uint8_t> PicturesInMemory(uint8_t* base);

// Once for each picture that's shown, between two of them, from the thread that draws: ModRegistry::RegisterTick
void OnShownPicture();

}  // namespace sf3tsoereborn::menu
