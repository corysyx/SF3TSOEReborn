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
                            "outfit 0\n2 = 32 0 0", "outfit 0\n2 = 1 2 3 4", "outfit 0\n2 = 1 2 x", "outfit 0\nhello"})
        CHECK(!FromText(bad));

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
