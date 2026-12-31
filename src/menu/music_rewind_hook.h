// Where the game's own music step meets music_rewind.h
#pragma once

namespace sf3tsoereborn::menu {

// On the game's own thread, as it asks for a round's song: is this the first time in this match?
bool FirstSongOfMatch();

}  // namespace sf3tsoereborn::menu
