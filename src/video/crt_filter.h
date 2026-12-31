// The filters of a fight's picture. DRAW FILTER, the game's FILTER with more choices: how the arcade's dots are drawn. CRT FILTER, in the place of
// SCAN LINES: an old screen on top of that. Both can be on. See docs/crt-filter.md.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace rex {
class Runtime;
}

namespace sf3tsoereborn::video {

struct Filter {
    const char* value;  // of the setting `crt_filter`
    const char* row;    // on the game's own options screen
    const char* words;  // in the Esc menu
    int shader;         // Type() in shaders/crt.glsl
};
// In the order of the game's row
inline constexpr std::array<Filter, 15> kFilters = {{
    {"off", "OFF", "Off", 0},
    {"arcade", "ARCADE", "Arcade monitor", 1},
    {"trinitron", "TRINITRON", "Trinitron (sharp stripes)", 2},
    {"dots", "DOT MASK", "Dot mask (fine dots)", 3},
    {"tv", "HOME TV", "TV at home (soft)", 4},
    {"cabinet", "CABINET", "Arcade cabinet (round glass)", 5},
    {"lines", "SCAN LINES", "Scan lines only", 6},
    {"light", "LIGHT", "Light (a little of everything)", 7},
    {"cga", "CGA MONITOR", "CGA monitor (black gaps)", 8},
    {"vga", "VGA MONITOR", "VGA monitor (each line twice)", 9},
    {"glowdots", "DOTS OF LIGHT", "Dots of light", 10},
    {"trinitron-tv", "TRINITRON TV", "Trinitron TV (round from side to side)", 11},
    {"old-tv", "OLD TV", "Old TV (soft, round, dark corners)", 12},
    {"handheld", "HANDHELD", "Handheld (a grid of small windows)", 13},
    {"mono", "BLACK AND WHITE", "Black and white TV", 14},
}};

struct DrawFilter {
    const char* value;  // of the setting `draw_filter`
    const char* row;
    const char* words;
    int shader;         // Drawn() in shaders/draw.glsl
    uint8_t games;      // what the game's own setting has then: 0 crisp, 1 smooth, 2 none
};
inline constexpr std::array<DrawFilter, 13> kDrawFilters = {{
    {"crisp", "CRISP", "Crisp (the arcade's dots)", 0, 0},
    {"smooth", "SMOOTH", "Smooth (round outlines)", 1, 1},
    {"hd-smooth", "HD SMOOTH", "HD smooth (outlines and shades)", 2, 1},
    {"scale2x", "SCALE2X", "Scale2x", 3, 1},
    {"scale3x", "SCALE3X", "Scale3x", 4, 1},
    {"eagle", "EAGLE", "Eagle", 5, 1},
    {"hq", "HQ", "HQ (soft outlines)", 6, 1},
    {"xbr-square", "XBR SQUARE", "xBR, square", 7, 1},
    {"xbr-round", "XBR ROUND", "xBR, round", 8, 1},
    {"bold", "BOLD", "Bold (thick outlines)", 9, 1},
    {"blend", "BLEND", "Blend", 10, 1},
    {"soft", "SOFT", "Soft (blurred)", 11, 1},
    {"none", "NONE", "None (the game's own)", 0, 2},
}};

// CURVED SCREEN, a row of our own under CRT FILTER: how round the screen's front is, whatever the CRT filter says.
struct CurveChoice {
    const char* value;  // of the setting `screen_curve`
    const char* row;
    const char* words;
};
// In the order of the row, and the number the shader takes
inline constexpr std::array<CurveChoice, 5> kCurves = {{
    {"auto", "AUTO", "As the CRT filter has it"},
    {"off", "OFF", "Off (flat)"},
    {"slight", "SLIGHT", "Slight"},
    {"medium", "MEDIUM", "Medium"},
    {"strong", "STRONG", "Strong"},
}};
inline constexpr std::string_view kCurveRowName = "CURVED SCREEN";
// What the options screen tells the game, with the row's number behind it ("CurvedScreen3"), and under which name the game tells it that number
inline constexpr std::string_view kCurvePicked = "CurvedScreen", kCurveShown = "curvedScreen";

// Which row a value of the setting is; 0 for one that isn't known
size_t RowOf(std::string_view value);
size_t CurveRowOf(std::string_view value);
// The same for the draw filter. One that was never picked is "game": then it's what the game's own setting says.
size_t DrawRowOf(std::string_view value, uint8_t games);
size_t DrawRow();  // the one in use

// The number the shader takes: the CRT filter's kind, how strong it is (0 to 100) behind the point, 32 times the draw filter's and 512 times the
// curve's. All of them stay readable at any strength. 0: none of them.
float ForShader(int kind, int percent, int draw, int curve);

// The game's options screen with the longer rows and the new one. Nothing when the file isn't as expected.
std::optional<std::vector<uint8_t>> AddFilterRow(std::span<const uint8_t> flash);

// As the game starts, in this order. Prepare() says whether the filters can work here; only then is the row changed.
bool Prepare(const std::filesystem::path& settings);          // before the game's files are opened
bool Ready();
bool NeedsVulkan();  // the engine draws here in a way that the filters aren't for: Direct3D 12 on an Intel chip
void PutShader(rex::Runtime& runtime, bool with_pictures);    // once before the engine makes its shaders and once after

// Picks a filter and saves it. "Smooth edges" goes off with it, as it would smear the filter's fine pattern.
void Pick(size_t row);
void PickDraw(size_t row);
void PickCurve(size_t row);

}  // namespace sf3tsoereborn::video
