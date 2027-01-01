// What moves on an old stage, with a made-up stage: that only what changes is put together anew, that it comes out as if all of it was, and that broken files are
// refused. With <folder of a stage>: how long that one takes, and that it's right too. With a file name after it, a tick and a round: writes its two pictures there.
#include "menu/old_stage_moving_file.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <set>

#include "check.h"

using namespace sf3tsoereborn::menu;

namespace {
using Bytes = std::vector<uint8_t>;

void Little(Bytes& out, uint32_t value, int size) { for (int i = 0; i < size; ++i) out.push_back(uint8_t(value >> (8 * i))); }
void Big(Bytes& out, uint32_t value) { for (int i = 3; i >= 0; --i) out.push_back(uint8_t(value >> (8 * i))); }

// As zlib has it, without making it any smaller
Bytes Pack(const Bytes& plain)
{
    Bytes out{0x78, 0x01};
    size_t at = 0;
    do {
        const size_t size = std::min<size_t>(plain.size() - at, 0xFFFF);
        out.push_back(at + size == plain.size());
        Little(out, uint32_t(size), 2), Little(out, uint32_t(size) ^ 0xFFFF, 2);
        out.insert(out.end(), plain.begin() + ptrdiff_t(at), plain.begin() + ptrdiff_t(at + size));
        at += size;
    } while (at < plain.size());
    uint32_t a = 1, b = 0;
    for (const uint8_t byte : plain) a = (a + byte) % 65521, b = (b + a) % 65521;
    Big(out, b << 16 | a);
    return out;
}

struct Step { int frames, picture, left, top; };
struct Thing { int onto, behind, rounds, again; std::vector<Step> steps; int when = 0; };
struct Shape { int wide, high; std::vector<uint16_t> dots; };
struct Made {
    std::vector<uint8_t> rows = std::vector<uint8_t>(4096);
    std::vector<uint16_t> still = std::vector<uint16_t>(2 * 512 * 1024), colours = std::vector<uint16_t>(4096);
    std::vector<Shape> shapes;
    std::vector<Thing> things;
    uint32_t version = 0;  // 0: as it has to be
    // In front of the fighters: which dots of the near `still`, and which squares have a box on the third picture's tiles. Empty: the stage has no such picture.
    std::vector<bool> front, boxes;

    Bytes Moving() const
    {
        Bytes plain(rows);
        for (const uint16_t dot : still) Little(plain, dot, 2);
        for (size_t i = 0; i < front.size(); i += 8) {
            uint8_t bits = 0;
            for (size_t k = 0; k < 8; ++k) bits |= uint8_t(front[i + k] << k);
            plain.push_back(bits);
        }
        Little(plain, uint32_t(shapes.size()), 2);
        for (const Shape& shape : shapes) {
            Little(plain, uint32_t(shape.wide), 2), Little(plain, uint32_t(shape.high), 2);
            for (const uint16_t dot : shape.dots) Little(plain, dot, 2);
        }
        Little(plain, uint32_t(things.size()), 2);
        for (const Thing& thing : things) {
            for (const int value : {thing.onto, thing.behind, thing.rounds, thing.when}) plain.push_back(uint8_t(value));
            Little(plain, uint32_t(thing.again), 2), Little(plain, uint32_t(thing.steps.size()), 2);
            for (const Step& step : thing.steps)
                for (const int value : {step.frames, step.picture, step.left, step.top}) Little(plain, uint32_t(value), 2);
        }
        Bytes out{'o', 'M', 'O', 'V'};
        Little(out, version ? version : !front.empty() ? 3 : std::ranges::any_of(things, [](const Thing& thing) { return thing.when != 0; }) ? 2 : 1, 4), Little(out, uint32_t(plain.size()), 4);
        const Bytes packed = Pack(plain);
        out.insert(out.end(), packed.begin(), packed.end());
        return out;
    }
    uint8_t Number(size_t square, uint16_t dot) const
    {
        if (!dot) return 0;
        for (size_t i = 1; i < 64; ++i)
            if (colours[size_t(rows[square]) * 64 + i] == dot) return uint8_t(i);
        return 0xFF;
    }
    // The picture that should be there, put together in the plainest way
    std::vector<uint8_t> Shown(uint32_t tick, int round) const { return Shown(StageMoment{.tick = tick, .round = round, .in_round = tick}); }
    std::vector<uint8_t> Shown(const StageMoment& moment) const
    {
        std::vector<uint16_t> dots(still.size());
        std::vector<bool> in_front(512 * 1024);  // of the near picture: what's on top there is in front of the fighters
        const auto draw = [&](int behind) {
            for (const Thing& thing : things) {
                if ((thing.behind == 1) != (behind == 1) || !(thing.rounds >> std::min(moment.round, 2) & 1) || thing.steps.empty()) continue;
                const int start = thing.when & 3;
                const bool over = moment.decided && (!(thing.when & 16) || moment.ibuki_lost);
                if ((start == 2 && !over) || (thing.when & 4 && over)) continue;
                const int apart = thing.when & 8 ? moment.loser : thing.when & 32 ? moment.camera : 0;
                size_t at = 0;
                for (uint32_t left = start == 2 ? *moment.decided : start == 1 ? moment.in_round : moment.tick;; at = at + 1 < thing.steps.size() ? at + 1 : size_t(thing.again)) {
                    if (left < uint32_t(thing.steps[at].frames)) break;
                    left -= uint32_t(thing.steps[at].frames);
                }
                const Step& step = thing.steps[at];
                if (step.picture < 0) continue;
                const Shape& shape = shapes[size_t(step.picture)];
                for (int y = 0; y < shape.high; ++y)
                    for (int x = 0; x < shape.wide; ++x) {
                        const int to_x = step.left + apart + x, to_y = step.top + y;
                        const uint16_t dot = shape.dots[size_t(y * shape.wide + x)];
                        if (!dot || to_x < 0 || to_x >= 1024 || to_y < 0 || to_y >= 512) continue;
                        dots[size_t(thing.onto) * 512 * 1024 + size_t(to_y * 1024 + to_x)] = dot;
                        if (thing.onto == 1) in_front[size_t(to_y * 1024 + to_x)] = thing.behind == 2 || (thing.behind == 3 && front[size_t(to_y * 1024 + to_x)]);
                    }
            }
        };
        draw(1);
        for (size_t i = 0; i < still.size(); ++i)
            if (still[i]) {
                dots[i] = still[i];
                if (i >= 512 * 1024 && !front.empty()) in_front[i - 512 * 1024] = front[i - 512 * 1024];
            }
        draw(0);
        std::vector<uint8_t> out(dots.size());
        for (size_t i = 0; i < dots.size(); ++i) out[i] = Number(i / (512 * 1024) * 2048 + i / 1024 % 512 / 16 * 64 + i % 1024 / 16, dots[i]);
        // The third picture: the near one's dot where that's in front, and nothing in a square without a box
        for (size_t i = 0; !front.empty() && i < 512 * 1024; ++i) out.push_back(in_front[i] && boxes[i / 1024 / 16 * 64 + i % 1024 / 16] ? out[512 * 1024 + i] : uint8_t(0));
        return out;
    }
    Bytes Pictures() const
    {
        Bytes out;
        const auto shown = Shown(0, 0);
        for (size_t place = 0; place < (front.empty() ? 64u : 96u); ++place) {
            if (place >= 32 && place % 32 < 2) continue;
            const size_t left = place % 8 * 128, top = place % 32 / 8 * 128, layer = place / 32;
            Bytes plain, boxes;
            for (size_t y = 0; y < 128; ++y)
                for (size_t x = 0; x < 128; ++x) plain.push_back(shown[layer * 512 * 1024 + (top + y) * 1024 + left + x]);
            // The third picture has the near one's rows, and a box only where something can be in front
            for (size_t i = 0; i < 64; ++i)
                if (const size_t square = (top / 16 + i / 8) * 64 + left / 16 + i % 8; layer < 2 || this->boxes[square]) boxes.insert(boxes.end(), {rows[std::min<size_t>(layer, 1) * 2048 + square], uint8_t(i), 0});
            const Bytes packed = Pack(plain);
            out.insert(out.end(), {'p', 'T', 'E', 'X'});
            Big(out, uint32_t(16 + boxes.size() + packed.size()));
            out.insert(out.end(), {8, 8, 2, 0x81});
            Big(out, uint32_t(boxes.size() / 3));
            out.insert(out.end(), boxes.begin(), boxes.end());
            out.insert(out.end(), packed.begin(), packed.end());
            while (out.size() % 4) out.push_back(0);
        }
        out.insert(out.end(), {'p', 'E', 'N', 'D'});
        return out;
    }
    Bytes Colours() const
    {
        Bytes out;
        for (const uint16_t colour : colours) Little(out, colour, 2);
        return out;
    }
};

Made Stage(uint32_t seed, bool at_times = false, bool with_front = false)
{
    std::mt19937 random(seed);
    const auto from = [&](int low, int high) { return int(random() % uint32_t(high - low + 1)) + low; };
    Made made;
    // Every row has the same colours in another order, so everything fits everywhere and a wrong row shows
    for (size_t row = 0; row < 64; ++row)
        for (size_t i = 1; i < 64; ++i) made.colours[row * 64 + i] = uint16_t(0x8000 | ((i + row) % 63 + 1) * 331);
    const auto colour = [&] { return uint16_t(0x8000 | from(1, 63) * 331); };
    for (uint8_t& row : made.rows) row = uint8_t(from(0, 63));
    for (uint16_t& dot : made.still) dot = from(0, 3) ? colour() : uint16_t(0);
    for (int i = 0; i < 12; ++i) {
        Shape shape{from(1, 90), from(1, 90), {}};
        for (int k = 0; k < shape.wide * shape.high; ++k) shape.dots.push_back(from(0, 2) ? colour() : uint16_t(0));
        made.shapes.push_back(std::move(shape));
    }
    for (int i = 0; i < 14; ++i) {
        Thing thing{from(0, 1), from(0, 3) == 0, from(1, 7), 0, {}};
        for (int k = from(1, 6); k > 0; --k) thing.steps.push_back({from(1, 9), from(-1, 11), from(-60, 1050), from(-60, 530)});
        thing.again = from(0, int(thing.steps.size()) - 1);
        if (at_times) {
            constexpr int kWhen[] = {1, 2, 4, 5, 20, 21, 18, 2 | 8, 2 | 8 | 16, 2 | 32, 2 | 32 | 16, 0};
            thing.when = kWhen[i % 12];
            if (thing.when & 40) thing.onto = 1;
        }
        // In front of the fighters, or what stands still there drawn once more
        if (with_front && thing.onto == 1 && !thing.behind) thing.behind = from(0, 3) == 1 ? 0 : from(2, 3);
        made.things.push_back(std::move(thing));
    }
    if (with_front) {
        for (size_t i = 0; i < 512 * 1024; ++i) made.front.push_back(made.still[512 * 1024 + i] && (i / 40 + i / 1024 / 24) % 3 == 0);
        for (size_t i = 0; i < 2048; ++i) made.boxes.push_back(from(0, 9) != 0);
    }
    return made;
}

bool Same(const MovingPictures& pictures, const std::vector<uint8_t>& wanted, const std::array<bool, 96>& touched)
{
    for (size_t place = 0; place < wanted.size() / (128 * 128); ++place) {
        if (place >= 32 && place % 32 < 2) continue;
        const auto tile = pictures.Tile(int(place / 32), int(place % 32));
        for (size_t i = 0; i < tile.size(); ++i)
            if (tile[i] != wanted[place / 32 * 512 * 1024 + (place % 32 / 8 * 128 + i / 128) * 1024 + place % 8 * 128 + i % 128]) return std::printf("tile %zu of %d\n", place, touched[place]), false;
    }
    return true;
}

Bytes Load(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(in), {});
}
double Since(std::chrono::steady_clock::time_point start) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count(); }

void Real(int count, char** words)
{
    const std::filesystem::path folder = words[1];
    const Bytes moving = Load(folder / "moving.bin"), tiles = Load(folder / "Stage" / "stage13.ppg"), colours = Load(folder / "Colors" / "bg130.bin");
    std::string wrong;
    auto start = std::chrono::steady_clock::now();
    auto stage = MovingPictures::Read(moving, tiles, colours, wrong);
    std::printf("%s: %zu bytes, read in %.1f ms\n", stage ? "can be used" : wrong.c_str(), moving.size(), Since(start));
    CHECK(stage);
    if (!stage) return;
    if (count > 3) {  // <file> <tick> <round>: a byte a dot, the numbers of both pictures
        stage->Go(uint32_t(std::atoi(words[3])), count > 4 ? std::atoi(words[4]) : 0);
        std::ofstream out(words[2], std::ios::binary);
        for (int line = 0; line < 64; ++line) out.write(reinterpret_cast<const char*>(stage->Square(uint16_t(line * 64))), 16 * 1024);
        return;
    }
    double most = 0, all = 0;
    size_t squares = 0, most_squares = 0;
    start = std::chrono::steady_clock::now();
    stage->Go(0, 0);
    std::printf("%zu things; the first picture: %zu squares are different from the tiles, %.2f ms\n", stage->Things(), stage->Changed().size(), Since(start));
    constexpr uint32_t kTicks = 3600;
    for (uint32_t tick = 1; tick <= kTicks; ++tick) {
        start = std::chrono::steady_clock::now();
        stage->Go(tick, 0);
        const double took = Since(start);
        most = std::max(most, took), all += took, squares += stage->Changed().size(), most_squares = std::max(most_squares, stage->Changed().size());
    }
    std::printf("a minute: %.3f ms a tick, at most %.2f; %.1f squares a tick, at most %zu\n", all / kTicks, most, double(squares) / kTicks, most_squares);
}
}  // namespace

int main(int count, char** words)
{
    std::string wrong;
    // The last two with something in front of the fighters
    for (uint32_t seed = 1; seed <= 4; ++seed) {
        const Made made = Stage(seed, false, seed > 2);
        const Bytes moving = made.Moving(), tiles = made.Pictures(), colours = made.Colours();
        auto stage = MovingPictures::Read(moving, tiles, colours, wrong);
        CHECK(stage);
        if (!stage) { std::puts(wrong.c_str()); break; }
        const auto touched = stage->TilesTouched();
        CHECK(Same(*stage, made.Shown(0, 0), touched));  // the tiles as they are, before anything
        std::vector<uint8_t> before = made.Shown(0, 0);
        stage->Go(0, 0);
        CHECK(stage->Changed().empty());
        std::mt19937 random(seed);
        uint32_t tick = 0;
        for (int i = 0; i < 14; ++i) {
            // On, at times by a lot, and at times back to the start as for another match
            tick = i % 9 == 8 ? 0 : tick + (random() % 4 ? 1 : random() % 100000);
            const int round = i / 5;
            stage->Go(tick, round);
            const auto now = made.Shown(tick, round);
            CHECK(Same(*stage, now, touched));
            // What it says has changed is just what has
            std::set<uint16_t> changed;
            for (size_t k = 0; k < now.size(); ++k)
                if (now[k] != before[k] && !(k >= 512 * 1024 && k % (512 * 1024) < 128 * 1024 && k % 1024 < 256)) changed.insert(uint16_t(k / (512 * 1024) * 2048 + k / 1024 % 512 / 16 * 64 + k % 1024 / 16));
            CHECK(changed == std::set<uint16_t>(stage->Changed().begin(), stage->Changed().end()));
            for (const uint16_t square : changed) CHECK(touched[size_t(square / 2048 * 32 + square % 2048 / 512 * 8 + square % 64 / 8)]);
            before = now;
        }
        stage->Again();  // the tiles are made anew
        CHECK(Same(*stage, made.Shown(0, 0), touched));
        stage->Go(tick, 7);  // any later round is like the third
        CHECK(Same(*stage, made.Shown(tick, 2), touched));
    }

    // With things that start with a round, or come and go at its end; and the same with some of them in front of the fighters
    for (const bool with_front : {false, true}) {
        const Made made = Stage(3, true, with_front);
        auto stage = MovingPictures::Read(made.Moving(), made.Pictures(), made.Colours(), wrong);
        CHECK(stage);
        if (!stage) std::puts(wrong.c_str());
        const auto touched = stage ? stage->TilesTouched() : std::array<bool, 96>{};
        std::mt19937 random(3);
        StageMoment moment;
        std::vector<uint8_t> before = made.Shown(moment);
        for (int i = 0; stage && i < 40; ++i) {
            const uint32_t on = random() % 12;
            moment.tick += on, moment.in_round += on;
            if (moment.decided) *moment.decided += on;
            if (i % 9 == 4) moment.decided = 0, moment.loser = int(random() % 1400) - 200, moment.camera = int(random() % 1024), moment.ibuki_lost = i % 2;
            if (i == 24) moment.loser = 500;                   // taken back online, and then it ends elsewhere
            if (i % 9 == 8) moment.decided.reset(), moment.in_round = 0, ++moment.round;
            stage->Go(moment);
            StageMoment kept = moment;
            kept.loser = std::clamp(kept.loser, 0, 1023);
            const auto now = made.Shown(kept);
            CHECK(Same(*stage, now, touched));
            std::set<uint16_t> changed;
            for (size_t k = 0; k < now.size(); ++k)
                if (now[k] != before[k] && !(k >= 512 * 1024 && k % (512 * 1024) < 128 * 1024 && k % 1024 < 256)) changed.insert(uint16_t(k / (512 * 1024) * 2048 + k / 1024 % 512 / 16 * 64 + k % 1024 / 16));
            CHECK(i == 0 || changed == std::set<uint16_t>(stage->Changed().begin(), stage->Changed().end()));
            before = now;
        }
    }
    // Without anything that moves it's the still stage
    {
        const Made made = Stage(4);
        auto stage = MovingPictures::Read({}, made.Pictures(), made.Colours(), wrong);
        CHECK(stage && stage->Things() == 0);
        if (stage) stage->Go(5, 1);
        CHECK(stage && stage->Changed().empty() && Same(*stage, made.Shown(0, 0), {}));
    }

    // One thing, by hand: 3 ticks here, 2 there, then for ever gone and there again
    Made plain;
    plain.colours[1] = 0xFFFF, plain.colours[2] = 0x801F, plain.colours[3] = 0x801F;
    plain.shapes = {{16, 16, std::vector<uint16_t>(256, 0xFFFF)}};
    plain.things = {{0, 0, 1, 1, {{3, 0, 32, 48}, {2, 0, 40, 48}, {4, -1, 0, 0}}}, {1, 1, 7, 0, {{1, 0, 320, 64}}}};
    plain.still[1024 * 512 + 64 * 1024 + 320] = 0x801F;
    auto one = MovingPictures::Read(plain.Moving(), plain.Pictures(), plain.Colours(), wrong);
    CHECK(one && one->Things() == 2);
    if (one) {
        const int steps[] = {0, 0, 0, 1, 1, 2, 2, 2, 2, 1, 1, 2};
        for (uint32_t i = 0; i < std::size(steps); ++i) CHECK(one->StepOf(0, i) == steps[i]);
        CHECK(one->StepOf(0, 0xFFFFFFFF) > 0 && one->StepOf(1, 12345) == 0);
        one->Go(0, 0), one->Go(2, 0);
        CHECK(one->Changed().empty());
        one->Go(3, 0);
        CHECK(std::ranges::equal(one->Changed(), std::array<uint16_t, 2>{3 * 64 + 2, 3 * 64 + 3}));
        one->Go(3, 1);  // not in the second round
        CHECK(one->Changed().size() == 2 && one->Square(3 * 64 + 2)[8] == 0);
        // Behind: only where the picture has a hole. And the first of two places with the same colour.
        CHECK(one->Square(2048 + 4 * 64 + 20)[0] == 2 && one->Square(2048 + 4 * 64 + 20)[1] == 1);
    }
    // A colour that isn't in the row: the nearest
    plain.shapes[0].dots.assign(256, 0x801D);
    one = MovingPictures::Read(plain.Moving(), plain.Pictures(), plain.Colours(), wrong);
    CHECK(one);
    if (one) {
        one->Go(0, 0);
        CHECK(one->Square(3 * 64 + 2)[0] == 2);
    }
    // Nothing that takes any time, and no steps at all
    plain.things = {{0, 0, 7, 0, {{0, 0, 0, 0}, {0, -1, 0, 0}}}, {0, 0, 7, 0, {}}};
    plain.shapes[0].dots.assign(256, 0xFFFF);
    {
        Made without = plain;
        without.things.clear();
        one = MovingPictures::Read(plain.Moving(), without.Pictures(), plain.Colours(), wrong);
        CHECK(one);
        for (uint32_t i = 0; one && i < 5; ++i) one->Go(i, 0);
    }

    // Broken in every way
    const Made made = Stage(9);
    const Bytes moving = made.Moving(), tiles = made.Pictures(), colours = made.Colours();
    CHECK(!MovingPictures::Read({}, {}, colours, wrong) && !MovingPictures::Read(moving, {}, colours, wrong) && !MovingPictures::Read(moving, tiles, {}, wrong));
    for (const size_t size : {3u, 11u, 12u, 20u, 5000u, 100000u}) CHECK(!MovingPictures::Read(std::span(moving).first(size), tiles, colours, wrong));
    CHECK(!MovingPictures::Read(std::span(moving).first(moving.size() - 1), tiles, colours, wrong));
    CHECK(!MovingPictures::Read(moving, std::span(tiles).first(tiles.size() - 1), colours, wrong));
    const auto with = [&](auto&& change) { Made other = made; change(other); return MovingPictures::Read(other.Moving(), tiles, colours, wrong).has_value(); };
    CHECK(with([](Made&) {}));
    CHECK(!with([](Made& other) { other.things[0].onto = 2; }));
    CHECK(!with([](Made& other) { other.things[0].again = 50; }));
    CHECK(!with([](Made& other) { other.things[0].steps[0].picture = 12; }));
    CHECK(!with([](Made& other) { other.things[0].steps[0].picture = -2; }));
    CHECK(!with([](Made& other) { other.rows[5] = 64; }));
    // When: these can be, those can't
    const auto at = [&](int when, int onto, uint32_t version) { return with([&](Made& other) { other.things.push_back({onto, 0, 7, 0, {{1, -1, 0, 0}}, when}), other.version = version; }); };
    for (const int when : {0, 1, 2, 4, 5, 2 | 16, 4 | 16, 5 | 16}) CHECK(at(when, 0, 2) && at(when, 1, 2) && at(when, 1, 1) == !when);
    for (const int when : {2 | 8, 2 | 32, 2 | 8 | 16, 2 | 32 | 16}) CHECK(at(when, 1, 2) && !at(when, 0, 2));
    for (const int when : {3, 6, 8, 16, 17, 32, 33, 4 | 8, 4 | 32, 2 | 8 | 32, 64, 128}) CHECK(!at(when, 1, 2));
    CHECK(!at(0, 1, 3) && at(0, 1, 1));
    // In front of the fighters: both files have to say so, and only something on the near picture can be
    {
        const Made front = Stage(9, false, true);
        const Bytes its_moving = front.Moving(), its_tiles = front.Pictures();
        const auto read = MovingPictures::Read(its_moving, its_tiles, colours, wrong);
        CHECK(read && read->HasFront() && !MovingPictures::Read(moving, tiles, colours, wrong)->HasFront());
        CHECK(!MovingPictures::Read(its_moving, tiles, colours, wrong) && !MovingPictures::Read(moving, its_tiles, colours, wrong));
        const auto still = MovingPictures::Read({}, its_tiles, colours, wrong);  // without moving.bin it stands still, with what's in front where it is
        CHECK(still && still->HasFront() && still->Tile(2, 9) == read->Tile(2, 9));
        const auto how = [&](int behind, int onto, bool third) {
            Made other = third ? front : made;
            other.things.push_back({onto, behind, 7, 0, {{1, -1, 0, 0}}});
            return MovingPictures::Read(other.Moving(), third ? its_tiles : tiles, colours, wrong).has_value();
        };
        CHECK(how(2, 1, true) && how(3, 1, true) && how(1, 0, true) && !how(2, 0, true) && !how(3, 0, true) && !how(4, 1, true) && !how(2, 1, false) && !how(3, 1, false));
    }
    CHECK(!with([](Made& other) { other.shapes[0].wide = 2049; }));
    CHECK(!with([](Made& other) { other.shapes[0].dots.pop_back(); }));
    CHECK(!with([](Made& other) { for (uint8_t& row : other.rows) row ^= 1; }));  // not this stage's tiles
    std::mt19937 random(5);
    for (int i = 0; i < 12; ++i) {
        Bytes bad = moving;
        bad[random() % bad.size()] ^= uint8_t(1 + random() % 255);
        if (bad == moving) continue;
        CHECK(!MovingPictures::Read(bad, tiles, colours, wrong));
    }

    // What the sum doesn't tell about: anything may come out, but nothing else may happen
    for (int i = 0; i < 16; ++i) {
        Bytes bad = tiles;
        for (int k = 0; k < 3; ++k) bad[random() % (i % 2 ? 400 : bad.size())] = uint8_t(random());
        if (auto stage = MovingPictures::Read(moving, bad, colours, wrong)) stage->Go(uint32_t(i), 0);
    }

    if (count > 1) Real(count, words);
    if (!g_failed) std::puts("ok");
    return g_failed != 0;
}
