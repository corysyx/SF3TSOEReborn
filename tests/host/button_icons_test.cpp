// The game's menus aren't in here. With screens.zip and startscreen.wad.zip as arguments, checks them all.
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>

#include "check.h"
#include "colours/menu_row.h"
#include "lobby/game_font.h"
#include "menu/button_icons.h"

using namespace sf3tsoereborn;

int main(int count, char** words)
{
    CHECK(!menu::PlayStationButtons());
    CHECK(!std::strcmp(menu::ButtonName("RT"), "RT"));
    menu::ShowPlayStationButtons(true);
    CHECK(!std::strcmp(menu::ButtonName("RT"), "R2"));
    CHECK(!std::strcmp(menu::ButtonName("A"), "Cross"));
    CHECK(!std::strcmp(menu::ButtonName("Start"), "Start"));

    CHECK(!menu::KeysShown());
    CHECK(menu::PromptName("A") == "Cross");
    const std::pair<const char*, const char*> to_begin_with[] = {{"A", "J"}, {"B", "K"}, {"X", "U"}, {"Y", "I"}, {"LT", "Y"}, {"RT", "L"},
                                                                {"LB", "H"}, {"RB", "O"}, {"START", "ENTER"}, {"BACK", "TAB"}};
    for (const auto& [button, key] : to_begin_with) CHECK(menu::KeyName(button) == key);
    menu::ShowKeys(true);
    CHECK(menu::KeysShown() && menu::PromptName("A") == "J");
    menu::SetKeyName("Start", "Space"), menu::SetKeyName("BACK", "Return"), menu::SetKeyName("A", "Semicolon,Space"), menu::SetKeyName("LT", "");
    CHECK(menu::KeyName("START") == "SPACE" && menu::KeyName("BACK") == "ENTER" && menu::KeyName("A") == ";" && menu::KeyName("LT") == "NONE");
    menu::SetKeyName("Up", "W");  // not one that our menus show
    CHECK(menu::KeyName("Up") == "Up");
    menu::ShowKeys(false);
    CHECK(!menu::KeysShown());

    std::vector<uint8_t> flash(4380, 0);  // the right size, but not the right menu
    const auto before = flash;
    CHECK(!menu::PickPlayStationIcons("flash/trainingControls.gfx", flash) && flash == before);
    flash[0xCFD] = 0x49, flash[0xCFE] = 0x12;
    CHECK(menu::PickPlayStationIcons("flash/trainingControls.gfx", flash) && flash[0xCFD] == 0x67);
    CHECK(!menu::PickPlayStationIcons("flash/trainingControls.gfx", flash));
    CHECK(!menu::PickPlayStationIcons("flash/mainMenu.gfx", flash));

    for (int i = 1; i < count && i < 3; ++i) {
        std::ifstream in(words[i], std::ios::binary);
        std::vector<uint8_t> zip{std::istreambuf_iterator<char>(in), {}};
        for (const auto name : i == 1 ? menu::MenusWithIcons() : menu::StartMenusWithIcons()) {
            auto file = lobby::FromZip(zip, name);
            CHECK(file && menu::PickPlayStationIcons(name, *file));
            const auto whole = file ? colours::ReplaceInZip(zip, name, *file) : std::nullopt;
            CHECK(whole && lobby::FromZip(*whole, name) == file);
            if (whole) zip = *whole;
        }
        if (count > i + 2) std::ofstream(words[i + 2], std::ios::binary).write(reinterpret_cast<const char*>(zip.data()), std::streamsize(zip.size()));
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
