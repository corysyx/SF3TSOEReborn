#pragma once

#include <array>
#include <optional>
#include <span>

#include "colours/colour_editor.h"
#include "colours/pick_look.h"

struct ImDrawList;
struct ImVec2;
namespace sf3tsoereborn::lobby { struct Fonts; class Canvas; }

namespace sf3tsoereborn::colours {

// A fighter's looks as the menu after picking him needs them.
struct PickLooks {
    int fighter = -1;
    std::array<Palette, kLooks> colours{};
    std::array<bool, kLooks> own{};  // changed by the player
    std::array<int, 3> shown{1, 1, 1};
    std::optional<Picture> picture;
};
// The three colours that tell his looks apart best: they show much of him, and differ much. All looks use the same three, so that the boxes compare.
std::array<int, 3> ShownColours(const Picture& picture, std::span<const Palette> looks);
// One look as a box of these three; a corner of it for one of the player's own.
void DrawChip(lobby::Canvas& canvas, float x, float y, float right, float bottom, const Palette& colours, const std::array<int, 3>& shown, bool own);

void DrawPick(ImDrawList& list, const ImVec2& window, const PickView& view, const PickLooks& looks, int player, const lobby::Fonts& fonts);
// A custom one that nothing was made of yet: its number, or 0 for a +
void DrawEmpty(lobby::Canvas& canvas, float x, float y, float right, float bottom, int number);

}  // namespace sf3tsoereborn::colours
