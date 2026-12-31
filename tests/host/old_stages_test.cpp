// The packing, the list of stages, and a stage from a made-up disc file. With <folder of the disc> <data>: all of them from the player's own.
#include "menu/old_stages.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>

#include "lobby/game_font.h"
#include "menu/old_stage_file.h"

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
    // The game's own way through the file (0x822E7BB4): only "pEND" ends it. How fast the far picture moves is behind that.
    const auto whole = files ? LookThrough(files->pictures) : std::nullopt;
    CHECK(whole && whole->tiles == kAllTiles && whole->speed == (FarSpeed{0xC000, 0xC000}) && at + 4 + kFarMark == files->pictures.size());
    CHECK(!MakePier(std::span(disc).first(5000), game) && !MakePier({}, {}));

    // What the list says has to be possible: everything within the pictures, from the back to the front, each folder once.
    std::set<std::string_view> ids;
    std::set<int> numbers;
    for (const OldStage& stage : OldStages()) {
        const Recipe& recipe = stage.recipe;
        CHECK(stage.number >= 0 && stage.number <= 62 && numbers.insert(stage.number).second);
        CHECK(ids.insert(stage.id).second && !stage.name.empty() && (stage.game == 1 || stage.game == 2));
        CHECK(std::ranges::all_of(stage.id, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; }));
        for (const auto line : stage.lines)
            CHECK(!line.empty() && line.size() <= 26 && std::ranges::all_of(line, [](char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '\''; }));
        CHECK(stage.far_x <= 0x10000 && stage.far_y && stage.far_y <= 0x14000);
        for (const Box& box : recipe.boxes)
            CHECK(box.onto <= kNear && box.layer >= 1 && box.layer <= 3 && box.x >= 0 && box.y >= 0 && box.x + box.wide <= 1024 && box.y + box.high <= 512 &&
                  box.sheet < 2 && box.from_x + box.wide <= 1024 && box.from_y + box.high <= 1024);
        CHECK(std::ranges::is_sorted(recipe.things, std::greater<>{}, &Thing::depth) && recipe.things.empty() == recipe.colours.empty());
        for (const Copy& copy : recipe.copies)
            CHECK(copy.x >= 0 && copy.y >= 0 && copy.x + copy.wide <= 1024 && copy.y + copy.high <= 512 && copy.from_x >= 0 && copy.from_y >= 0 &&
                  copy.from_x + copy.wide <= 1024 && copy.from_y + copy.high <= 512);
        const std::string text = StageText(stage);
        CHECK(text.starts_with("name ") && std::ranges::count(text, '\n') == 5);
    }
    CHECK(ids.contains("san-francisco"));
    {
        // The same made-up disc by another list: one thing turned round, and one that isn't there
        OldStage stage = *std::ranges::find(OldStages(), "san-francisco", &OldStage::id);
        const Thing turned[]{{kNear, 80, 0, 1, 300, 300, 0, true, false, false}}, missing[]{{kNear, 80, 1, 0, 300, 300, 0, false, false, false}};
        const ColourRows rows[]{{0, 0, 18, 1}};
        stage.recipe.things = turned, stage.recipe.colours = rows;
        CHECK(MakeStage(stage, disc, game));
        stage.recipe.things = missing;
        CHECK(!MakeStage(stage, disc, game));
        stage.recipe.things = turned, stage.recipe.set = 1;
        CHECK(!MakeStage(stage, disc, game));
    }

    if (count > 2) {
        const auto start = std::chrono::steady_clock::now();
        size_t asked = 0;
        const std::string problem = AddStages(words[1], words[2], [&](size_t done, size_t all) { return done == asked++ && all == OldStages().size(); });
        std::printf("%s, %.1f s\n", problem.empty() ? "made" : problem.c_str(), std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        CHECK(problem.empty() && asked == OldStages().size());
        for (const OldStage& stage : OldStages()) {
            std::string wrong;
            const auto real = ReadOldStage(StageFolder(words[2], stage.id), wrong);
            const auto look = real ? LookThrough(real->pictures) : std::nullopt;
            if (!look) std::printf("%s: %s\n", std::string(stage.id).c_str(), wrong.c_str());
            CHECK(look && look->tiles == kAllTiles && look->speed == (FarSpeed{int32_t(stage.far_x), int32_t(stage.far_y)}));
        }
        CHECK(!AddStages(words[2], words[2]).empty());
        for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(words[2]) / "stages")) CHECK(!entry.path().has_extension());
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
