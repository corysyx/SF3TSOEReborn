#include "menu/old_stage_moving_file.h"

#include <algorithm>
#include <climits>
#include <cstring>
#include <utility>

#include "lobby/game_font.h"

namespace sf3tsoereborn::menu {
namespace {

constexpr size_t kRowsOfColours = 64, kColoursOfRow = 64;
constexpr size_t kDotsOfLayer = size_t(kLayerWide) * kLayerHigh;
constexpr int kBiggest = 2048;  // a side of a picture
constexpr uint8_t kNoTile = 0xFF;

// Reads on from `at`, and stays at the end once there's too little left
struct Reader {
    std::span<const uint8_t> file;
    size_t at = 0;
    bool ok = true;

    std::span<const uint8_t> Take(size_t size)
    {
        if (!ok || size > file.size() - at) { ok = false; return {}; }
        const auto part = file.subspan(at, size);
        at += size;
        return part;
    }
    uint32_t Little(size_t size)
    {
        uint32_t value = 0;
        const auto part = Take(size);
        for (size_t i = 0; i < part.size(); ++i) value |= uint32_t(part[i]) << (8 * i);
        return value;
    }
    uint32_t Big()
    {
        uint32_t value = 0;
        for (const uint8_t byte : Take(4)) value = value << 8 | byte;
        return value;
    }
    bool Is(const char* word)
    {
        const auto part = Take(4);
        return part.size() == 4 && !std::memcmp(part.data(), word, 4);
    }
    bool Dots(std::vector<uint16_t>& out, size_t count)
    {
        const auto part = Take(2 * count);
        if (!ok) return false;
        out.reserve(out.size() + count);
        for (size_t i = 0; i < count; ++i) out.push_back(uint16_t(part[2 * i] | part[2 * i + 1] << 8));
        return true;
    }
};

// zlib's two bytes before and four behind, which are a sum of what's packed
std::optional<std::vector<uint8_t>> Unpack(std::span<const uint8_t> packed, size_t size)
{
    if (packed.size() < 6 || (packed[0] & 15) != 8 || (packed[0] << 8 | packed[1]) % 31 || packed[1] & 0x20) return {};
    auto plain = lobby::Inflate(packed.subspan(2), size);
    if (!plain || plain->size() != size) return {};
    return plain;
}
bool SumIsRight(std::span<const uint8_t> packed, std::span<const uint8_t> plain)
{
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < plain.size();) {
        for (const size_t end = std::min(plain.size(), i + 5000); i < end; ++i) a += plain[i], b += a;
        a %= 65521, b %= 65521;
    }
    const auto sum = packed.last(4);
    return (b << 16 | a) == (uint32_t(sum[0]) << 24 | uint32_t(sum[1]) << 16 | uint32_t(sum[2]) << 8 | sum[3]);
}

// The numbers and rows of the game's own tiles. Which picture has which: the tiles come in the order that the hook has the game ask for them, all 32
// of the far one and then the near one's without its first two.
bool ReadTiles(std::span<const uint8_t> file, std::vector<uint8_t>& shown, std::vector<uint8_t>& rows)
{
    Reader in{file};
    for (int place = 0; place < kLayers * kTilesOfLayer; ++place) {
        if (place == kTilesOfLayer || place == kTilesOfLayer + 1) continue;
        const size_t start = in.at;
        if (!in.Is("pTEX")) return false;
        const size_t size = in.Big();
        in.Take(4);
        const size_t boxes = in.Big();
        if (!in.ok || boxes > 64 || size < 16 + 3 * boxes || size > file.size() - start) return false;
        const int layer = place / kTilesOfLayer, left = place % 8 * kTileSide, top = place % kTilesOfLayer / 8 * kTileSide;
        const size_t corner = size_t(layer) * kSquaresOfLayer + size_t(top / kSquareSide) * kSquaresAcross + size_t(left / kSquareSide);
        for (size_t i = 0; i < boxes; ++i) {
            const auto box = in.Take(3);
            if (!in.ok) return false;
            const int across = box[1] % 8, down = box[1] / 8, wide = (box[2] >> 4) + 1, high = (box[2] & 15) + 1;
            if (box[1] > 63 || across + wide > 8 || down + high > 8) return false;
            for (int y = down; y < down + high; ++y)
                for (int x = across; x < across + wide; ++x) rows[corner + size_t(y) * kSquaresAcross + size_t(x)] = box[0];
        }
        const auto plain = Unpack(in.Take(size - 16 - 3 * boxes), size_t(kTileSide) * kTileSide);
        if (!plain) return false;
        for (int y = 0; y < kTileSide; ++y)
            std::ranges::copy_n(plain->begin() + ptrdiff_t(y) * kTileSide, kTileSide, shown.begin() + ptrdiff_t(size_t(layer) * kDotsOfLayer + size_t(top + y) * kLayerWide + size_t(left)));
        in.at = start + size;
        in.Take((4 - size % 4) % 4);
    }
    return in.Is("pEND");
}

// The first dot of a square in both layers
size_t CornerOf(uint16_t square)
{
    const size_t of_layer = square % kSquaresOfLayer;
    return size_t(square / kSquaresOfLayer) * kDotsOfLayer + of_layer / kSquaresAcross * kSquareSide * kLayerWide + of_layer % kSquaresAcross * kSquareSide;
}

}  // namespace

std::optional<MovingPictures> MovingPictures::Read(std::span<const uint8_t> moving, std::span<const uint8_t> pictures, std::span<const uint8_t> colours,
                                                   std::string& wrong)
{
    const auto no = [&](const char* why) { wrong = why; return std::nullopt; };
    Reader head{moving};
    if (!head.Is("oMOV")) return no("it isn't one of ours");
    if (head.Little(4) != 1) return no("it's from another version");
    const size_t size = head.Little(4);
    if (!head.ok || size > kMostOfMoving) return no("it's too big");
    const auto packed = moving.subspan(head.at);
    const auto plain = Unpack(packed, size);
    if (!plain || !SumIsRight(packed, *plain)) return no("it's damaged");

    MovingPictures all;
    Reader in{*plain};
    const auto rows = in.Take(size_t(kLayers) * kSquaresOfLayer);
    all.rows_.assign(rows.begin(), rows.end());
    if (!in.ok || !in.Dots(all.still_, kLayers * kDotsOfLayer)) return no("it ends too soon");
    if (std::ranges::any_of(all.rows_, [](uint8_t row) { return row >= kRowsOfColours; })) return no("a row of colours that there isn't");

    const size_t count = in.Little(2);
    for (size_t i = 0; i < count; ++i) {
        const int wide = int(in.Little(2)), high = int(in.Little(2));
        if (!in.ok || wide > kBiggest || high > kBiggest) return no("a picture that's too big");
        all.pictures_.push_back({wide, high, all.dots_.size()});
        if (!in.Dots(all.dots_, size_t(wide) * size_t(high))) return no("it ends too soon");
    }
    const size_t things = in.Little(2);
    for (size_t i = 0; i < things; ++i) {
        Thing thing{};
        thing.onto = uint8_t(in.Little(1)), thing.behind = in.Little(1) != 0, thing.rounds = uint8_t(in.Little(1));
        in.Take(1);
        thing.again = uint16_t(in.Little(2));
        const size_t steps = in.Little(2);
        if (!in.ok) return no("it ends too soon");
        if (thing.onto >= kLayers || (steps && thing.again >= steps)) return no("a thing that can't be");
        uint32_t until = 0;
        for (size_t k = 0; k < steps; ++k) {
            until += in.Little(2);
            const int picture = int16_t(in.Little(2)), left = int16_t(in.Little(2)), top = int16_t(in.Little(2));
            if (!in.ok) return no("it ends too soon");
            if (picture < -1 || picture >= int(count)) return no("a picture that there isn't");
            thing.steps.push_back({until, int16_t(picture), int16_t(left), int16_t(top)});
        }
        all.things_.push_back(std::move(thing));
    }
    if (in.at != plain->size()) return no("there's more in it than there should be");

    if (colours.size() != 2 * kRowsOfColours * kColoursOfRow) return no("the colours aren't there");
    Reader own{colours};
    own.Dots(all.colours_, kRowsOfColours * kColoursOfRow);
    all.shown_.assign(kLayers * kDotsOfLayer, 0);
    std::vector<uint8_t> of_tiles(all.rows_.size(), kNoTile);
    if (!ReadTiles(pictures, all.shown_, of_tiles)) return no("the stage's tiles can't be read");

    // Only where something moves: nothing else is ever touched
    all.marked_.assign(all.rows_.size(), 0);
    for (size_t square = 0; square < of_tiles.size(); ++square)
        if (of_tiles[square] == kNoTile) all.rows_[square] = kNoTile;
    bool fits = true;
    for (const Thing& thing : all.things_)
        for (int step = 0; step < int(thing.steps.size()); ++step)
            all.EachSquare(thing, step, [&](uint16_t square) {
                if (!all.marked_[square]) all.touched_.push_back(square);
                all.marked_[square] = 1;
                fits = fits && of_tiles[square] == all.rows_[square];
            });
    if (!fits) return no("the stage's tiles are from another making");
    // Each colour's place in its row, the first if it's there twice. Those that are in none are looked for when they're needed.
    for (const uint16_t square : all.touched_) {
        auto& numbers = all.numbers_[all.rows_[square]];
        if (numbers) continue;
        numbers = std::make_unique<std::array<uint8_t, 0x8000>>();
        for (size_t i = kColoursOfRow; --i > 0;) (*numbers)[all.colours_[all.rows_[square] * kColoursOfRow + i] & 0x7FFF] = uint8_t(i);
    }
    all.marked_.assign(all.marked_.size(), 0);
    all.own_ = all.shown_;
    return all;
}

void MovingPictures::Again()
{
    shown_ = own_;
    for (Thing& thing : things_) thing.now = -1;
    changed_.clear();
    begun_ = false;
}

MovingPictures::Box MovingPictures::Around(const Thing& thing, int step) const
{
    if (step < 0) return {};
    const Step& own = thing.steps[size_t(step)];
    if (own.picture < 0) return {};
    const Picture& picture = pictures_[size_t(own.picture)];
    return {std::max(0, int(own.left)), std::max(0, int(own.top)), std::min(kLayerWide, own.left + picture.wide), std::min(kLayerHigh, own.top + picture.high)};
}

// Those that the game has no tile for are left out
template <class What>
void MovingPictures::EachSquare(const Thing& thing, int step, What&& what) const
{
    const Box box = Around(thing, step);
    if (box.left >= box.right || box.top >= box.bottom) return;
    for (int y = box.top / kSquareSide; y <= (box.bottom - 1) / kSquareSide; ++y)
        for (int x = box.left / kSquareSide; x <= (box.right - 1) / kSquareSide; ++x)
            if (const int square = thing.onto * kSquaresOfLayer + y * kSquaresAcross + x; rows_[size_t(square)] != kNoTile) what(uint16_t(square));
}

int MovingPictures::StepOf(size_t which, uint32_t tick) const
{
    const Thing& thing = things_[which];
    if (thing.steps.empty()) return -1;
    const uint32_t end = thing.steps.back().until, back = thing.again ? thing.steps[size_t(thing.again) - 1].until : 0;
    if (tick >= end) {
        if (back == end) return int(thing.steps.size()) - 1;  // it goes on with something that takes no time: it stays
        tick = back + (tick - back) % (end - back);
    }
    const auto it = std::ranges::upper_bound(thing.steps, tick, {}, &Step::until);
    return int(it - thing.steps.begin());
}

void MovingPictures::Go(uint32_t tick, int round)
{
    const int bit = std::clamp(round, 0, 2);
    to_do_.clear();
    changed_.clear();
    const auto mark = [&](uint16_t square) {
        if (marked_[square]) return;
        marked_[square] = 1;
        to_do_.push_back(square);
    };
    if (!begun_) std::ranges::for_each(touched_, mark);  // what the tiles show isn't known to be any of the steps
    for (size_t i = 0; i < things_.size(); ++i) {
        Thing& thing = things_[i];
        const int next = thing.rounds >> bit & 1 ? StepOf(i, tick) : -1;
        if (next == thing.now) continue;
        const bool same = next >= 0 && thing.now >= 0 && std::ranges::equal(std::array{thing.steps[size_t(next)].picture, thing.steps[size_t(next)].left, thing.steps[size_t(next)].top},
                                                                          std::array{thing.steps[size_t(thing.now)].picture, thing.steps[size_t(thing.now)].left, thing.steps[size_t(thing.now)].top});
        if (begun_ && !same) {
            EachSquare(thing, thing.now, mark);
            EachSquare(thing, next, mark);
        }
        thing.now = next;
    }
    begun_ = true;
    for (const uint16_t square : to_do_) {
        marked_[square] = 0;
        if (PutTogether(square)) changed_.push_back(square);
    }
}

uint8_t MovingPictures::Number(uint8_t row, uint16_t dot)
{
    if (!dot) return 0;
    uint8_t& number = (*numbers_[row])[dot & 0x7FFF];
    if (number) return number;
    int best = INT_MAX;
    for (size_t i = 1; i < kColoursOfRow; ++i) {
        const uint16_t own = colours_[row * kColoursOfRow + i];
        const int r = (own >> 10 & 31) - (dot >> 10 & 31), g = (own >> 5 & 31) - (dot >> 5 & 31), b = (own & 31) - (dot & 31);
        if (const int apart = 3 * r * r + 5 * g * g + 2 * b * b; apart < best) best = apart, number = uint8_t(i);
    }
    return number;
}

bool MovingPictures::PutTogether(uint16_t square)
{
    const int layer = square / kSquaresOfLayer;
    const int left = square % kSquaresAcross * kSquareSide, top = square % kSquaresOfLayer / kSquaresAcross * kSquareSide;
    const size_t corner = CornerOf(square);
    std::array<uint16_t, kSquareSide * kSquareSide> dots{};
    const auto draw = [&](bool behind) {
        for (const Thing& thing : things_) {
            if (thing.onto != layer || thing.behind != behind || thing.now < 0) continue;
            const Box box = Around(thing, thing.now);
            const int x1 = std::max(left, box.left), x2 = std::min(left + kSquareSide, box.right), y1 = std::max(top, box.top), y2 = std::min(top + kSquareSide, box.bottom);
            if (x1 >= x2 || y1 >= y2) continue;
            const Step& step = thing.steps[size_t(thing.now)];
            const Picture& picture = pictures_[size_t(step.picture)];
            for (int y = y1; y < y2; ++y) {
                const uint16_t* from = &dots_[picture.dots + size_t(y - step.top) * size_t(picture.wide) + size_t(x1 - step.left)];
                uint16_t* to = &dots[size_t((y - top) * kSquareSide + x1 - left)];
                for (int x = x1; x < x2; ++x, ++from, ++to)
                    if (*from) *to = *from;
            }
        }
    };
    draw(true);
    for (size_t y = 0; y < size_t(kSquareSide); ++y)
        for (size_t x = 0; x < size_t(kSquareSide); ++x)
            if (const uint16_t dot = still_[corner + y * kLayerWide + x]) dots[y * kSquareSide + x] = dot;
    draw(false);

    const uint8_t row = rows_[square];
    const uint16_t* own = &colours_[row * kColoursOfRow];
    bool different = false;
    for (size_t y = 0; y < size_t(kSquareSide); ++y) {
        uint8_t* shown = &shown_[corner + y * kLayerWide];
        for (size_t x = 0; x < size_t(kSquareSide); ++x) {
            const uint8_t now = Number(row, dots[y * kSquareSide + x]);
            if (now == shown[x]) continue;
            // The tiles can have another number of the same colour
            different = different || !now || !shown[x] || own[now] != own[shown[x] % kColoursOfRow];
            shown[x] = now;
        }
    }
    return different;
}

const uint8_t* MovingPictures::Square(uint16_t square) const { return &shown_[CornerOf(square)]; }

std::array<uint8_t, kTileSide * kTileSide> MovingPictures::Tile(int layer, int tile) const
{
    std::array<uint8_t, kTileSide * kTileSide> out;
    const auto corner = shown_.begin() + ptrdiff_t(size_t(layer) * kDotsOfLayer + size_t(tile / 8 * kTileSide) * kLayerWide + size_t(tile % 8 * kTileSide));
    for (int y = 0; y < kTileSide; ++y) std::ranges::copy_n(corner + ptrdiff_t(y) * kLayerWide, kTileSide, out.begin() + ptrdiff_t(y) * kTileSide);
    return out;
}

std::array<bool, kLayers * kTilesOfLayer> MovingPictures::TilesTouched() const
{
    std::array<bool, kLayers * kTilesOfLayer> touched{};
    for (const uint16_t square : touched_) touched[size_t(square / kSquaresOfLayer * kTilesOfLayer + square % kSquaresOfLayer / 512 * 8 + square % kSquaresAcross / 8)] = true;
    return touched;
}

}  // namespace sf3tsoereborn::menu
