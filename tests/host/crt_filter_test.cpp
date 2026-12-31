// The game's options screen isn't in here. With screens.zip as an argument, checks the real one too, and writes the changed one to a second argument.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

#include "check.h"
#include "lobby/game_font.h"
#include "video/crt_filter.h"
#include "video/final_picture_shader.h"
#include "video/final_picture_spirv.h"

using namespace sf3tsoereborn::video;

namespace {

void Put(std::vector<uint8_t>& to, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) to.push_back(uint8_t(value >> (8 * i)));
}

// A Flash file with one set of steps, which ends as the real one's does
std::vector<uint8_t> Movie(std::string_view name, std::vector<uint8_t> end)
{
    std::vector<uint8_t> steps{0x88};
    std::string words("\2\0btnArr5\0btnArr6\0%screenFilter\0", 32);
    words += name;
    words += '\0';
    Put(steps, uint32_t(words.size()), 2);
    steps.insert(steps.end(), words.begin(), words.end());
    steps.resize(steps.size() + 80, 0x17);
    steps.insert(steps.end(), end.begin(), end.end());
    std::vector<uint8_t> flash{'G', 'F', 'X', 10, 0, 0, 0, 0, 0, 0, 24, 1, 0};
    Put(flash, 12 << 6 | 63, 2);
    Put(flash, uint32_t(steps.size()), 4);
    flash.insert(flash.end(), steps.begin(), steps.end());
    Put(flash, 0, 2);
    for (int i = 0; i < 4; ++i) flash[4 + size_t(i)] = uint8_t(flash.size() >> (8 * i));
    return flash;
}

bool Has(const std::vector<uint8_t>& data, std::string_view text)
{
    return std::string(data.begin(), data.end()).find(text) != std::string::npos;
}

// Goes through a screen's steps one by one, as Flash would find them: each has to end where the next starts, a function's steps inside the
// function, and a jump at the start of a step of the same function. `functions` gets the names in the order they're made.
bool WellFormed(const std::vector<uint8_t>& steps, size_t from, size_t to, std::vector<std::string>& functions)
{
    std::set<size_t> starts{to};
    std::vector<size_t> jumps;
    size_t at = from;
    while (at < to) {
        starts.insert(at);
        const uint8_t step = steps[at];
        if (step < 0x80) {
            ++at;
            continue;
        }
        if (at + 3 > to) return false;
        const size_t next = at + 3 + (steps[at + 1] | size_t(steps[at + 2]) << 8);
        if (next > to) return false;
        if (step == 0x99 || step == 0x9D) jumps.push_back(next + size_t(int16_t(steps[next - 2] | steps[next - 1] << 8)));
        const size_t name = at + 3;
        at = next;
        if (step != 0x9B && step != 0x8E) continue;  // the two kinds of function: the name comes first, the size of its steps last
        const size_t body = steps[next - 2] | size_t(steps[next - 1]) << 8;
        if (body > to - next) return false;
        functions.emplace_back(reinterpret_cast<const char*>(&steps[name]));
        if (!WellFormed(steps, next, next + body, functions)) return false;
        at = next + body;
    }
    return at == to && std::ranges::all_of(jumps, [&](size_t jump) { return starts.contains(jump); });
}

// The same for the part of a file that has the options screen's steps. They end with a 0.
bool StepsAreWellFormed(const std::vector<uint8_t>& flash, std::vector<std::string>& functions)
{
    size_t at = 8 + (5 + 4 * size_t(flash[8] >> 3) + 7) / 8 + 4;
    while (at + 6 <= flash.size()) {
        const size_t head = flash[at] | size_t(flash[at + 1]) << 8;
        const bool is_long = (head & 63) == 63;
        size_t size = head & 63;
        if (is_long) size = flash[at + 2] | size_t(flash[at + 3]) << 8 | size_t(flash[at + 4]) << 16 | size_t(flash[at + 5]) << 24;
        const size_t body = at + (is_long ? 6 : 2);
        if (size > flash.size() - body) return false;
        const std::string_view own(reinterpret_cast<const char*>(&flash[body]), size);
        if (head >> 6 == 12 && own.find("btnArr6") != own.npos) return size && !flash[body + size - 1] && WellFormed(flash, body, body + size - 1, functions);
        at = body + size;
    }
    return false;
}

// What the new row adds, in a screen that has the steps well formed
void CheckCurveRow(const std::vector<uint8_t>& flash)
{
    std::vector<std::string> functions;
    CHECK(StepsAreWellFormed(flash, functions));
    // Ours come last, so they're the ones that count; the screen's own are kept under another name before that
    const std::vector<std::string> ours{"createButtons", "setToggles", "navMenu", "btnPress", "sendToggleMessage"};
    CHECK(functions.size() >= ours.size() && std::equal(ours.begin(), ours.end(), functions.end() - std::ptrdiff_t(ours.size())));
    for (const std::string& name : ours) CHECK(Has(flash, name + "Before"));
    for (const auto& curve : kCurves) CHECK(Has(flash, std::string(1, '\0') + curve.row + std::string(1, '\0')));
    CHECK(Has(flash, kCurveRowName) && Has(flash, kCurvePicked) && Has(flash, kCurveShown));
}

}  // namespace

int main(int count, char** words)
{
    CHECK(RowOf("off") == 0 && RowOf("cabinet") == 5 && RowOf("lines") == 6 && RowOf("something") == 0);

    // The shader takes the kind as the whole part and the strength from the rest
    for (const auto& filter : kFilters)
        for (const auto& draw : kDrawFilters)
            for (const bool bars : {false, true})
                for (int percent = 0; percent <= 100; ++percent)
                    for (int curve = 0; curve < int(kCurves.size()); ++curve) {
                    // As final_picture.hlsl and .frag take it apart
                    float number = ForShader(filter.shader, percent, draw.shader, curve);
                    CHECK((number == 0) == (!filter.shader && !draw.shader && !curve));
                    number += bars ? 16.0f : 0.0f;
                    const int curved = int(std::floor(number / 512.0f));
                    number -= float(curved) * 512.0f;
                    CHECK(curved == curve);
                    const int drawn = int(std::floor(number / 32.0f));
                    number -= float(drawn) * 32.0f;
                    CHECK(drawn == draw.shader && (number >= 16.0f) == bars);
                    if (bars) number -= 16.0f;
                    const float whole = std::floor(number + 0.001f);
                    CHECK(whole == float(filter.shader) && whole < 16);
                    CHECK(!filter.shader || std::abs((number - whole) * 2 - float(percent) / 100) < 0.01f);
                }
    for (size_t i = 0; i < kFilters.size(); ++i) CHECK(RowOf(kFilters[i].value) == i && kFilters[i].shader == int(i));
    for (size_t i = 0; i < kDrawFilters.size(); ++i) CHECK(DrawRowOf(kDrawFilters[i].value, 2) == i && kDrawFilters[i].games < 3);
    for (size_t i = 0; i < kCurves.size(); ++i) CHECK(CurveRowOf(kCurves[i].value) == i);
    CHECK(CurveRowOf("something") == 0 && std::string_view(kCurves[0].value) == "auto" && std::string_view(kCurves[1].value) == "off");
    CHECK(DrawRowOf("game", 0) == 0 && DrawRowOf("game", 1) == 1 && std::string_view(kDrawFilters[DrawRowOf("game", 2)].value) == "none" && DrawRowOf("", 0) == 0);

    const std::vector<uint8_t> init{0x96, 7, 0, 7, 0, 0, 0, 0, 8, 0x4A, 0x3D, 0x17, 0};
    const auto movie = Movie("%scanLines", init);
    const auto longer = AddFilterRow(movie);
    CHECK(longer && Has(*longer, "CRT FILTER") && !Has(*longer, "%scanLines") && Has(*longer, "TRINITRON") && Has(*longer, std::string("\0DRAW FILTER  \0", 15)) && !Has(*longer, "%screenFilter") && Has(*longer, "XBR SQUARE"));
    CHECK(longer && longer->size() == ((*longer)[4] | size_t((*longer)[5]) << 8));
    CHECK(longer && std::equal(init.begin(), init.end(), longer->end() - 2 - std::ptrdiff_t(init.size())));
    if (longer) CheckCurveRow(*longer);
    CHECK(!AddFilterRow(Movie("%scanLine", init)));
    CHECK(!AddFilterRow(Movie("%scanLines", {0x17, 0x17, 0})));
    CHECK(!AddFilterRow(std::span(movie).first(40)) && !AddFilterRow({}));

    CHECK(std::string_view(reinterpret_cast<const char*>(kFinalPictureShader), 4) == "DXBC");
    CHECK((kFinalPictureShader[24] | size_t(kFinalPictureShader[25]) << 8) == (sizeof kFinalPictureShader & 0xFFFF));

    CHECK(kFinalPictureSpirv[0] == 0x03 && kFinalPictureSpirv[1] == 0x02 && kFinalPictureSpirv[2] == 0x23 && kFinalPictureSpirv[3] == 0x07);
    CHECK(sizeof kFinalPictureSpirv % 4 == 0);

    if (count > 1) {
        std::ifstream in(words[1], std::ios::binary);
        const std::vector<uint8_t> zip{std::istreambuf_iterator<char>(in), {}};
        const auto options = sf3tsoereborn::lobby::FromZip(zip, "flash/options.gfx");
        const auto changed = options ? AddFilterRow(*options) : std::nullopt;
        CHECK(changed);
        std::vector<std::string> before;
        CHECK(options && StepsAreWellFormed(*options, before));  // the check itself, on the game's own steps
        for (const char* name : {"createButtons", "setToggles", "navMenu", "btnPress", "sendToggleMessage", "init"})
            CHECK(std::ranges::count(before, std::string(name)) == 1);  // what ours take the place of, and what calls them
        if (changed) CheckCurveRow(*changed);
        // For scripts/testing/options_screen_check.py, which plays the screen
        if (changed && count > 2) std::ofstream(words[2], std::ios::binary).write(reinterpret_cast<const char*>(changed->data()), std::streamsize(changed->size()));
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
