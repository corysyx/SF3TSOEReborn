#include "menu/old_stages.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <queue>
#include <system_error>
#include <utility>

#include "lobby/game_font.h"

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

std::vector<Square> Squares(std::span<const uint8_t> b, size_t most)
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
    return out;
}

using Picture = std::vector<Dot>;  // 1024 by 512

Picture Layer(const std::vector<Square>& squares, size_t left, size_t right)
{
    Picture out(size_t(kWide * kPage));
    for (int half = 0; half < 2; ++half)
        for (int y = 0; y < kPage; ++y)
            for (int x = 0; x < kPage; ++x) {
                const Square& square = squares[(half ? right : left) * 1024 + size_t(Turn(x / kSquare, y / kSquare))];
                out[size_t(y * kWide + half * kPage + x)] = square[size_t(y % kSquare * kSquare + x % kSquare)];
            }
    return out;
}

bool There(Dot dot) { return dot & 0x8000; }

// ---- What stands on the picture: after the squares, a list of pieces that the disc's game draws by itself. On the pier that's the front of the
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

struct Pieces {
    size_t start = 0, dots = 0;  // in the file
    std::vector<StageBytes> blocks;
};
std::optional<Pieces> FindPieces(std::span<const uint8_t> b)
{
    for (size_t start = 0; start + 32 < b.size(); start += 2048) {
        const size_t squares = Small(b, start + 16), dots = start + Small(b, start + 20);
        if (!squares || squares > 20000 || dots <= start + 32 || dots + 4 > b.size()) continue;
        const size_t count = Small(b, dots);
        if (count != (squares + 15) / 16 || Small(b, dots + 4) != 4 + 4 * count) continue;
        Pieces out{start, dots, {}};
        for (size_t i = 0; i < count; ++i) {
            const size_t at = dots + Small(b, dots + 4 + 4 * i);
            auto block = at < b.size() ? Unpack(b.subspan(at)) : std::nullopt;
            if (!block) break;
            out.blocks.push_back(std::move(*block));
        }
        if (out.blocks.size() == count) return out;
    }
    return {};
}

constexpr size_t kPieceColours = 64;  // to a row

// Where the pier's rows of colours start in the disc's game. Another country's disc may have them elsewhere, so they're looked for by a square of
// the picture itself.
std::optional<size_t> FindColours(std::span<const uint8_t> game, const std::vector<Square>& squares)
{
    constexpr size_t kUsual = 0x207D6C, kKnown = 2022, kKnownRow = 15, kRowSize = kPieceColours * 2;
    if (squares.size() <= kKnown) return {};
    std::vector<Dot> wanted;
    for (const Dot dot : squares[kKnown])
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
    constexpr size_t kAhead = kKnownRow * kRowSize;
    if (holds(kUsual + kAhead)) return kUsual;
    for (size_t at = kAhead; at + kRowSize <= game.size(); at += 2)
        // The first of a row is "nothing there", so it's 0 in each
        if (!(Word(game, at) & 0x7FFF) && !(Word(game, at - kRowSize) & 0x7FFF) && !(Word(game, at + kRowSize) & 0x7FFF) && holds(at)) return at - kAhead;
    return {};
}

// Paints the list's thing number `which` where it belongs: the places count from the middle of the picture's lower edge.
bool Paint(Picture& picture, std::span<const uint8_t> b, const Pieces& pieces, size_t which, std::span<const uint8_t> game, size_t colours, int right = 0, int down = 0)
{
    const auto Signed = [](uint32_t v) { return int(int16_t(v)); };
    const size_t entry = pieces.start + 0x22 + 12 * which, first = pieces.start + Small(b, entry + 6);
    if (first <= entry || first + 8 > pieces.dots) return false;
    const int left = kWide / 2 + right + Signed(Word(b, entry)), top = kPage + down + Signed(Word(b, entry + 2));
    const size_t count = Word(b, first + 6);
    if (!count || first + 8 + 8 * count > pieces.dots) return false;
    for (size_t i = count; i-- > 0;) {  // the first is on top
        const size_t at = first + 8 + 8 * i;
        const size_t square = Word(b, at), row = Word(b, at + 2) & 0x1FF;
        const uint32_t last = Word(b, at + 6);
        const int wide = 8 << (last >> 12 & 3), high = 8 << (last >> 14);
        const int x0 = left + Signed(Word(b, at + 4)) - wide / 2, y0 = top + (int(last & 0xFFF) ^ 0x800) - 0x800 - high / 2;
        for (int y = 0; y < high; ++y)
            for (int x = 0; x < wide; ++x) {
                const size_t own = square + size_t(x / kSquare * (high / kSquare) + y / kSquare);  // down first, then across
                if (own / 16 >= pieces.blocks.size()) return false;
                const uint8_t dot = pieces.blocks[own / 16][own % 16 * 256 + size_t(y % kSquare * kSquare + x % kSquare)];
                const size_t colour = colours + 2 * (row * kPieceColours + dot);
                if (!dot || x0 + x < 0 || x0 + x >= kWide || y0 + y < 0 || y0 + y >= kPage) continue;
                if (dot >= kPieceColours || colour + 2 > game.size()) return false;
                picture[size_t((y0 + y) * kWide + x0 + x)] = Dot(Word(game, colour) | 0x8000);
            }
    }
    return true;
}

// ---- Into the game's kind: tiles of 128 by 128 with a byte for each dot, and for each square one of 64 rows of 64 colours. The first of a
// row is "nothing there".

constexpr char kEnd[] = {'p', 'E', 'N', 'D'};
constexpr int kRows = 64, kColours = 64;
// Which of the 32 tiles each picture has. The near one's is the game's own for that stage. The far one is whole here, unlike the jungle's
// (0xFFFFFF38): old_stages_hook.cpp tells the game.
constexpr uint32_t kFarTiles = 0xFFFFFFFF, kNearTiles = 0x3FFFFFFF;
constexpr size_t kTiles = 62;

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
    const auto miss = [&](size_t square, const Row& row) {
        float sum = 0;
        for (const auto& [dot, count] : squares[square]) {
            const Colour c = Of(dot);
            float least = 1e9f;
            for (const Colour& one : row) least = std::min(least, Apart(one, c));
            sum += least * float(count);
        }
        return sum;
    };
    // One row to start with, and for each new one the square that the rows so far show worst
    std::vector<float> worst(squares.size(), 1e30f);
    size_t next = *std::ranges::max_element(used, {}, [&](size_t i) { return squares[i].size(); });
    while (fitted.rows.size() < size_t(kRows)) {
        fitted.rows.push_back(Best(squares[next], nullptr));
        for (const size_t i : used)
            if (const float m = miss(i, fitted.rows.back()); m < worst[i]) worst[i] = m, fitted.of[i] = int(fitted.rows.size()) - 1;
        next = *std::ranges::max_element(used, {}, [&](size_t i) { return worst[i]; });
        if (worst[next] <= 0) break;
    }
    for (int round = 0; round < 4; ++round) {
        std::vector<Counts> together(fitted.rows.size());
        for (const size_t i : used)
            for (const auto& [dot, count] : squares[i]) together[size_t(fitted.of[i])][dot] += count;
        for (size_t r = 0; r < fitted.rows.size(); ++r)
            if (!together[r].empty()) fitted.rows[r] = Best(together[r], nullptr);
        for (const size_t i : used) {
            float least = 1e30f;
            for (size_t r = 0; r < fitted.rows.size(); ++r)
                if (const float m = miss(i, fitted.rows[r]); m < least) least = m, fitted.of[i] = int(r);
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

std::optional<StageFiles> MakePier(std::span<const uint8_t> disc_pictures, std::span<const uint8_t> disc_game)
{
    const auto squares = Squares(disc_pictures, 4096);
    if (squares.size() != 4096) return {};
    Picture behind = Layer(squares, 0, 2), front = Layer(squares, 1, 3);
    const auto at = [](int x, int y) { return size_t(y * kWide + x); };
    if (std::ranges::count_if(front, There) < 100000 || std::ranges::count_if(behind, There) < 100000) return {};
    const auto pieces = FindPieces(disc_pictures);
    const auto colours = FindColours(disc_game, squares);
    if (!pieces || !colours) return {};
    // From the back to the front: the lamp with its flag, rail, ropes, bench, bicycle. The disc's game moves some from where their numbers put
    // them; how far is measured from a picture of the whole stage.
    struct Thing {
        size_t which;
        int right, down;
    };
    for (const auto& [which, right, down] : {Thing{0, 176, -176}, Thing{3, 0, 0}, Thing{4, 49, 0}, Thing{1, 0, 0}, Thing{2, 0, 0}})
        if (!Paint(front, disc_pictures, *pieces, which, disc_game, *colours, right, down)) return {};
    // The first corner of the far picture is a mark of the disc's own, and its lower part is only there where the pier shows it. Our camera
    // moves a little differently, so the rest is filled with what's next to it.
    for (int y = 0; y < 48; ++y)
        for (int x = 0; x < 48; ++x) behind[at(x, y)] = behind[at(60, 60)];
    for (int y = 0; y < kPage; ++y) {
        std::vector<int> there;
        for (int x = 0; x < kWide; ++x)
            if (There(behind[at(x, y)])) there.push_back(x);
        if (int(there.size()) == kWide) continue;
        for (int x = 0; x < kWide; ++x) {
            if (There(behind[at(x, y)])) continue;
            if (there.empty()) {
                if (y) behind[at(x, y)] = behind[at(x, y - 1)];
                continue;
            }
            const auto right = std::ranges::lower_bound(there, x);
            const int nearest = right == there.end() ? there.back() : right == there.begin() ? *right : x - right[-1] <= *right - x ? right[-1] : *right;
            behind[at(x, y)] = behind[at(nearest, y)];
        }
    }

    std::vector<Counts> counts(2 * 64 * 32);
    const Picture* const both[] = {&behind, &front};
    const uint32_t tiles[] = {kFarTiles, kNearTiles};
    const auto has = [&](int layer, int column, int row) { return tiles[layer] >> (31 - row / 8 * 8 - column / 8) & 1; };
    for (int layer = 0; layer < 2; ++layer)
        for (int y = 0; y < kPage; ++y)
            for (int x = 0; x < kWide; ++x)
                if (const Dot dot = (*both[layer])[at(x, y)]; There(dot) && has(layer, x / kSquare, y / kSquare)) ++counts[size_t(layer * 2048 + y / kSquare * 64 + x / kSquare)][dot];
    const Fitted fitted = Fit(counts);

    StageFiles files;
    files.colours.assign(size_t(kRows * kColours * 2), 0);
    std::vector<std::vector<Colour>> shown{size_t(kRows)};
    for (int r = 0; r < kRows; ++r)
        for (int c = 1; c < kColours; ++c) {
            uint32_t value = 0x8000;
            if (size_t(r) < fitted.rows.size() && size_t(c - 1) < fitted.rows[size_t(r)].size()) {
                const Colour& own = fitted.rows[size_t(r)][size_t(c - 1)];
                value |= uint32_t(own.r + 0.5f) << 10 | uint32_t(own.g + 0.5f) << 5 | uint32_t(own.b + 0.5f);
                shown[size_t(r)].push_back(Of(Dot(value)));
            }
            files.colours[size_t(2 * (r * kColours + c))] = uint8_t(value), files.colours[size_t(2 * (r * kColours + c) + 1)] = uint8_t(value >> 8);
        }
    for (int layer = 0; layer < 2; ++layer)
        for (int tile = 0; tile < 32; ++tile) {
            if (!(tiles[layer] >> (31 - tile) & 1)) continue;
            StageBytes plain(size_t(kTile * kTile));
            std::array<int, 64> rows{};
            for (int block = 0; block < 64; ++block) {
                const int column = tile % 8 * 8 + block % 8, line = tile / 8 * 8 + block / 8;
                const int row = rows[size_t(block)] = fitted.of[size_t(layer * 2048 + line * 64 + column)];
                std::map<Dot, uint8_t> known;
                for (int y = 0; y < kSquare; ++y)
                    for (int x = 0; x < kSquare; ++x) {
                        const Dot dot = (*both[layer])[at(column * kSquare + x, line * kSquare + y)];
                        if (!There(dot)) continue;
                        auto [found, fresh] = known.try_emplace(dot, uint8_t(0));
                        if (fresh) {
                            const auto& own = shown[size_t(row)];
                            found->second = uint8_t(std::ranges::min_element(own, {}, [&](const Colour& one) { return Apart(one, Of(dot)); }) - own.begin() + 1);
                        }
                        plain[size_t((block / 8 * kSquare + y) * kTile + block % 8 * kSquare + x)] = found->second;
                    }
            }
            // The squares with the same row as boxes: row, first square, then how wide and how high, each less one
            StageBytes boxes;
            std::array<bool, 64> done{};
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
    return files;
}

fs::path PierFolder(const fs::path& data) { return data / "stages" / "san-francisco"; }

void MendPier(const fs::path& data)
{
    const fs::path file = PierFolder(data) / "Stage" / "stage13.ppg";
    std::array<char, 4> last{};
    std::error_code error;
    const auto size = fs::file_size(file, error);
    if (error || size < 16 || size % 4) return;
    {
        std::ifstream in(file, std::ios::binary);
        in.seekg(-4, std::ios::end);
        if (!in.read(last.data(), last.size()) || std::ranges::equal(last, kEnd)) return;
    }
    std::ofstream(file, std::ios::binary | std::ios::app).write(kEnd, sizeof(kEnd));
}

bool PierIsWhole(const fs::path& data)
{
    std::ifstream in(PierFolder(data) / "Stage" / "stage13.ppg", std::ios::binary);
    size_t tiles = 0;
    for (std::array<uint8_t, 8> head; in.read(reinterpret_cast<char*>(head.data()), head.size()); ++tiles) {
        if (std::memcmp(head.data(), "pTEX", 4)) break;
        const uint32_t size = uint32_t(head[4]) << 24 | uint32_t(head[5]) << 16 | uint32_t(head[6]) << 8 | head[7];
        in.seekg((size + 3) / 4 * 4 - std::streamoff(head.size()), std::ios::cur);
    }
    return tiles == kTiles;
}

bool HasPier(const fs::path& data)
{
    std::error_code error;
    return fs::is_regular_file(PierFolder(data) / "Stage" / "stage13.ppg", error) && fs::is_regular_file(PierFolder(data) / "Colors" / "bg130.bin", error);
}

// On unless this is there, so that it's on as soon as it's made.
fs::path OffMark(const fs::path& data) { return PierFolder(data) / "off.txt"; }

bool PierOn(const fs::path& data)
{
    std::error_code error;
    return HasPier(data) && !fs::exists(OffMark(data), error);
}

void UsePier(const fs::path& data, bool on)
{
    std::error_code error;
    if (on) fs::remove(OffMark(data), error);
    else std::ofstream(OffMark(data)) << "The game's own stage is used.\n";
}

std::string AddPier(const fs::path& folder, const fs::path& data)
{
    const auto track = FindDisc(folder);
    if (!track) return "No Double Impact disc in that folder. It needs the big file, Track 3, taken out of the zip";
    const auto pictures = FromDisc(*track, "SFNG2/B0C.PK");
    const auto game = FromDisc(*track, "SFNG2/SF3_2ND.BIN");
    const auto files = pictures && game ? MakePier(*pictures, *game) : std::nullopt;
    if (!files) return "The pier on that disc couldn't be read";
    std::error_code error;
    const auto write = [&](const char* where, const char* name, const StageBytes& bytes) {
        fs::create_directories(PierFolder(data) / where, error);
        std::ofstream out(PierFolder(data) / where / name, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        out.close();
        return bool(out);
    };
    if (write("Colors", "bg130.bin", files->colours) && write("Stage", "stage13.ppg", files->pictures)) return {};
    fs::remove_all(PierFolder(data), error);  // half a stage would be worse than none
    return "It couldn't be saved";
}

}  // namespace sf3tsoereborn::menu
