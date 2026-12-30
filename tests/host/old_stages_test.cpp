// The packing, and a stage from a made-up disc file. With <folder of the disc> <data>: the player's own.
#include "menu/old_stages.h"

#include <algorithm>
#include <cstdio>
#include <random>

#include "lobby/game_font.h"

using namespace sf3tsoereborn::menu;

namespace {
int g_failed = 0;
#define CHECK(x) \
    if (!(x)) std::printf("line %d: %s\n", __LINE__, #x), ++g_failed

bool Same(const StageBytes& plain)
{
    const StageBytes packed = Pack(plain);
    const auto back = sf3tsoereborn::lobby::Inflate(std::span(packed).subspan(2, packed.size() - 6), plain.size());
    return back && std::ranges::equal(*back, plain);
}
}  // namespace

int main(int count, char** words)
{
    std::mt19937 random(7);
    CHECK(Same({}) && Same({5}) && Same(StageBytes(16384, 0)) && Same(StageBytes(70000, 9)));
    for (const int kinds : {2, 5, 64, 256}) {
        StageBytes bytes(16384);
        for (size_t i = 0; i < bytes.size(); ++i) bytes[i] = random() % 3 && i > 300 ? bytes[i - 1 - random() % 300] : uint8_t(random() % unsigned(kinds));
        CHECK(Same(bytes));
    }

    // A disc's file: every square its own few colours, all there
    StageBytes disc;
    const auto word = [&](unsigned v) { disc.push_back(uint8_t(v)), disc.push_back(uint8_t(v >> 8)); };
    for (int square = 0; square < 4096; ++square) {
        if (square > 200 && square % 3) {
            word(0x8000u | unsigned(random() % 200));
            continue;
        }
        word(4);
        for (int i = 0; i < 4; ++i) word(0x8000u | (random() & 0x7FFF));
        for (int i = 0; i < 128; ++i) disc.push_back(uint8_t(random() & 0x33));
    }
    const auto files = MakePier(disc);
    CHECK(files && files->colours.size() == 8192);
    size_t at = 0, tiles = 0;
    while (files && at + 16 <= files->pictures.size()) {
        const auto& b = files->pictures;
        const auto big = [&](size_t i) { return size_t(b[i]) << 24 | size_t(b[i + 1]) << 16 | size_t(b[i + 2]) << 8 | b[i + 3]; };
        const size_t size = big(at + 4), boxes = big(at + 12);
        CHECK(b[at] == 'p' && b[at + 1] == 'T' && at + size <= b.size() && boxes >= 1 && boxes <= 64);
        size_t covered = 0;
        for (size_t i = 0; i < boxes; ++i) covered += size_t((b[at + 18 + 3 * i] >> 4) + 1) * size_t((b[at + 18 + 3 * i] & 15) + 1);
        CHECK(covered == 64);
        const size_t from = at + 16 + 3 * boxes;
        const auto dots = sf3tsoereborn::lobby::Inflate(std::span(b).subspan(from + 2, at + size - from - 6), 16384);
        CHECK(dots && dots->size() == 16384 && std::ranges::all_of(*dots, [](uint8_t d) { return d < 64; }));
        at += (size + 3) / 4 * 4, ++tiles;
    }
    CHECK(tiles == 57);  // as many as the stage has that it's in place of
    CHECK(!MakePier(std::span(disc).first(5000)) && !MakePier({}));

    if (count > 2) {
        const std::string problem = AddPier(words[1], words[2]);
        std::printf("%s\n", problem.empty() ? "made" : problem.c_str());
        CHECK(problem.empty() && PierOn(words[2]));
        UsePier(words[2], false);
        CHECK(HasPier(words[2]) && !PierOn(words[2]));
        UsePier(words[2], true);
        CHECK(PierOn(words[2]) && !AddPier(words[2], words[2]).empty());
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
