// The CRT filters: the game's SCAN LINES setting with seven choices instead of two, and a better "Smooth". See docs/crt-filter.md.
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
inline constexpr std::array<Filter, 7> kFilters = {{
    {"off", "OFF", "Off", 0},
    {"arcade", "ARCADE", "Arcade monitor", 1},
    {"trinitron", "TRINITRON", "Trinitron (sharp stripes)", 2},
    {"dots", "DOT MASK", "Dot mask (fine dots)", 3},
    {"tv", "HOME TV", "TV at home (soft)", 4},
    {"cabinet", "CABINET", "Arcade cabinet (round glass)", 5},
    {"lines", "SCAN LINES", "Scan lines only", 6},
}};
inline constexpr int kSmooth = 7;

// Which row a value of the setting is; 0 for one that isn't known
size_t RowOf(std::string_view value);

// The number the shader takes: the kind, and how strong it is (0 to 100) behind the point. The kind stays readable at any strength.
float ForShader(int kind, int percent);

// The game's options screen with the longer row. Nothing when the file isn't as expected.
std::optional<std::vector<uint8_t>> AddFilterRow(std::span<const uint8_t> flash);

// As the game starts, in this order. Prepare() says whether the filters can work here; only then is the row changed.
bool Prepare(const std::filesystem::path& settings);          // before the game's files are opened
bool Ready();
bool NeedsVulkan();  // the engine draws here in a way that the filters aren't for: Direct3D 12 on an Intel chip
void PutShader(rex::Runtime& runtime, bool with_pictures);    // once before the engine makes its shaders and once after

// Picks a filter and saves it. "Smooth edges" goes off with it, as it would smear the filter's fine pattern.
void Pick(size_t row);

}  // namespace sf3tsoereborn::video
