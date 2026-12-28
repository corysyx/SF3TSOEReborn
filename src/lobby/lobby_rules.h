// The host's dip switch menu in the online lobby, tied to the game: when it can open, what it does with the controller, and
// getting a change to the friend before a fight can start.
//
// A fight starts only when everyone in the lobby is ready, the host too (matchLobby.gfx, getReadyStatus). The menu opens only
// while the host isn't ready and keeps the controller, so no fight can start under it. It closes once the friend's PC has
// said that it has the new switches. So both PCs always go into a fight with the same ones.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "lobby/switch_menu.h"

namespace sf3tsoereborn::lobby {

// What to draw now. Safe from any thread.
struct View {
    bool in_lobby = false;
    bool hint = false;      // the host, in the lobby: show how to open the menu
    bool can_open = false;  // else the host has to stop being ready first
    std::optional<SwitchMenu> menu;
    bool sending = false;  // closed by the host, waiting for the friend's PC
    std::string add_friend;  // what LT does with the other player, if anything
    std::string notice;    // a line to show for a moment
    Words words;           // only with `menu`
};
View CurrentView();

// Called by the game's thread every frame.
void OnFrame(uint8_t* base);
// The menus told the game something, by name.
void OnScreenMessage(std::string_view message);
// The lobby screen shows this player as ready, or not.
void OnReady(uint32_t place, bool ready);
// Every time the game reads the controller. True: the game must see an untouched one.
bool TakePad(const Pad& pad);
bool PadTaken();

}  // namespace sf3tsoereborn::lobby
