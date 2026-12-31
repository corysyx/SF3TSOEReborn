// Who plays with what. The engine gives every controller to the first player, so a second one did nothing of its own. Here the first
// that's connected is Player 1's and the second Player 2's, and Esc, Controls, can change that, and what each player's controller does.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "menu/pads.h"

namespace rex::input {
class InputSystem;
}

namespace sf3tsoereborn::menu {

inline constexpr int kNobody = -1;

// The settings that hold all this, for saving them
std::vector<std::string> PadCvars();
// After the settings are loaded. Without an input system nothing changes.
void ConnectPads(rex::input::InputSystem* input);

// One that's connected, in the order that they came.
struct Connected {
    std::string name;
    int place = 0;
    int player = kNobody;
};
std::vector<Connected> ConnectedPads(rex::input::InputSystem& input);
void GivePad(int place, int player);
int KeyboardPlayer();
void GiveKeyboard(int player);

// With what Player 1 holds, on his controller or the keyboard: FirstPress. When the players change places it's for this time only, nothing is saved.
void SeeFirstPress(uint16_t held);

PadSetup SetupOf(int player);
void ChangeSetup(int player, const PadSetup& setup);

// Whether letting go of a button counts as pressing it for this player's moves, as in the arcade (moves/button_release.h). Any thread.
bool ReleaseInput(int player);
void SetReleaseInput(int player, bool on);

// While one of these is there, what this thread reads comes only from controllers, or only from the keyboard.
class ReadOnly {
public:
    enum class What { kAll, kPads, kKeyboard };
    explicit ReadOnly(What what);
    ~ReadOnly();
    ReadOnly(const ReadOnly&) = delete;
    ReadOnly& operator=(const ReadOnly&) = delete;

private:
    What before_;
};
// A player's controller itself, before the setup and without the keyboard.
PadState ReadRaw(rex::input::InputSystem& input, int player);

}  // namespace sf3tsoereborn::menu
