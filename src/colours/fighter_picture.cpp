#include "colours/fighter_picture.h"

#include <algorithm>
#include <cmath>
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

void NoSkinOnBelt(Changes& ryus)
{
    for (auto& [row, colours] : ryus) {
        const auto belt = colours.find(kBelt);
        if (row >= kOutfits || belt == colours.end()) continue;
        // A belt that was given a colour always has it in its two other shades too. A black one goes with coloured hair.
        const bool skin = colours.contains(kBelt - 1) || colours.contains(kBelt + 1), rest = colours.contains(52) || colours.contains(53);
        const Colour& c = belt->second;
        if (skin && !rest && c.red + c.green + c.blue > 12) colours.erase(belt);
    }
    std::erase_if(ryus, [](const auto& each) { return each.second.empty(); });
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

Picture Turned(const Picture& picture, double degrees)
{
    const double angle = degrees * 3.14159265358979 / 180, c = std::cos(angle), s = std::sin(angle);
    std::vector<uint8_t> dots(size_t(picture.width) * size_t(picture.height));
    for (const Picture::Run& run : picture.runs)
        for (int x = 0; x < run.width; ++x) dots[size_t(run.y) * size_t(picture.width) + size_t(run.x + x)] = run.colour;

    int reach = 0;  // the furthest that any of it can get
    for (const int x : {picture.left, picture.left + picture.width})
        for (const int y : {picture.top, picture.top + picture.height}) reach = std::max(reach, int(std::ceil(std::hypot(x, y))));
    Picture out;
    int left = reach, right = -reach - 1, top = reach, bottom = -reach - 1;
    const auto dot = [&](int x, int y) -> uint8_t {
        const double mid_x = x + 0.5, mid_y = y + 0.5;
        const int from_x = int(std::floor(c * mid_x - s * mid_y)) - picture.left, from_y = int(std::floor(s * mid_x + c * mid_y)) - picture.top;
        if (from_x < 0 || from_x >= picture.width || from_y < 0 || from_y >= picture.height) return 0;
        return dots[size_t(from_y) * size_t(picture.width) + size_t(from_x)];
    };
    for (int y = -reach; y < reach; ++y)
        for (int x = -reach; x < reach; ++x)
            if (dot(x, y)) left = std::min(left, x), right = std::max(right, x), top = std::min(top, y), bottom = std::max(bottom, y);
    if (right < left) return out;
    out.width = right - left + 1, out.height = bottom - top + 1, out.left = left, out.top = top;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right;) {
            const uint8_t colour = dot(x, y);
            const int start = x;
            while (x <= right && dot(x, y) == colour) ++x;
            if (!colour) continue;
            out.runs.push_back({uint16_t(start - left), uint16_t(y - top), uint16_t(x - start), colour});
            out.dots[colour] += uint32_t(x - start);
        }
    }
    return out;
}

std::optional<Picture> WithOpenHand(File file, File akumas, int number)
{
    // All in dots from the point where the game has the fighter: how far in front of him, and how far down (above is negative).
    struct Place { int akumas, from, top, bottom, fist, hand, forward, down; };
    constexpr Place kPlaces[] = {{771, 52, -70, -50, 59, 46, 8, 1}, {772, 30, -80, -60, 36, 44, -13, -5}};
    if (number < kFirstOpenHand || number > kLastOpenHand) return {};
    const Place& place = kPlaces[number - kFirstOpenHand];
    const auto own = ReadPicture(file, size_t(number)), other = ReadPicture(akumas, size_t(place.akumas));
    if (!own || !other) return {};

    constexpr int kSide = 400, kMiddle = 200, kSkin = 34, kGlove = 54, kBand = 7;  // kBand: how wide the glove is before the hand begins
    std::vector<uint8_t> dots(size_t(kSide) * kSide);
    const auto at = [&](int forward, int down) -> uint8_t& { return dots[size_t(std::clamp(down + kMiddle, 0, kSide - 1) * kSide + std::clamp(kMiddle - 1 - forward, 0, kSide - 1))]; };
    const auto each = [](const Picture& picture, const auto& use) {  // the pictures look to the left
        for (const Picture::Run& run : picture.runs)
            for (int x = run.x; x < run.x + run.width; ++x) use(-1 - (picture.left + x), picture.top + run.y, run.colour);
    };
    each(*own, [&](int forward, int down, uint8_t colour) {
        const bool fist = forward >= place.from && down >= place.top && down < place.bottom && (colour >= kGlove || forward >= place.fist);
        if (!fist) at(forward, down) = colour;
    });
    each(*other, [&](int forward, int down, uint8_t colour) {
        if (forward < place.hand || down < -80 || down >= -50 || colour < kSkin || (colour < kGlove && forward < place.hand + kBand)) return;
        switch (colour) {  // shades that only he has
        case 40: case 46: case 47: colour = 39; break;
        case 54: case 55: colour = 56; break;
        case 58: colour = 59; break;
        default: break;
        }
        at(forward + place.forward, down + place.down) = colour;
    });

    int left = kSide, right = -1, top = kSide, bottom = -1;
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x)
            if (dots[size_t(y * kSide + x)]) left = std::min(left, x), right = std::max(right, x), top = std::min(top, y), bottom = std::max(bottom, y);
    if (right < 0) return {};
    Picture out;
    out.width = right - left + 1, out.height = bottom - top + 1, out.left = left - kMiddle, out.top = top - kMiddle;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right;) {
            const uint8_t colour = dots[size_t(y * kSide + x)];
            const int start = x;
            while (x <= right && dots[size_t(y * kSide + x)] == colour) ++x;
            if (!colour) continue;
            out.runs.push_back({uint16_t(start - left), uint16_t(y - top), uint16_t(x - start), colour});
            out.dots[colour] += uint32_t(x - start);
        }
    }
    return out;
}

Picture Shrunk(const Picture& picture, double size, int middle_x, int middle_y)
{
    std::vector<uint8_t> dots(size_t(picture.width) * size_t(picture.height));
    for (const Picture::Run& run : picture.runs)
        for (int x = 0; x < run.width; ++x) dots[size_t(run.y) * size_t(picture.width) + size_t(run.x + x)] = run.colour;
    Picture out;
    out.width = std::max(1, int(picture.width * size)), out.height = std::max(1, int(picture.height * size));
    out.left = middle_x - out.width / 2, out.top = middle_y - out.height / 2;
    const auto dot = [&](int x, int y) {
        return dots[size_t(y * picture.height / out.height) * size_t(picture.width) + size_t(x * picture.width / out.width)];
    };
    for (int y = 0; y < out.height; ++y) {
        for (int x = 0; x < out.width;) {
            const uint8_t colour = dot(x, y);
            const int start = x;
            while (x < out.width && dot(x, y) == colour) ++x;
            if (!colour) continue;
            out.runs.push_back({uint16_t(start), uint16_t(y), uint16_t(x - start), colour});
            out.dots[colour] += uint32_t(x - start);
        }
    }
    return out;
}

PictureParts MakePictures(std::span<const Picture> pictures, uint32_t first_picture, uint32_t first_square, uint32_t row, std::span<const Picture> in_front,
                          uint32_t their_row)
{
    constexpr int kSide = 32;
    constexpr uint8_t kWhole = 0x93;  // a square of 32 dots, all of it used
    const auto put = [](std::vector<uint8_t>& out, uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) out.push_back(uint8_t(value >> (8 * i)));
    };
    const auto put_at = [](std::vector<uint8_t>& out, size_t at, uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) out[at + size_t(i)] = uint8_t(value >> (8 * i));
    };
    PictureParts parts;
    std::vector<std::vector<uint8_t>> squares;
    parts.pictures.resize(4 * pictures.size());
    for (size_t n = 0; n < pictures.size(); ++n) {
        put_at(parts.pictures, 4 * n, uint32_t(parts.pictures.size()) + 4 * first_picture, 4);
        const size_t count_at = parts.pictures.size();
        put(parts.pictures, 0, 2);
        uint32_t count = 0;
        int from_x = 0, from_y = 0;
        const auto add = [&](const Picture& picture, uint32_t its_row) {
            const int wide = (picture.width + kSide - 1) / kSide, high = (picture.height + kSide - 1) / kSide;
            std::vector<std::vector<uint8_t>> own(size_t(wide * high));
            for (const Picture::Run& run : picture.runs)
                for (int x = run.x; x < run.x + run.width; ++x) {
                    auto& square = own[size_t(run.y / kSide * wide + x / kSide)];
                    if (square.empty()) square.resize(size_t(kSide * kSide));
                    square[Place(x % kSide, run.y % kSide)] = run.colour;
                }
            for (int i = 0; i < wide * high; ++i) {
                if (own[size_t(i)].empty()) continue;
                const int x = -(picture.left + i % wide * kSide), y = -(picture.top + i / wide * kSide);
                put(parts.pictures, uint32_t(x - from_x), 2), put(parts.pictures, uint32_t(y - from_y), 2);
                put(parts.pictures, its_row, 2), put(parts.pictures, first_square + uint32_t(squares.size()), 2);
                from_x = x, from_y = y;
                squares.push_back(std::move(own[size_t(i)]));
                ++count;
            }
        };
        add(pictures[n], row);
        if (n < in_front.size()) add(in_front[n], their_row);
        put_at(parts.pictures, count_at, count, 2);
        while (parts.pictures.size() % 4) parts.pictures.push_back(0);
    }
    parts.squares.resize(4 * squares.size());
    for (size_t i = 0; i < squares.size(); ++i) {
        put_at(parts.squares, 4 * i, uint32_t(parts.squares.size()) + 4 * first_square, 4);
        parts.squares.push_back(kWhole);
        parts.squares.insert(parts.squares.end(), squares[i].begin(), squares[i].end());  // each dot by itself
    }
    return parts;
}

uint32_t RowOf(File file, size_t number)
{
    const auto at = Number(file, 4 * number, 4);
    return at ? Number(file, *at + 6, 2).value_or(0) & 0x3FFF : 0;
}

}  // namespace sf3tsoereborn::colours
