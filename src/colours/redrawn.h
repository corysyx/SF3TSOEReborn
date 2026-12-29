// Poses that a fighter doesn't have, for moves that he takes from another one (moves/versions.h). Ryu, Ken, Sean and Akuma are the same drawing
// underneath, with the same numbers for skin, suit and gloves. So the other one's picture in his own colours, with his own head on it, is him.
// They're made on the player's PC from his own game's files. Standard library only.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "colours/fighter_picture.h"

namespace sf3tsoereborn::colours {

struct Redrawn { int fighter, from, picture; };  // who it's for, whose it is, and which; counted from the first one of each
std::span<const Redrawn> AllRedrawn();
int WhichRedrawn(int fighter, int from, int picture);  // among those, or -1

// `file` gives a fighter's file of pictures, by the game's number. Nothing when something in them isn't as expected.
std::optional<Picture> Redraw(const Redrawn& which, const std::function<std::span<const uint8_t>(int)>& file);

// Ryu's belt in its own colour (kBelt), for when his own pictures have it too.
void OwnBelt(Picture& picture, const Redrawn& which);

}  // namespace sf3tsoereborn::colours
