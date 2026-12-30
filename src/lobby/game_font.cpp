#include "lobby/game_font.h"

#include <algorithm>
#include <array>
#include <string>

namespace sf3tsoereborn::lobby {
namespace {

// Reads never leave the data: past the end they give 0 and set `ok` to false.
struct Reader {
    std::span<const uint8_t> data;
    size_t at = 0;
    bool ok = true;
    uint32_t Next(int bytes)  // little-endian
    {
        uint32_t value = 0;
        for (int i = 0; i < bytes; ++i) {
            if (at >= data.size()) {
                ok = false;
                return 0;
            }
            value |= uint32_t(data[at++]) << (8 * i);
        }
        return value;
    }
};

struct Bits {
    std::span<const uint8_t> data;
    size_t at = 0;  // in bits
    bool ok = true;
    bool from_top = false;  // Flash counts from the top bit, deflate from the bottom one
    uint32_t Next(int count)
    {
        uint32_t value = 0;
        for (int i = 0; i < count; ++i, ++at) {
            if (at / 8 >= data.size()) {
                ok = false;
                return 0;
            }
            const uint32_t bit = data[at / 8] >> (from_top ? 7 - at % 8 : at % 8) & 1;
            value = from_top ? value << 1 | bit : value | bit << i;
        }
        return value;
    }
    int32_t Signed(int count)
    {
        const uint32_t value = Next(count);
        return count && value >> (count - 1) ? int32_t(value) - (int32_t(1) << count) : int32_t(value);
    }
};

struct Huffman {
    std::array<uint16_t, 16> count{};
    std::vector<uint16_t> symbols;
    explicit Huffman(std::span<const uint8_t> lengths) : symbols(lengths.size())
    {
        for (const uint8_t length : lengths)
            ++count[length];
        count[0] = 0;
        std::array<uint16_t, 16> start{};
        for (size_t i = 1; i < 15; ++i)
            start[i + 1] = uint16_t(start[i] + count[i]);
        for (size_t i = 0; i < lengths.size(); ++i)
            if (lengths[i]) symbols[start[lengths[i]]++] = uint16_t(i);
    }
    int Read(Bits& bits) const
    {
        int code = 0, first = 0, index = 0;
        for (size_t length = 1; length < 16 && bits.ok; ++length) {
            code |= int(bits.Next(1));
            if (code - count[length] < first) return symbols[size_t(index + code - first)];
            index += count[length];
            first = (first + count[length]) << 1;
            code <<= 1;
        }
        bits.ok = false;
        return 0;
    }
};

void PutBig(Bytes& out, uint32_t value, int bytes)
{
    for (int i = bytes - 1; i >= 0; --i)
        out.push_back(uint8_t(value >> (8 * i)));
}

struct Point {
    int x, y;
    bool on;
};
using Contour = std::vector<Point>;

constexpr int kShrink = 10;  // Flash's 20480 units to a letter square become TrueType's 2048
constexpr int kEm = 2048;
constexpr int kSpace = 656;  // 0.32 of it. The font's own space is half that, and words run together

// One letter's outline. Both formats use lines and the same kind of curve.
std::optional<std::vector<Contour>> ReadShape(std::span<const uint8_t> data)
{
    Bits bits{data, 0, true, true};
    const int fill = int(bits.Next(4)), line = int(bits.Next(4));
    std::vector<Contour> shape;
    int x = 0, y = 0;
    const auto add = [&](bool on) { shape.back().push_back({x / kShrink, -y / kShrink, on}); };
    while (bits.ok) {
        if (!bits.Next(1)) {
            const uint32_t flags = bits.Next(5);
            if (!flags) {
                std::erase_if(shape, [](Contour& c) {
                    if (c.size() > 1 && c.front().x == c.back().x && c.front().y == c.back().y) c.pop_back();
                    return c.size() < 3;
                });
                return bits.ok ? std::optional(shape) : std::nullopt;
            }
            if (flags & 16) return std::nullopt;  // new styles: not in a font
            if (flags & 1) {
                const int size = int(bits.Next(5));
                x = bits.Signed(size), y = bits.Signed(size);
                shape.emplace_back();
                add(true);
            }
            if (flags & 2) bits.Next(fill);
            if (flags & 4) bits.Next(fill);
            if (flags & 8) bits.Next(line);
            continue;
        }
        if (shape.empty()) return std::nullopt;
        const bool straight = bits.Next(1);
        const int size = int(bits.Next(4)) + 2;
        if (straight) {
            if (bits.Next(1)) {
                x += bits.Signed(size);
                y += bits.Signed(size);
            } else {
                int& moved = bits.Next(1) ? y : x;
                moved += bits.Signed(size);
            }
        } else {
            x += bits.Signed(size);
            y += bits.Signed(size);
            add(false);
            x += bits.Signed(size);
            y += bits.Signed(size);
        }
        add(true);
    }
    return std::nullopt;
}

struct Glyph {
    uint16_t code;
    int advance;
    std::vector<Contour> shape;
};

Bytes WriteGlyph(const std::vector<Contour>& shape)
{
    Bytes out;
    if (shape.empty()) return out;
    int left = 32767, right = -32768, bottom = 32767, top = -32768;
    size_t points = 0;
    for (const Contour& contour : shape) {
        for (const Point& p : contour) {
            left = std::min(left, p.x), right = std::max(right, p.x);
            bottom = std::min(bottom, p.y), top = std::max(top, p.y);
        }
    }
    PutBig(out, uint32_t(shape.size()), 2);
    for (const int edge : {left, bottom, right, top})
        PutBig(out, uint32_t(edge), 2);
    for (const Contour& contour : shape)
        PutBig(out, uint32_t((points += contour.size()) - 1), 2);
    PutBig(out, 0, 2);  // no instructions
    for (const Contour& contour : shape)
        for (const Point& p : contour)
            out.push_back(p.on ? 1 : 0);
    for (int Point::* axis : {&Point::x, &Point::y}) {
        int last = 0;
        for (const Contour& contour : shape) {
            for (const Point& p : contour) {
                PutBig(out, uint32_t(p.*axis - last), 2);
                last = p.*axis;
            }
        }
    }
    while (out.size() % 4)
        out.push_back(0);
    return out;
}

Bytes WriteFont(std::vector<Glyph> glyphs)
{
    std::ranges::sort(glyphs, {}, &Glyph::code);
    const auto [repeated, end] = std::ranges::unique(glyphs, {}, &Glyph::code);
    glyphs.erase(repeated, end);
    const uint32_t count = uint32_t(glyphs.size()) + 1;  // number 0 is "no such letter"

    Bytes glyf, loca, hmtx, cmap, head(54), hhea(36), maxp(32);
    PutBig(loca, 0, 4);
    PutBig(loca, 0, 4);
    PutBig(hmtx, kEm / 2, 2);
    PutBig(hmtx, 0, 2);
    for (const Glyph& glyph : glyphs) {
        const Bytes data = WriteGlyph(glyph.shape);
        int left = 0;
        if (!glyph.shape.empty()) {
            left = 32767;
            for (const Contour& contour : glyph.shape)
                for (const Point& p : contour)
                    left = std::min(left, p.x);
        }
        glyf.insert(glyf.end(), data.begin(), data.end());
        PutBig(loca, uint32_t(glyf.size()), 4);
        PutBig(hmtx, uint32_t(glyph.advance), 2);
        PutBig(hmtx, uint32_t(left), 2);
    }
    const auto put16 = [](Bytes& table, size_t at, int value) {
        table[at] = uint8_t(value >> 8), table[at + 1] = uint8_t(value);
    };
    put16(head, 0, 1);
    put16(head, 12, 0x5F0F), put16(head, 14, 0x3CF5);
    put16(head, 18, kEm);
    put16(head, 50, 1);  // 32-bit places in `loca`
    put16(hhea, 0, 1);
    put16(hhea, 4, 1760), put16(hhea, 6, 1760 - kEm);  // together the letter square, so that sizes match the game's
    put16(hhea, 34, int(count));
    put16(maxp, 0, 1), put16(maxp, 4, int(count));

    // The list of letters, format 4: one stretch for each, and the closing one.
    const uint32_t stretches = count;
    for (const uint32_t value : {0u, 1u, 3u, 1u}) PutBig(cmap, value, 2);
    PutBig(cmap, 12, 4);
    for (const uint32_t value : {4u, 16 + 8 * stretches, 0u, 2 * stretches}) PutBig(cmap, value, 2);
    uint32_t power = 1, log = 0;
    while (power * 2 <= stretches) power *= 2, ++log;
    for (const uint32_t value : {2 * power, log, 2 * (stretches - power)}) PutBig(cmap, value, 2);
    for (const Glyph& glyph : glyphs) PutBig(cmap, glyph.code, 2);
    PutBig(cmap, 0xFFFF, 2);
    PutBig(cmap, 0, 2);
    for (const Glyph& glyph : glyphs) PutBig(cmap, glyph.code, 2);
    PutBig(cmap, 0xFFFF, 2);
    for (uint32_t i = 0; i < glyphs.size(); ++i) PutBig(cmap, i + 1 - glyphs[i].code, 2);
    PutBig(cmap, 1, 2);
    for (uint32_t i = 0; i < stretches; ++i) PutBig(cmap, 0, 2);

    const std::pair<const char*, const Bytes*> tables[] = {{"cmap", &cmap}, {"glyf", &glyf}, {"head", &head},
                                                           {"hhea", &hhea}, {"hmtx", &hmtx}, {"loca", &loca},
                                                           {"maxp", &maxp}};
    Bytes font, body;
    PutBig(font, 0x00010000, 4);
    for (const int value : {7, 64, 2, 48}) PutBig(font, uint32_t(value), 2);
    const size_t start = 12 + 16 * std::size(tables);
    for (const auto& [tag, table] : tables) {
        font.insert(font.end(), tag, tag + 4);
        PutBig(font, 0, 4);  // a sum nobody checks here
        PutBig(font, uint32_t(start + body.size()), 4);
        PutBig(font, uint32_t(table->size()), 4);
        body.insert(body.end(), table->begin(), table->end());
        while (body.size() % 4) body.push_back(0);
    }
    font.insert(font.end(), body.begin(), body.end());
    return font;
}

// DefineFont3, Flash's font format.
std::optional<Bytes> ReadFont(std::span<const uint8_t> tag, std::string_view wanted)
{
    Reader in{tag};
    in.Next(2);
    const uint32_t flags = in.Next(1);
    in.Next(1);
    const uint32_t name_size = in.Next(1);
    if (!in.ok || in.at + name_size > tag.size()) return std::nullopt;
    std::string name(tag.begin() + ptrdiff_t(in.at), tag.begin() + ptrdiff_t(in.at + name_size));
    name.resize(std::min(name.size(), name.find('\0')));
    if (name != wanted) return std::nullopt;
    in.at += name_size;
    const uint32_t count = in.Next(2);
    const size_t start = in.at;
    const int wide = flags & 8 ? 4 : 2;
    if (!(flags & 0x80)) return std::nullopt;  // without its widths it's no use
    std::vector<size_t> places;
    for (uint32_t i = 0; i <= count; ++i) places.push_back(start + in.Next(wide));
    std::vector<Glyph> glyphs(count);
    in.at = places.back();
    for (Glyph& glyph : glyphs) glyph.code = uint16_t(in.Next(2));
    in.Next(2), in.Next(2), in.Next(2);
    for (Glyph& glyph : glyphs) glyph.advance = int16_t(in.Next(2)) / kShrink;
    for (Glyph& glyph : glyphs)
        if (glyph.code == ' ') glyph.advance = std::max(glyph.advance, kSpace);
    if (!in.ok || !count) return std::nullopt;
    for (uint32_t i = 0; i < count; ++i) {
        if (places[i] >= tag.size()) return std::nullopt;
        auto shape = ReadShape(tag.subspan(places[i]));
        if (!shape) return std::nullopt;
        glyphs[i].shape = std::move(*shape);
    }
    return WriteFont(std::move(glyphs));
}

}  // namespace

std::optional<Bytes> Inflate(std::span<const uint8_t> packed, size_t most)
{
    static constexpr uint16_t kLength[] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                           31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static constexpr uint8_t kLengthMore[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                              2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static constexpr uint16_t kBack[] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                         193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static constexpr uint8_t kBackMore[] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                            6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    static constexpr uint8_t kOrder[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    Bits bits{packed};
    Bytes out;
    for (bool last = false; !last;) {
        last = bits.Next(1);
        const uint32_t kind = bits.Next(2);
        if (kind == 0) {
            bits.at = (bits.at + 7) / 8 * 8;
            const uint32_t size = bits.Next(16), check = bits.Next(16);
            if (!bits.ok || (size ^ 0xFFFF) != check || out.size() + size > most) return std::nullopt;
            for (uint32_t i = 0; i < size; ++i) out.push_back(uint8_t(bits.Next(8)));
            if (!bits.ok) return std::nullopt;
            continue;
        }
        std::vector<uint8_t> lengths;
        size_t letters = 288;
        if (kind == 1) {
            lengths.assign(144, 8);
            lengths.resize(256, 9);
            lengths.resize(280, 7);
            lengths.resize(288, 8);
            lengths.resize(318, 5);
        } else if (kind == 2) {
            letters = bits.Next(5) + 257;
            const size_t backs = bits.Next(5) + 1, coded = bits.Next(4) + 4;
            if (letters > 286 || backs > 30) return std::nullopt;
            std::array<uint8_t, 19> first{};
            for (size_t i = 0; i < coded; ++i) first[kOrder[i]] = uint8_t(bits.Next(3));
            const Huffman code(first);
            while (bits.ok && lengths.size() < letters + backs) {
                const int symbol = code.Read(bits);
                if (symbol < 16) {
                    lengths.push_back(uint8_t(symbol));
                    continue;
                }
                if (symbol == 16 && lengths.empty()) return std::nullopt;
                const uint8_t again = symbol == 16 ? lengths.back() : 0;
                lengths.insert(lengths.end(),
                               symbol == 16 ? bits.Next(2) + 3 : symbol == 17 ? bits.Next(3) + 3 : bits.Next(7) + 11, again);
            }
            if (!bits.ok || lengths.size() != letters + backs) return std::nullopt;
        } else {
            return std::nullopt;
        }
        const std::span<const uint8_t> all(lengths);
        const Huffman letter(all.first(letters)), back(all.subspan(letters));
        for (;;) {
            const int symbol = letter.Read(bits);
            if (!bits.ok || out.size() >= most + (symbol == 256)) return std::nullopt;
            if (symbol == 256) break;
            if (symbol < 256) {
                out.push_back(uint8_t(symbol));
                continue;
            }
            if (symbol > 285) return std::nullopt;
            const size_t size = kLength[symbol - 257] + bits.Next(kLengthMore[symbol - 257]);
            const int reach = back.Read(bits);
            if (!bits.ok || reach > 29) return std::nullopt;
            const size_t distance = kBack[reach] + bits.Next(kBackMore[reach]);
            if (!bits.ok || distance > out.size() || out.size() + size > most) return std::nullopt;
            for (size_t i = 0; i < size; ++i) out.push_back(out[out.size() - distance]);
        }
    }
    return out;
}

std::optional<Bytes> FromZip(std::span<const uint8_t> zip, std::string_view name)
{
    if (zip.size() < 22) return std::nullopt;
    size_t end = zip.size() - 22;
    while (Reader{zip, end}.Next(4) != 0x06054B50) {
        if (end == 0 || zip.size() - end > 0x10000 + 22) return std::nullopt;
        --end;
    }
    Reader list{zip, end + 10};
    uint32_t files = list.Next(2);
    list.Next(4);
    list.at = list.Next(4);
    for (; files; --files) {
        Reader entry{zip, list.at};
        if (entry.Next(4) != 0x02014B50) return std::nullopt;
        entry.at += 6;
        const uint32_t method = entry.Next(2);
        entry.at += 8;
        const uint32_t packed = entry.Next(4), size = entry.Next(4);
        const uint32_t name_size = entry.Next(2), more = entry.Next(2), comment = entry.Next(2);
        entry.at += 8;
        const uint32_t place = entry.Next(4);
        if (!entry.ok || entry.at + name_size > zip.size()) return std::nullopt;
        const std::string_view its_name(reinterpret_cast<const char*>(zip.data()) + entry.at, name_size);
        list.at = entry.at + name_size + more + comment;
        if (!its_name.ends_with(name)) continue;
        Reader local{zip, size_t(place) + 26};
        const uint32_t local_name = local.Next(2), local_more = local.Next(2);
        const size_t start = local.at + local_name + local_more;
        if (!local.ok || start > zip.size() || packed > zip.size() - start || size > (64u << 20)) return std::nullopt;
        const auto data = zip.subspan(start, packed);
        if (method == 0) return Bytes(data.begin(), data.end());
        if (method != 8) return std::nullopt;
        auto out = Inflate(data, size);
        return out && out->size() == size ? out : std::nullopt;
    }
    return std::nullopt;
}

std::optional<Bytes> FlashFontToTrueType(std::span<const uint8_t> flash, std::string_view name)
{
    if (flash.size() < 21 || (flash[0] != 'G' && flash[0] != 'F')) return std::nullopt;  // GFX or FWS: not compressed
    Reader in{flash, 8 + size_t(5 + 4 * (flash[8] >> 3) + 7) / 8 + 4};
    while (in.ok) {
        const uint32_t head = in.Next(2), kind = head >> 6;
        const size_t size = (head & 63) == 63 ? in.Next(4) : head & 63;
        if (!in.ok || kind == 0 || size > flash.size() - in.at) return std::nullopt;
        if (kind == 75) {
            if (auto font = ReadFont(flash.subspan(in.at, size), name)) return font;
        }
        in.at += size;
    }
    return std::nullopt;
}

std::optional<Bytes> MenuFont(std::span<const uint8_t> zip)
{
    const auto flash = FromZip(zip, "font_lib.gfx");
    return flash ? FlashFontToTrueType(*flash, "DistrictTF-RegularItalic") : std::nullopt;
}

}  // namespace sf3tsoereborn::lobby
