// The game's own font isn't in here, so a small one is made up: a square with a square hole, as a Flash font in a zip.
// With a file name, reads that font.wad.zip and writes the font to the second name.
#include <fstream>
#include <iterator>

#include "check.h"
#include "lobby/game_font.h"

using namespace sf3tsoereborn::lobby;

namespace {

struct BitWriter {
    bool brief;  // lines along one axis have a shorter form
    Bytes out;
    int used = 0;
    void Put(int value, int count)
    {
        for (int i = count - 1; i >= 0; --i, ++used) {
            if (used % 8 == 0) out.push_back(0);
            out.back() |= uint8_t((value >> i & 1) << (7 - used % 8));
        }
    }
    void Move(int x, int y) { Put(0, 1), Put(1, 5), Put(16, 5), Put(x, 16), Put(y, 16); }
    void Line(int x, int y)
    {
        Put(3, 2), Put(14, 4), Put(brief ? 0 : 1, 1);
        if (brief) return Put(y ? 1 : 0, 1), Put(y ? y : x, 16);
        Put(x, 16), Put(y, 16);
    }
};

void Little(Bytes& out, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) out.push_back(uint8_t(value >> (8 * i)));
}

Bytes FlashFont(bool brief = false)
{
    BitWriter shape{brief, {}};
    shape.Put(1, 4), shape.Put(0, 4);
    shape.Move(1000, 0);
    shape.Line(10000, 0), shape.Line(0, -10000), shape.Line(-10000, 0), shape.Line(0, 10000);
    shape.Move(3000, -2000);
    shape.Line(0, -6000), shape.Line(6000, 0), shape.Line(0, 6000), shape.Line(-6000, 0);
    shape.Put(0, 6);

    Bytes tag;
    Little(tag, 7, 2);
    tag.push_back(0x84), tag.push_back(1);
    tag.push_back(5);
    for (const char c : {'T', 'e', 's', 't', '\0'}) tag.push_back(uint8_t(c));
    // Two letters: the square, and a space that's too narrow
    Little(tag, 2, 2);
    Little(tag, 6, 2);
    Little(tag, uint32_t(6 + shape.out.size()), 2);
    Little(tag, uint32_t(8 + shape.out.size()), 2);
    tag.insert(tag.end(), shape.out.begin(), shape.out.end());
    Little(tag, 0x10, 2);  // no lines at all
    Little(tag, 'A', 2), Little(tag, ' ', 2);
    Little(tag, 18000, 2), Little(tag, 2000, 2), Little(tag, 0, 2);
    Little(tag, 12000, 2), Little(tag, 3280, 2);

    Bytes flash = {'G', 'F', 'X', 8, 0, 0, 0, 0, 0, 0, 24, 1, 0};
    Little(flash, 75 << 6 | 63, 2);
    Little(flash, uint32_t(tag.size()), 4);
    flash.insert(flash.end(), tag.begin(), tag.end());
    Little(flash, 0, 2);
    while (flash.size() < 30) flash.push_back(0);
    return flash;
}

Bytes Zip(const Bytes& data, const std::string& name)
{
    Bytes zip;
    Little(zip, 0x04034B50, 4);
    zip.resize(18);
    Little(zip, uint32_t(data.size()), 4), Little(zip, uint32_t(data.size()), 4);
    Little(zip, uint32_t(name.size()), 2), Little(zip, 0, 2);
    zip.insert(zip.end(), name.begin(), name.end());
    zip.insert(zip.end(), data.begin(), data.end());
    const auto list = uint32_t(zip.size());
    Little(zip, 0x02014B50, 4);
    zip.resize(list + 20);
    Little(zip, uint32_t(data.size()), 4), Little(zip, uint32_t(data.size()), 4);
    Little(zip, uint32_t(name.size()), 2);
    zip.resize(list + 46);
    zip.insert(zip.end(), name.begin(), name.end());
    const auto size = uint32_t(zip.size()) - list;
    Little(zip, 0x06054B50, 4), Little(zip, 0, 4), Little(zip, 1, 2), Little(zip, 1, 2);
    Little(zip, size, 4), Little(zip, list, 4), Little(zip, 0, 2);
    return zip;
}

// How far a letter moves on, by its place in the font
int Advance(const Bytes& font, size_t place)
{
    const auto big = [&](size_t at, int bytes) {
        size_t value = 0;
        for (int i = 0; i < bytes; ++i) value = value << 8 | font.at(at + size_t(i));
        return value;
    };
    for (size_t table = 12; table < 12 + 16 * big(4, 2); table += 16)
        if (big(table, 4) == 0x686D7478) return int(big(big(table + 8, 4) + 4 * place, 2));  // "hmtx"
    return -1;
}

int Real(const char* from, const char* to)
{
    std::ifstream in(from, std::ios::binary);
    const Bytes zip{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const auto font = MenuFont(zip);
    if (!font) return 1;
    std::ofstream(to, std::ios::binary).write(reinterpret_cast<const char*>(font->data()), std::streamsize(font->size()));
    std::printf("%zu bytes\n", font->size());
    return 0;
}

}  // namespace

int main(int count, char** arguments)
{
    if (count == 3) return Real(arguments[1], arguments[2]);

    // "aaaaaaaaaa" as Python's zlib packs it, and damaged.
    const Bytes packed = {0x4B, 0x84, 0x03, 0x00};
    CHECK(Inflate(packed, 100) == Bytes(10, 'a'));
    CHECK(!Inflate(packed, 9));
    CHECK(!Inflate(std::span(packed).first(2), 100));

    const Bytes flash = FlashFont();
    const auto font = FlashFontToTrueType(flash, "Test");
    CHECK(font && font->size() > 200 && font->size() % 4 == 0);
    CHECK(FlashFontToTrueType(FlashFont(true), "Test") == font);
    // In the order of their codes, after "no such letter": the space is made wider, the others stay
    CHECK(font && Advance(*font, 1) >= 2048 * 0.32 && Advance(*font, 1) < 2048 * 0.4 && Advance(*font, 2) == 1200);
    CHECK(!FlashFontToTrueType(flash, "Other"));
    CHECK(FromZip(Zip(flash, "font/font_lib.gfx"), "font_lib.gfx") == flash);
    CHECK(!FromZip(Zip(flash, "font/other.gfx"), "font_lib.gfx"));

    // Cut short or damaged anywhere: no font, or some font, but never a crash.
    for (size_t size = 0; size < flash.size(); ++size) FlashFontToTrueType(std::span(flash).first(size), "Test");
    const Bytes zip = Zip(flash, "font_lib.gfx");
    for (size_t size = 0; size < zip.size(); ++size) FromZip(std::span(zip).first(size), "font_lib.gfx");
    for (size_t i = 0; i < flash.size(); ++i) {
        for (const uint8_t change : {0x01, 0x80, 0xFF}) {
            Bytes bad = flash;
            bad[i] ^= change;
            FlashFontToTrueType(bad, "Test");
            Inflate(bad, 100000);
            Bytes bad_zip = Zip(flash, "font_lib.gfx");
            bad_zip[bad_zip.size() - 1 - i % 90] ^= change;
            FromZip(bad_zip, "font_lib.gfx");
        }
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed ? 1 : 0;
}
