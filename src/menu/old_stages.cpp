#include "menu/old_stages.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <queue>
#include <set>
#include <system_error>
#include <utility>

#include "lobby/game_font.h"
#include "menu/old_stage_file.h"
#include "menu/old_stages_moving.h"
#include "menu/old_stages_night.h"

namespace sf3tsoereborn::menu {
namespace {

namespace fs = std::filesystem;
using Dot = uint16_t;  // as on the disc: 1 bit for "there", then 5 each of red, green and blue

constexpr int kSquare = 16, kPage = 512, kWide = 1024, kTile = 128;

// ---- The disc

constexpr uint32_t kFirstSector = 45000;  // of the third track

class Disc {
public:
    explicit Disc(const fs::path& track) : in_(track, std::ios::binary)
    {
        std::array<uint8_t, 16> head{};
        in_.read(reinterpret_cast<char*>(head.data()), head.size());
        raw_ = in_ && head[0] == 0 && std::all_of(head.begin() + 1, head.begin() + 11, [](uint8_t b) { return b == 0xFF; }) && head[11] == 0;
    }
    // Nothing when it goes past the end
    std::optional<StageBytes> Read(uint32_t sector, uint32_t size)
    {
        if (sector < kFirstSector || size > (64u << 20)) return {};
        StageBytes out;
        out.reserve(size + 2048);
        std::array<char, 2048> part;
        for (uint32_t i = 0; i < (size + 2047) / 2048; ++i) {
            const uint64_t at = uint64_t(sector - kFirstSector + i) * (raw_ ? 2352 : 2048) + (raw_ ? 16 : 0);
            in_.clear();
            in_.seekg(std::streamoff(at));
            if (!in_.read(part.data(), part.size())) return {};
            out.insert(out.end(), part.begin(), part.end());
        }
        out.resize(size);
        return out;
    }

private:
    std::ifstream in_;
    bool raw_ = false;
};

uint32_t Small(std::span<const uint8_t> b, size_t at) { return at + 4 > b.size() ? 0 : uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24; }

struct Place {
    uint32_t sector = 0, size = 0;
};
std::optional<Place> Find(Disc& disc, Place folder, std::string_view name)
{
    const auto list = disc.Read(folder.sector, folder.size);
    if (!list) return {};
    for (size_t at = 0; at < list->size();) {
        const size_t length = (*list)[at];
        if (!length) {  // the rest of the sector is empty
            at = (at / 2048 + 1) * 2048;
            continue;
        }
        if (length < 34 || at + length > list->size()) return {};
        const size_t letters = std::min<size_t>((*list)[at + 32], length - 33);
        std::string_view own(reinterpret_cast<const char*>(list->data()) + at + 33, letters);
        own = own.substr(0, own.find(';'));
        if (own == name) return Place{Small(*list, at + 2), Small(*list, at + 10)};
        at += length;
    }
    return {};
}

// ---- The pictures of the disc: squares of 16 by 16, each with its own colours, or the number of an earlier one that's the same

using Square = std::array<Dot, kSquare * kSquare>;

// Where the dot is in the order that the Dreamcast keeps them: the bits of y and x take turns.
constexpr int Turn(int x, int y)
{
    int at = 0;
    for (int bit = 0; bit < 5; ++bit) at |= (y >> bit & 1) << (2 * bit) | (x >> bit & 1) << (2 * bit + 1);
    return at;
}

std::vector<Square> Squares(std::span<const uint8_t> b, size_t most, size_t* used)
{
    std::vector<Square> out;
    size_t at = 0;
    const auto word = [&](size_t i) { return Dot(b[i] | b[i + 1] << 8); };
    while (out.size() < most && at + 2 <= b.size()) {
        const uint32_t count = word(at);
        at += 2;
        if (count & 0x8000) {
            const size_t same = count & 0x7FFF;
            if (same >= out.size()) break;
            out.push_back(Square(out[same]));
            continue;
        }
        Square square{};
        if (count) {
            const size_t dots = count <= 16 ? 128 : 256;
            if (count > 256 || at + 2 * count + dots > b.size()) break;
            std::array<Dot, 256> colours{};
            for (size_t i = 0; i < count; ++i) colours[i] = word(at + 2 * i);
            at += 2 * count;
            // Stored back to front in each group of four, or of two
            for (int y = 0; y < kSquare; ++y)
                for (int x = 0; x < kSquare; ++x) {
                    const int i = Turn(x, y) ^ (count <= 16 ? 3 : 1);
                    const uint8_t dot = count <= 16 ? uint8_t(b[at + size_t(i / 2)] >> (i % 2 ? 4 : 0) & 15) : b[at + size_t(i)];
                    square[size_t(y * kSquare + x)] = colours[dot];
                }
            at += dots;
        }
        out.push_back(square);
    }
    *used = at;
    return out;
}

using Picture = std::vector<Dot>;  // 1024 by 512

bool There(Dot dot) { return dot & 0x8000; }

// ---- What stands on the picture: after the squares, lists of pieces that the disc's game draws by itself. On the pier that's the front of the
// bicycle, the back of the bench, a rail and the ropes; without them the picture has holes there.

uint32_t Word(std::span<const uint8_t> b, size_t at) { return at + 2 > b.size() ? 0 : uint32_t(b[at]) | uint32_t(b[at + 1]) << 8; }

constexpr size_t kBlock = 4096;  // 16 squares, a byte a dot, one after another

// It's written from the end to the start, with the last 16 new bytes at hand.
std::optional<StageBytes> Unpack(std::span<const uint8_t> b)
{
    StageBytes out(kBlock);
    std::array<uint8_t, 16> recent{};
    for (size_t i = 0; i < 16; ++i) recent[i] = uint8_t(i + 1);
    uint8_t last = 17;
    size_t next = 0, left = kBlock;
    for (const uint8_t v : b) {
        size_t many = 1;
        uint8_t dot = 0;
        if (v & 0x80) dot = last = recent[v >> 3 & 15], many = size_t(v & 7) + 1;
        else if (v & 0x40) dot = v & 32 ? last : uint8_t(0), many = size_t(v & 31) + 1;
        else dot = last = recent[next] = v, next = (next + 1) % 16;
        many = std::min(many, left);
        std::fill_n(out.begin() + std::ptrdiff_t(left - many), many, dot);
        if (!(left -= many)) return out;
    }
    return {};
}
// The lists with 256 colours to a row: a byte with 8 flags, and for each a new dot or the last one again. From the end to the start too.
std::optional<StageBytes> UnpackFlags(std::span<const uint8_t> b)
{
    StageBytes out(kBlock);
    uint8_t last = 0;
    size_t left = kBlock, at = 0;
    while (left) {
        if (at >= b.size()) return {};
        const uint8_t flags = b[at++];
        for (int bit = 0; bit < 8 && left; ++bit) {
            if (flags >> bit & 1) {
                if (at >= b.size()) return {};
                last = b[at++];
            }
            out[--left] = last;
        }
    }
    return out;
}

struct Pieces {
    size_t start = 0, dots = 0, count = 0;  // in the file, and how many blocks
    std::map<size_t, StageBytes> blocks;    // those that were asked for
};
std::vector<Pieces> FindPieces(std::span<const uint8_t> b)
{
    std::vector<Pieces> all;
    for (size_t start = 0; start + 32 < b.size(); start += 2048) {
        const size_t squares = Small(b, start + 16), dots = start + Small(b, start + 20);
        if (!squares || squares > 20000 || dots <= start + 32 || dots + 4 > b.size()) continue;
        const size_t count = Small(b, dots);
        if (count != (squares + 15) / 16 || Small(b, dots + 4) != 4 + 4 * count || dots + 4 + 4 * count > b.size()) continue;
        bool rising = true;
        for (size_t i = 1; i < count; ++i) rising = rising && Small(b, dots + 4 + 4 * i) > Small(b, dots + 4 * i);
        if (rising) all.push_back({start, dots, count, {}});
    }
    return all;
}

constexpr size_t kPieceColours = 64;  // to a row

// Where rows of colours are in the disc's game: in their usual place, or, on another country's disc, wherever the same ones are.
struct Adder {  // of 16-bit numbers in a row; one can be taken off the front again
    static constexpr uint64_t kTimes = 0x100000001B3;
    uint64_t sum = 0, front = 1;
    explicit Adder(size_t words)
    {
        for (size_t i = 0; i < words; ++i) front *= kTimes;
    }
    void Add(uint32_t word) { sum = sum * kTimes + word + 1; }
    void Drop(uint32_t word) { sum -= front * (word + 1); }
};
std::optional<size_t> FindRows(std::span<const uint8_t> game, const ColourRows& rows)
{
    const size_t words = size_t(rows.rows) * kPieceColours;
    if (rows.at + 2 * words <= game.size()) {
        Adder usual(words);
        for (size_t i = 0; i < words; ++i) usual.Add(Word(game, rows.at + 2 * i));
        if (usual.sum == rows.sum) return rows.at;
    }
    Adder all(words);
    for (size_t i = 0; 2 * i + 2 <= game.size(); ++i) {
        all.Add(Word(game, 2 * i));
        if (i >= words) all.Drop(Word(game, 2 * (i - words)));
        if (i + 1 >= words && all.sum == rows.sum) return 2 * (i + 1 - words);
    }
    return {};
}

// By a square of the picture itself that's known to have the colours of one row
std::optional<size_t> FindColours(std::span<const uint8_t> game, const std::vector<Square>& squares, size_t known, size_t known_row)
{
    constexpr size_t kRowSize = kPieceColours * 2;
    if (!known || squares.size() <= known) return {};
    std::vector<Dot> wanted;
    for (const Dot dot : squares[known])
        if (There(dot)) wanted.push_back(dot & 0x7FFF);
    std::ranges::sort(wanted);
    wanted.erase(std::ranges::unique(wanted).begin(), wanted.end());
    if (wanted.size() < 24) return {};
    const auto holds = [&](size_t at) {
        if (at + kRowSize > game.size()) return false;
        std::array<Dot, kPieceColours> row;
        for (size_t i = 0; i < row.size(); ++i) row[i] = Dot(Word(game, at + 2 * i) & 0x7FFF);
        return std::ranges::all_of(wanted, [&](Dot dot) { return std::ranges::find(row, dot) != row.end(); });
    };
    const size_t ahead = known_row * kRowSize;
    for (size_t at = ahead; at + kRowSize <= game.size(); at += 2)
        // The first of a row is "nothing there", so it's 0 in each
        if (!(Word(game, at) & 0x7FFF) && !(Word(game, at - kRowSize) & 0x7FFF) && !(Word(game, at + kRowSize) & 0x7FFF) && holds(at)) return at - ahead;
    return {};
}

struct Colours {
    size_t at, first, rows;  // in the disc's game, and which rows they are for the pieces
};

// A thing by itself: its dots, and where they are from its own 0, 0
struct Raster {
    int left = 0, top = 0, wide = 0, high = 0;
    std::vector<Dot> dots;
};
// Without its place: `thing.x` and `y` aren't used
std::optional<Raster> Drawn(std::span<const uint8_t> b, Pieces& pieces, const Thing& thing, std::span<const uint8_t> game, const std::vector<Colours>& colours)
{
    const auto Signed = [](uint32_t v) { return int(int16_t(v)); };
    const size_t entry = pieces.start + 0x22 + 12 * size_t(thing.which), first = pieces.start + Small(b, entry + 6);
    if (first <= entry || first + 8 > pieces.dots) return {};
    const int own_x = Signed(Word(b, entry)), own_y = Signed(Word(b, entry + 2));
    const size_t count = Word(b, first + 6);
    if (!count || first + 8 + 8 * count > pieces.dots) return {};
    const auto colour_at = [&](size_t row, size_t dot) -> size_t {
        const size_t place = thing.many_colours ? row * 256 + thing.row * kPieceColours + dot : (row + thing.row) * kPieceColours + dot;
        for (const Colours& one : colours)
            if (place >= one.first * kPieceColours && place < (one.first + one.rows) * kPieceColours) return one.at + 2 * (place - one.first * kPieceColours);
        return 0;
    };
    struct Piece {
        size_t square, row;
        bool turned, upside_down;
        int x, y, wide, high;
    };
    std::vector<Piece> all;
    int left = 1 << 20, top = 1 << 20, right = -(1 << 20), bottom = -(1 << 20);
    for (size_t i = count; i-- > 0;) {  // the first is on top
        const size_t at = first + 8 + 8 * i, look = Word(b, at + 2);
        const uint32_t last = Word(b, at + 6);
        const int wide = 8 << (last >> 12 & 3), high = 8 << (last >> 14);
        const int middle = own_x + Signed(Word(b, at + 4) << 4) / 16;  // 12 bits, like y
        all.push_back({Word(b, at), thing.one_row ? 0 : look & 0x1FF, bool(look & 0x1000) != thing.mirrored, bool(look & 0x800),
                       (thing.mirrored ? -middle : middle) - wide / 2, own_y + (int(last & 0xFFF) ^ 0x800) - 0x800 - high / 2, wide, high});
        const Piece& one = all.back();
        left = std::min(left, one.x), top = std::min(top, one.y), right = std::max(right, one.x + wide), bottom = std::max(bottom, one.y + high);
    }
    Raster out{left, top, right - left, bottom - top, {}};
    if (out.wide > 4 * kWide || out.high > 4 * kWide) return {};
    out.dots.resize(size_t(out.wide) * size_t(out.high));
    for (const Piece& one : all)
        for (int y = 0; y < one.high; ++y)
            for (int x = 0; x < one.wide; ++x) {
                const int from_x = one.turned ? one.wide - 1 - x : x, from_y = one.upside_down ? one.high - 1 - y : y;
                const size_t own = one.square + size_t(from_x / kSquare * std::max(1, one.high / kSquare) + from_y / kSquare);  // down first, then across
                auto block = pieces.blocks.find(own / 16);
                if (block == pieces.blocks.end()) {
                    if (own / 16 >= pieces.count) return {};
                    const size_t from = pieces.dots + Small(b, pieces.dots + 4 + 4 * (own / 16));
                    if (from >= b.size()) return {};
                    auto dots = thing.many_colours ? UnpackFlags(b.subspan(from)) : Unpack(b.subspan(from));
                    if (!dots) return {};
                    block = pieces.blocks.emplace(own / 16, std::move(*dots)).first;
                }
                const uint8_t dot = block->second[own % 16 * 256 + size_t(from_y % kSquare * kSquare + from_x % kSquare)];
                if (!dot) continue;
                const size_t colour = colour_at(one.row, dot);
                if (!colour || colour + 2 > game.size() || (dot >= kPieceColours && !thing.many_colours)) return {};
                out.dots[size_t(one.y - top + y) * size_t(out.wide) + size_t(one.x - left + x)] = Dot(Word(game, colour) | 0x8000);
            }
    return out;
}
// What of it is on the picture, dot by dot: what(x, y, dot)
void Each(const Raster& raster, int left, int top, auto&& what)
{
    for (int y = std::max(0, -(top + raster.top)); y < raster.high && top + raster.top + y < kPage; ++y)
        for (int x = std::max(0, -(left + raster.left)); x < raster.wide && left + raster.left + x < kWide; ++x)
            if (const Dot dot = raster.dots[size_t(y) * size_t(raster.wide) + size_t(x)]; There(dot)) what(left + raster.left + x, top + raster.top + y, dot);
}

// ---- Putting a stage together

size_t At(int x, int y) { return size_t(y * kWide + x); }

// A file can have several sets of pictures, each from a multiple of 2048 on, and "the same as an earlier one" counts from the set's own start.
std::vector<Square> SquaresOfSet(std::span<const uint8_t> b, size_t set)
{
    constexpr size_t kInASet = 8192;
    size_t at = 0;
    for (size_t i = 0;; ++i) {
        size_t used = 0;
        auto squares = Squares(b.subspan(std::min(at, b.size())), kInASet, &used);
        if (i == set) return squares;
        if (squares.size() < kInASet) return {};
        at = (at + used + 2047) / 2048 * 2048;
    }
}

// A dot of the sheets: 1024 by 1024 each, of pages of 512 by 512 in the order left above, left below, right above, right below
Dot OfSheet(const std::vector<Square>& squares, int sheet, int x, int y)
{
    const size_t page = size_t(sheet * 4 + x / kPage * 2 + y / kPage);
    const size_t at = page * 1024 + size_t(Turn(x % kPage / kSquare, y % kPage / kSquare));
    return at < squares.size() ? squares[at][size_t(y % kSquare * kSquare + x % kSquare)] : Dot(0);
}

// A dot of a finished picture, and which dot it's the same as: mirrored edges and copied parts go along with what moves on the dot that they're from.
struct Cell {
    uint32_t from = 0;     // picture * 1024 * 512 + At(x, y) before anything was mirrored or copied; kNowhere: a hole that nothing is ever seen in
    Dot dot = 0;           // without what moves
    bool covered = false;  // by something that moves, as the stage starts
    bool always = false;   // by something that goes past behind all else, at all times
    bool copied = false;   // by a `Copy`, and not only mirrored
    bool mirrored = false; // one of the sides
    bool front = false;    // `dot` is of something in front of the fighters
};
constexpr uint32_t kNowhere = 0xFFFFFFFF;
constexpr size_t kDots = size_t(kWide) * size_t(kPage);
bool There(const Cell& cell) { return There(cell.dot); }
using Cells = std::vector<Cell>;

// The sides of the near picture: a mirrored strip, only where there's nothing
template <typename One>
void Mirror(std::vector<One>& picture, int left, int right)
{
    for (int y = 0; y < kPage; ++y) {
        for (int x = left - 1; x >= 0; --x)
            if (One& dot = picture[At(x, y)]; !There(dot) && 2 * left - 1 - x < kWide) dot = picture[At(2 * left - 1 - x, y)];
        for (int x = right; x < kWide; ++x)
            if (One& dot = picture[At(x, y)]; !There(dot) && 2 * right - 1 - x >= 0) dot = picture[At(2 * right - 1 - x, y)];
    }
}

// Nothing is behind the far picture, so it gets no holes: mirrored at its sides and at its top, and within it the nearest dot of the same line.
void Whole(Cells& picture)
{
    const auto something = [&](int x, int y) {
        const Cell& cell = picture[At(x, y)];
        return There(cell) || cell.covered || cell.always;
    };
    const auto solid = [&](int x, int y) {
        const Cell& cell = picture[At(x, y)];
        return There(cell) || cell.always;
    };
    std::array<bool, kPage> any{};
    // Where hardly anything is, as with the tips of trees above where the sky ends, a line can't be made whole from itself.
    std::array<int, kPage> lefts{}, rights{};
    int widest = 0;
    for (int y = 0; y < kPage; ++y) {
        int left = kWide, right = 0;
        for (int x = 0; x < kWide; ++x)
            if (something(x, y)) left = std::min(left, x), right = x + 1;
        lefts[size_t(y)] = left, rights[size_t(y)] = right, widest = std::max(widest, right - left);
    }
    for (int y = 0; y < kPage; ++y) {
        const int left = lefts[size_t(y)], right = rights[size_t(y)];
        if (left >= right || 2 * (right - left) < widest) continue;
        any[size_t(y)] = true;
        int last = left - 1;
        for (int x = left; x < right; ++x) {
            if (solid(x, y)) {
                last = x;
                continue;
            }
            int next = x;
            while (next < right && !solid(next, y)) ++next;
            // Only what stands still: if something that moves is there, it's still on top of this.
            const Dot before = last < left ? Dot(0) : picture[At(last, y)].dot, after = next >= right ? Dot(0) : picture[At(next, y)].dot;
            for (int i = x; i < next; ++i) picture[At(i, y)].dot = last >= left && (next >= right || i - last <= next - i) ? before : after;
            x = last = next;
        }
        const int wide = right - left;
        const auto folded = [&](int x) {  // there and back again, as often as it takes
            int at = (x - left) % (2 * wide);
            if (at < 0) at += 2 * wide;
            return left + (at < wide ? at : 2 * wide - 1 - at);
        };
        for (int x = 0; x < kWide; ++x)
            if (x < left || x >= right) picture[At(x, y)] = picture[At(folded(x), y)];
    }
    const int top = int(std::ranges::find(any, true) - any.begin());
    if (top == kPage) return;
    for (int y = top - 1; y >= 0; --y) {
        const int from = std::min(2 * top - 1 - y, kPage - 1);
        for (int x = 0; x < kWide; ++x)
            if (!solid(x, y)) picture[At(x, y)] = picture[At(x, any[size_t(from)] ? from : y + 1)];
    }
    for (int y = top; y < kPage; ++y)
        for (int x = 0; x < kWide && !any[size_t(y)]; ++x)
            if (!solid(x, y)) picture[At(x, y)] = picture[At(x, y - 1)];
}

// Something that moves, as the game gets it: whole pictures and when they are where
struct Showing {
    uint8_t onto = 0;
    bool behind = false;  // seen through the holes of what stands still, and not cut out to fit
    uint8_t front = 0;    // kInFront: in front of the fighters. kAsStill: each dot is what stands still there once more, and in front if that is.
    uint8_t rounds = 0, when = 0;
    uint16_t again = 0;
    struct Step {
        uint32_t frames = 0;
        int picture = -1, left = 0, top = 0;
        bool operator==(const Step&) const = default;
    };
    std::vector<Step> steps;
    std::vector<Step> counted;  // for the colours, when it isn't all of `steps` (MovingThing::counted)
};
enum : uint8_t { kInFront = 2, kAsStill = 3 };  // as moving.bin has them
struct Together {
    std::array<Cells, 2> still;  // far, near
    std::vector<Raster> pictures;
    std::vector<Showing> things;  // from the back to the front
    uint8_t front = 0;            // how deep the picture in front of the fighters is; 0: the stage has none
};

// In front of the fighters, by the disc's own number for how deep something is. Only on the near picture, which moves as the fighters do; the old
// games have nothing else there.
bool InFront(uint8_t onto, int depth) { return onto == kNear && depth < kFightersDepth; }

// What stands still or moves, in the order that it's laid down. Things that stand still are in the recipe's order.
struct Laid {
    int depth = 0, kind = 0;  // kind 0: a picture of the disc, 1: what goes in its place, 2: a thing
    size_t among = 0, which = 0;
    bool moves = false;
};

const MovingStage* MovingOf(std::string_view id)
{
    const auto all = MovingStages();
    const auto it = std::ranges::find(all, id, &MovingStage::id);
    return it == all.end() ? nullptr : &*it;
}

bool StartsLater(uint8_t when) { return (when & 3) == kDecided; }
bool Anywhere(uint8_t when) { return when & (kFromLoser | kFromCamera); }  // across, that is

// The first corner of 2nd Impact's sheets is a mark of the disc's own.
bool IsMark(int game, int sheet, int x, int y) { return game == 2 && !sheet && x < 48 && y < 48; }

// A part of the sheets for something that moves as a whole. Where the disc has its mark it's as in the next one.
Raster DrawnBox(const std::vector<Square>& squares, std::span<const MovingBox> boxes, size_t which, int game)
{
    const MovingBox& box = boxes[which];
    Raster out{0, 0, box.wide, box.high, std::vector<Dot>(size_t(box.wide) * size_t(box.high))};
    for (int y = 0; y < box.high; ++y)
        for (int x = 0; x < box.wide; ++x) {
            const MovingBox* one = &box;
            for (size_t i = 1; i < boxes.size() && IsMark(game, one->sheet, one->from_x + x, one->from_y + y); ++i) {
                const MovingBox& next = boxes[(which + i) % boxes.size()];
                if (next.wide == box.wide && next.high == box.high) one = &next;
            }
            if (!IsMark(game, one->sheet, one->from_x + x, one->from_y + y)) out.dots[size_t(y) * size_t(box.wide) + size_t(x)] = OfSheet(squares, one->sheet, one->from_x + x, one->from_y + y);
        }
    return out;
}

// Smaller or bigger than on the disc, from its own 0, 0
Raster Scaled(const Raster& raster, int scale)
{
    const auto below = [](int v) { return v >= 0 ? v / 64 : -((63 - v) / 64); };
    const int left = below(raster.left * scale), right = -below(-(raster.left + raster.wide) * scale);
    const int top = below(raster.top * scale), bottom = -below(-(raster.top + raster.high) * scale);
    const auto from = [&](int v) { return int(std::floor((2 * v + 1) * 32.0 / scale)); };
    Raster out{left, top, right - left, bottom - top, std::vector<Dot>(size_t(right - left) * size_t(bottom - top))};
    for (int y = top; y < bottom; ++y)
        for (int x = left; x < right; ++x) {
            const int from_x = from(x) - raster.left, from_y = from(y) - raster.top;
            if (from_x < 0 || from_x >= raster.wide || from_y < 0 || from_y >= raster.high) continue;
            out.dots[size_t(y - top) * size_t(out.wide) + size_t(x - left)] = raster.dots[size_t(from_y) * size_t(raster.wide) + size_t(from_x)];
        }
    return out;
}

// Pictures of what moves, each only once
class Pictures {
public:
    explicit Pictures(std::vector<Raster>& all) : all_(all) {}
    // Cut down to what's there; with its place on the stage's picture. Nothing there: -1
    Showing::Step Add(const Raster& raster)
    {
        int left = raster.wide, right = 0, top = raster.high, bottom = 0;
        for (int y = 0; y < raster.high; ++y)
            for (int x = 0; x < raster.wide; ++x)
                if (There(raster.dots[size_t(y) * size_t(raster.wide) + size_t(x)])) left = std::min(left, x), right = std::max(right, x + 1), top = std::min(top, y), bottom = y + 1;
        if (left >= right) return {};
        Raster cut{0, 0, right - left, bottom - top, {}};
        cut.dots.reserve(size_t(cut.wide) * size_t(cut.high));
        uint64_t sum = uint64_t(cut.wide);
        for (int y = top; y < bottom; ++y)
            for (int x = left; x < right; ++x) cut.dots.push_back(raster.dots[size_t(y) * size_t(raster.wide) + size_t(x)]), sum = (sum ^ cut.dots.back()) * 0x100000001B3;
        auto& same = known_[sum];
        for (const int i : same)
            if (all_[size_t(i)].wide == cut.wide && all_[size_t(i)].dots == cut.dots) return {0, i, raster.left + left, raster.top + top};
        same.push_back(int(all_.size()));
        all_.push_back(std::move(cut));
        return {0, same.back(), raster.left + left, raster.top + top};
    }

private:
    std::vector<Raster>& all_;
    std::map<uint64_t, std::vector<int>> known_;
};

void SaveCorner(std::array<Cells, 2>& still, const OldStage& stage);

std::optional<Together> PutTogether(const OldStage& stage, const MovingStage* moving, std::span<const uint8_t> disc_pictures, std::span<const uint8_t> disc_game)
{
    const Recipe& recipe = stage.recipe;
    const auto squares = SquaresOfSet(disc_pictures, recipe.set);
    if (squares.size() < 4096) return {};
    std::vector<Colours> colours;
    for (const ColourRows& rows : recipe.colours) {
        auto at = FindRows(disc_game, rows);
        if (!at) at = FindColours(disc_game, squares, recipe.known_square, recipe.known_row);
        if (!at) return {};
        colours.push_back({*at, rows.first, rows.rows});
    }
    const std::span<const MovingThing> movers = moving ? moving->things : std::span<const MovingThing>{};
    auto lists = recipe.things.empty() && movers.empty() ? std::vector<Pieces>{} : FindPieces(disc_pictures);

    // Each picture of the disc by itself first
    std::array<Picture, 4> layers;
    std::array<int, 4> depth{};
    std::array<uint8_t, 4> onto{};
    for (size_t i = 0; i < recipe.boxes.size(); ++i) {
        const Box& box = recipe.boxes[i];
        Picture& layer = layers[box.layer];
        if (layer.empty()) layer.resize(kDots);
        depth[box.layer] = box.depth, onto[box.layer] = box.onto;
        if (moving && std::ranges::find(moving->instead_boxes, i) != moving->instead_boxes.end()) continue;
        for (int y = 0; y < box.high; ++y)
            for (int x = 0; x < box.wide; ++x) {
                const int from_x = box.from_x + x, from_y = box.from_y + y;
                if (IsMark(stage.game, box.sheet, from_x, from_y)) continue;
                if (const Dot dot = OfSheet(squares, box.sheet, from_x, from_y); There(dot)) layer[At(box.x + x, box.y + y)] = dot;
            }
    }

    // Then the order of it all, from the back to the front. What moves takes the place of the still thing that it's instead of.
    std::vector<Laid> order;
    for (size_t i = 1; i < layers.size(); ++i)
        if (!layers[i].empty()) {
            if (onto[i] == kNear && !recipe.whole) Mirror(layers[i], recipe.left, recipe.right);
            order.push_back({depth[i], 0, i, i, false});
        }
    std::vector<size_t> open;  // still things that something else is instead of
    for (size_t i = 0; i < recipe.things.size(); ++i)
        if (moving && std::ranges::find(moving->instead, i) != moving->instead.end()) open.push_back(i);
        else order.push_back({recipe.things[i].depth, 2, i, i, false});
    for (size_t i = 0; i < movers.size(); ++i) {
        const MovingThing& mover = movers[i];
        Laid laid{mover.depth, mover.boxes.empty() ? 2 : 1, recipe.things.size() + i, i, true};
        const auto stood = std::ranges::find_if(open, [&](size_t one) {
            const Thing& thing = recipe.things[one];
            return mover.boxes.empty() && thing.list == mover.list && thing.row == mover.row && thing.depth == mover.depth &&
                   std::ranges::any_of(mover.steps, [&](const MovingStep& step) { return step.which == thing.which && step.x == thing.x && step.y == thing.y; });
        });
        if (stood != open.end()) laid.among = *stood, open.erase(stood);
        order.push_back(laid);
    }
    std::ranges::stable_sort(order, [](const Laid& a, const Laid& b) { return a.depth != b.depth ? a.depth > b.depth : a.kind != b.kind ? a.kind < b.kind : a.among < b.among; });

    // What stands still, and for each dot how far to the front it is
    Together out;
    int deepest = 0;  // of what's in front of the fighters
    std::array<std::vector<uint16_t>, 2> front;
    for (size_t which = 0; which < 2; ++which) {
        out.still[which].resize(kDots), front[which].resize(kDots);
        for (size_t i = 0; i < kDots; ++i) out.still[which][i].from = uint32_t(which * kDots + i);
    }
    // A part of the near picture is on its mirrored edges too, as those are made before anything stands on it.
    const auto edges = [&](const MovingThing& mover, int x, auto&& what) {
        if (mover.boxes.empty() || mover.onto != kNear || recipe.whole) return;
        if (const int to = 2 * recipe.left - 1 - x; x >= recipe.left && to >= 0) what(to);
        if (const int to = 2 * recipe.right - 1 - x; x < recipe.right && to < kWide) what(to);
    };
    std::vector<std::map<int, Raster>> drawn(movers.size());  // of each thing that moves, by number and size
    const auto look_of = [](const MovingStep& step) { return step.which < 0 ? -1 : step.scale << 16 | step.which; };
    std::vector<bool> goes_past(movers.size()), wanders(movers.size()), uncut(movers.size());
    for (size_t i = 0; i < order.size(); ++i) {
        const Laid& laid = order[i];
        if (!laid.moves) {
            const uint8_t to = laid.kind == 0 ? onto[laid.which] : recipe.things[laid.which].onto;
            const bool in_front = InFront(to, laid.depth);
            if (in_front) deepest = std::max(deepest, laid.depth);
            const auto lay = [&](size_t at, Dot dot) { out.still[to][at].dot = dot, out.still[to][at].front = in_front, front[to][at] = uint16_t(i + 1); };
            if (laid.kind == 0) {
                for (size_t at = 0; at < kDots; ++at)
                    if (There(layers[laid.which][at])) lay(at, layers[laid.which][at]);
                continue;
            }
            const Thing& thing = recipe.things[laid.which];
            const auto raster = thing.list < lists.size() ? Drawn(disc_pictures, lists[thing.list], thing, disc_game, colours) : std::nullopt;
            if (!raster) return {};
            Each(*raster, thing.x, thing.y, [&](int x, int y, Dot dot) { lay(At(x, y), dot); });
            continue;
        }
        const MovingThing& mover = movers[laid.which];
        if (mover.steps.empty() || mover.again >= mover.steps.size()) return {};
        if (InFront(mover.onto, mover.depth)) deepest = std::max(deepest, int(mover.depth));
        std::set<std::pair<int, int>> places;
        for (const MovingStep& step : mover.steps) {
            if (step.which < 0) continue;
            places.insert({step.x, step.y});
            if (drawn[laid.which].contains(look_of(step))) continue;
            std::optional<Raster> raster;
            if (!mover.boxes.empty()) {
                if (size_t(step.which) < mover.boxes.size()) raster = DrawnBox(squares, mover.boxes, size_t(step.which), stage.game);
            } else if (mover.list < lists.size()) {
                raster = Drawn(disc_pictures, lists[mover.list], {mover.onto, mover.depth, mover.list, uint16_t(step.which), 0, 0, mover.row, mover.mirrored, mover.many_colours, mover.one_row}, disc_game, colours);
            }
            if (!raster) return {};
            if (const int scale = step.scale ? step.scale : mover.scale; scale != 64 && scale) *raster = Scaled(*raster, scale);
            drawn[laid.which].emplace(look_of(step), std::move(*raster));
        }
        wanders[laid.which] = places.size() > 8;
        // A big cloud that passes behind trees would be another picture at each of its many places. So it stays whole, and the trees come once more on top.
        // It isn't on mirrored edges then, but goes on over them itself.
        size_t biggest = 0;
        for (const auto& [which, raster] : drawn[laid.which]) biggest = std::max(biggest, raster.dots.size());
        uncut[laid.which] = places.size() * biggest > (8u << 20) || (mover.onto == kFar && places.size() > 64) || Anywhere(mover.when);
        Cells& picture = out.still[mover.onto];
        // The land behind the windows of a train: nothing is behind it, so it isn't cut out anew for each of its many places.
        goes_past[laid.which] = !mover.boxes.empty() && places.size() > 64 && std::ranges::none_of(picture, [](const Cell& cell) { return There(cell); });
        if (goes_past[laid.which]) {
            // Where it has all dots of a line: there it's always to be seen through the holes, so those stay open.
            const auto& [which, raster] = *drawn[laid.which].begin();
            for (int y = 0; y < raster.high; ++y) {
                const auto line = std::span(raster.dots).subspan(size_t(y) * size_t(raster.wide), size_t(raster.wide));
                const int to = places.begin()->second + y;
                if (to < 0 || to >= kPage || !std::ranges::all_of(line, [](Dot dot) { return There(dot); })) continue;
                for (int x = 0; x < kWide; ++x) picture[At(x, to)].always = true;
            }
        } else if (const MovingStep& start = mover.steps[0]; start.which >= 0 && mover.rounds & 1 && !StartsLater(mover.when)) {
            Each(drawn[laid.which].at(look_of(start)), start.x, start.y, [&](int x, int y, Dot) {
                picture[At(x, y)].covered = true;
                edges(mover, x, [&](int to) { picture[At(to, y)].covered = true; });
            });
        }
    }

    // The sides, the copies and the holes
    if (recipe.whole) {
        Cells& picture = out.still[kNear];
        Mirror(picture, recipe.left, recipe.right);
        for (size_t at = 0; at < kDots; ++at) picture[at].mirrored = picture[at].from != kDots + at;
    }
    for (const Copy& copy : recipe.copies) {
        Cells& picture = out.still[copy.onto];
        const Cells from = picture;
        for (int y = 0; y < copy.high; ++y)
            for (int x = 0; x < copy.wide; ++x) {
                const double across = (2 * x + 1.0) / copy.wide - 1, along = (2 * y + 1.0) / copy.high - 1;
                if (copy.how & kOval && across * across + along * along > 1) continue;
                Cell& to = picture[At(copy.x + x, copy.y + y)];
                if (copy.how & kClear) {
                    to = {.from = kNowhere};
                    continue;
                }
                const Cell& cell = from[At(copy.from_x + (copy.how & kMirrored ? copy.wide - 1 - x : x), copy.from_y + (copy.how & kUpsideDown ? copy.high - 1 - y : y))];
                if ((There(cell) || cell.covered) && (copy.how & kOver || !There(to))) to = cell, to.copied = true;
            }
    }
    const auto filled = [](const Cells& picture) { return std::ranges::count_if(picture, [](const Cell& cell) { return There(cell) || cell.covered || cell.always; }); };
    if (filled(out.still[kNear]) < 40000 || filled(out.still[kFar]) < 40000) return {};
    Whole(out.still[kFar]);
    SaveCorner(out.still, stage);
    // Nothing of the far picture is in front of anybody, whatever was put there. And the picture in front of the fighters is as deep as the deepest
    // thing on it, so that whatever the game draws between the two (a spark, a fireball) isn't hidden by more than it was.
    for (Cell& cell : out.still[kFar]) cell.front = false;
    out.front = uint8_t(deepest ? deepest : HasFrontPicture(stage.id) ? int(kUsualFront) : 0);

    // Which dots are the same as another one
    std::vector<std::pair<uint32_t, uint32_t>> same;
    if (!movers.empty())
        for (uint32_t at = 0; at < 2 * kDots; ++at)
            if (const uint32_t from = out.still[at / kDots][at % kDots].from; from != at && from != kNowhere) same.push_back({from, at});
    std::ranges::sort(same);
    std::vector<uint32_t> first_same(2 * kDots + 1);
    for (const auto& one : same) ++first_same[one.first + 1];
    for (size_t i = 1; i < first_same.size(); ++i) first_same[i] += first_same[i - 1];

    // What moves, cut out so that what stands in front of it needn't be drawn again
    Pictures pictures(out.pictures);
    std::vector<int> passed(size_t(kWide + 1) * size_t(kPage + 1));
    bool all_later = true;  // whether none of those that passed is there before the round is decided
    for (size_t i = 0; i < order.size(); ++i) {
        if (!order[i].moves) continue;
        const size_t which = order[i].which;
        const MovingThing& mover = movers[which];
        const bool as_it_is = goes_past[which] || uncut[which];
        const uint8_t in_front = InFront(mover.onto, mover.depth) && !goes_past[which] ? kInFront : 0;
        Showing whole{mover.onto, goes_past[which], in_front, mover.rounds, mover.when, mover.again, {}, {}};
        // The same again on mirrored edges and copied parts: far and near, left and right
        std::array<Showing, 4> others;
        for (size_t part = 0; part < 4; ++part) others[part] = {uint8_t(part / 2), false, uint8_t(part / 2 == kNear ? in_front : 0), mover.rounds, mover.when, mover.again, {}, {}};
        std::map<std::array<int, 3>, std::array<Showing::Step, 5>> known;
        for (const MovingStep& step : mover.steps) {
            std::array<Showing::Step, 5> now;
            if (step.which >= 0) {
                auto [found, fresh] = known.try_emplace({look_of(step), step.x, step.y});
                if (fresh) {
                    const Raster& raster = drawn[which].at(look_of(step));
                    if (as_it_is) {
                        found->second[0] = pictures.Add(raster);
                        found->second[0].left += step.x, found->second[0].top += step.y;
                    } else {
                        Raster cut{step.x + raster.left, step.y + raster.top, raster.wide, raster.high, std::vector<Dot>(raster.dots.size())};
                        struct Other {
                            int left = kWide, top = kPage, right = 0, bottom = 0;
                            std::vector<std::pair<uint32_t, Dot>> dots;
                        };
                        std::array<Other, 4> there;
                        const auto put = [&](uint32_t at, Dot dot) {
                            const int x = int(at % kWide), y = int(at % kDots / kWide);
                            Other& other = there[at / kDots * 2 + (x >= kWide / 2)];
                            other.left = std::min(other.left, x), other.right = std::max(other.right, x + 1);
                            other.top = std::min(other.top, y), other.bottom = std::max(other.bottom, y + 1);
                            other.dots.push_back({at, dot});
                        };
                        // Wherever this dot of the picture is, unless something stands in front of it
                        const auto all_of = [&](int x, int y, Dot dot, auto&& here) {
                            const uint32_t own = uint32_t(mover.onto * kDots + At(x, y));
                            // What wanders goes on over a mirrored side by itself, and isn't mirrored there.
                            if (const Cell& cell = out.still[mover.onto][At(x, y)]; wanders[which] && cell.mirrored && !cell.copied) {
                                if (cell.from == kNowhere || front[cell.from / kDots][cell.from % kDots] <= i) here(own);
                                return;
                            }
                            if (front[mover.onto][At(x, y)] > i) return;
                            if (out.still[mover.onto][At(x, y)].from == own) here(own);
                            for (uint32_t k = first_same[own]; k < first_same[own + 1]; ++k) {
                                // A bush that's copied has no bird flying past in it.
                                const uint32_t at = same[k].second;
                                if (const Cell& cell = out.still[at / kDots][at % kDots]; !wanders[which] || !(cell.copied || cell.mirrored)) put(at, dot);
                            }
                        };
                        Each(raster, step.x, step.y, [&](int x, int y, Dot dot) {
                            all_of(x, y, dot, [&](uint32_t) { cut.dots[size_t(y - cut.top) * size_t(cut.wide) + size_t(x - cut.left)] = dot; });
                            edges(mover, x, [&](int to) { all_of(to, y, dot, [&](uint32_t at) { put(at, dot); }); });
                        });
                        found->second[0] = pictures.Add(cut);
                        for (size_t part = 0; part < 4; ++part) {
                            const Other& other = there[part];
                            if (other.dots.empty()) continue;
                            Raster image{other.left, other.top, other.right - other.left, other.bottom - other.top, {}};
                            image.dots.resize(size_t(image.wide) * size_t(image.high));
                            for (const auto& [at, dot] : other.dots) image.dots[size_t(int(at % kDots / kWide) - image.top) * size_t(image.wide) + size_t(int(at % kWide) - image.left)] = dot;
                            found->second[1 + part] = pictures.Add(image);
                        }
                    }
                }
                now = found->second;
            }
            for (size_t part = 0; part < 5; ++part) {
                now[part].frames = step.frames;
                (part ? others[part - 1] : whole).steps.push_back(now[part]);
            }
        }
        for (const MovingStep& step : mover.counted) {
            std::array<Showing::Step, 5> now;
            if (step.which >= 0) {
                const auto found = known.find({look_of(step), step.x, step.y});
                if (found == known.end()) return {};  // not one of its steps
                now = found->second;
            }
            for (size_t part = 0; part < 5; ++part) {
                now[part].frames = step.frames;
                (part ? others[part - 1] : whole).counted.push_back(now[part]);
            }
        }
        const auto shown = [](const Showing& one) { return std::ranges::any_of(one.steps, [](const Showing::Step& step) { return step.picture >= 0; }); };
        if (shown(whole)) out.things.push_back(std::move(whole));
        for (Showing& one : others)
            if (shown(one)) out.things.push_back(std::move(one));
        if (goes_past[which] || !uncut[which]) continue;
        all_later = all_later && StartsLater(mover.when);
        // What stands in front, once for all such things that are right after one another
        for (const MovingStep& step : mover.steps) {
            if (step.which < 0) continue;
            const Raster& raster = drawn[which].at(look_of(step));
            const auto edge = [](int at, int most) { return size_t(std::clamp(at, 0, most)); };
            const bool anywhere = Anywhere(mover.when);
            const size_t left = anywhere ? 0 : edge(step.x + raster.left, kWide), right = anywhere ? kWide : edge(step.x + raster.left + raster.wide, kWide);
            const size_t top = edge(step.y + raster.top, kPage), bottom = edge(step.y + raster.top + raster.high, kPage);
            constexpr size_t kLine = kWide + 1;
            ++passed[top * kLine + left], --passed[top * kLine + right], --passed[bottom * kLine + left], ++passed[bottom * kLine + right];
        }
        size_t next = i + 1;
        while (next < order.size() && !order[next].moves && (order[next].kind == 0 ? onto[order[next].which] : recipe.things[order[next].which].onto) != mover.onto) ++next;
        if (next < order.size() && order[next].moves && movers[order[next].which].onto == mover.onto && uncut[order[next].which] && !goes_past[order[next].which]) continue;
        Raster cover{0, 0, kWide, kPage, std::vector<Dot>(kDots)};
        for (int y = 0; y <= kPage; ++y)
            for (int x = 0; x <= kWide; ++x) {
                const size_t at = size_t(y) * size_t(kWide + 1) + size_t(x);
                passed[at] += (x ? passed[at - 1] : 0) + (y ? passed[at - size_t(kWide + 1)] : 0) - (x && y ? passed[at - size_t(kWide + 1) - 1] : 0);
                if (x == kWide || y == kPage || !passed[at]) continue;
                const Cell& cell = out.still[mover.onto][At(x, y)];
                if (cell.from != kNowhere && front[cell.from / kDots][cell.from % kDots] > i) cover.dots[At(x, y)] = cell.dot;
            }
        std::ranges::fill(passed, 0);
        Showing trees{mover.onto, false, uint8_t(mover.onto == kNear ? kAsStill : 0), 7, uint8_t(all_later ? kDecided : 0), 0, {pictures.Add(cover)}, {}};
        all_later = true;
        trees.steps[0].frames = 60;
        if (trees.steps[0].picture >= 0) out.things.push_back(std::move(trees));
    }
    return out;
}

// ---- Into the game's kind: tiles of 128 by 128 with a byte for each dot, and for each square one of 64 rows of 64 colours. The first of a
// row is "nothing there".

constexpr char kEnd[] = {'p', 'E', 'N', 'D'};
constexpr int kRows = 64, kColours = 64;
// Which of the 32 tiles each picture has. The near one's is the game's own for that stage. The far one is whole here, unlike the jungle's
// (0xFFFFFF38): old_stages_hook.cpp tells the game.
constexpr uint32_t kFarTiles = 0xFFFFFFFF, kNearTiles = 0x3FFFFFFF;

struct Colour {
    float r = 0, g = 0, b = 0;
};
Colour Of(Dot d) { return {float(d >> 10 & 31), float(d >> 5 & 31), float(d & 31)}; }
float Apart(const Colour& a, const Colour& b)
{
    const float r = a.r - b.r, g = a.g - b.g, c = a.b - b.b;
    return 3 * r * r + 5 * g * g + 2 * c * c;  // about how much the eye minds
}
using Counts = std::map<Dot, uint32_t>;
using Row = std::vector<Colour>;  // at most 63

// The colours that a set of dots is shown best with
Row Best(const Counts& counts, const Row* from)
{
    Row row;
    if (counts.size() < size_t(kColours)) {
        for (const auto& [dot, count] : counts) row.push_back(Of(dot));
        return row;
    }
    if (from) row = *from;
    if (row.size() + 1 != size_t(kColours)) {  // halve the box that's the most spread out, again and again
        std::vector<std::vector<std::pair<Dot, uint32_t>>> boxes{{counts.begin(), counts.end()}};
        const auto spread = [](const auto& box, int part) {
            float sum = 0, square = 0, all = 0;
            for (const auto& [dot, count] : box) {
                const Colour c = Of(dot);
                const float v = part == 0 ? c.r : part == 1 ? c.g : c.b, n = float(count);
                sum += v * n, square += v * v * n, all += n;
            }
            return (square - sum * sum / all) * (part == 0 ? 3.f : part == 1 ? 5.f : 2.f);
        };
        while (boxes.size() + 1 < size_t(kColours)) {
            size_t widest = 0;
            int along = 0;
            float most = 0;
            for (size_t i = 0; i < boxes.size(); ++i)
                for (int part = 0; part < 3; ++part)
                    if (const float s = boxes[i].size() > 1 ? spread(boxes[i], part) : 0; s > most) most = s, widest = i, along = part;
            if (most <= 0) break;
            auto box = std::move(boxes[widest]);
            const int shift = along == 0 ? 10 : along == 1 ? 5 : 0;
            std::ranges::stable_sort(box, {}, [&](const auto& one) { return one.first >> shift & 31; });
            uint64_t all = 0, half = 0;
            for (const auto& one : box) all += one.second;
            size_t cut = 0;
            while (cut + 1 < box.size() - 1 && half + box[cut].second < all / 2) half += box[cut++].second;
            cut = std::max<size_t>(cut, 1);
            boxes[widest].assign(box.begin(), box.begin() + std::ptrdiff_t(cut));
            boxes.emplace_back(box.begin() + std::ptrdiff_t(cut), box.end());
        }
        row.clear();
        for (const auto& box : boxes) {
            Colour sum;
            float all = 0;
            for (const auto& [dot, count] : box) {
                const Colour c = Of(dot);
                sum.r += c.r * float(count), sum.g += c.g * float(count), sum.b += c.b * float(count), all += float(count);
            }
            row.push_back({sum.r / all, sum.g / all, sum.b / all});
        }
    }
    for (int round = 0; round < 3; ++round) {
        std::vector<Colour> sums(row.size());
        std::vector<float> all(row.size());
        for (const auto& [dot, count] : counts) {
            const Colour c = Of(dot);
            const size_t at = size_t(std::ranges::min_element(row, {}, [&](const Colour& one) { return Apart(one, c); }) - row.begin());
            const float n = float(count);
            sums[at].r += c.r * n, sums[at].g += c.g * n, sums[at].b += c.b * n, all[at] += n;
        }
        for (size_t i = 0; i < row.size(); ++i)
            if (all[i] > 0) row[i] = {sums[i].r / all[i], sums[i].g / all[i], sums[i].b / all[i]};
    }
    return row;
}

// Rows for all squares together: squares that look alike share one.
struct Fitted {
    std::vector<Row> rows;
    std::vector<int> of;  // each square's
};
Fitted Fit(const std::vector<Counts>& squares)
{
    Fitted fitted;
    fitted.of.assign(squares.size(), 0);
    std::vector<size_t> used;
    for (size_t i = 0; i < squares.size(); ++i)
        if (!squares[i].empty()) used.push_back(i);
    if (used.empty()) return fitted;
    // All colours that there are, by number: how far each is from a row is worked out only once for all squares.
    std::vector<int> number(1 << 16, -1);
    std::vector<Colour> kinds;
    std::vector<std::vector<std::pair<int, float>>> listed(squares.size());
    for (const size_t i : used)
        for (const auto& [dot, count] : squares[i]) {
            if (number[dot] < 0) number[dot] = int(kinds.size()), kinds.push_back(Of(dot));
            listed[i].push_back({number[dot], float(count)});
        }
    std::vector<float> off(kinds.size());
    const auto look_at = [&](const Row& row) {
        std::ranges::fill(off, 1e9f);
        for (const Colour& one : row)
            for (size_t i = 0; i < kinds.size(); ++i) off[i] = std::min(off[i], Apart(one, kinds[i]));
    };
    const auto miss = [&](size_t square) {
        float sum = 0;
        for (const auto& [kind, count] : listed[square]) sum += off[size_t(kind)] * count;
        return sum;
    };
    // One row to start with, and for each new one the square that the rows so far show worst
    std::vector<float> worst(squares.size(), 1e30f);
    size_t next = *std::ranges::max_element(used, {}, [&](size_t i) { return squares[i].size(); });
    while (fitted.rows.size() < size_t(kRows)) {
        fitted.rows.push_back(Best(squares[next], nullptr));
        look_at(fitted.rows.back());
        for (const size_t i : used)
            if (const float m = miss(i); m < worst[i]) worst[i] = m, fitted.of[i] = int(fitted.rows.size()) - 1;
        next = *std::ranges::max_element(used, {}, [&](size_t i) { return worst[i]; });
        if (worst[next] <= 0) break;
    }
    for (int round = 0; round < 4; ++round) {
        std::vector<Counts> together(fitted.rows.size());
        for (const size_t i : used)
            for (const auto& [dot, count] : squares[i]) together[size_t(fitted.of[i])][dot] += count;
        for (size_t r = 0; r < fitted.rows.size(); ++r)
            if (!together[r].empty()) fitted.rows[r] = Best(together[r], nullptr);
        std::ranges::fill(worst, 1e30f);
        for (size_t r = 0; r < fitted.rows.size(); ++r) {
            look_at(fitted.rows[r]);
            for (const size_t i : used)
                if (const float m = miss(i); m < worst[i]) worst[i] = m, fitted.of[i] = int(r);
        }
    }
    return fitted;
}

void Big(StageBytes& out, uint32_t value)
{
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(uint8_t(value >> shift));
}

uint32_t Check(std::span<const uint8_t> plain)
{
    uint32_t a = 1, b = 0;
    for (const uint8_t byte : plain) a = (a + byte) % 65521, b = (b + a) % 65521;
    return b << 16 | a;
}

// How many bits each symbol gets: by Huffman, and none more than `most`
std::vector<uint8_t> Lengths(std::vector<uint32_t> counts, int most)
{
    for (;;) {
        struct Node {
            uint64_t count;
            int left, right;
        };
        std::vector<Node> nodes;
        using Entry = std::pair<uint64_t, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
        for (const uint32_t count : counts) {
            nodes.push_back({count, -1, -1});
            if (count) open.push({count, int(nodes.size()) - 1});
        }
        std::vector<uint8_t> lengths(counts.size());
        if (open.empty()) return lengths;
        if (open.size() == 1) {
            lengths[size_t(open.top().second)] = 1;
            return lengths;
        }
        while (open.size() > 1) {
            const auto [a, i] = open.top();
            open.pop();
            const auto [b, j] = open.top();
            open.pop();
            nodes.push_back({a + b, i, j});
            open.push({a + b, int(nodes.size()) - 1});
        }
        std::vector<int> depth(nodes.size());
        int deepest = 0;
        for (int i = int(nodes.size()) - 1; i >= 0; --i) {
            const Node& node = nodes[size_t(i)];
            if (node.left >= 0) depth[size_t(node.left)] = depth[size_t(node.right)] = depth[size_t(i)] + 1;
            else if (node.count) lengths[size_t(i)] = uint8_t(depth[size_t(i)]), deepest = std::max(deepest, depth[size_t(i)]);
        }
        if (deepest <= most) return lengths;
        for (uint32_t& count : counts)
            if (count) count = count / 2 + 1;  // less far apart, so less deep
    }
}
std::vector<uint16_t> Codes(const std::vector<uint8_t>& lengths)
{
    std::array<uint16_t, 17> next{}, count{};
    for (const uint8_t length : lengths) ++count[length];
    count[0] = 0;
    for (size_t bits = 1; bits < 17; ++bits) next[bits] = uint16_t((next[bits - 1] + count[bits - 1]) << 1);
    std::vector<uint16_t> codes(lengths.size());
    for (size_t i = 0; i < lengths.size(); ++i) {
        if (!lengths[i]) continue;
        const uint16_t code = next[lengths[i]]++;
        for (int bit = 0; bit < lengths[i]; ++bit) codes[i] = uint16_t(codes[i] | (code >> bit & 1) << (lengths[i] - 1 - bit));  // they go out from the other end
    }
    return codes;
}

}  // namespace

StageBytes Pack(std::span<const uint8_t> plain)
{
    static constexpr std::array<uint16_t, 29> kLength{3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static constexpr std::array<uint8_t, 29> kLengthMore{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static constexpr std::array<uint16_t, 30> kBack{1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static constexpr std::array<uint8_t, 19> kOrder{16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    struct Step {
        uint16_t length, back;  // back 0: a byte by itself
    };
    // What was seen before, and how far back
    std::vector<Step> steps;
    const int size = int(plain.size());
    std::vector<int> first(1 << 15, -1), before(plain.size(), -1);
    const auto key = [&](int i) { return size_t((plain[size_t(i)] * 0x9E5Fu ^ plain[size_t(i + 1)] * 0x3D1u ^ plain[size_t(i + 2)] * 0x1Fu) & 0x7FFF); };
    const auto longest = [&](int i) {
        Step best{0, 0};
        if (i + 3 > size) return best;
        const int end = std::min(258, size - i);
        int tries = 256;
        for (int j = first[key(i)]; j >= 0 && i - j <= 32768 && tries--; j = before[size_t(j)]) {
            int n = 0;
            while (n < end && plain[size_t(j + n)] == plain[size_t(i + n)]) ++n;
            if (n > best.length && n >= 3 && i - j < 32768) best = {uint16_t(n), uint16_t(i - j)};
            if (n == end) break;
        }
        return best;
    };
    const auto note = [&](int i) {
        if (i + 3 > size) return;
        before[size_t(i)] = std::exchange(first[key(i)], i);
    };
    for (int i = 0; i < size;) {
        Step now = longest(i);
        note(i);
        if (now.length && i + 1 < size) {  // a longer one a byte later is better
            if (longest(i + 1).length > now.length) now = {0, 0};
        }
        if (!now.length) {
            steps.push_back({plain[size_t(i++)], 0});
            continue;
        }
        steps.push_back(now);
        for (int n = 1; n < now.length; ++n) note(i + n);
        i += now.length;
    }

    const auto of = [](const auto& table, uint32_t value) { return size_t(std::ranges::upper_bound(table, value) - table.begin()) - 1; };
    const auto more_back = [](size_t i) { return i < 4 ? 0 : int(i) / 2 - 1; };
    std::vector<uint32_t> letters(286), distances(30);
    ++letters[256];
    for (const Step& step : steps) {
        if (!step.back) ++letters[step.length];
        else ++letters[257 + of(kLength, step.length)], ++distances[of(kBack, step.back)];
    }
    if (std::ranges::count_if(distances, [](uint32_t n) { return n > 0; }) == 0) distances[0] = 1;
    const auto letter_bits = Lengths(letters, 15), distance_bits = Lengths(distances, 15);
    const auto letter_codes = Codes(letter_bits), distance_codes = Codes(distance_bits);
    std::vector<uint32_t> tables(19);
    std::vector<uint8_t> both(letter_bits);
    both.insert(both.end(), distance_bits.begin(), distance_bits.end());
    for (const uint8_t bits : both) ++tables[bits];
    const auto table_bits = Lengths(tables, 7);
    const auto table_codes = Codes(table_bits);

    StageBytes out{0x78, 0x9C};
    uint64_t held = 0;
    int bits = 0;
    const auto put = [&](uint32_t value, int count) {
        held |= uint64_t(value) << bits, bits += count;
        while (bits >= 8) out.push_back(uint8_t(held)), held >>= 8, bits -= 8;
    };
    put(1, 1), put(2, 2), put(286 - 257, 5), put(30 - 1, 5), put(19 - 4, 4);
    for (const uint8_t i : kOrder) put(table_bits[i], 3);
    for (const uint8_t one : both) put(table_codes[one], table_bits[one]);
    for (const Step& step : steps) {
        if (!step.back) {
            put(letter_codes[step.length], letter_bits[step.length]);
            continue;
        }
        const size_t l = of(kLength, step.length), d = of(kBack, step.back);
        put(letter_codes[257 + l], letter_bits[257 + l]), put(uint32_t(step.length - kLength[l]), kLengthMore[l]);
        put(distance_codes[d], distance_bits[d]), put(uint32_t(step.back - kBack[d]), more_back(d));
    }
    put(letter_codes[256], letter_bits[256]);
    if (bits) put(0, 8 - bits);
    Big(out, Check(plain));
    return out;
}

std::optional<StageBytes> FromDisc(const fs::path& track, std::string_view path)
{
    Disc disc(track);
    const auto start = disc.Read(kFirstSector + 16, 2048);
    if (!start || std::memcmp(start->data() + 1, "CD001", 5)) return {};
    Place at{Small(*start, 156 + 2), Small(*start, 156 + 10)};
    while (!path.empty()) {
        const size_t slash = std::min(path.find('/'), path.size());
        const auto next = Find(disc, at, path.substr(0, slash));
        if (!next) return {};
        at = *next;
        path.remove_prefix(std::min(slash + 1, path.size()));
    }
    return disc.Read(at.sector, at.size);
}

std::optional<fs::path> FindDisc(const fs::path& folder)
{
    std::error_code error;
    if (fs::is_regular_file(folder, error)) return FromDisc(folder, "SFNG2/B0C.PK") ? std::optional(folder) : std::nullopt;
    int looked = 0;
    for (fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, error), end; !error && it != end; it.increment(error)) {
        if (it.depth() >= 3) it.disable_recursion_pending();
        if (++looked > 20000) break;
        std::error_code own;
        if (!it->is_regular_file(own) || it->file_size(own) < (100u << 20) || own) continue;
        if (FromDisc(it->path(), "SFNG2/B0C.PK")) return it->path();
    }
    return {};
}

namespace {

// How far the game's camera goes on the stage whose place these take: its middle from left to right, and up. The near picture is seen from
// 192 left of it to 192 right of it, and 224 high.
constexpr int kLeftmost = 268, kRightmost = 760, kHighest = 227, kHalf = 192, kSeen = 224;

// The two leftmost tiles of the near picture's top row aren't there: the game never asks for them. What would be on them goes on the far one,
// where it's right with the camera as far left and as high as it goes, which is about the only time that they're seen. A far picture that moves
// slowly would show them in the middle of the stage too, so there they're left out, unless the near picture is in front of them.
void SaveCorner(std::array<Cells, 2>& still, const OldStage& stage)
{
    constexpr int kFromMiddle = kWide / 2 - kLeftmost;
    const int right = kFromMiddle - int((int64_t(kFromMiddle) * stage.far_x + 65535) / 65536);
    const int down = (kHighest * 65536 - int(kHighest * stage.far_y)) / 65536;
    const auto something = [](const Cell& cell) { return There(cell) || cell.covered; };
    int all = 0, open = 0;
    const auto each = [&](auto&& what) {
        for (int y = kPage - kSeen - kHighest; y < kTile; ++y)
            for (int x = kLeftmost - kHalf - 8; x < 2 * kTile; ++x)
                if (const Cell& cell = still[kNear][At(x, y)]; something(cell)) what(x, y, cell);
    };
    each([&](int x, int y, const Cell&) { ++all, open += x + right >= kWide / 2 - kHalf && !something(still[kNear][At(x + right, y)]); });
    if (20 * open > all) return;
    each([&](int x, int y, const Cell& cell) {
        Cell& to = still[kFar][At(x + right, y + down)];
        const Dot behind = to.dot;
        to = cell;
        if (!There(to)) to.dot = behind;  // something moves there: this is seen when it's gone
    });
}

// The two pictures as the stage starts, and which dots of the near one are in front of the fighters then
struct First {
    std::array<Picture, 2> pictures;
    std::vector<bool> front;
};
First AtFirst(const Together& all)
{
    First out;
    for (size_t which = 0; which < 2; ++which)
        for (const Cell& cell : all.still[which]) out.pictures[which].push_back(cell.dot);
    for (const Cell& cell : all.still[kNear]) out.front.push_back(cell.front && There(cell));
    for (const Showing& thing : all.things) {
        const Showing::Step& step = thing.steps[0];
        if (!(thing.rounds & 1) || step.picture < 0 || StartsLater(thing.when)) continue;
        Each(all.pictures[size_t(step.picture)], step.left, step.top, [&](int x, int y, Dot dot) {
            if (thing.behind && There(all.still[thing.onto][At(x, y)])) return;
            out.pictures[thing.onto][At(x, y)] = dot;
            if (thing.onto == kNear) out.front[At(x, y)] = thing.front == kInFront || (thing.front == kAsStill && all.still[kNear][At(x, y)].front && There(all.still[kNear][At(x, y)]));
        });
    }
    return out;
}

// The squares of the near picture where something can ever be in front of the fighters: only those get a box on the third picture's tiles.
std::vector<bool> EverInFront(const Together& all)
{
    std::vector<bool> ever(size_t(kWide / kSquare) * size_t(kPage / kSquare));
    const auto square = [](int x, int y) { return size_t(y / kSquare * (kWide / kSquare) + x / kSquare); };
    for (int y = 0; y < kPage; ++y)
        for (int x = 0; x < kWide; ++x)
            if (const Cell& cell = all.still[kNear][At(x, y)]; cell.front && There(cell)) ever[square(x, y)] = true;
    for (const Showing& thing : all.things) {
        if (thing.front != kInFront || thing.onto != kNear) continue;
        for (const Showing::Step& step : thing.steps) {
            if (step.picture < 0) continue;
            const Raster& raster = all.pictures[size_t(step.picture)];
            // Where the loser or the camera was: it can be anywhere across
            const int left = Anywhere(thing.when) ? 0 : std::max(0, step.left), right = Anywhere(thing.when) ? kWide : std::min(kWide, step.left + raster.wide);
            for (int y = std::max(0, step.top) / kSquare * kSquare; y < std::min(kPage, step.top + raster.high); y += kSquare)
                for (int x = left / kSquare * kSquare; x < right; x += kSquare) ever[square(x, y)] = true;
        }
    }
    return ever;
}

void Little(StageBytes& out, uint32_t value, int bytes = 2)
{
    for (int i = 0; i < bytes; ++i) out.push_back(uint8_t(value >> (8 * i)));
}

constexpr uint64_t kRoundLasts = 30 * 60, kPlaces = 24;  // about: in 1/60 s, and how many squares across somebody can stand on

// How often each colour is on each square, over all the time that it takes until everything starts again
std::vector<Counts> CountAll(const Together& all, const std::function<bool(int layer, int column, int row)>& matters)
{
    std::vector<Counts> counts(2 * 64 * 32);
    const auto square = [](int layer, int x, int y) { return size_t(layer * 2048 + y / kSquare * 64 + x / kSquare); };
    std::vector<bool> counted(counts.size());
    for (int layer = 0; layer < 2; ++layer)
        for (int row = 0; row < 32; ++row)
            for (int column = 0; column < 64; ++column) counted[size_t(layer * 2048 + row * 64 + column)] = matters(layer, column, row);
    const uint32_t still = all.things.empty() ? 1 : 64;
    for (int layer = 0; layer < 2; ++layer)
        for (int y = 0; y < kPage; ++y)
            for (int x = 0; x < kWide; ++x)
                if (const Dot dot = all.still[size_t(layer)][At(x, y)].dot; There(dot) && counted[square(layer, x, y)]) counts[square(layer, x, y)][dot] += still;
    for (const Showing& thing : all.things) {
        uint64_t whole = 0;
        std::map<std::array<int, 3>, uint64_t> times;
        for (const Showing::Step& step : thing.counted.empty() ? thing.steps : thing.counted) {
            whole += step.frames;
            if (step.picture >= 0) times[{step.picture, step.left, step.top}] += step.frames;
        }
        // It's there for some seconds of a round, and not until it's decided
        if (StartsLater(thing.when)) whole = std::max<uint64_t>(whole, kRoundLasts);
        if (Anywhere(thing.when)) {
            // Each square of its lines can get any of it
            std::array<std::map<Dot, uint64_t>, 32> lines;
            for (const auto& [place, frames] : times) {
                const Raster& raster = all.pictures[size_t(place[0])];
                for (int y = std::max(0, -place[2]); y < raster.high && place[2] + y < kPage; ++y)
                    for (int x = 0; x < raster.wide; ++x)
                        if (const Dot dot = raster.dots[size_t(y) * size_t(raster.wide) + size_t(x)]; There(dot)) lines[size_t((place[2] + y) / kSquare)][dot] += frames;
            }
            for (size_t row = 0; row < 32; ++row)
                for (size_t column = 0; column < 64; ++column)
                    if (const size_t at = size_t(thing.onto) * 2048 + row * 64 + column; counted[at])
                        for (const auto& [dot, count] : lines[row]) counts[at][dot] += uint32_t(std::max<uint64_t>(1, 64 * count / whole / kPlaces));
            continue;
        }
        if (thing.behind) {
            // It gets to everywhere on its lines, so every square on them gets all of it, by how much of a hole it has
            const auto& [first, frames] = *times.begin();
            const Raster& raster = all.pictures[size_t(first[0])];
            std::array<Counts, 32> lines;
            std::array<uint64_t, 32> many{};
            for (int y = 0; y < raster.high; ++y)
                for (int x = 0; x < raster.wide; ++x)
                    if (const int line = first[2] + y; line >= 0 && line < kPage)
                        if (const Dot dot = raster.dots[size_t(y) * size_t(raster.wide) + size_t(x)]; There(dot)) ++lines[size_t(line / kSquare)][dot], ++many[size_t(line / kSquare)];
            for (size_t row = 0; row < 32; ++row)
                for (size_t column = 0; column < 64; ++column) {
                    uint64_t holes = 0;
                    const size_t at = size_t(thing.onto) * 2048 + row * 64 + column;
                    if (!counted[at] || !many[row]) continue;
                    for (int i = 0; i < kSquare * kSquare; ++i) holes += !There(all.still[thing.onto][At(int(column) * kSquare + i % kSquare, int(row) * kSquare + i / kSquare)]);
                    if (!holes) continue;
                    for (const auto& [dot, count] : lines[row]) counts[at][dot] += uint32_t(std::max<uint64_t>(1, count * 64 * holes / many[row]));
                }
            continue;
        }
        // Of something big at very many places some of them are enough
        const size_t apart = 1 + times.size() * all.pictures[size_t(times.empty() ? 0 : times.begin()->first[0])].dots.size() / (4u << 20);
        size_t place_number = 0;
        for (const auto& [place, frames] : times)
            if (place_number++ % apart == 0) Each(all.pictures[size_t(place[0])], place[1], place[2], [&, weight = uint32_t(std::max<uint64_t>(1, 64 * frames * apart / std::max<uint64_t>(whole, 1)))](int x, int y, Dot dot) {
                if (counted[square(thing.onto, x, y)]) counts[square(thing.onto, x, y)][dot] += weight;
            });
    }
    return counts;
}

std::optional<StageFiles> Finish(const Together& all, const OldStage& stage)
{
    // Only what the camera can get to counts for the colours, with a little to spare.
    const auto seen = [&](int layer, int column, int row) {
        const double along = layer ? 1 : stage.far_x / 65536.0, up = layer ? 1 : stage.far_y / 65536.0;
        const double left = kWide / 2 + (kLeftmost - kWide / 2) * along - kHalf - 16, right = kWide / 2 + (kRightmost - kWide / 2) * along + kHalf + 16;
        return (column + 1) * kSquare > left && column * kSquare < right && (row + 1) * kSquare > kPage - kSeen - kHighest * up - 16;
    };
    const uint32_t tiles[] = {kFarTiles, kNearTiles};
    const auto has = [&](int layer, int column, int row) { return tiles[layer] >> (31 - row / 8 * 8 - column / 8) & 1; };
    const Fitted fitted = Fit(CountAll(all, [&](int layer, int column, int row) { return has(layer, column, row) && seen(layer, column, row); }));

    StageFiles files;
    files.colours.assign(size_t(kRows * kColours * 2), 0);
    std::vector<std::vector<Dot>> shown{size_t(kRows)};
    for (int r = 0; r < kRows; ++r)
        for (int c = 1; c < kColours; ++c) {
            uint32_t value = 0x8000;
            if (size_t(r) < fitted.rows.size() && size_t(c - 1) < fitted.rows[size_t(r)].size()) {
                const Colour& own = fitted.rows[size_t(r)][size_t(c - 1)];
                value |= uint32_t(own.r + 0.5f) << 10 | uint32_t(own.g + 0.5f) << 5 | uint32_t(own.b + 0.5f);
                shown[size_t(r)].push_back(Dot(value));
            }
            // The rest of a row is its last colour again, so that whoever looks for the nearest colour in the file finds the same one as here.
            else if (!all.things.empty() && !shown[size_t(r)].empty()) value = shown[size_t(r)].back();
            files.colours[size_t(2 * (r * kColours + c))] = uint8_t(value), files.colours[size_t(2 * (r * kColours + c) + 1)] = uint8_t(value >> 8);
        }
    // The number of a colour in a row: the nearest one, 0 for nothing there
    std::vector<int8_t> known(size_t(kRows) << 15, -1);
    const auto number = [&](int row, Dot dot) -> uint8_t {
        if (!There(dot)) return 0;
        int8_t& found = known[size_t(row) << 15 | (dot & 0x7FFF)];
        if (found < 0) {
            const auto& own = shown[size_t(row)];
            found = int8_t(own.empty() ? 0 : std::ranges::min_element(own, {}, [&](Dot one) { return Apart(Of(one), Of(dot)); }) - own.begin() + 1);
        }
        return uint8_t(found);
    };
    const auto row_of = [&](int layer, int x, int y) { return fitted.of[size_t(layer * 2048 + y / kSquare * 64 + x / kSquare)]; };
    const First first = AtFirst(all);
    const std::vector<bool> ever = all.front ? EverInFront(all) : std::vector<bool>();
    // The third picture, if there is one, has the near one's tiles and rows, and of its dots those in front of the fighters. A square where nothing
    // ever is gets no box, so the game draws nothing for it.
    for (int set = 0; set < (all.front ? 3 : 2); ++set)
        for (int tile = 0; tile < 32; ++tile) {
            const int layer = std::min(set, int(kNear));
            if (!(tiles[layer] >> (31 - tile) & 1)) continue;
            StageBytes plain(size_t(kTile * kTile));
            std::array<int, 64> rows{};
            std::array<bool, 64> done{};
            for (int block = 0; block < 64; ++block) {
                const int column = tile % 8 * 8 + block % 8, line = tile / 8 * 8 + block / 8;
                rows[size_t(block)] = row_of(layer, column * kSquare, line * kSquare);
                done[size_t(block)] = set == 2 && !ever[size_t(line * 64 + column)];
            }
            for (int y = 0; y < kTile; ++y)
                for (int x = 0; x < kTile; ++x) {
                    const size_t at = At(tile % 8 * kTile + x, tile / 8 * kTile + y), block = size_t(y / kSquare * 8 + x / kSquare);
                    if (set < 2 || (first.front[at] && !done[block])) plain[size_t(y * kTile + x)] = number(rows[block], first.pictures[size_t(layer)][at]);
                }
            // The squares with the same row as boxes: row, first square, then how wide and how high, each less one
            StageBytes boxes;
            for (int block = 0; block < 64; ++block) {
                if (done[size_t(block)]) continue;
                const int row = rows[size_t(block)];
                const auto fits = [&](int i) { return !done[size_t(i)] && rows[size_t(i)] == row; };
                int wide = 1, high = 1;
                while (block % 8 + wide < 8 && fits(block + wide)) ++wide;
                const auto line = [&](int down) {
                    for (int i = 0; i < wide; ++i)
                        if (!fits(block + 8 * down + i)) return false;
                    return true;
                };
                while (block / 8 + high < 8 && line(high)) ++high;
                for (int down = 0; down < high; ++down)
                    for (int i = 0; i < wide; ++i) done[size_t(block + 8 * down + i)] = true;
                boxes.insert(boxes.end(), {uint8_t(row), uint8_t(block), uint8_t((wide - 1) << 4 | (high - 1))});
            }
            const StageBytes packed = Pack(plain);
            StageBytes& out = files.pictures;
            const uint32_t size = uint32_t(16 + boxes.size() + packed.size());
            out.insert(out.end(), {'p', 'T', 'E', 'X'});
            Big(out, size);
            out.insert(out.end(), {8, 8, 2, 0x81});
            Big(out, uint32_t(boxes.size() / 3));
            out.insert(out.end(), boxes.begin(), boxes.end());
            out.insert(out.end(), packed.begin(), packed.end());
            while (out.size() % 4) out.push_back(0);
        }
    // The game goes from tile to tile until it finds this and never looks at the file's size. Without it, it reads on into memory and crashes.
    files.pictures.insert(files.pictures.end(), std::begin(kEnd), std::end(kEnd));
    const auto mark = FarMark({int32_t(stage.far_x), int32_t(stage.far_y)}, all.front);
    files.pictures.insert(files.pictures.end(), mark.begin(), mark.end());
    if (all.things.empty()) return files;

    // moving.bin, as old_stage_moving_file.h says
    if (all.pictures.size() > 0x7FFF || all.things.size() > 0xFFFF) return {};
    StageBytes plain;
    plain.reserve(4u << 20);
    for (const int row : fitted.of) plain.push_back(uint8_t(row));
    for (int layer = 0; layer < 2; ++layer)
        for (int y = 0; y < kPage; ++y)
            for (int x = 0; x < kWide; ++x) {
                const int row = row_of(layer, x, y);
                const uint8_t dot = number(row, all.still[size_t(layer)][At(x, y)].dot);
                Little(plain, dot ? shown[size_t(row)][size_t(dot - 1)] : 0);
            }
    // Which of the near picture's dots are in front of the fighters, eight to a byte
    for (size_t at = 0; all.front && at < kDots; at += 8) {
        uint8_t bits = 0;
        for (size_t i = 0; i < 8; ++i) bits |= uint8_t((all.still[kNear][at + i].front && There(all.still[kNear][at + i])) << i);
        plain.push_back(bits);
    }
    Little(plain, uint32_t(all.pictures.size()));
    for (const Raster& one : all.pictures) {
        Little(plain, uint32_t(one.wide)), Little(plain, uint32_t(one.high));
        for (const Dot dot : one.dots) Little(plain, dot);
    }
    Little(plain, uint32_t(all.things.size()));
    for (const Showing& thing : all.things) {
        // Steps after one another that look the same are one, but not over the place where it goes on
        std::vector<Showing::Step> steps;
        size_t again = 0;
        for (size_t i = 0; i < thing.steps.size(); ++i) {
            const Showing::Step& step = thing.steps[i];
            if (i == thing.again) again = steps.size();
            const bool same = !steps.empty() && i != thing.again && steps.back().picture == step.picture && (step.picture < 0 || (steps.back().left == step.left && steps.back().top == step.top)) &&
                              steps.back().frames + step.frames <= 0xFFFF;
            if (same) steps.back().frames += step.frames;
            else steps.push_back(step);
        }
        if (steps.size() > 0xFFFF) return {};
        plain.insert(plain.end(), {thing.onto, uint8_t(thing.behind ? 1 : all.front ? thing.front : 0), thing.rounds, thing.when});
        Little(plain, uint32_t(again)), Little(plain, uint32_t(steps.size()));
        for (const Showing::Step& step : steps) Little(plain, step.frames), Little(plain, uint32_t(step.picture)), Little(plain, uint32_t(step.picture < 0 ? 0 : step.left)), Little(plain, uint32_t(step.picture < 0 ? 0 : step.top));
    }
    for (const char c : std::string_view("oMOV")) files.moving.push_back(uint8_t(c));
    // The first version knows no `when`, and the second nothing in front of the fighters: what doesn't need them is as it always was
    const bool newer = std::ranges::any_of(all.things, [](const Showing& thing) { return thing.when; });
    Little(files.moving, all.front ? 3 : newer ? 2 : 1, 4), Little(files.moving, uint32_t(plain.size()), 4);
    const StageBytes packed = Pack(plain);
    files.moving.insert(files.moving.end(), packed.begin(), packed.end());
    return files;
}

constexpr std::string_view kPier = "san-francisco";

const OldStage* Named(std::string_view id)
{
    const auto all = OldStages();
    const auto it = std::ranges::find(all, id, &OldStage::id);
    return it == all.end() ? nullptr : &*it;
}

// By the lists alone, without a disc
bool SomethingInFront(std::string_view id)
{
    const OldStage* const stage = id == NightWaterfall().id ? &NightWaterfall() : Named(id);
    if (!stage) return false;
    const MovingStage* const moving = MovingOf(id);
    return std::ranges::any_of(stage->recipe.things, [](const Thing& thing) { return InFront(thing.onto, thing.depth); }) ||
           std::ranges::any_of(stage->recipe.boxes, [](const Box& box) { return InFront(box.onto, box.depth); }) ||
           (moving && std::ranges::any_of(moving->things, [](const MovingThing& thing) { return InFront(thing.onto, thing.depth); }));
}

}  // namespace

bool HasFrontPicture(std::string_view id)
{
    if (SomethingInFront(id)) return true;
    // The game makes the tiles once for a match, so every place of it has them if one needs them
    for (const RoundPlaces& places : AllRoundPlaces()) {
        if (places.id != id && std::ranges::find(places.shown, id) == places.shown.end()) continue;
        if (SomethingInFront(places.id) || std::ranges::any_of(places.shown, SomethingInFront)) return true;
    }
    return false;
}

std::optional<StageFiles> MakeStage(const OldStage& stage, std::span<const uint8_t> disc_pictures, std::span<const uint8_t> disc_game)
{
    return MakeStage(stage, MovingOf(stage.id), disc_pictures, disc_game);
}

std::optional<StageFiles> MakeStage(const OldStage& stage, const MovingStage* moving, std::span<const uint8_t> disc_pictures, std::span<const uint8_t> disc_game)
{
    const auto all = PutTogether(stage, moving, disc_pictures, disc_game);
    if (!all) return {};
    return Finish(*all, stage);
}

std::optional<StageFiles> MakePier(std::span<const uint8_t> disc_pictures, std::span<const uint8_t> disc_game)
{
    return MakeStage(*Named(kPier), disc_pictures, disc_game);
}

// ---- Elena's second place in 2nd Impact

namespace {

constexpr size_t kNightRows = 32, kSheets = 2 * 4096, kSkyRow = 3, kTreesRow = 3, kElephantRow = 9, kFirstWater = 20;
constexpr ColourRows kDayRows{0x1c0d88, 64, 32, 0xa4d256e464bd7a79ull}, kNightRowsOnDisc{0x20456c, 64, 32, 0xc987fa4b69b083eeull};
using RowsOfColours = std::array<std::array<Dot, kPieceColours>, kNightRows>;

RowsOfColours ReadRows(std::span<const uint8_t> game, size_t at)
{
    RowsOfColours out{};
    for (size_t row = 0; row < kNightRows; ++row)
        for (size_t i = 0; i < kPieceColours; ++i) out[row][i] = Dot(Word(game, at + 2 * (row * kPieceColours + i)) & 0x7FFF);
    return out;
}

// The sky by day is a blue that gets lighter towards the ground, from 0 on. By night it's as many steps, from nearly black to blue.
std::optional<size_t> StepOfSky(Dot dot)
{
    const int blue = dot & 31, green = dot >> 5 & 31, red = dot >> 10 & 31;
    if (blue != 31 || green > 27 || red > 14) return {};
    return size_t(std::clamp(green - 22, 0, 4));
}
constexpr std::array<uint8_t, 16> kUpperSky{48, 48, 48, 48, 48, 48, 49, 50, 51, 52, 53, 54, 54, 54, 54, 54};  // of row 14, for 48 to 63 of the day's row
constexpr size_t kLowerSky = 48;                                                                               // of row 15, the first of five

// As on the disc, but each square with its own colours
void PutSquare(StageBytes& out, const Square& square)
{
    std::vector<Dot> colours(square.begin(), square.end());
    std::ranges::sort(colours);
    colours.erase(std::ranges::unique(colours).begin(), colours.end());
    if (colours.size() == 1 && !colours[0]) return Little(out, 0);
    const bool few = colours.size() <= 16;
    Little(out, uint32_t(colours.size()));
    for (const Dot colour : colours) Little(out, colour);
    const size_t at = out.size();
    out.resize(at + (few ? 128 : 256));
    for (int y = 0; y < kSquare; ++y)
        for (int x = 0; x < kSquare; ++x) {
            const int i = Turn(x, y) ^ (few ? 3 : 1);
            const auto number = uint8_t(std::ranges::lower_bound(colours, square[size_t(y * kSquare + x)]) - colours.begin());
            if (few) out[at + size_t(i / 2)] |= uint8_t(number << (i % 2 ? 4 : 0));
            else out[at + size_t(i)] = number;
        }
}

// The fire is drawn by us, after the one that 2nd Impact has there: the disc has none that would do. Waves run up its sides, and all are over after as many pictures
// as there are, so the last one goes on into the first.
constexpr int kFlameWide = 64, kFlameHigh = 80, kFlames = 16, kFlameSheetX = 608;
constexpr std::array<uint8_t, 9> kFlameColours{40, 39, 38, 37, 36, 23, 34, 33, 32};  // of row 12, from dark red to yellow
int HeatOf(int picture, int x, int y)  // 0: nothing there, or the number of its colour and 1 more
{
    const double turn = 2 * 3.14159265358979 * picture / kFlames, up = double(kFlameHigh - 1 - y) / (kFlameHigh - 10);  // 0 at its foot, 1 at its tip
    const double aside = x + 0.5 - kFlameWide / 2 - (4.5 * std::sin(5 * up - turn) + 2.5 * std::sin(9.5 * up - 2 * turn + 1)) * up, side = aside > 0 ? 1.3 : 4.1;
    const double half = up < 1 ? 11.5 * std::min(1.0, 0.55 + 4 * up) * std::pow(1 - up, 0.55) * (1 + 0.12 * std::sin(12 * up - 3 * turn)) : 0;
    const double ragged = (1.8 * std::sin(16 * up - 3 * turn + side) + 1.1 * std::sin(31 * up - 5 * turn + 2 * side)) * std::min(1.0, 3 * up);
    const double tip = std::max(0.0, up - 1) * 30 + std::max(0.0, up - 0.6) * 3 * (1 + std::sin(2 * turn + 7 * up));
    const double inside = half + ragged - std::abs(aside) - tip + 7.5 * (1 - 0.5 * up);  // from the outer edge of its glow, in dots
    return inside > 0 ? 1 + std::min(8, int(inside * (inside < 5 ? 0.63 : 0.92))) : 0;
}

constexpr Box kNightBoxes[] = {
    {0, 94, 1, 128, 0, 256, 512, 0, 768, 0}, {0, 94, 1, 384, 0, 304, 352, 1, 0, 0}, {0, 94, 1, 688, 0, 208, 512, 1, 304, 0},
    {1, 84, 2, 128, 64, 256, 384, 0, 768, 512}, {1, 84, 2, 384, 64, 512, 384, 1, 0, 512}, {0, 94, 1, 384, 352, 304, 160, 0, 0, 0},
    {1, 84, 2, 128, 448, 256, 64, 0, 768, 960}, {1, 84, 2, 384, 448, 512, 64, 1, 0, 960},
};
// The trees behind the plants, and the elephant. Nobody is there by night, and no beam.
constexpr Thing kNightThings[] = {{0, 86, 0, 96, 385, 416, 64, false, false, false}, {1, 82, 0, 98, 560, 450, 64, false, false, false}};
// What's beyond the edges is the other end of the picture: both end in the middle of a tree.
constexpr Copy kNightCopies[] = {
    {1, 128, 496, 64, 16, 832, 496, kMirrored | kOver},  // the lower left corner is the right one, turned round, as in 2nd Impact
    {1, 0, 0, 128, 512, 0, 0, kClear}, {1, 896, 0, 128, 512, 0, 0, kClear}, {1, 0, 0, 128, 512, 768, 0, kOver}, {1, 896, 0, 128, 512, 128, 0, kOver},
    // Each line is cut through a trunk, with a rock beside it. So the trunk gets its other half, wider towards the ground, and a bit
    // lower, so that it doesn't look like a mirror.
    {1, 120, 306, 8, 30, 128, 306, kMirrored | kOver}, {1, 119, 336, 9, 14, 128, 324, kMirrored | kOver},
    {1, 118, 350, 10, 8, 128, 338, kMirrored | kOver}, {1, 117, 358, 11, 6, 128, 346, kMirrored | kOver},
    {1, 116, 364, 12, 5, 128, 352, kMirrored | kOver}, {1, 115, 369, 13, 5, 128, 357, kMirrored | kOver},
    {1, 114, 374, 14, 5, 128, 362, kMirrored | kOver}, {1, 113, 379, 15, 5, 128, 367, kMirrored | kOver},
    {1, 112, 384, 16, 6, 128, 372, kMirrored | kOver}, {1, 110, 390, 18, 44, 128, 378, kMirrored | kOver},
    {1, 888, 306, 8, 30, 896, 306, kMirrored | kOver}, {1, 887, 336, 9, 14, 896, 324, kMirrored | kOver},
    {1, 886, 350, 10, 8, 896, 338, kMirrored | kOver}, {1, 885, 358, 11, 6, 896, 346, kMirrored | kOver},
    {1, 884, 364, 12, 5, 896, 352, kMirrored | kOver}, {1, 883, 369, 13, 5, 896, 357, kMirrored | kOver},
    {1, 882, 374, 14, 5, 896, 362, kMirrored | kOver}, {1, 881, 379, 15, 5, 896, 367, kMirrored | kOver},
    {1, 880, 384, 16, 6, 896, 372, kMirrored | kOver}, {1, 878, 390, 18, 44, 896, 378, kMirrored | kOver},
    // Leaves and bushes on top
    {1, 94, 76, 70, 60, 752, 80, kOver | kOval}, {1, 102, 418, 52, 46, 846, 416, kOver | kOval}, {1, 94, 190, 70, 56, 752, 80, kOver | kOval},
    {1, 98, 236, 66, 54, 762, 82, kOver | kOval}, {1, 862, 76, 70, 60, 752, 80, kOver | kOval}, {1, 870, 418, 52, 46, 846, 416, kOver | kOval},
    {1, 862, 190, 70, 56, 752, 80, kOver | kOval}, {1, 866, 236, 66, 54, 762, 82, kOver | kOval},
    {1, 118, 432, 46, 38, 850, 422, kOver | kOval}, {1, 886, 432, 46, 38, 850, 422, kOver | kOval},
    {1, 107, 400, 44, 34, 846, 422, kOver | kOval}, {1, 875, 400, 44, 34, 846, 422, kOver | kOval},
};
constexpr OldStage kNightWaterfall{-1, "2i-waterfall-at-night", 2, "Elena", "Waterfall at Night", {"KENYA", "WATERFALL AT NIGHT", "ELENA 2ND IMPACT"}, 0x8000, 0x8000,
                                   {{}, 0, kNightBoxes, kNightThings, {}, kNightCopies, 0, 0, 128, 896, false}};

}  // namespace

const OldStage& NightWaterfall() { return kNightWaterfall; }

std::optional<StageFiles> MakeNightWaterfall(const NightSources& disc)
{
    const auto day_at = FindRows(disc.first_game, kDayRows), night_at = FindRows(disc.second_game, kNightRowsOnDisc);
    auto squares = SquaresOfSet(disc.waterfall, 1);
    const auto bridge = SquaresOfSet(disc.bridge, 0);
    const auto lists = FindPieces(disc.waterfall);
    const MovingStage* const day_moving = MovingOf("ng-waterfall");
    if (!day_at || !night_at || squares.size() < kSheets || bridge.size() < 4096 || lists.size() < 2 || !day_moving) return {};
    const RowsOfColours day = ReadRows(disc.first_game, *day_at), night = ReadRows(disc.second_game, *night_at);
    const auto of_table = [&](char what, size_t from, size_t place) -> std::optional<Dot> {
        for (const NightTable& table : kNightTables)
            if (table.what == what && table.from == from) return night[table.to[place] / 64][table.to[place] % 64];
        return {};
    };
    const auto place_of = [&](size_t row, Dot dot) { return size_t(std::ranges::find(day[row].begin() + 1, day[row].end(), dot & 0x7FFF) - day[row].begin()); };

    // Where each square of the sheets is on the stage, and on which picture
    struct Where {
        int onto = -1, column = 0, line = 0;
    };
    std::vector<Where> where(size_t(2 * 64 * 64));
    for (const Box& box : kNightBoxes)
        for (int y = 0; y < box.high / kSquare; ++y)
            for (int x = 0; x < box.wide / kSquare; ++x)
                where[size_t(box.sheet * 4096 + (box.from_y / kSquare + y) * 64 + box.from_x / kSquare + x)] = {box.onto, box.x / kSquare + x, box.y / kSquare + y};
    // The stars are those of her bridge: bright dots that are alone
    const auto bright = [&](int x, int y) {
        const Dot dot = OfSheet(bridge, 0, x, y);
        return 3 * (dot >> 10 & 31) + 6 * (dot >> 5 & 31) + (dot & 31);
    };
    const auto star = [&](int x, int y) -> std::optional<Dot> {
        constexpr int kFrom = 90, kTo = 292, kHigher = 30;
        if (y < kFrom || y >= kTo || x < 257 || x >= 767) return {};
        const int own = bright(x, y + kHigher);
        if (own < 36 || bright(x - 1, y + kHigher) + bright(x + 1, y + kHigher) + bright(x, y + kHigher - 1) + bright(x, y + kHigher + 1) > 2 * own) return {};
        return night[14][own > 170 ? 63 : own > 110 ? 61 : own > 70 ? 20 : 22];
    };
    for (int sheet = 0; sheet < 2; ++sheet)
        for (int line = 0; line < 64; ++line)
            for (int column = 0; column < 64; ++column) {
                Square& square = squares[size_t(sheet * 4 + column / 32 * 2 + line / 32) * 1024 + size_t(Turn(column % 32, line % 32))];
                const Where& at = where[size_t(sheet * 4096 + line * 64 + column)];
                if (at.onto == kNear) {
                    const int x = at.column - kNightLeft, y = at.line - kNightTop;
                    const char from = x < 0 || y < 0 || x >= int(kNightFrom[0].size()) || y >= int(kNightFrom.size()) ? '.' : kNightFrom[size_t(y)][size_t(x)];
                    const char to = from == '.' ? '.' : kNightTo[size_t(y)][size_t(x)];
                    for (Dot& dot : square) {
                        if (!There(dot)) continue;
                        const size_t row = size_t(from - 'a'), place = to == '.' ? kPieceColours : place_of(row, dot);
                        if (place == kPieceColours) dot = 0;
                        else if (to >= '0' && to <= '9') dot = Dot(of_table(to, row, place).value_or(0) | 0x8000);
                        else dot = Dot(night[size_t(to >= 'a' ? to - 'a' : to - 'A' + 26)][place] | 0x8000);
                    }
                    continue;
                }
                // The far picture, and the other pictures of the water: the water's row if it has all colours of the square, or else the first that does
                size_t row = kNightRows;
                for (const size_t one : {kFirstWater, size_t(0), size_t(1), size_t(2), kSkyRow, size_t(11), size_t(16)})
                    if (row == kNightRows && std::ranges::all_of(square, [&](Dot dot) { return !There(dot) || place_of(one, dot) < kPieceColours; })) row = one;
                const bool trees = at.onto == kFar && at.line < 22;
                for (int i = 0; i < kSquare * kSquare; ++i) {
                    Dot& dot = square[size_t(i)];
                    if (!There(dot)) continue;
                    const size_t place = row == kNightRows ? kPieceColours : place_of(row, dot);
                    const auto step = StepOfSky(dot);
                    Dot now = night[14][26];
                    if (row == kSkyRow && place >= 48) now = night[14][kUpperSky[place - 48]];
                    else if (row == kFirstWater) now = night[16][place];
                    else if (step) now = night[15][kLowerSky + *step];
                    else if (place < kPieceColours) now = of_table(trees ? '6' : '7', row, place).value_or(now);
                    if (at.onto == kFar && row != kFirstWater && (step || row == kSkyRow)) now = star(at.column * kSquare + i % kSquare, at.line * kSquare + i / kSquare).value_or(now);
                    dot = Dot(now | 0x8000);
                }
            }
    // The fire goes where the sheets have nothing that's used
    std::vector<MovingBox> flame_boxes;
    std::vector<MovingStep> burning;
    for (int one = 0; one < kFlames; ++one) {
        const int left = kFlameSheetX + one / 12 * kFlameWide, top = one % 12 * kFlameHigh;
        flame_boxes.push_back({0, int16_t(left), int16_t(top), kFlameWide, kFlameHigh});
        burning.push_back({5, int16_t(one), 335 - kFlameWide / 2, 414 - kFlameHigh});
        for (int y = 0; y < kFlameHigh; ++y)
            for (int x = 0; x < kFlameWide; ++x) {
                const int column = left + x, line = top + y;
                const int heat = HeatOf(one, x, y);
                squares[size_t(column / kPage * 2 + line / kPage) * 1024 + size_t(Turn(column % kPage / kSquare, line % kPage / kSquare))][size_t(line % kSquare * kSquare + column % kSquare)] =
                    heat ? Dot(night[12][kFlameColours[size_t(heat - 1)]] | 0x8000) : Dot(0);
            }
    }

    // As if it were on the disc
    StageBytes pictures, game;
    for (const Square& square : squares) PutSquare(pictures, square);
    while (pictures.size() % 2048) pictures.push_back(0);
    pictures.insert(pictures.end(), disc.waterfall.begin() + std::ptrdiff_t(lists[1].start), disc.waterfall.end());
    Adder sum(kNightRows * kPieceColours);
    for (size_t row = 0; row < kNightRows; ++row)  // for the two things: the trees and the elephant
        for (size_t i = 0; i < kPieceColours; ++i) {
            const Dot colour = row == kTreesRow ? night[14][i] : row == kElephantRow && i ? of_table('1', row, i).value_or(0) : Dot(0);
            Little(game, colour), sum.Add(colour);
        }
    const ColourRows colours[]{{0, 64, uint16_t(kNightRows), sum.sum}};
    OldStage stage = kNightWaterfall;
    stage.recipe.colours = colours;
    std::vector<MovingThing> things;
    for (const MovingThing& thing : day_moving->things)
        if (!thing.boxes.empty()) things.push_back(thing);  // the water
    things.push_back({kNear, 74, 0, 0, false, false, false, 7, flame_boxes, 0, burning});
    const uint8_t instead_boxes[]{5};
    const MovingStage moving{stage.id, {}, instead_boxes, things};
    return MakeStage(stage, &moving, pictures, game);
}

std::string StageText(const OldStage& stage)
{
    std::string out = "name " + std::string(stage.name) + "\n";
    for (size_t i = 0; i < stage.lines.size(); ++i) out += "line" + std::to_string(i + 1) + " " + std::string(stage.lines[i]) + "\n";
    std::array<char, 32> speeds{};
    std::snprintf(speeds.data(), speeds.size(), "far %08X %08X\n", unsigned(stage.far_x), unsigned(stage.far_y));
    return out + speeds.data() + "made " + std::to_string(kMadeNow) + "\n";
}

fs::path StageFolder(const fs::path& data, std::string_view id) { return data / "stages" / fs::path(id); }

namespace {

std::string Save(const fs::path& folder, const OldStage& stage, const StageFiles& files)
{
    std::error_code error;
    const auto write = [&](const fs::path& file, std::span<const uint8_t> bytes) {
        fs::create_directories(file.parent_path(), error);
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        out.close();
        return bool(out);
    };
    // Beside the one that's there, and then in its place: the game may load that one at any moment, and it's better than none if this fails.
    const auto beside = [&](const char* what) { return folder.parent_path() / (folder.filename().string() + what); };
    const fs::path fresh = beside(".new"), old = beside(".old");
    fs::remove_all(fresh, error);
    fs::remove_all(old, error);
    const std::string text = StageText(stage);
    if (write(fresh / "Colors" / "bg130.bin", files.colours) && write(fresh / "stage.txt", {reinterpret_cast<const uint8_t*>(text.data()), text.size()}) &&
        write(fresh / "Stage" / "stage13.ppg", files.pictures) && (files.moving.empty() || write(fresh / "moving.bin", files.moving))) {
        const bool there = fs::exists(folder, error);
        std::error_code problem;
        if (there) fs::rename(folder, old, problem);
        if (!problem) {
            fs::rename(fresh, folder, problem);
            if (problem && there) fs::rename(old, folder, error);
            if (!problem) fs::remove_all(old, error);
        }
        if (!problem) return {};
    }
    fs::remove_all(fresh, error);
    return "The stage " + std::string(stage.name) + " couldn't be saved. Is the disk full?";
}

constexpr const char* kNoDisc = "No Double Impact disc in that folder. It needs the big file, Track 3, taken out of the zip.";
constexpr int kFrontPictures = 1;  // goes up when something new has them made again that kMadeNow doesn't count
constexpr const char* kDiscNote = "old-stages-disc.txt";  // in the data folder, beside the player's other notes

std::optional<StageBytes> ProgramOf(const fs::path& track, int game) { return FromDisc(track, game == 1 ? "SFNG/SF3_1ST.BIN" : "SFNG2/SF3_2ND.BIN"); }

std::string AddOne(const fs::path& track, const fs::path& data, const OldStage& stage, const std::optional<StageBytes>& program)
{
    const auto pictures = FromDisc(track, (stage.game == 1 ? "SFNG/" : "SFNG2/") + std::string(stage.recipe.file));
    auto files = pictures && program ? MakeStage(stage, *pictures, *program) : std::nullopt;
    if (!files && pictures && program) files = MakeStage(stage, nullptr, *pictures, *program);  // better one that stands still than none
    if (!files) return "The stage " + std::string(stage.name) + " on that disc couldn't be read";
    return Save(StageFolder(data, stage.id), stage, *files);
}

}  // namespace

std::string AddStage(const fs::path& folder, const fs::path& data, const OldStage& stage)
{
    const auto track = FindDisc(folder);
    return track ? AddOne(*track, data, stage, ProgramOf(*track, stage.game)) : kNoDisc;
}

std::string AddStages(const fs::path& folder, const fs::path& data, const std::function<bool(size_t done, size_t all)>& go_on)
{
    const auto track = FindDisc(folder);
    if (!track) return kNoDisc;
    const std::array<std::optional<StageBytes>, 2> programs{ProgramOf(*track, 1), ProgramOf(*track, 2)};
    const auto all = OldStages();
    std::string first;  // one is enough to read: when the disc is a bad one it's the same for most of them
    size_t missing = 0;
    for (size_t i = 0; i < all.size(); ++i) {
        if (go_on && !go_on(i, all.size())) break;
        if (const std::string problem = AddOne(*track, data, all[i], programs[size_t(all[i].game - 1)]); !problem.empty() && !missing++) first = problem;
    }
    // Not one of the stages: only rounds 2 and 3 of Elena's bridge. Without it, those are on the bridge too.
    if (!missing) {
        const auto falls = FromDisc(*track, "SFNG/B09.PK"), bridge = FromDisc(*track, "SFNG2/B08.PK");
        const auto files = falls && bridge && programs[0] && programs[1] ? MakeNightWaterfall({*falls, *programs[0], *bridge, *programs[1]}) : std::nullopt;
        first = files ? Save(StageFolder(data, NightWaterfall().id), NightWaterfall(), *files) : "The stage " + std::string(NightWaterfall().name) + " on that disc couldn't be read";
    }
    if (first.empty()) {
        // For the next time that they have to be made again. Nothing depends on it being there.
        std::error_code error;
        const auto name = fs::absolute(*track, error).u8string();
        std::ofstream(data / kDiscNote, std::ios::binary | std::ios::trunc).write(reinterpret_cast<const char*>(name.data()), std::streamsize(name.size()));
    }
    return missing > 1 ? first + " (and " + std::to_string(missing - 1) + " more)" : first;
}

bool FirstTry(const fs::path& data, const fs::path& disc)
{
    std::error_code error;
    const auto name = disc.u8string();
    const std::string now = std::to_string(kMadeNow) + "." + std::to_string(kFrontPictures) + " " + std::to_string(fs::file_size(disc, error)) + " " +
                            std::string(name.begin(), name.end());
    const fs::path file = data / "old-stages-tried.txt";
    {
        std::ifstream in(file, std::ios::binary);
        if (std::string{std::istreambuf_iterator<char>(in), {}} == now) return false;
    }
    // When that can't be written it isn't tried either: it would be tried for ever.
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    return bool(out.write(now.data(), std::streamsize(now.size())).flush());
}

void PutBackCutOffStages(const fs::path& data)
{
    std::error_code error;
    const auto put_back = [&](const OldStage& stage) {
        const fs::path folder = StageFolder(data, stage.id), old = folder.parent_path() / (folder.filename().string() + ".old");
        if (!fs::exists(folder, error) && !error && fs::is_directory(old, error)) fs::rename(old, folder, error);
    };
    for (const OldStage& stage : OldStages()) put_back(stage);
    put_back(NightWaterfall());
}

std::optional<fs::path> DiscOfLastTime(const fs::path& data)
{
    std::ifstream in(data / kDiscNote, std::ios::binary);
    const std::string name{std::istreambuf_iterator<char>(in), {}};
    if (name.empty() || name.size() > 4096) return {};
    return FindDisc(fs::path(std::u8string(name.begin(), name.end())));
}

}  // namespace sf3tsoereborn::menu
