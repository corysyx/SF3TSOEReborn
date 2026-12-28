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
    // As a message: only effects, and nothing from a damaged one that isn't a real colour of a real row
    const std::string packed = PackEffects(11, effects);
    CHECK(packed.size() == 2 + 2 * (9 + 2));
    CHECK(UnpackEffects(packed) == (EffectColours{11, {{16, {{1, {1, 2, 3}}}}, {21, {{63, {0, 0, 0}}}}}}));
    CHECK(UnpackEffects(PackEffects(3, {})) == (EffectColours{3, {}}));
    CHECK(!UnpackEffects("") && !UnpackEffects(packed + "x") && !UnpackEffects(packed + packed.substr(2)));
    for (size_t size = 0; size < packed.size(); ++size) CHECK(size == 2 || size == 2 + 11 || !UnpackEffects(std::string_view(packed).substr(0, size)));
    CHECK(!UnpackEffects(PackEffects(0, effects)) && !UnpackEffects(PackEffects(20, effects)));
    // Everything changed doesn't fit in one packet: the flashes stay behind, and what's there is whole.
    Changes most;
    for (int row = 16; row < 26; ++row)
        for (int number = 1; number < kColours; ++number) most[row][number] = {uint8_t(row), uint8_t(number / 2), 1};
    most[52] = most[20];
    const auto fits = UnpackEffects(PackEffects(13, most));
    CHECK(PackEffects(13, most).size() <= 1400 && fits && fits->changes.contains(19) && fits->changes.contains(21) && fits->changes.contains(52));
    if (fits) for (const auto& [row, colours] : fits->changes) CHECK(colours == most[row]);
    uint32_t seed = 7;
    for (int i = 0; i < 50000; ++i) {  // damaged ones: only real rows and colours may come out
        std::string broken = packed;
        for (int k = 0; k < 3; ++k) seed = seed * 1103515245 + 12345, broken[(seed >> 8) % broken.size()] = char(seed >> 20);
        if (const auto out = UnpackEffects(broken))
            for (const auto& [row, colours] : out->changes)
                for (const auto& [number, colour] : colours) CHECK(row >= 16 && row < 64 && number >= 1 && number < 64);
    }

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
    return g_failed;
}
