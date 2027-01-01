// A small title screen like the game's, made here: nothing of the game's is in this file.
//   title_name_test [the game's startscreen.wad.zip]   checks the real one too
#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"
#include "colours/menu_row.h"
#include "lobby/game_font.h"
#include "menu/button_icons.h"
#include "menu/title_art.h"
#include "menu/title_name.h"

using namespace sf3tsoereborn;
using namespace sf3tsoereborn::menu;
using Bytes = std::vector<uint8_t>;

namespace {

void Add(Bytes& to, const Bytes& more) { to.insert(to.end(), more.begin(), more.end()); }
void Add(Bytes& to, std::string_view text) { to.insert(to.end(), text.begin(), text.end()); }
Bytes Low(uint32_t value, int bytes)
{
    Bytes out;
    for (int i = 0; i < bytes; ++i) out.push_back(uint8_t(value >> (8 * i)));
    return out;
}
uint32_t Get(const Bytes& data, size_t at, int bytes)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= uint32_t(data.at(at + size_t(i))) << (8 * i);
    return value;
}
bool Has(const Bytes& data, const Bytes& part) { return !std::ranges::search(data, part).empty(); }
bool Has(const Bytes& data, std::string_view text) { return Has(data, Bytes(text.begin(), text.end())); }

// Numbers in as few bits as they need, the way Flash writes a place
struct Bits {
    Bytes data;
    int used = 8;
    void Put(int32_t value, int count)
    {
        for (int i = count - 1; i >= 0; --i) {
            if (used == 8) data.push_back(0), used = 0;
            data.back() |= uint8_t((uint32_t(value) >> i & 1) << (7 - used++));
        }
    }
};
Bytes At(int32_t x, int32_t y, int32_t scale = 0)  // 22 bits each: enough for all here
{
    Bits bits;
    bits.Put(scale != 0, 1);
    if (scale) bits.Put(22, 5), bits.Put(scale, 22), bits.Put(scale, 22);
    bits.Put(0, 1), bits.Put(22, 5), bits.Put(x, 22), bits.Put(y, 22);
    return bits.data;
}
Bytes BoxOf(int32_t left, int32_t right, int32_t top, int32_t bottom)
{
    Bits bits;
    bits.Put(16, 5);
    for (const int32_t side : {left, right, top, bottom}) bits.Put(side, 16);
    return bits.data;
}

Bytes Tag(uint32_t kind, const Bytes& body, bool is_long = false)
{
    Bytes out = Low(kind << 6 | (is_long || body.size() >= 63 ? 63 : uint32_t(body.size())), 2);
    if (is_long || body.size() >= 63) Add(out, Low(uint32_t(body.size()), 4));
    Add(out, body);
    return out;
}
Bytes Picture(uint16_t number, uint16_t width, uint16_t height, std::string_view file)
{
    Bytes body = Low(number, 4);
    Add(body, Low(14, 2)), Add(body, Low(width, 2)), Add(body, Low(height, 2)), Add(body, Bytes{0, uint8_t(file.size())}), Add(body, file);
    return Tag(1009, body);
}
Bytes Place(uint16_t depth, uint16_t what, const Bytes& at, std::string_view name = {})
{
    Bytes body{uint8_t(name.empty() ? 6 : 0x26)};
    Add(body, Low(depth, 2)), Add(body, Low(what, 2)), Add(body, at);
    if (!name.empty()) Add(body, name), body.push_back(0);
    return Tag(26, body, !name.empty());
}
Bytes Clip(uint16_t number, const std::vector<Bytes>& parts)
{
    Bytes body = Low(number, 2);
    Add(body, Low(1, 2));
    for (const Bytes& part : parts) Add(body, part);
    Add(body, Bytes{0x40, 0, 0, 0});
    return Tag(39, body);
}

const Bytes kSteps = {0x96, 2, 0, 8, 0, 0x17, 0};  // some steps of the start button, which have to stay

// A title screen: the logo 0x31 with its marks in clip 0x38, the plate 0x4A in clip 0x4B, the start button's clip 0x60.
Bytes Title(std::string_view mark = "tm")
{
    Bytes file{'G', 'F', 'X', 10, 0, 0, 0, 0, 0x08, 0, 24, 0, 1, 0};
    Add(file, Tag(71, [] { Bytes body; Add(body, "font.swf"); Add(body, Bytes{0, 1, 0, 1, 0, 0x63, 0, '$', 'L', 0}); return body; }()));
    Add(file, Picture(0x30, 583, 289, kTitleLogo));
    Bytes logo = Low(0x31, 2);
    Add(logo, BoxOf(-5830, 5830, -2890, 2890)), Add(logo, Bytes{1, 0x41, 0x30, 0}), Add(logo, At(-5830, -2890, 20 << 16));
    Add(logo, Bytes{0, 0x10, 0});
    Add(file, Tag(2, logo));
    Add(file, Clip(0x38, {Place(1, 0x31, At(0, 0)), Place(2, 0x34, At(4060, -320), mark), Place(4, 0x37, At(4080, -360), "r")}));
    Add(file, Picture(0x48, 318, 95, kTitleWords)), Add(file, Picture(0x49, 379, 159, kTitlePlate));
    Bytes plate = Low(0x4A, 2);
    Add(plate, BoxOf(-3790, 3790, -1590, 1590)), Add(plate, Bytes{2, 0x41, 0xFF, 0xFF}), Add(plate, At(0, 0, 20 << 16));
    Add(plate, Bytes{0x41, 0x49, 0}), Add(plate, At(-3790, -1590, 20 << 16)), Add(plate, Bytes{0, 0x20, 0x80, 1, 0x41, 0x48, 0});
    Add(plate, At(-3180, -950, 20 << 16)), Add(plate, Bytes{0, 0x10, 0});
    Add(file, Tag(22, plate));
    Add(file, Clip(0x4B, {Place(2, 0x4A, At(0, 0))}));
    Add(file, Clip(0x60, {Tag(12, kSteps, true), Place(1, 0x54, At(70, 0), "mc1"), Place(3, 0x5F, At(0, 0), "mc2")}));
    Add(file, Bytes{0x40, 0, 0, 0});
    const Bytes size = Low(uint32_t(file.size()), 4);
    std::copy(size.begin(), size.end(), file.begin() + 4);
    return file;
}

struct Part {
    uint32_t kind;
    Bytes body;
};
// The parts of a file or of a clip; none when they don't fit.
std::vector<Part> Parts(const Bytes& data, size_t at)
{
    std::vector<Part> parts;
    while (at + 2 <= data.size()) {
        const uint32_t head = Get(data, at, 2);
        const bool is_long = (head & 63) == 63;
        const size_t body = at + (is_long ? 6 : 2), size = is_long ? Get(data, at + 2, 4) : head & 63;
        if (body + size > data.size()) return {};
        parts.push_back({head >> 6, Bytes(data.begin() + std::ptrdiff_t(body), data.begin() + std::ptrdiff_t(body + size))});
        at = body + size;
        if (head >> 6 == 0) break;
    }
    return at == data.size() ? parts : std::vector<Part>{};
}
// The clip with that number: what is on its stage
std::vector<Part> ClipIn(const std::vector<Part>& parts, uint16_t number)
{
    for (const Part& part : parts)
        if (part.kind == 39 && Get(part.body, 0, 2) == number) return Parts(part.body, 4);
    return {};
}
struct Seen {
    uint16_t depth, what;
    int32_t scale, x, y;
    std::string name;
};
Seen Read(const Part& place)
{
    const Bytes& body = place.body;
    Seen seen{uint16_t(Get(body, 1, 2)), uint16_t(Get(body, 3, 2)), 65536, 0, 0, {}};
    size_t bit = 40;
    const auto take = [&](int count) {
        int64_t value = 0;
        for (int i = 0; i < count; ++i, ++bit) value = value << 1 | (body.at(bit / 8) >> (7 - bit % 8) & 1);
        return count && value >> (count - 1) ? int32_t(value - (int64_t(1) << count)) : int32_t(value);
    };
    if (take(1)) {
        const int bits = take(5) & 31;
        seen.scale = take(bits), take(bits);
    }
    take(1);
    const int bits = take(5) & 31;
    seen.x = take(bits), seen.y = take(bits);
    if (body[0] & 0x20) seen.name = reinterpret_cast<const char*>(body.data()) + (bit + 7) / 8;
    return seen;
}

const TitleLook kLook = {.logo = {55050, 14, 572}, .name = {1024, 512, 918, 478, {21845, -3056, -3383}}, .name_behind = true,
                         .online = {1024, 256, 723, 192, {21845, -2406, -528}}, .words = {39322, -3236, 722}, .words_first_row = 79,
                         .words_end_row = 120, .start_shift = -200, .logo_picture = 0, .words_picture = 0};

// Deflate's way of keeping bytes as they are: what a zip would have for a file that doesn't pack
Bytes Kept(const Bytes& data)
{
    Bytes out{1, uint8_t(data.size()), uint8_t(data.size() >> 8), uint8_t(~data.size()), uint8_t(~data.size() >> 8)};
    Add(out, data);
    return out;
}
uint32_t Crc(const Bytes& data)
{
    uint32_t crc = ~0u;
    for (const uint8_t byte : data) {
        crc ^= byte;
        for (int i = 0; i < 8; ++i) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0);
    }
    return ~crc;
}
Bytes Dds(uint32_t width, uint32_t height)
{
    Bytes file{'D', 'D', 'S', ' '};
    file.resize(128 + 64);
    file[12] = uint8_t(height), file[13] = uint8_t(height >> 8), file[16] = uint8_t(width), file[17] = uint8_t(width >> 8);
    return file;
}
Bytes ReadFile(const char* path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

int main(int count, char** words)
{
    const char* why = nullptr;
    {  // the Flash file
        const Bytes before = Title();
        CHECK(!Parts(before, 14).empty());
        const auto title = TitleWithName(before, kLook, 512, 128, why);
        CHECK(title.has_value());
        if (title) {
            const Bytes& after = title->flash;
            CHECK(Get(after, 4, 4) == after.size());
            const auto parts = Parts(after, 14);
            CHECK(parts.size() == Parts(before, 14).size() + 5);  // two pictures and three shapes of ours
            // 0x63 was the highest number in use, so ours are 0x64 to 0x68
            CHECK(title->name_file == "startscreen_I64.dds" && title->online_file == "startscreen_I66.dds");
            CHECK(Has(after, title->name_file) && Has(after, title->online_file));

            const auto logo = ClipIn(parts, 0x38);  // ULTRA under the logo, the logo smaller, its marks still beside it
            CHECK(logo.size() == 6);
            if (logo.size() == 6) {
                const Seen name = Read(logo[0]), game = Read(logo[1]), tm = Read(logo[2]), r = Read(logo[3]);
                CHECK(name.what == 0x65 && name.depth == 1 && name.scale == 21845 && name.x == -3056 && name.y == -3383);
                CHECK(game.what == 0x31 && game.depth == 2 && game.scale == 55050 && game.x == 14 && game.y == 572);
                CHECK(tm.what == 0x34 && tm.name == "tm" && tm.scale == 55050 && tm.x == 14 + 3410 && tm.y == 572 - 269);
                CHECK(r.what == 0x37 && r.name == "r" && r.scale == 55050 && r.x == 14 + 3427 && r.y == 572 - 302);
                CHECK(logo[4].kind == 1 && logo[5].kind == 0);
            }
            const auto plate = ClipIn(parts, 0x4B);  // the plate, ONLINE, and the game's own words
            CHECK(plate.size() == 5);
            if (plate.size() == 5) {
                const Seen under = Read(plate[0]), online = Read(plate[1]), future = Read(plate[2]);
                CHECK(under.what == 0x4A && under.scale == 65536 && under.x == 0 && under.y == 0);
                CHECK(online.what == 0x67 && online.scale == 21845 && online.x == -2406 && online.y == -528);
                // Row 79 of the picture, 1580 twips down its shape, lands on y 722: 722 - 1580 * 0.6
                CHECK(future.what == 0x68 && future.scale == 39322 && future.x == -3236 && future.y == 722 - 948);
            }
            for (const Part& part : parts) {
                if (part.kind != 2 && part.kind != 22) continue;
                const uint32_t number = Get(part.body, 0, 2);
                // The plate no longer has the picture with ONLINE EDITION on it; only the shape of the words has
                CHECK(Has(part.body, Bytes{0x41, 0x48, 0}) == (number == 0x68));
                if (number == 0x4A) CHECK(part.kind == 2 && Has(part.body, Bytes{0x41, 0x49, 0}));
            }
            const auto start = ClipIn(parts, 0x60);  // the words 10 units to the left, all else as it was
            CHECK(start.size() == 5);
            if (start.size() == 5) {
                CHECK(start[0].kind == 12 && start[0].body == kSteps);
                const Seen text = Read(start[1]), button = Read(start[2]);
                CHECK(text.name == "mc1" && text.what == 0x54 && text.depth == 1 && text.x == 70 - 200 && text.y == 0);
                CHECK(button.name == "mc2" && button.what == 0x5F && button.depth == 3 && button.x == 0);
            }
        }
        TitleLook above = kLook;
        above.name_behind = false;
        const auto other = TitleWithName(before, above, 512, 128, why);
        CHECK(other.has_value());
        if (other) {
            const auto logo = ClipIn(Parts(other->flash, 14), 0x38);
            CHECK(logo.size() == 6 && Read(logo[0]).what == 0x31 && Read(logo[3]).what == 0x65);
        }

        // Anything unexpected: nothing, with a reason
        why = nullptr;
        CHECK(!TitleWithName(Title("mt"), kLook, 512, 128, why) && why);
        CHECK(!TitleWithName(before, kLook, 512, 100, why));  // the rows with the words aren't in such a picture
        Bytes cut = before;
        cut.pop_back();
        CHECK(!TitleWithName(cut, kLook, 512, 128, why));
        Bytes twice = before;
        Add(twice, Clip(0x4C, {Place(1, 0x4A, At(0, 0))}));
        Add(twice, Bytes{0, 0});
        twice[4] = uint8_t(twice.size()), twice[5] = uint8_t(twice.size() >> 8);
        CHECK(!TitleWithName(twice, kLook, 512, 128, why));
        CHECK(!TitleWithName({}, kLook, 512, 128, why));
    }
    {  // zips
        const Bytes empty{'P', 'K', 5, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        const Bytes one{1, 2, 3, 4, 5}, two{9, 8, 7};
        auto zip = AddToZip(empty, "a/one.bin", Kept(one), Crc(one), uint32_t(one.size()));
        CHECK(zip && lobby::FromZip(*zip, "a/one.bin") == one);
        if (zip) {
            CHECK(!AddToZip(*zip, "a/one.bin", Kept(two), Crc(two), uint32_t(two.size())));  // there already
            zip = AddToZip(*zip, "a/two.bin", Kept(two), Crc(two), uint32_t(two.size()));
            CHECK(zip && lobby::FromZip(*zip, "a/one.bin") == one && lobby::FromZip(*zip, "a/two.bin") == two);
            if (zip) {
                CHECK(Get(*zip, zip->size() - 12, 2) == 2 && Get(*zip, zip->size() - 14, 2) == 2);
                const auto other = colours::ReplaceInZip(*zip, "a/one.bin", two);  // the project's other zip tool still takes it
                CHECK(other && lobby::FromZip(*other, "a/one.bin") == two && lobby::FromZip(*other, "a/two.bin") == two);
            }
        }
        CHECK(!AddToZip(one, "x", Kept(one), 0, 5));

        const std::string_view text[] = {"TWFu", "TWE="};
        CHECK(FromBase64(text) == Bytes{'M', 'a', 'n', 'M', 'a'});
        CHECK(Fnv({}) == 0xCBF29CE484222325ull && Fnv(Bytes{'a'}) == 0xAF63DC4C8601EC8Cull);

        // A whole start screen zip
        const Bytes flash = Title(), logo = Dds(1024, 512), future = Dds(512, 128);
        auto start = AddToZip(empty, kTitleFlash, Kept(flash), Crc(flash), uint32_t(flash.size()));
        if (start) start = AddToZip(*start, "startscreen/" + std::string(kTitleLogo), Kept(logo), Crc(logo), uint32_t(logo.size()));
        if (start) start = AddToZip(*start, "startscreen/" + std::string(kTitleWords), Kept(future), Crc(future), uint32_t(future.size()));
        CHECK(start.has_value());
        if (start) {
            const std::string_view name_lines[] = {"AQUA+v8B", "AgMEBQ=="}, online_lines[] = {"AQMA/P8JCAc="};  // Kept(one), Kept(two)
            const TitleFile name{name_lines, 10, 5, Crc(one)}, online{online_lines, 8, 3, Crc(two)};
            const auto whole = ZipWithName(*start, kLook, name, online, why);
            CHECK(whole.has_value());
            if (whole) {
                CHECK(lobby::FromZip(*whole, "startscreen/startscreen_I64.dds") == one);
                CHECK(lobby::FromZip(*whole, "startscreen/startscreen_I66.dds") == two);
                CHECK(lobby::FromZip(*whole, "startscreen/" + std::string(kTitleLogo)) == logo);
                const auto changed = lobby::FromZip(*whole, kTitleFlash);
                CHECK(changed && *changed == TitleWithName(flash, kLook, 512, 128, why)->flash);
            }
            TitleLook known = kLook;
            known.words_picture = 1;  // measured on another picture than the one in the zip
            why = nullptr;
            CHECK(!ZipWithName(*start, known, name, online, why) && why);
            const TitleFile damaged{name_lines, 11, 5, Crc(one)};
            CHECK(!ZipWithName(*start, kLook, damaged, online, why));
        }
        CHECK(!ZipWithName(empty, kLook, {}, {}, why));
    }
    {  // our own pictures, as they are in the program
        for (const TitleFile* file : {&title_art::kNameFile, &title_art::kOnlineFile}) {
            const Bytes packed = FromBase64(file->base64);
            CHECK(packed.size() == file->packed);
            const Bytes empty{'P', 'K', 5, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
            const auto zip = AddToZip(empty, "x.dds", packed, file->crc, file->size);
            const auto dds = zip ? lobby::FromZip(*zip, "x.dds") : std::nullopt;
            CHECK(dds && dds->size() == file->size && Crc(*dds) == file->crc);
            const TitlePicture& picture = file == &title_art::kNameFile ? title_art::kLook.name : title_art::kLook.online;
            if (dds) {
                CHECK(Get(*dds, 0, 4) == 0x20534444 && Get(*dds, 16, 4) == picture.width && Get(*dds, 12, 4) == picture.height);
                CHECK(dds->size() == 128 + size_t(picture.width) * picture.height);  // DXT5: a byte for each dot
            }
            CHECK(picture.used_width <= picture.width && picture.used_height <= picture.height);
        }
        CHECK(NewNameShown());
        ShowNewName(false);
        CHECK(!NewNameShown());
    }

    if (count > 1) {  // the game's own start screen
        const Bytes zip = ReadFile(words[1]);
        why = nullptr;
        const auto whole = ZipWithNewName(zip, why);
        CHECK(whole.has_value());
        if (!whole) std::printf("the real file: %s\n", why ? why : "?");
        if (whole) {
            const auto before = lobby::FromZip(zip, kTitleFlash), after = lobby::FromZip(*whole, kTitleFlash);
            CHECK(before && after && *before != *after && Get(*after, 4, 4) == after->size());
            const size_t first = 8 + (5 + 4 * size_t((*after)[8] >> 3) + 7) / 8 + 4;
            const auto parts = Parts(*after, first);
            CHECK(parts.size() == Parts(*before, first).size() + 5);
            CHECK(ClipIn(parts, 56).size() == 6 && ClipIn(parts, 75).size() == 5);
            if (ClipIn(parts, 56).size() == 6) {
                const auto logo = ClipIn(parts, 56);
                const Seen tm = Read(logo[2]), r = Read(logo[3]);
                CHECK(Read(logo[1]).what == 49 && tm.name == "tm" && r.name == "r");
                std::printf("the real file: ULTRA is %u, the marks at %d,%d and %d,%d twips\n", Read(logo[0]).what, tm.x, tm.y, r.x, r.y);
            }
            // The game's own pictures are the same byte for byte: all that was in the zip but the Flash file
            for (const char* name : {"startscreen_I30.dds", "startscreen_I48.dds", "startscreen_I49.dds", "startscreen_I32.dds",
                                     "startscreen_I35.dds", "startscreen_I9.dds", "genericPopup.gfx", "startscreen_I51.dds"}) {
                const std::string path = std::string("startscreen/") + name;
                CHECK(lobby::FromZip(zip, path) && lobby::FromZip(zip, path) == lobby::FromZip(*whole, path));
            }
            int ours = 0;  // our two pictures are in the zip under the names that the Flash file has for them
            for (const Part& part : parts) {
                if (part.kind != 1009 || Get(part.body, 0, 4) < 0x94) continue;
                const auto dds = lobby::FromZip(*whole, "startscreen/" + std::string(part.body.begin() + 12, part.body.end()));
                CHECK(dds && (Crc(*dds) == title_art::kNameFile.crc || Crc(*dds) == title_art::kOnlineFile.crc));
                ++ours;
            }
            CHECK(ours == 2);
            // With PlayStation icons, which know the file by its length: those first, then the name
            Bytes icons = *before;
            CHECK(PickPlayStationIcons(kTitleFlash, icons));
            const auto with_icons = colours::ReplaceInZip(zip, kTitleFlash, icons);
            CHECK(with_icons && ZipWithNewName(*with_icons, why));
            CHECK(!ZipWithNewName(*whole, why));  // not twice
            if (count > 2) {
                std::ofstream out(words[2], std::ios::binary);
                out.write(reinterpret_cast<const char*>(whole->data()), std::streamsize(whole->size()));
            }
        }
    }
    if (!g_failed) std::printf("title_name_test: all passed\n");
    return g_failed ? 1 : 0;
}
