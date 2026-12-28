// Content > Music Packs, tied to the game: its row on the main menu, the controller, the player's choice in data/music-choice.txt, and the
// game's own list of songs in memory, where a change counts from the next song on. The choice and the menu are in music_choice.h.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

#include "lobby/switch_menu.h"

struct PPCContext;

namespace rex::ui {
class ImGuiDialog;
class ImGuiDrawer;
}  // namespace rex::ui

namespace sf3tsoereborn::menu {

// Before the game opens its files. Gives the folders of the packs that go on top of them.
std::vector<std::filesystem::path> PrepareMusic(const std::filesystem::path& data, const std::filesystem::path& game_files);
std::vector<int> MusicReady();    // the packs that can play now: those that were there as the game started
int MusicForAll();                // the pack that plays everywhere, or -1
void UseMusicForAll(int pack);    // 0: the game's own

std::unique_ptr<rex::ui::ImGuiDialog> CreateMusicOverlay(rex::ui::ImGuiDrawer* drawer);
bool OnMusicMessage(std::string_view name);  // as in colours/colour_screen.h
bool TakeMusicPad(const lobby::Pad& pad);
bool MusicPadTaken();
void OnMusicFrame(const PPCContext& ctx, uint8_t* base);  // on the game's own thread

}  // namespace sf3tsoereborn::menu
