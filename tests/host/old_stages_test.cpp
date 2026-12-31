// The packing, and a stage from a made-up disc file. With <folder of the disc> <data>: the player's own.
#include "menu/old_stages.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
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
    std::vector<unsigned> known;  // the colours of the square that the disc's colours are found by
    for (int square = 0; square < 4096; ++square) {
        if (square == 2022) {
            word(30);
            for (unsigned i = 0; i < 30; ++i) known.push_back(0x100 + i * 37), word(0x8000u | known.back());
            for (int i = 0; i < 256; ++i) disc.push_back(uint8_t(i % 30));
            continue;
        }
        if (square > 200 && square % 3) {
            word(0x8000u | unsigned(random() % 200));
            continue;
        }
        word(4);
        for (int i = 0; i < 4; ++i) word(0x8000u | (random() & 0x7FFF));
        for (int i = 0; i < 128; ++i) disc.push_back(uint8_t(random() & 0x33));
    }
    // Its pieces: five things of one 16 by 16 piece each, all of them dot 7 in row 2 of the colours
    while (disc.size() % 2048) disc.push_back(0);
    const size_t start = disc.size();
    const auto number = [&](size_t v) { word(unsigned(v & 0xFFFF)), word(unsigned(v >> 16)); };
    constexpr size_t kThing = 0x60, kDots = 0x70;
    for (const size_t v : {size_t(1), size_t(1), size_t(0), size_t(0), size_t(5), kDots, size_t(0), size_t(0)}) number(v);
    word(0);
    for (int i = 0; i < 5; ++i) word(unsigned(-8 + 40 * i) & 0xFFFF), word(unsigned(-100) & 0xFFFF), word(0), number(kThing), word(0);
    disc.resize(start + kThing);
    for (const unsigned v : {72u, 0u, 1u, 1u, 0u, 0x202u, 0u, 0x5000u}) word(v);
    number(1), number(8), disc.push_back(7);
    for (int i = 0; i < 128; ++i) disc.push_back(0x7F);  // 32 more of the same
    // The disc's game: the colours somewhere else than on the disc that this was written with
    StageBytes game(9000);
    for (int i = 0; i < 9000; ++i) game[size_t(i)] = 0xFF;
    constexpr size_t kColours = 1234;
    const auto set = [&](size_t row, size_t i, unsigned v) { game[kColours + 128 * row + 2 * i] = uint8_t(v), game[kColours + 128 * row + 2 * i + 1] = uint8_t(v >> 8); };
    for (size_t row = 0; row < 18; ++row) set(row, 0, 0);
    for (size_t i = 0; i < known.size(); ++i) set(15, i + 1, known[i]);
    set(2, 7, 0x7C1F);
    const auto files = MakePier(disc, game);
    CHECK(files && !MakePier(disc, std::span(game).first(1000)) && !MakePier(std::span(disc).first(start), game));
    CHECK(files && files->colours.size() == 8192);
    size_t at = 0, tiles = 0;
    while (files && at + 16 <= files->pictures.size() && files->pictures[at + 1] == 'T') {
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
    CHECK(tiles == 62);  // the far picture whole, the near one as many as the stage has that it's in place of
    // The game's own way through the file (0x822E7BB4): only this ends it.
    CHECK(at + 4 == files->pictures.size() && std::equal(files->pictures.end() - 4, files->pictures.end(), "pEND"));
    {
        const auto folder = std::filesystem::temp_directory_path() / "old_stages_test";
        const auto file = PierFolder(folder) / "Stage" / "stage13.ppg";
        std::filesystem::create_directories(file.parent_path());
        const auto write = [&](size_t size) { std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(files->pictures.data()), std::streamsize(size)); };
        write(files->pictures.size() - 4);
        CHECK(PierIsWhole(folder));
        MendPier(folder);
        CHECK(std::filesystem::file_size(file) == files->pictures.size() && PierIsWhole(folder));
        MendPier(folder);
        CHECK(std::filesystem::file_size(file) == files->pictures.size());
        write(200);
        CHECK(!PierIsWhole(folder));
        std::filesystem::remove_all(folder);
        CHECK(!PierIsWhole(folder));
        MendPier(folder);
    }
    CHECK(!MakePier(std::span(disc).first(5000), game) && !MakePier({}, {}));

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
