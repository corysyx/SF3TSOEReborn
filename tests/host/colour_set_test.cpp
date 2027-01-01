#include "check.h"
#include "colours/colour_set.h"

#include <vector>

using namespace sf3tsoereborn::colours;

int main()
{
    CHECK(ToGame({31, 0, 0}) == 0xFC00 && ToGame({0, 31, 0}) == 0x83E0 && ToGame({0, 0, 31}) == 0x801F);
    for (int v = 0; v < 0x8000; ++v) CHECK(ToGame(FromGame(uint16_t(v))) == (v | 0x8000));

    CHECK(ToFull(0) == 0 && ToFull(31) == 255 && ToFull(16) == 132);

    const Changes changes = {{0, {{2, {31, 28, 10}}, {63, {0, 0, 31}}}}, {12, {{1, {1, 2, 3}}}}};
    CHECK(ToText(changes) == "outfit 0\n2 = 31 28 10\n63 = 0 0 31\noutfit 12\n1 = 1 2 3\n");
    CHECK(FromText(ToText(changes)) == changes);
    CHECK(FromText("# mine\r\n\r\noutfit 0\r\n2=31 28 10\r\n63 = 0 0 31\r\noutfit 12\r\n1 = 1 2 3") == changes);
    CHECK(FromText("") == Changes{});
    std::string problem;
    CHECK(!FromText("outfit 0\n2 = 31 28\n", &problem) && problem == "line 2");
    for (const char* bad : {"2 = 1 2 3", "outfit 13", "outfit -1", "outfit", "outfit 0\n0 = 1 2 3", "outfit 0\n64 = 1 2 3",
                            "outfit 0\n2 = 32 0 0", "outfit 0\n2 = 1 2 3 4", "outfit 0\n2 = 1 2 x", "outfit 0\nhello", "outfit 16", "effect 0", "effect 15", "effect 26", "effect 31", "effect 64"})
        CHECK(!FromText(bad));

    const Changes effects = {{2, {{9, {9, 9, 9}}}}, {16, {{1, {1, 2, 3}}}}, {21, {{63, {0, 0, 0}}}}};
    CHECK(FromText(ToText(effects)) == effects && ToText(effects).ends_with("effect 21\n63 = 0 0 0\n"));
    std::vector<uint8_t> whole(0xE00);
    Apply(effects, whole);
    CHECK(whole[16 * 128 + 2] == 0x43 && whole[21 * 128 + 126] == 0 && whole[21 * 128 + 127] == 0x80);
    std::vector<uint8_t> file(0xE00, 0x55);
    Apply(changes, file);
    CHECK(file[4] == 0x8A && file[5] == 0xFF);  // 1 11111 11100 01010, low byte first
    CHECK(file[126] == 0x1F && file[127] == 0x80);
    CHECK(file[12 * 128 + 2] == 0x43 && file[12 * 128 + 3] == 0x84);
    size_t untouched = 0;
    for (const uint8_t b : file) untouched += b == 0x55;
    CHECK(untouched == file.size() - 6);
    std::vector<uint8_t> small(200, 0x55);
    Apply(changes, small);  // room for outfit 0 only
    CHECK(small[4] == 0x8A);

    // Gill's glow in the player's colours. A step that is the row's own colours in other places: his from those places, and nothing else moves.
    GlowRow normal{}, his{}, step{};
    for (int i = 0; i < kGillGlows; ++i) normal[size_t(i)] = {uint8_t(i / 2), uint8_t(31 - i / 2), uint8_t(i % 32)};
    his = normal;
    for (int i = 17; i <= 31; ++i) his[size_t(i)] = {uint8_t(i - 16), 30, 0};
    for (int i = 0; i < kGillGlows; ++i) step[size_t(i)] = normal[size_t(i >= 17 && i < 31 ? i + 1 : i >= 1 && i < 15 ? i + 1 : i)];
    GlowRow shown = step;
    GlowInHisColours(normal, his, shown);
    for (int i = 0; i < kGillGlows; ++i) CHECK(shown[size_t(i)] == (i >= 17 && i <= 31 ? his[size_t(i < 31 ? i + 1 : i)] : step[size_t(i)]));
    shown = step;
    GlowInHisColours(normal, normal, shown);  // nothing changed: exactly the game's
    CHECK(shown == step);
    // A colour that no place has: the nearest one's, lighter or darker by as much. White and black stay what they are.
    for (int i = 34; i <= 41; ++i) normal[size_t(i)] = {0, 0, 31};
    normal[33] = {20, 20, 0}, his = normal, his[33] = {0, 10, 20};
    const auto one = [&](Colour painted) {
        GlowRow row = normal;
        row[33] = painted;
        GlowInHisColours(normal, his, row);
        return row[33];
    };
    CHECK(one({20, 20, 0}) == (Colour{0, 10, 20}) && one({10, 10, 0}) == (Colour{0, 5, 10}) && one({31, 31, 31}) == (Colour{31, 31, 31}));
    const Colour lighter = one({24, 24, 8});
    CHECK(lighter.red > 0 && lighter.green > 10 && lighter.blue > 20 && lighter.blue > lighter.green && lighter.green > lighter.red);
    // A side never takes the other side's colour, even where that is nearer
    normal[1] = {31, 0, 0}, normal[17] = {30, 0, 0}, his = normal, his[1] = {0, 31, 0};
    GlowRow sides = normal;
    sides[17] = {31, 0, 0};
    GlowInHisColours(normal, his, sides);
    CHECK(sides[17] == (Colour{31, 0, 0}) && sides[1] == (Colour{0, 31, 0}));
    return g_failed;
}
