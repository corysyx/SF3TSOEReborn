#pragma once

#include <string>

#include "combos/combo_editor.h"
#include "combos/combo_player.h"
#include "lobby/switch_menu_draw.h"

struct ImDrawList;
struct ImVec2;

namespace sf3tsoereborn::combos {

void Draw(ImDrawList& list, const ImVec2& window, const Editor& editor, const lobby::Fonts& fonts);

// The line in a fight: which combo a click of the stick plays, and how the last one went.
struct Strip {
    int fighter = 0;
    size_t number = 0, of = 0;  // counts from 0; how many he has
    Combo combo;
    bool playing = false;
    size_t at = 0, wrong = 0;
    Player::Result result = Player::Result::kNone;
};
void DrawStrip(ImDrawList& list, const ImVec2& window, const Strip& strip, const lobby::Fonts& fonts);

}  // namespace sf3tsoereborn::combos
