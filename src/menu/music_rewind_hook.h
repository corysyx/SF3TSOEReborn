// Where the game's own music step meets music_rewind.h
#pragma once

namespace sf3tsoereborn::menu {

// On the game's own thread, as it asks for a round's song: is this the first time in this match?
bool FirstSongOfMatch();
// On the game's own thread: the frame that it's in was wound back and is played again. What's only to be seen or heard, and isn't part of what
// the game saves, belongs to the frame that's played for the first time.
bool FramePlayedAgain();

}  // namespace sf3tsoereborn::menu
