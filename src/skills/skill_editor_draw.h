#pragma once

#include "lobby/switch_menu_draw.h"
#include "skills/skill_editor.h"

struct ImDrawList;
struct ImVec2;

namespace sf3tsoereborn::skills {

void Draw(ImDrawList& list, const ImVec2& window, const Editor& editor, const lobby::Fonts& fonts, double seconds);

}  // namespace sf3tsoereborn::skills
