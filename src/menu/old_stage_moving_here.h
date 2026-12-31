// Shows what moves on an old stage in the running game: moving.bin (old_stage_moving_file.h) is read beside the game, and the parts that change are written
// over the dots of the game's own tiles. Pictures only: nothing of it is in what the game keeps for a match online, so two players may see different things.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

#include "menu/old_stage_file.h"

namespace sf3tsoereborn::menu {

// All of these but the last are for the game's own thread.

// The files of a stage are asked for: an old one, or (nothing) one of the game's own. Returns at once; a thread of its own does the reading.
void LoadMoving(const std::filesystem::path& folder, const OldStageFiles& files);
void NothingMoves();
// The game has made its tiles from the files that were last asked for
void TilesAreMade(const uint8_t* base);
// It lets go of one of its pictures, by its number, or of all (0). Before it does.
void PictureGoes(uint32_t number);
// The stage is drawn, while the fight goes on or while it's paused
void StageIsDrawn(const uint8_t* base);
// The screen is dark and both pictures are put back to where a round begins
void RoundBegins(const uint8_t* base);

// Once for each picture that's shown, between two of them, from the thread that draws: ModRegistry::RegisterTick
void OnShownPicture();

}  // namespace sf3tsoereborn::menu
