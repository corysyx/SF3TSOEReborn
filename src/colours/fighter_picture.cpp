#include "colours/fighter_picture.h"

#include <algorithm>
#include <utility>

namespace sf3tsoereborn::colours {
namespace {

using File = std::span<const uint8_t>;

std::optional<uint32_t> Number(File file, size_t at, int bytes)
{
    if (at > file.size() || file.size() - at < size_t(bytes)) return {};
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= uint32_t(file[at + size_t(i)]) << (8 * i);
    return value;
}

struct Tile {
    int side = 0;  // 8, 16, 24 or 32
    int width = 0, height = 0;  // the part of it that's used; turning it round stays inside that
    std::vector<uint8_t> dots;
};

// The first byte says how big the square is, and how much of it is used. The dots follow, packed; the top two bits of each byte say how to go on.
std::optional<Tile> ReadTile(File file, size_t at)
{
    const auto first = Number(file, at++, 1);
    if (!first) return {};
    Tile tile{int(8 * ((*first & 3) + 1)), int(8 * (*first >> 5 & 7)), int(8 * (*first >> 2 & 7)), {}};
    if (!tile.width || !tile.height || tile.width > tile.side || tile.height > tile.side) return {};
    if (tile.side == 24) return {};  // the order below is for 8, 16 and 32, and no fighter has it
    const size_t size = size_t(tile.side * tile.side);
    auto& out = tile.dots;
    const auto again = [&out](size_t back, size_t count) {
        if (back > out.size()) return false;
        while (count--) out.push_back(out[out.size() - back]);
        return true;
    };
    while (out.size() < size) {
        const auto byte = Number(file, at++, 1);
        if (!byte) return {};
        const uint32_t low = *byte & 63;
        switch (*byte >> 6) {
        case 0:  // one dot
            out.push_back(uint8_t(low));
            break;
        case 1:  // up to 5 dots again, from close by
            if (!again((low >> 2) + 1, (low & 3) + 2)) return {};
            break;
        case 2: {  // up to 65 dots again, from up to 256 back
            const auto next = Number(file, at++, 1);
            if (!next) return {};
            const uint32_t both = low << 8 | *next;
            if (!again((both >> 6) + 1, (both & 63) + 2)) return {};
            break;
        }
        default:  // pairs of dots that share their upper bits
            for (uint32_t i = 0; i < (low & 15) + 2; ++i) {
                const auto pair = Number(file, at++, 1);
                if (!pair) return {};
                out.push_back(uint8_t((low & 0x30) | *pair >> 4));
                out.push_back(uint8_t((low & 0x30) | (*pair & 15)));
            }
        }
    }
    return tile;
}

// The dots of a square go by halves: every other bit of the place is for x, the rest for y.
size_t Place(int x, int y)
{
    size_t place = 0;
    for (int bit = 0; bit < 5; ++bit) place |= size_t(y >> bit & 1) << (2 * bit) | size_t(x >> bit & 1) << (2 * bit + 1);
    return place;
}

}  // namespace

// The file: a list of where each picture is. A picture: a count, then for each square a step from the one before (left, up),
// flags and the square's number. After the last picture: the list of squares, counted from that list.
std::optional<Picture> ReadPicture(File file, size_t number)
{
    constexpr int kSide = 512, kMiddle = 256;
    const uint32_t count = Number(file, 0, 4).value_or(0) / 4;
    if (number >= count) return {};
    size_t squares = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto at = Number(file, 4 * i, 4);
        const auto parts = at ? Number(file, *at, 2) : at;
        if (!parts) return {};
        squares = std::max(squares, size_t(*at) + 2 + 8 * size_t(*parts));
    }
    squares = (squares + 3) & ~size_t(3);

    std::vector<uint8_t> canvas(size_t(kSide) * kSide);
    const size_t at = *Number(file, 4 * number, 4);
    int x = 0, y = 0;
    for (uint32_t part = 0; part < *Number(file, at, 2); ++part) {
        const size_t entry = at + 2 + 8 * size_t(part);
        const auto flags = Number(file, entry + 4, 2), square = Number(file, entry + 6, 2);
        if (!flags || !square) return {};
        x += int16_t(*Number(file, entry, 2));
        y += int16_t(*Number(file, entry + 2, 2));
        const auto where = Number(file, squares + 4 * size_t(*square), 4);
        const auto tile = where ? ReadTile(file, squares + *where) : std::nullopt;
        if (!tile) return {};
        for (int v = 0; v < tile->height; ++v) {
            for (int u = 0; u < tile->width; ++u) {
                const int from_x = *flags & 0x8000 ? tile->width - 1 - u : u, from_y = *flags & 0x4000 ? tile->height - 1 - v : v;
                const uint8_t dot = tile->dots[Place(from_x, from_y)];
                const int to_x = kMiddle - x + u, to_y = kMiddle - y + v;
                if (dot && to_x >= 0 && to_x < kSide && to_y >= 0 && to_y < kSide) canvas[size_t(to_y * kSide + to_x)] = dot & 63;
            }
        }
    }

    int left = kSide, right = -1, top = kSide, bottom = -1;
    for (int py = 0; py < kSide; ++py) {
        for (int px = 0; px < kSide; ++px) {
            if (!canvas[size_t(py * kSide + px)]) continue;
            left = std::min(left, px), right = std::max(right, px), top = std::min(top, py), bottom = std::max(bottom, py);
        }
    }
    if (right < 0) return {};
    Picture picture{right - left + 1, bottom - top + 1, {}, {}};
    picture.left = left - kMiddle, picture.top = top - kMiddle;
    for (int py = top; py <= bottom; ++py) {
        for (int px = left; px <= right;) {
            const uint8_t dot = canvas[size_t(py * kSide + px)];
            const int start = px;
            while (px <= right && canvas[size_t(py * kSide + px)] == dot) ++px;
            if (!dot) continue;
            picture.runs.push_back({uint16_t(start - left), uint16_t(py - top), uint16_t(px - start), dot});
            picture.dots[dot] += uint32_t(px - start);
        }
    }
    return picture;
}

std::optional<std::vector<uint8_t>> WithOwnBelt(File file)
{
    constexpr int kSide = 512, kMiddle = 256;
    constexpr uint32_t kLastPose = 930;            // after that he's a statue
    constexpr uint32_t kStruck[] = {792, 793};     // by lightning
    constexpr int kHairReach = 14, kBeltReach = 40;
    const uint32_t count = Number(file, 0, 4).value_or(0) / 4;
    size_t squares = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto at = Number(file, 4 * i, 4);
        const auto parts = at ? Number(file, *at, 2) : at;
        if (!parts) return {};
        squares = std::max(squares, size_t(*at) + 2 + 8 * size_t(*parts));
    }
    squares = (squares + 3) & ~size_t(3);
    const uint32_t tiles = Number(file, squares, 4).value_or(0) / 4;
    if (!count || !tiles || tiles > 0x10000) return {};
    std::vector<std::optional<Tile>> read(tiles);
    std::vector<std::vector<int16_t>> votes(tiles);  // for each dot: belt or not, as squares are in many pictures

    struct Piece { int x, y; uint32_t flags, tile; };
    struct Dot { int16_t piece = -1; uint8_t colour = 0, belongs = 0; };  // 1 belt, 2 hair
    std::vector<Dot> canvas(size_t(kSide) * kSide);
    std::vector<int> all, black, next;
    std::vector<uint8_t> reach(canvas.size());
    for (uint32_t number = 0; number < std::min(count, kLastPose); ++number) {
        if (std::ranges::find(kStruck, number) != std::end(kStruck)) continue;
        for (const int at : all) canvas[size_t(at)] = {};
        all.clear(), black.clear(), next.clear();
        std::vector<Piece> pieces;
        const size_t at = *Number(file, 4 * number, 4);
        int x = 0, y = 0;
        for (uint32_t part = 0; part < *Number(file, at, 2); ++part) {
            const size_t entry = at + 2 + 8 * size_t(part);
            const auto flags = Number(file, entry + 4, 2), square = Number(file, entry + 6, 2);
            if (!flags || !square || *square >= tiles) return {};
            x += int16_t(*Number(file, entry, 2)), y += int16_t(*Number(file, entry + 2, 2));
            auto& tile = read[*square];
            if (!tile) {
                const auto where = Number(file, squares + 4 * size_t(*square), 4);
                tile = where ? ReadTile(file, squares + *where) : std::nullopt;
                if (!tile) return {};
                votes[*square].resize(tile->dots.size());
            }
            for (int v = 0; v < tile->height; ++v) {
                for (int u = 0; u < tile->width; ++u) {
                    const size_t from = Place(*flags & 0x8000 ? tile->width - 1 - u : u, *flags & 0x4000 ? tile->height - 1 - v : v);
                    const int to_x = kMiddle - x + u, to_y = kMiddle - y + v;
                    if (!tile->dots[from] || to_x < 1 || to_x >= kSide - 1 || to_y < 1 || to_y >= kSide - 1) continue;
                    Dot& dot = canvas[size_t(to_y * kSide + to_x)];
                    if (!dot.colour) all.push_back(to_y * kSide + to_x);
                    dot = {int16_t(pieces.size()), uint8_t(tile->dots[from] & 63), 0};
                }
            }
            pieces.push_back({x, y, *flags, *square});
        }
        // From the lighter dots of the belt and of the hair along the black ones. The nearer one gets them.
        for (const int place : all) {
            Dot& dot = canvas[size_t(place)];
            if (dot.colour == kBlack) black.push_back(place);
            dot.belongs = dot.colour == 52 || dot.colour == 53 ? 1 : dot.colour >= 48 && dot.colour <= 51 ? 2 : 0;
        }
        if (black.empty()) continue;
        for (const uint8_t who : {1, 2})
            for (const int place : all)
                if (canvas[size_t(place)].belongs == who) next.push_back(place), reach[size_t(place)] = 0;
        constexpr int kAround[] = {-kSide - 1, -kSide, -kSide + 1, -1, 1, kSide - 1, kSide, kSide + 1};
        for (size_t i = 0; i < next.size(); ++i) {
            const Dot from = canvas[size_t(next[i])];
            const uint8_t steps = reach[size_t(next[i])];
            if (steps >= (from.belongs == 1 ? kBeltReach : kHairReach)) continue;
            for (const int step : kAround) {
                Dot& to = canvas[size_t(next[i] + step)];
                if (to.colour != kBlack || to.belongs) continue;
                to.belongs = from.belongs, reach[size_t(next[i] + step)] = uint8_t(steps + 1);
                next.push_back(next[i] + step);
            }
        }
        // What's left in the middle of his suit is belt too: he's seen from behind.
        for (const int start : black) {
            if (canvas[size_t(start)].belongs) continue;
            next.assign(1, start);
            canvas[size_t(start)].belongs = 3;
            int suit = 0, other = 0;
            for (size_t i = 0; i < next.size(); ++i) {
                for (const int step : kAround) {
                    Dot& to = canvas[size_t(next[i] + step)];
                    if (to.colour == kBlack && !to.belongs) to.belongs = 3, next.push_back(next[i] + step);
                    const bool beside = step == -kSide || step == kSide || step == 1 || step == -1;
                    if (beside && to.colour > kBlack) (to.colour <= 33 ? suit : other)++;
                }
            }
            if (next.size() >= 8 && 2 * suit > 3 * other)
                for (const int place : next) canvas[size_t(place)].belongs = 1;
        }
        for (const int place : black) {
            const Dot& dot = canvas[size_t(place)];
            const Piece& piece = pieces[size_t(dot.piece)];
            const Tile& tile = *read[piece.tile];
            const int u = place % kSide - kMiddle + piece.x, v = place / kSide - kMiddle + piece.y;
            votes[piece.tile][Place(piece.flags & 0x8000 ? tile.width - 1 - u : u, piece.flags & 0x4000 ? tile.height - 1 - v : v)] += dot.belongs == 1 ? 1 : -1;
        }
    }
    // The changed squares go at the end, each dot by itself, and the list says where.
    std::vector<uint8_t> out(file.begin(), file.end());
    size_t changed = 0;
    for (uint32_t i = 0; i < tiles; ++i) {
        if (!read[i] || std::ranges::none_of(votes[i], [](int16_t each) { return each > 0; })) continue;
        const auto to = uint32_t(out.size() - squares);
        out.push_back(uint8_t(read[i]->side / 8 - 1) | (file[squares + *Number(file, squares + 4 * size_t(i), 4)] & 0xFC));
        for (size_t dot = 0; dot < votes[i].size(); ++dot) out.push_back(votes[i][dot] > 0 ? uint8_t(kBelt) : uint8_t(read[i]->dots[dot] & 63));
        for (size_t byte = 0; byte < 4; ++byte) out[squares + 4 * size_t(i) + byte] = uint8_t(to >> (8 * byte));
        ++changed;
    }
    if (!changed) return {};
    return out;
}

Picture Stack(std::span<const Picture> pictures)
{
    constexpr int kGap = 8;
    Picture all;
    for (const Picture& each : pictures) all.width = std::max(all.width, each.width);
    for (const Picture& each : pictures) {
        const int left = (all.width - each.width) / 2, top = all.height ? all.height + kGap : 0;
        for (Picture::Run run : each.runs) {
            run.x = uint16_t(run.x + left), run.y = uint16_t(run.y + top);
            all.runs.push_back(run);
        }
        for (size_t i = 0; i < all.dots.size(); ++i) all.dots[i] += each.dots[i];
        all.height = top + each.height;
    }
    return all;
}

}  // namespace sf3tsoereborn::colours
