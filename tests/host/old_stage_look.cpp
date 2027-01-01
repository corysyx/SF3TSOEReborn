// Puts a made stage together from its files, as the game does while playing: the still picture and what moves of moving.bin, turned into numbers of each
// square's row of colours, and those shown with the colours of bg130.bin. To look at, and to compare with what stage13.ppg shows. No test by itself.
//
//   old_stage_look check <stage's folder>
//       what's in the files, and whether stage13.ppg is the same as moving.bin at its start, dot by dot
//   old_stage_look film <stage's folder> <round, from 1> <first tick> <frames> <ticks a frame> [camera x, 268 to 760] [camera up, 0 to 227]
//                        [tick when the round is decided, -1: never] [where the loser stands, 512] [1: it's Ibuki]
//       the game's view of 384 by 224, rgb24, one frame after another, to the standard output. Ticks are counted from the round's start.
//   old_stage_look whole <stage's folder> <round> <tick> <far, near, both or front> [decided] [loser] [Ibuki]
//       1024 by 512, rgb24 (both: the far picture where it is with the camera in the middle; front: only what's in front of the fighters; pink: nothing there)
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "lobby/game_font.h"
#include "menu/old_stage_file.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

using Bytes = std::vector<uint8_t>;
constexpr int kWide = 1024, kHigh = 512, kTile = 128, kSquare = 16;

Bytes Read(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

struct Dots {
    int wide = 0, high = 0;
    std::vector<uint16_t> dots;
};
struct Step {
    int frames, picture, left, top;
};
struct Thing {
    int onto = 0, behind = 0, rounds = 0, when = 0;  // `behind` and `when`: old_stage_moving_file.h
    size_t again = 0;
    std::vector<Step> steps;
};
struct Stage {
    std::vector<uint16_t> colours;           // 64 rows of 64
    std::vector<uint8_t> tiles[3], rows[3];  // of stage13.ppg: a byte a dot, and the row of each square (255: none). The third: in front of the fighters, if it has that.
    std::vector<bool> front_still;           // of moving.bin: which dots of the near `still` are in front of them
    std::vector<uint8_t> own_rows;           // of moving.bin
    std::vector<uint16_t> still[2];
    std::vector<Dots> pictures;
    std::vector<Thing> things;
    double far_x = 1, far_y = 1;
    size_t plain = 0;
};

std::optional<Stage> Load(const std::filesystem::path& folder)
{
    Stage out;
    const Bytes ppg = Read(folder / "Stage" / "stage13.ppg"), colours = Read(folder / "Colors" / "bg130.bin"), moving = Read(folder / "moving.bin");
    const auto look = sf3tsoereborn::menu::LookThrough(ppg);
    if (!look || !look->speed || !sf3tsoereborn::menu::IsWhole(*look) || colours.size() != 8192) return {};
    out.far_x = look->speed->x / 65536.0, out.far_y = look->speed->y / 65536.0;
    for (size_t i = 0; i < 4096; ++i) out.colours.push_back(uint16_t(colours[2 * i] | colours[2 * i + 1] << 8));
    size_t at = 0;
    const auto big = [&](size_t i) { return size_t(ppg[i]) << 24 | size_t(ppg[i + 1]) << 16 | size_t(ppg[i + 2]) << 8 | ppg[i + 3]; };
    for (int tile = 0; tile < look->tiles; ++tile) {
        // The first two of the near picture aren't there, nor of the one in front of the fighters
        const int which = tile < 32 ? 0 : tile < 62 ? 1 : 2, place = tile < 32 ? tile : tile < 62 ? tile - 30 : tile - 60, column = place % 8, line = place / 8;
        out.tiles[which].resize(size_t(kWide * kHigh)), out.rows[which].resize(2048, which == 2 ? 255 : 0);
        const size_t size = big(at + 4), boxes = big(at + 12);
        for (size_t i = 0; i < boxes; ++i) {
            const uint8_t* const box = &ppg[at + 16 + 3 * i];
            for (int y = 0; y <= (box[2] & 15); ++y)
                for (int x = 0; x <= box[2] >> 4; ++x) out.rows[which][size_t((line * 8 + box[1] / 8 + y) * 64 + column * 8 + box[1] % 8 + x)] = box[0];
        }
        const size_t from = at + 16 + 3 * boxes;
        const auto dots = sf3tsoereborn::lobby::Inflate(std::span(ppg).subspan(from + 2, at + size - from - 6), size_t(kTile * kTile));
        if (!dots) return {};
        for (int y = 0; y < kTile; ++y) std::copy_n(dots->begin() + y * kTile, kTile, out.tiles[which].begin() + (line * kTile + y) * kWide + column * kTile);
        at += (size + 3) / 4 * 4;
    }
    if (moving.empty()) return out;
    const auto four = [&](size_t i) { return uint32_t(moving[i]) | uint32_t(moving[i + 1]) << 8 | uint32_t(moving[i + 2]) << 16 | uint32_t(moving[i + 3]) << 24; };
    if (moving.size() < 18 || std::memcmp(moving.data(), "oMOV", 4) || four(4) < 1 || four(4) > 3 || (four(4) == 3) != (look->front != 0)) return {};
    out.plain = four(8);
    const auto plain = sf3tsoereborn::lobby::Inflate(std::span(moving).subspan(14, moving.size() - 18), four(8));
    if (!plain || plain->size() != four(8)) return {};
    size_t p = 0;
    const auto two = [&] { return p += 2, uint16_t(plain->at(p - 2) | plain->at(p - 1) << 8); };
    out.own_rows.assign(plain->begin(), plain->begin() + 4096), p = 4096;
    for (auto& still : out.still)
        for (int i = 0; i < kWide * kHigh; ++i) still.push_back(two());
    if (four(4) == 3) {
        for (int i = 0; i < kWide * kHigh; ++i) out.front_still.push_back(plain->at(p + size_t(i / 8)) >> (i % 8) & 1);
        p += size_t(kWide * kHigh / 8);
    }
    for (int left = two(); left > 0; --left) {
        Dots one{two(), 0, {}};
        one.high = two();
        for (int i = 0; i < one.wide * one.high; ++i) one.dots.push_back(two());
        out.pictures.push_back(std::move(one));
    }
    for (int left = two(); left > 0; --left) {
        Thing one;
        one.onto = plain->at(p), one.behind = plain->at(p + 1), one.rounds = plain->at(p + 2), one.when = plain->at(p + 3), p += 4;
        one.again = two();
        for (int steps = two(); steps > 0; --steps) {
            const int frames = two(), picture = int16_t(two()), x = int16_t(two()), y = int16_t(two());
            one.steps.push_back({frames, picture, x, y});
            if (!frames || picture >= int(out.pictures.size())) return {};
        }
        if (one.again >= one.steps.size() || one.onto > 1 || one.behind > (four(4) == 3 ? 3 : 1)) return {};
        out.things.push_back(std::move(one));
    }
    if (p != plain->size()) return {};
    return out;
}

const Step& At(const Thing& thing, uint64_t tick)
{
    uint64_t before = 0, turn = 0;
    for (size_t i = 0; i < thing.steps.size(); ++i) (i < thing.again ? before : turn) += uint64_t(thing.steps[i].frames);
    size_t i = 0;
    if (tick >= before) tick = (tick - before) % turn, i = thing.again;
    for (; tick >= uint64_t(thing.steps[i].frames); ++i) tick -= uint64_t(thing.steps[i].frames);
    return thing.steps[i];
}

// The two pictures as numbers in the rows, and those rows. The third: what of the near one is in front of the fighters, if the stage has that.
struct Shown {
    std::vector<uint8_t> dots[3], rows[3];
};
struct End {
    int tick = -1, loser = 512, camera = 512;
    bool ibuki = false;
};
Shown Compose(const Stage& stage, int round, uint64_t tick, const End& end)
{
    Shown out;
    if (stage.things.empty()) {
        for (int i = 0; i < 3; ++i) out.dots[i] = stage.tiles[i], out.rows[i] = stage.rows[i];
        return out;
    }
    std::vector<uint16_t> picture[2] = {stage.still[0], stage.still[1]};
    // Of each dot of the near picture: whether what's on top there is in front of the fighters
    std::vector<bool> in_front = stage.front_still;
    in_front.resize(size_t(kWide * kHigh));
    for (const Thing& thing : stage.things) {
        if (!(thing.rounds >> (std::min(round, 3) - 1) & 1)) continue;
        const bool over = end.tick >= 0 && tick >= uint64_t(end.tick), his = !(thing.when & 16) || end.ibuki, later = (thing.when & 3) == 2;
        if (later ? !over || !his : thing.when & 4 && over && his) continue;
        const int apart = thing.when & 8 ? end.loser : thing.when & 32 ? end.camera : 0;
        Step step = At(thing, later ? tick - uint64_t(end.tick) : tick);
        if (step.picture < 0) continue;
        step.left += apart;
        const Dots& one = stage.pictures[size_t(step.picture)];
        for (int y = std::max(0, -step.top); y < one.high && step.top + y < kHigh; ++y)
            for (int x = std::max(0, -step.left); x < one.wide && step.left + x < kWide; ++x) {
                const uint16_t dot = one.dots[size_t(y * one.wide + x)];
                const size_t at = size_t((step.top + y) * kWide + step.left + x);
                if (!dot || (thing.behind == 1 && stage.still[thing.onto][at])) continue;
                picture[thing.onto][at] = dot;
                if (thing.onto == 1) in_front[at] = thing.behind == 2 || (thing.behind == 3 && !stage.front_still.empty() && stage.front_still[at]);
            }
    }
    static std::vector<int8_t> known;
    static const Stage* whose = nullptr;
    if (whose != &stage) known.assign(size_t(64) << 15, -1), whose = &stage;
    for (int which = 0; which < 2; ++which) {
        out.rows[which].assign(stage.own_rows.begin() + which * 2048, stage.own_rows.begin() + which * 2048 + 2048);
        out.dots[which].resize(size_t(kWide * kHigh));
        for (int i = 0; i < kWide * kHigh; ++i) {
            const uint16_t dot = picture[which][size_t(i)];
            if (!dot) continue;
            const int row = out.rows[which][size_t(i / kWide / kSquare * 64 + i % kWide / kSquare)];
            int8_t& found = known[size_t(row) << 15 | (dot & 0x7FFF)];
            if (found < 0) {
                int least = 1 << 30;
                for (int c = 1; c < 64; ++c) {
                    const uint16_t own = stage.colours[size_t(row * 64 + c)];
                    const int r = (own >> 10 & 31) - (dot >> 10 & 31), g = (own >> 5 & 31) - (dot >> 5 & 31), b = (own & 31) - (dot & 31);
                    if (const int off = 3 * r * r + 5 * g * g + 2 * b * b; off < least) least = off, found = int8_t(c);
                }
            }
            out.dots[which][size_t(i)] = uint8_t(found);
        }
    }
    if (stage.tiles[2].empty()) return out;
    // A square of the third picture without a box is never drawn
    out.rows[2] = stage.rows[2];
    out.dots[2].resize(size_t(kWide * kHigh));
    for (int i = 0; i < kWide * kHigh; ++i)
        if (in_front[size_t(i)] && out.rows[2][size_t(i / kWide / kSquare * 64 + i % kWide / kSquare)] != 255) out.dots[2][size_t(i)] = out.dots[1][size_t(i)];
    return out;
}

void Put(const Stage& stage, const Shown& shown, int which, int x, int y, uint8_t* to)
{
    if (x < 0 || y < 0 || x >= kWide || y >= kHigh || shown.dots[which].empty()) return;
    const uint8_t dot = shown.dots[which][size_t(y * kWide + x)], row = shown.rows[which][size_t(y / kSquare * 64 + x / kSquare)];
    if (!dot || row == 255) return;
    const uint16_t colour = stage.colours[size_t(row * 64 + dot)];
    for (int i = 0; i < 3; ++i) to[i] = uint8_t((colour >> (10 - 5 * i) & 31) * 255 / 31);
}

}  // namespace

int main(int count, char** words)
{
    const std::string_view what = count > 2 ? words[1] : "";
    const auto number = [&](int i, int otherwise) { return count > i ? std::atoi(words[i]) : otherwise; };
    const auto stage = what.empty() ? std::nullopt : Load(words[2]);
    if (!stage) {
        std::fprintf(stderr, "check|film|whole <stage's folder> ...: see the top of old_stage_look.cpp. Or the files there are wrong.\n");
        return 2;
    }
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (what == "check") {
        size_t off = 0, rows = 0, dots = 0, steps = 0;
        const Shown shown = Compose(*stage, 1, 0, {});
        size_t front = 0;
        for (int which = 0; which < (stage->tiles[2].empty() ? 2 : 3); ++which) {
            for (int i = 0; i < kWide * kHigh; ++i)
                if (!(which && i / kWide < kTile && i % kWide < 2 * kTile)) off += shown.dots[which][size_t(i)] != stage->tiles[which][size_t(i)], front += which == 2 && shown.dots[which][size_t(i)];
            // The third picture has the near one's rows, wherever it has a box
            for (int i = 0; i < 2048; ++i)
                rows += !(which && i / 64 < 8 && i % 64 < 16) && shown.rows[which][size_t(i)] != stage->rows[which][size_t(i)] && !(which == 2 && shown.rows[which][size_t(i)] == 255);
            for (int i = 0; which == 2 && i < 2048; ++i) rows += stage->rows[2][size_t(i)] != 255 && stage->rows[2][size_t(i)] != shown.rows[1][size_t(i)];
        }
        if (!stage->tiles[2].empty()) std::printf("%zu dots in front of the fighters at the start; ", front);
        for (const Dots& one : stage->pictures) dots += one.dots.size();
        for (const Thing& one : stage->things) steps += one.steps.size();
        std::printf("%zu things, %zu steps, %zu pictures of %zu dots, %zu bytes unpacked; at the start %zu dots and %zu rows differ from stage13.ppg\n", stage->things.size(), steps, stage->pictures.size(), dots, stage->plain, off, rows);
        return off || rows;
    }
    std::vector<uint8_t> frame;
    if (what == "whole") {
        const Shown shown = Compose(*stage, number(3, 1), uint64_t(number(4, 0)), {number(6, -1), number(7, 512), 512, number(8, 0) != 0});
        const std::string_view which = count > 5 ? words[5] : "both";
        for (int y = 0; y < kHigh; ++y)
            for (int x = 0; x < kWide; ++x) {
                uint8_t dot[3] = {255, 0, 255};
                if (which == "front") Put(*stage, shown, 2, x, y, dot);
                else if (which != "near") Put(*stage, shown, 0, x, y, dot);
                if (which != "far" && which != "front") Put(*stage, shown, 1, x, y, dot);
                frame.insert(frame.end(), dot, dot + 3);
            }
        std::fwrite(frame.data(), 1, frame.size(), stdout);
        return 0;
    }
    const int camera = number(7, 512), up = number(8, 0);
    const int far_left = 512 + int((camera - 512) * stage->far_x) - 192, far_top = kHigh - 224 - int(up * stage->far_y);
    for (int i = 0; i < number(5, 240); ++i) {
        const Shown shown = Compose(*stage, number(3, 1), uint64_t(number(4, 0) + i * number(6, 2)), {number(9, -1), number(10, 512), camera, number(11, 0) != 0});
        frame.clear();
        for (int y = 0; y < 224; ++y)
            for (int x = 0; x < 384; ++x) {
                uint8_t dot[3] = {255, 0, 255};
                Put(*stage, shown, 0, far_left + x, far_top + y, dot);
                Put(*stage, shown, 1, camera - 192 + x, kHigh - 224 - up + y, dot);
                Put(*stage, shown, 2, camera - 192 + x, kHigh - 224 - up + y, dot);
                frame.insert(frame.end(), dot, dot + 3);
            }
        std::fwrite(frame.data(), 1, frame.size(), stdout);
    }
    return 0;
}
