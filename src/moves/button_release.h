// "Button release input" in Esc, Controls. To the game, letting go of an attack button is as good as pressing it: a special move, an EX move or
// a Super Art whose motion is done comes out by either, and so does the next hit of some target combos. A player can turn that off for himself.
// Moves that go by a held button or by fast presses don't ask here and stay as they are. How it was found, with addresses: docs/controllers.md.
// Works on the game's memory alone, without ReXGlue code, so tests/host can run it. The addresses are for the game without a title update.
#pragma once

#include <cstdint>

namespace sf3tsoereborn::moves {

// Right after the game has read a player's buttons for a frame: from here on, only presses can bring out his moves.
void OnlyPresses(uint8_t* base, int player);

// While one of these is there, the game sees no button of this player let go.
class NoReleases {
public:
    NoReleases(uint8_t* base, int player);
    ~NoReleases();
    NoReleases(const NoReleases&) = delete;
    NoReleases& operator=(const NoReleases&) = delete;

private:
    uint8_t* base_;
    uint32_t at_;
    uint8_t own_[2];
};

// Online each PC sends the other what its player holds, 32 bits for each frame, and the game winds back and plays again with exactly those. The
// highest four are never anything. One of them, set all the time, says that this player's releases don't count: so both PCs know it for every frame.
inline constexpr uint32_t kReleaseOff = 0x80000000;
void MarkInput(uint8_t* base, uint32_t at, bool off);
bool TakeMark(uint8_t* base, uint32_t at);  // whether it's there; the game gets the word without it

// The user (0 or 1: whose controller it is) that plays this side of an offline fight.
int UserOf(const uint8_t* base, int side);
int OwnUser(const uint8_t* base);  // the one who is signed in, and plays online

// A recording of a fight has the switches that it was fought with, 72 bytes. One that means nothing gets a bit for each player with releases off.
class MarkRecording {
public:
    MarkRecording(uint8_t* base, bool first, bool second);
    ~MarkRecording();
    MarkRecording(const MarkRecording&) = delete;
    MarkRecording& operator=(const MarkRecording&) = delete;

private:
    uint8_t* base_;
    uint32_t at_;
    uint8_t own_;
};
bool PlaysRecording(const uint8_t* base, int side);     // his buttons come from a recording now
bool OffInRecording(const uint8_t* base, int side);

}  // namespace sf3tsoereborn::moves
