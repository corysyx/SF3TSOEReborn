// The purple K.O. burst after a custom combo, the parts that need no game: the colours, and the choice of what's written to the textures. With
// <Stage/Ake3rd.ppg of the game>: the same for its real rows. With a file name after it: writes the rows there, the game's and then the purple ones,
// four bytes a colour as the graphics card has them, so that a picture can be made of both. With a third: the rows as the game's own code made them,
// to compare.
#include "rules/combo_finish_look.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>
#include <vector>

#include "check.h"

using namespace sf3tsoereborn::rules;

namespace {
using Bytes = std::vector<uint8_t>;

std::optional<Bytes> ReadAll(const char* path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    return Bytes(std::istreambuf_iterator<char>(in), {});
}
uint32_t Big(const Bytes& bytes, size_t at, int size)
{
    uint32_t value = 0;
    for (int i = 0; i < size; ++i) value = value << 8 | bytes[at + size_t(i)];
    return value;
}

// The file's rows of colours as 0x822E68D8 finds them: pieces with a name and a length, up to "pEND"; the first "pPAL" has them
std::optional<BurstRows> RowsInFile(const Bytes& file)
{
    for (size_t at = 0; at + 16 <= file.size();) {
        const uint32_t name = Big(file, at, 4), length = Big(file, at + 4, 4);
        if (name == 0x70454E44) return {};
        if (name != 0x7050414C) {
            at += (size_t(length) + 3) & ~size_t(3);
            if (length < 8) return {};
            continue;
        }
        // Not packed, 64 colours a row, 1 bit and three times 5, three rows
        if (file[at + 10] & 3 || (file[at + 11] & 3) != 1 || Big(file, at + 12, 2) != 0x1555 || Big(file, at + 14, 2) != kBurstRows) return {};
        if (at + 16 + 2 * kBurstRows * kBurstColours > file.size()) return {};
        BurstRows rows;
        for (int row = 0; row < kBurstRows; ++row)
            for (int i = 0; i < kBurstColours; ++i)
                rows[size_t(row)][size_t(i)] = OnCard(uint16_t(Big(file, at + 16 + 2 * size_t(row * kBurstColours + i), 2)));
        return rows;
    }
    return {};
}

void Put(Bytes& out, const BurstRows& rows)
{
    for (const auto& row : rows)
        for (const uint32_t colour : row)
            for (int i = 3; i >= 0; --i) out.push_back(uint8_t(colour >> (8 * i)));
}

struct Sums {
    long red = 0, green = 0, blue = 0;
};
Sums SumsOf(const BurstRows& rows)
{
    Sums sums;
    for (const auto& row : rows)
        for (const uint32_t colour : row) sums.red += colour >> 16 & 255, sums.green += colour >> 8 & 255, sums.blue += colour & 255;
    return sums;
}

void Colours()
{
    // As the game's own code makes them (0x82382C18 run on these)
    CHECK(OnCard(0xFC80) == 0xFFFF2000);
    CHECK(OnCard(0x0000) == 0x00000000);
    CHECK(OnCard(0xFFFF) == 0xFFFFFFFF);
    CHECK(OnCard(0x7FFF) == 0x00FFFFFF);
    CHECK(OnCard(0x8421) == 0xFF080808);

    // Orange to violet, yellow to pink; white, grey, black and what's see-through stay
    CHECK(PurpleOf(0xFFFF2000) == 0xFFAC0CFF);
    CHECK(PurpleOf(0xFFFFFF00) == 0xFFC660FF);
    CHECK(PurpleOf(0xFFFFFFFF) == 0xFFFFFFFF);
    CHECK(PurpleOf(0xFF808080) == 0xFF808080);
    CHECK(PurpleOf(0xFF000000) == 0xFF000000);
    CHECK(PurpleOf(0x00FF2000) == 0x00AC0CFF);
    CHECK(PurpleOf(0x12345678) >> 24 == 0x12);
    for (uint32_t colour = 0; colour < 0x1000000; colour += 0x10305) {
        const uint32_t purple = PurpleOf(colour);
        CHECK((purple & 255) == (colour >> 16 & 255));  // its blue is the red that was
        CHECK(purple >> 24 == 0);
    }
}

BurstRows MadeUp(uint32_t seed)
{
    BurstRows rows;
    for (auto& row : rows)
        for (uint32_t& colour : row) colour = OnCard(uint16_t((seed = seed * 1103515245 + 12345) >> 8));
    return rows;
}

void Choice(const BurstRows& orange)
{
    const BurstRows purple = PurpleOf(orange);
    CHECK(purple != orange);
    BurstLook look;
    // A Super Art's first: nothing to do. Then a custom combo's, picture after picture.
    CHECK(!look.Drawn(orange, false));
    const BurstRows* wanted = look.Drawn(orange, true);
    CHECK(wanted && *wanted == purple);
    CHECK(!look.Drawn(purple, true));
    CHECK(!look.Drawn(purple, true));
    // The next round ends by a Super Art: back to the game's own, and it stays
    wanted = look.Drawn(purple, false);
    CHECK(wanted && *wanted == orange);
    CHECK(!look.Drawn(orange, false));
    // Taken back online and played again the other way, before anything was written
    wanted = look.Drawn(orange, true);
    CHECK(wanted && *wanted == purple);
    wanted = look.Drawn(orange, false);
    CHECK(!wanted);

    // A new match: the game made them anew, while ours were purple. They aren't taken for ours.
    wanted = look.Drawn(orange, true);
    CHECK(wanted && *wanted == purple);
    CHECK(!look.Drawn(purple, true));
    CHECK(!look.Drawn(orange, false));
    wanted = look.Drawn(orange, true);
    CHECK(wanted && *wanted == purple);
    // And with other colours in them, whatever they may be: those are the game's from then on
    const BurstRows other = MadeUp(7);
    wanted = look.Drawn(other, true);
    CHECK(wanted && *wanted == PurpleOf(other));
    wanted = look.Drawn(PurpleOf(other), false);
    CHECK(wanted && *wanted == other);

    // One that has never seen the game's own and finds purple takes that for the game's: it can't know better, and it never writes purple over purple
    // twice
    BurstLook late;
    wanted = late.Drawn(purple, false);
    CHECK(!wanted);
}
}  // namespace

int main(int argc, char** argv)
{
    Colours();
    Choice(MadeUp(1));
    if (argc > 1) {
        const auto file = ReadAll(argv[1]);
        const auto rows = file ? RowsInFile(*file) : std::nullopt;
        CHECK(rows);
        if (rows) {
            Choice(*rows);
            const BurstRows purple = PurpleOf(*rows);
            // The burst is orange and yellow: much red, little blue. Ours has the red for its blue and no more green than blue.
            const Sums before = SumsOf(*rows), after = SumsOf(purple);
            CHECK(before.red > 2 * before.blue && before.green > before.blue);
            CHECK(after.blue == before.red && after.blue > after.green && after.red > after.green);
            std::printf("the game's: red %ld green %ld blue %ld; ", before.red, before.green, before.blue);
            std::printf("purple: red %ld green %ld blue %ld\n", after.red, after.green, after.blue);
            Bytes out;
            Put(out, *rows);
            if (argc > 3) {
                // 256 colours a row there, of which the first 64 are the row
                const auto made = ReadAll(argv[3]);
                CHECK(made && made->size() == size_t(kBurstRows) * 1024);
                for (int row = 0; made && made->size() == size_t(kBurstRows) * 1024 && row < kBurstRows; ++row)
                    CHECK(std::equal(out.begin() + 256 * row, out.begin() + 256 * (row + 1), made->begin() + 1024 * row));
            }
            Put(out, purple);
            if (argc > 2) {
                std::ofstream to(argv[2], std::ios::binary);
                CHECK(bool(to.write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()))));
            }
        }
    }
    if (g_failed) return 1;
    std::printf("combo_finish_look_test: ok\n");
    return 0;
}
