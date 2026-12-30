#include "menu/button_icons.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>

namespace sf3tsoereborn::menu {
namespace {

std::atomic<bool> g_playstation = false;
std::atomic<bool> g_keys_shown = false;

struct Key {
    std::string_view button;
    std::string name;
};
std::mutex g_keys_lock;
// As in the game's own settings to begin with (settings.cpp)
std::array<Key, 10> g_keys = {{{"A", "J"}, {"B", "K"}, {"X", "U"}, {"Y", "I"}, {"LT", "Y"}, {"RT", "L"}, {"LB", "H"}, {"RB", "O"},
                               {"START", "ENTER"}, {"BACK", "TAB"}}};

std::string Capitals(std::string_view text)
{
    std::string out(text);
    for (char& c : out)
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    return out;
}

// Where a menu compares `_global.platform` with "xbox" or "ps3" to pick a picture. Found with a decompiler (JPEXS).
struct Menu {
    std::string_view name;
    size_t size;
    std::vector<size_t> places;
};
const Menu kMenus[] = {
    {"flash/controlConfig.gfx", 84747, {0x1A45, 0x1489E}},
    {"flash/frontend.gfx", 270461, {0xDBE2, 0x40FE4}},
    {"flash/ingame.gfx", 229128, {0x3319, 0x3481, 0x4F88}},
    {"flash/leaderboards.gfx", 96424, {0x44CB}},
    {"flash/local.gfx", 80079, {0xAC8}},
    {"flash/matchLobby.gfx", 111802, {0x5FD7}},
    {"flash/options.gfx", 92109, {0x27DA}},
    {"flash/replaybrowser.gfx", 130834, {0x8742}},
    {"flash/spectateControls.gfx", 9504, {0xEC5, 0x11DA}},
    {"flash/trainingControls.gfx", 4380, {0xCFD}},
    {"startscreen/genericPopup.gfx", 234776, {0x40B1, 0x41E4, 0x4C76, 0x4F5F, 0x5398, 0x5434}},
    {"startscreen/startscreen.gfx", 306214, {0x17338, 0x173D4, 0x1741D}},
};
constexpr std::string_view kInScreens[] = {
    "flash/controlConfig.gfx", "flash/frontend.gfx", "flash/ingame.gfx", "flash/leaderboards.gfx", "flash/local.gfx",
    "flash/matchLobby.gfx", "flash/options.gfx", "flash/replaybrowser.gfx", "flash/spectateControls.gfx", "flash/trainingControls.gfx"};
constexpr std::string_view kInStart[] = {"startscreen/genericPopup.gfx", "startscreen/startscreen.gfx"};

// Flash's instructions. The console is "xbox", so "is it xbox" becomes "is it after xbox": no; and "is it ps3" becomes "is it
// after ps3" in the alphabet: yes. Both then go the PlayStation way.
constexpr uint8_t kEquals = 0x49, kGreater = 0x67, kNot = 0x12;

}  // namespace

void ShowPlayStationButtons(bool on) { g_playstation = on; }
bool PlayStationButtons() { return g_playstation; }

const char* ButtonName(const char* xbox)
{
    if (!PlayStationButtons()) return xbox;
    static constexpr std::pair<std::string_view, const char*> kNames[] = {
        {"A", "Cross"}, {"B", "Circle"}, {"X", "Square"}, {"Y", "Triangle"}, {"LB", "L1"}, {"RB", "R1"},
        {"LT", "L2"}, {"RT", "R2"}, {"Back", "Select"}, {"BACK", "SELECT"},
    };
    for (const auto& [name, theirs] : kNames)
        if (name == xbox) return theirs;
    return xbox;
}

void ShowKeys(bool on) { g_keys_shown = on; }
bool KeysShown() { return g_keys_shown; }

void SetKeyName(std::string_view xbox, std::string key)
{
    // Short, as on the keys themselves
    static constexpr std::pair<std::string_view, std::string_view> kShort[] = {
        {"RETURN", "ENTER"}, {"NUMPADENTER", "ENTER"}, {"ESCAPE", "ESC"}, {"CONTROL", "CTRL"}, {"BACKTICK", "`"}, {"MINUS", "-"},
        {"PLUS", "+"}, {"COMMA", ","}, {"PERIOD", "."}, {"SEMICOLON", ";"}, {"SLASH", "/"}, {"BACKSLASH", "\\"}, {"LBRACKET", "["},
        {"RBRACKET", "]"}, {"QUOTE", "'"}, {"", "NONE"},
    };
    key = Capitals(key.substr(0, key.find(',')));
    if (const auto found = std::ranges::find(kShort, key, [](const auto& each) { return each.first; }); found != std::end(kShort))
        key = found->second;
    const std::lock_guard lock(g_keys_lock);
    const auto found = std::ranges::find(g_keys, Capitals(xbox), &Key::button);
    if (found != g_keys.end()) found->name = std::move(key);
}

std::string KeyName(std::string_view xbox)
{
    const std::lock_guard lock(g_keys_lock);
    const auto found = std::ranges::find(g_keys, Capitals(xbox), &Key::button);
    return found != g_keys.end() ? found->name : std::string(xbox);
}

std::string PromptName(const char* xbox) { return KeysShown() ? KeyName(xbox) : ButtonName(xbox); }

bool PickPlayStationIcons(std::string_view name, std::vector<uint8_t>& flash)
{
    const auto menu = std::ranges::find(kMenus, name, &Menu::name);
    if (menu == std::end(kMenus) || flash.size() != menu->size) return false;
    const auto right = [&](size_t at) { return flash[at] == kEquals && flash[at + 1] == kNot; };
    if (!std::ranges::all_of(menu->places, right)) return false;
    for (const size_t at : menu->places) flash[at] = kGreater;
    return true;
}

std::span<const std::string_view> MenusWithIcons() { return kInScreens; }
std::span<const std::string_view> StartMenusWithIcons() { return kInStart; }

}  // namespace sf3tsoereborn::menu
