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
#include "menu/old_stages_moving.h"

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
        CHECK(text.starts_with("name ") && std::ranges::count(text, '\n') == 6);
        CHECK(text.find("\nmade ") != std::string::npos);
    }
    CHECK(ids.contains("san-francisco"));
    // In front of the fighters, by the lists: the village's railing, and the hot spring because a match goes from one to the other
    CHECK(HasFrontPicture("ng-ryu-village") && HasFrontPicture("ng-hot-spring") && HasFrontPicture("ng-london-dusk") && HasFrontPicture(NightWaterfall().id));
    CHECK(!HasFrontPicture("san-francisco") && !HasFrontPicture("2i-snowy-hot-spring") && !HasFrontPicture("no such stage"));
    CHECK(std::ranges::count_if(OldStages(), [](const OldStage& stage) { return HasFrontPicture(stage.id); }) == 21);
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

    // What the list of what moves says has to be possible too.
    ids.clear();
    for (const MovingStage& moving : MovingStages()) {
        const auto stage = std::ranges::find(OldStages(), moving.id, &OldStage::id);
        CHECK(stage != OldStages().end() && ids.insert(moving.id).second && !moving.things.empty());
        if (stage == OldStages().end()) continue;
        CHECK(std::ranges::all_of(moving.instead, [&](size_t i) { return i < stage->recipe.things.size(); }));
        CHECK(std::ranges::all_of(moving.instead_boxes, [&](size_t i) { return i < stage->recipe.boxes.size(); }));
        for (const MovingThing& thing : moving.things) {
            const int start = thing.when & 3;
            CHECK(thing.when < 64 && start != 3 && !(start == kDecided && thing.when & kUntilDecided) && (!(thing.when & kIbukiLost) || start == kDecided || thing.when & kUntilDecided));
            CHECK(!(thing.when & (kFromLoser | kFromCamera)) || (start == kDecided && thing.onto == kNear && (thing.when & (kFromLoser | kFromCamera)) != (kFromLoser | kFromCamera)));
            CHECK(thing.onto <= kNear && thing.rounds && thing.rounds <= 7 && thing.again < thing.steps.size() && thing.steps.size() <= 0xFFFF);
            CHECK(std::ranges::all_of(thing.steps, [&](const MovingStep& step) { return step.frames && step.which >= kNothingShown && (thing.boxes.empty() || step.which < int(thing.boxes.size())); }));
            for (const MovingBox& box : thing.boxes)
                CHECK(box.sheet < 2 && box.wide > 0 && box.high > 0 && box.from_x >= 0 && box.from_y >= 0 && box.from_x + box.wide <= 1024 && box.from_y + box.high <= 1024);
        }
    }
    CHECK(!ids.contains("san-francisco") && !ids.contains("2i-desert-ruins"));

    // Round 1 is always the one that was picked, and all places are there
    std::set<std::string_view> begun;
    for (const RoundPlaces& places : AllRoundPlaces()) {
        CHECK(begun.insert(places.id).second && places.shown[0] == places.id);
        for (const auto id : places.shown) CHECK(id == NightWaterfall().id || std::ranges::find(OldStages(), id, &OldStage::id) != OldStages().end());
    }
    CHECK(begun.contains("ng-hanging-bridge") && !begun.contains("ng-waterfall") && !begun.contains("ng-london-dusk") && !begun.contains("ng-ninja-village-dusk"));
    {
        // One thing that's here, then there, then gone; and one that's only there in round 2. The made-up disc's things have one square of 16 by 16.
        OldStage stage = *std::ranges::find(OldStages(), "san-francisco", &OldStage::id);
        const Thing still[]{{kNear, 80, 0, 0, 300, 300, 0, false, false, false}};
        const ColourRows rows[]{{0, 0, 18, 1}};
        stage.recipe.things = still, stage.recipe.colours = rows;
        const MovingStep steps[]{{4, 0, 300, 300}, {3, 0, 300, 300}, {5, 0, 340, 300}, {6, kNothingShown, 0, 0}}, second[]{{60, 1, 400, 300}};
        const MovingThing things[]{{kNear, 80, 0, 0, false, false, false, 7, {}, 2, steps}, {kNear, 80, 0, 0, false, false, false, 2, {}, 0, second}};
        const uint16_t instead[]{0};
        const MovingStage moving{stage.id, instead, {}, things};
        const auto without = MakeStage(stage, nullptr, disc, game), with = MakeStage(stage, &moving, disc, game);
        CHECK(without && without->moving.empty() && with && with->moving.size() > 16);
        if (with && with->moving.size() > 16) {
            const auto& file = with->moving;
            const auto four = [&](size_t i) { return size_t(file[i]) | size_t(file[i + 1]) << 8 | size_t(file[i + 2]) << 16 | size_t(file[i + 3]) << 24; };
            CHECK(std::ranges::equal(std::span(file).first(4), std::string_view("oMOV"), {}, {}, [](char c) { return uint8_t(c); }) && four(4) == 1);
            const auto plain = sf3tsoereborn::lobby::Inflate(std::span(file).subspan(14, file.size() - 18), four(8));
            CHECK(plain && plain->size() == four(8));
            size_t p = 4096 + 4 * 1024 * 512;
            const auto two = [&] { return p += 2, int(int16_t((*plain)[p - 2] | (*plain)[p - 1] << 8)); };
            if (plain && plain->size() > p + 2 * (2 + 256) + 60) {
                CHECK(two() == 1 && two() == 16 && two() == 16);  // both are the same picture
                CHECK(uint16_t(two()) == 0xFC1F);
                p += 2 * 255;
                CHECK(two() == 2);
                CHECK((*plain)[p] == kNear && !(*plain)[p + 1] && (*plain)[p + 2] == 7);
                p += 4;
                // The first two steps look the same, so they're one, and it goes on with the second then
                CHECK(two() == 1 && two() == 3);
                const int x = 300 - 8 - 8, y = 300 - 100 - 8;
                for (const int wanted : {7, 0, x, y, 5, 0, x + 40, y, 6, -1, 0, 0}) CHECK(two() == wanted);
                CHECK((*plain)[p + 2] == 2);
            }
        }
        {
            // A step more that doesn't count for the colours: those stay as they were without it, and the step is there
            const MovingStep more[]{{4, 0, 300, 300}, {3, 0, 300, 300}, {5, 0, 340, 300}, {6, kNothingShown, 0, 0}, {9, 1, 520, 300}};
            const MovingThing added[]{{kNear, 80, 0, 0, false, false, false, 7, {}, 2, more, 64, 0, std::span(more).first(4)}, things[1]};
            const MovingThing all_count[]{{kNear, 80, 0, 0, false, false, false, 7, {}, 2, more}, things[1]};
            const MovingStage longer{stage.id, instead, {}, added}, plain{stage.id, instead, {}, all_count};
            const auto kept = MakeStage(stage, &longer, disc, game), shifted = MakeStage(stage, &plain, disc, game);
            CHECK(kept && with && kept->colours == with->colours && kept->pictures == with->pictures && kept->moving.size() > with->moving.size());
            CHECK(shifted && kept && shifted->moving.size() > 16 && kept->moving != with->moving);
            const MovingStep other[]{{4, 0, 301, 300}};
            const MovingThing not_there[]{{kNear, 80, 0, 0, false, false, false, 7, {}, 2, more, 64, 0, other}};
            const MovingStage wrong_count{stage.id, instead, {}, not_there};
            CHECK(!MakeStage(stage, &wrong_count, disc, game));
        }
        {
            // In front of the fighters: what's less deep than they are, whether it stands still (20) or moves (22). The file gets a third picture right after
            // the near one's tiles, with just those dots, and all else is what it would be with the same things behind the fighters.
            OldStage other = stage;
            const Thing standing[]{{kNear, 80, 0, 1, 300, 300, 0, false, false, false}, {kNear, 20, 0, 2, 600, 400, 0, false, false, false}};
            const Thing behind[]{{kNear, 80, 0, 1, 300, 300, 0, false, false, false}, {kNear, 50, 0, 2, 600, 400, 0, false, false, false}};
            const MovingStep falls[]{{5, 3, 200, 350}, {5, 3, 200, 366}};
            const MovingThing petals[]{{kNear, 80, 0, 0, false, false, false, 7, {}, 0, second}, {kNear, 22, 0, 0, false, false, false, 7, {}, 0, falls}};
            const MovingThing leaves[]{{kNear, 80, 0, 0, false, false, false, 7, {}, 0, second}, {kNear, 50, 0, 0, false, false, false, 7, {}, 0, falls}};
            const MovingStage in_front{other.id, {}, {}, petals}, not_in_front{other.id, {}, {}, leaves};
            other.recipe.things = standing;
            const auto made = MakeStage(other, &in_front, disc, game), alone = MakeStage(other, nullptr, disc, game);
            other.recipe.things = behind;
            const auto usual = MakeStage(other, &not_in_front, disc, game);
            const auto look = made ? LookThrough(made->pictures) : std::nullopt, look_alone = alone ? LookThrough(alone->pictures) : std::nullopt;
            const auto look_usual = usual ? LookThrough(usual->pictures) : std::nullopt;
            CHECK(look && look->tiles == kAllTiles + kFrontTiles && look->front == 22 && IsWhole(*look) && made->moving.size() > 16 && made->moving[4] == 3);
            CHECK(look_alone && look_alone->tiles == kAllTiles + kFrontTiles && look_alone->front == 20 && alone->moving.empty());
            CHECK(look_usual && look_usual->tiles == kAllTiles && !look_usual->front && usual->moving.size() > 16 && usual->moving[4] == 1);
            if (look && look_usual && look->tiles == kAllTiles + kFrontTiles && look_usual->tiles == kAllTiles) {
                CHECK(made->colours == usual->colours && std::ranges::equal(std::span(made->pictures).first(look->starts[kAllTiles]), std::span(usual->pictures).first(look->starts[kAllTiles])));
                // The third picture: the two things' 16 by 16 dots and nothing else, the same numbers as on the near one; boxes only where they are
                size_t dots = 0, boxes = 0, off = 0;
                const auto& b = made->pictures;
                const auto big = [&](size_t i) { return size_t(b[i]) << 24 | size_t(b[i + 1]) << 16 | size_t(b[i + 2]) << 8 | b[i + 3]; };
                const auto tile = [&](int which) {
                    const size_t at = look->starts[size_t(which)], from = at + 16 + 3 * big(at + 12);
                    return sf3tsoereborn::lobby::Inflate(std::span(b).subspan(from + 2, at + big(at + 4) - from - 6), 16384);
                };
                for (int i = 0; i < kFrontTiles; ++i) {
                    const auto front = tile(kAllTiles + i), near = tile(kAllTiles - kFrontTiles + i);
                    CHECK(front && near);
                    boxes += big(look->starts[size_t(kAllTiles + i)] + 12);
                    for (size_t k = 0; front && near && k < 16384; ++k) dots += (*front)[k] != 0, off += (*front)[k] && (*front)[k] != (*near)[k];
                }
                CHECK(dots == 2 * 256 && !off && boxes >= 2 && boxes <= 12);
            }
        }
        // Two that come when the round is decided: one that counts from the loser, and in half its size from its second step on. The still thing goes then.
        const MovingStep comes[]{{4, 1, -20, 300}, {6, 1, -10, 300, 32}};
        const MovingThing later[]{{kNear, 80, 0, 0, false, false, false, 7, {}, 0, std::span(steps).first(1), 64, kUntilDecided},
                                  {kNear, 79, 0, 0, false, false, false, 7, {}, 1, comes, 64, kDecided | kFromLoser}, {kNear, 78, 0, 0, false, false, false, 7, {}, 0, second, 64, kDecided}};
        const MovingStage decided{stage.id, instead, {}, later};
        const auto newer = MakeStage(stage, &decided, disc, game);
        CHECK(newer && with && newer->moving.size() > 16 && newer->moving[4] == 2 && newer->pictures.size() > 1000);
        if (newer && newer->moving.size() > 16) {
            const auto& file = newer->moving;
            const auto plain = sf3tsoereborn::lobby::Inflate(std::span(file).subspan(14, file.size() - 18), size_t(file[8]) | size_t(file[9]) << 8 | size_t(file[10]) << 16);
            CHECK(plain.has_value());
            size_t p = 4096 + 4 * 1024 * 512;
            const auto two = [&] { return p += 2, int(int16_t((*plain)[p - 2] | (*plain)[p - 1] << 8)); };
            if (plain) {
                CHECK(two() == 2);  // the whole and the half one
                for (int i = 0; i < 2; ++i) {
                    const int wide = two(), high = two();
                    CHECK(wide == (i ? 8 : 16) && high == wide);
                    p += size_t(2 * wide * high);
                }
                CHECK(two() == 3);
                CHECK((*plain)[p + 3] == kUntilDecided);
                p += 8 + 8;
                CHECK((*plain)[p + 3] == (kDecided | kFromLoser));
                p += 4;
                CHECK(two() == 1 && two() == 2);
                // Its piece is 32 to the right of its own 0, 0 and 100 above it
                for (const int wanted : {4, 0, -20 + 32 - 8, 300 - 100 - 8, 6, 1, -10 + 12, 300 - 54}) CHECK(two() == wanted);
                CHECK((*plain)[p + 3] == kDecided);
            }
        }
        MovingStep wrong[]{{4, 99, 300, 300}};
        const MovingThing bad[]{{kNear, 80, 0, 0, false, false, false, 7, {}, 0, wrong}};
        const MovingStage no{stage.id, {}, {}, bad};
        CHECK(!MakeStage(stage, &no, disc, game));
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
            std::error_code none;
            const auto size = std::filesystem::file_size(StageFolder(words[2], stage.id) / "moving.bin", none);
            CHECK(ids.contains(stage.id) ? !none && size < (3u << 20) : bool(none));
            CHECK(look && IsWhole(*look) && (look->front != 0) == HasFrontPicture(stage.id) && look->speed == (FarSpeed{int32_t(stage.far_x), int32_t(stage.far_y)}));
        }
        {
            // Elena's second place in 2nd Impact, which isn't in the list
            std::string wrong;
            const auto real = ReadOldStage(StageFolder(words[2], NightWaterfall().id), wrong);
            const auto look = real ? LookThrough(real->pictures) : std::nullopt;
            CHECK(look && IsWhole(*look) && look->front && look->speed == (FarSpeed{0x8000, 0x8000}) && std::filesystem::exists(StageFolder(words[2], NightWaterfall().id) / "moving.bin"));
            // Where the disc was, for the next time
            const auto again = DiscOfLastTime(words[2]);
            CHECK(again && FromDisc(*again, "SFNG2/B0C.PK"));
        }
        CHECK(!AddStages(words[2], words[2]).empty());
        for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(words[2]) / "stages")) CHECK(!entry.path().has_extension());
    }
    {
        // Made again by itself once for each disc; and a stage whose saving was cut off between its two steps comes back
        namespace fs = std::filesystem;
        const fs::path data = fs::temp_directory_path() / ("old-stages-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        const auto id = OldStages().front().id, next = OldStages()[1].id;
        fs::create_directories(data / "stages" / (std::string(id) + ".old"));
        fs::create_directories(data / "stages" / (std::string(next) + ".old"));
        fs::create_directories(StageFolder(data, next));
        std::ofstream(data / "stages" / (std::string(id) + ".old") / "stage.txt") << "mine";
        PutBackCutOffStages(data);
        CHECK(fs::exists(StageFolder(data, id) / "stage.txt") && !fs::exists(data / "stages" / (std::string(id) + ".old")));
        CHECK(fs::is_empty(StageFolder(data, next)) && fs::exists(data / "stages" / (std::string(next) + ".old")));
        std::ofstream(data / "disc") << "one";
        CHECK(FirstTry(data, data / "disc") && !FirstTry(data, data / "disc"));
        std::ofstream(data / "disc") << "another";
        CHECK(FirstTry(data, data / "disc") && !FirstTry(data, data / "disc"));
        CHECK(!FirstTry(data / "not there", data / "disc"));
        fs::remove_all(data);
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
