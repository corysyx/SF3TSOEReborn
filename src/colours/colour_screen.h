// The colour menu, tied to the game: its row on the main menu, the controller, the player's files, and the drawing.
#pragma once

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "colours/colour_set.h"
#include "colours/projectiles.h"
#include "lobby/switch_menu.h"

namespace rex { class Runtime; }
namespace rex::ui {
class ImGuiDialog;
class ImGuiDrawer;
}  // namespace rex::ui

namespace sf3tsoereborn::colours {

// data/colours/NN.txt of a fighter, by the game's number. Nothing when there's none, or when it has a mistake.
Changes LoadChanges(int fighter);  // also kHitSparks (0 and 1: the players) and kLifeBars (0)
// data/colours/projectiles/NN.txt: what a fighter's projectiles look like. Nothing when there's none, or when it has a mistake.
ButtonSwaps LoadSwaps(int fighter);
std::vector<uint8_t> RyuWithOwnBelt();  // his pictures, see fighter_picture.h
std::filesystem::path GameFiles();  // the folder with the player's game
// The hit sparks' colours for players 1 and 2, as the game has them inside (colour_hook.cpp).
std::array<std::array<Colour, kColours>, 2> BuiltInSparks();
// Online: show the colours, effects and projectiles that the other player made. The player's choice, in the colour menu and in the Esc menu.
bool ShowsOther();
void ShowOther(bool show);  // and keeps it
// Something of the other player's was left out because of that (colour_hook.cpp), and whether to say so on the screen now.
void SaidHidden();
bool SaysHidden();

// Before the game starts: from now on it sees its files with the changed main menu among them. The copy goes in `copies`.
void MountMenuRow(rex::Runtime& runtime, const std::filesystem::path& game_files, const std::filesystem::path& copies,
                  std::span<const std::filesystem::path> music = {});
std::unique_ptr<rex::ui::ImGuiDialog> CreateColourOverlay(rex::ui::ImGuiDrawer* drawer);

// Everything the menus tell the game (0x822734A8). True: it was our row, which the game doesn't know.
bool OnScreenMessage(std::string_view name);
// Every time the game reads the controller. True: the game must see an untouched one.
bool TakePad(const lobby::Pad& pad);
bool PadTaken();
void PadIsMenus();  // instead of TakePad, while the Esc menu has the controller

// Online: which of the two fighters is played on this PC, 0 or 1 (colour_hook.cpp). Nothing offline.
std::optional<uint32_t> OwnPlayer(const uint8_t* base);

}  // namespace sf3tsoereborn::colours
