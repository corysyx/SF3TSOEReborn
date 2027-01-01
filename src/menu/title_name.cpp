#include "menu/title_name.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <initializer_list>

#include "colours/menu_row.h"
#include "lobby/game_font.h"
#include "menu/title_art.h"

namespace sf3tsoereborn::menu {
namespace {

using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;

std::atomic<bool> g_new_name{true};

// Flash's parts ("tags") by their numbers
constexpr uint32_t kEnd = 0, kShowFrame = 1, kShape = 2, kShape2 = 22, kPlace = 26, kShape3 = 32, kClip = 39, kImport = 57, kImport2 = 71;
constexpr uint32_t kPicture = 1009;             // Scaleform's own: a picture in a file of its own
constexpr uint8_t kHasClip = 2, kHasMatrix = 4, kHasName = 32;  // what a place says of itself
constexpr uint8_t kPictureFill = 0x41;          // a fill with a picture that isn't repeated
constexpr int32_t kOne = 65536, kTwips = 20;

size_t Get(View data, size_t at, int bytes)
{
    size_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= at + size_t(i) < data.size() ? size_t(data[at + size_t(i)]) << (8 * i) : 0;
    return value;
}
void Add(Bytes& to, size_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) to.push_back(uint8_t(value >> (8 * i)));
}
void Add(Bytes& to, View more) { to.insert(to.end(), more.begin(), more.end()); }
void Add(Bytes& to, std::string_view text) { to.insert(to.end(), text.begin(), text.end()); }

// Flash packs numbers into as few bits as they need, the first bit of a byte first.
struct BitsIn {
    View data;
    size_t bit = 0;
    bool ok = true;
    uint32_t Take(int count)
    {
        uint32_t value = 0;
        for (int i = 0; i < count; ++i, ++bit) {
            if (bit / 8 >= data.size()) return ok = false, 0;
            value = value << 1 | (data[bit / 8] >> (7 - bit % 8) & 1);
        }
        return value;
    }
    int32_t Signed(int count)
    {
        const uint32_t value = Take(count);
        return count && count < 32 && value >> (count - 1) ? int32_t(value) - (int32_t(1) << count) : int32_t(value);
    }
    size_t NextByte() { return bit = (bit + 7) / 8 * 8, bit / 8; }
};
struct BitsOut {
    Bytes data;
    int used = 8;  // bits of the last byte
    void Put(uint32_t value, int count)
    {
        for (int i = count - 1; i >= 0; --i) {
            if (used == 8) data.push_back(0), used = 0;
            data.back() |= uint8_t((value >> i & 1) << (7 - used++));
        }
    }
    void NextByte() { used = 8; }
};
// How many bits hold each of these numbers, with their sign
int BitsFor(std::initializer_list<int32_t> values)
{
    int count = 0;
    for (const int32_t value : values)
        for (int n = 1; n <= 32; ++n)
            if (n == 32 || (value >= -(int32_t(1) << (n - 1)) && value < int32_t(1) << (n - 1))) {
                count = std::max(count, n);
                break;
            }
    return count;
}

// Where and how large: Flash's matrix without turning, which nothing here needs.
struct Matrix {
    int32_t across = kOne, down = kOne, x = 0, y = 0;
};
std::optional<Matrix> ReadMatrix(BitsIn& in)
{
    Matrix matrix;
    if (in.Take(1)) {
        const int bits = int(in.Take(5));
        matrix.across = in.Signed(bits), matrix.down = in.Signed(bits);
    }
    if (in.Take(1)) return {};  // turned
    const int bits = int(in.Take(5));
    matrix.x = in.Signed(bits), matrix.y = in.Signed(bits);
    in.NextByte();
    return in.ok ? std::optional(matrix) : std::nullopt;
}
void Write(BitsOut& out, const Matrix& matrix)
{
    const bool scaled = matrix.across != kOne || matrix.down != kOne;
    out.Put(scaled, 1);
    if (scaled) {
        const int bits = BitsFor({matrix.across, matrix.down});
        out.Put(uint32_t(bits), 5), out.Put(uint32_t(matrix.across), bits), out.Put(uint32_t(matrix.down), bits);
    }
    out.Put(0, 1);
    const int bits = matrix.x || matrix.y ? BitsFor({matrix.x, matrix.y}) : 0;
    out.Put(uint32_t(bits), 5), out.Put(uint32_t(matrix.x), bits), out.Put(uint32_t(matrix.y), bits);
    out.NextByte();
}

struct Tag {
    uint32_t kind = 0;
    size_t at = 0, body = 0, size = 0;  // where it starts, where what it holds starts, and how long that is
};
// The parts from `at` up to `end`, which the last of them has to reach exactly. Nothing when they don't fit.
std::optional<std::vector<Tag>> TagsIn(View flash, size_t at, size_t end)
{
    std::vector<Tag> tags;
    while (at + 2 <= end) {
        const size_t head = Get(flash, at, 2);
        const bool is_long = (head & 63) == 63;
        const size_t body = at + (is_long ? 6 : 2), size = is_long ? Get(flash, at + 2, 4) : head & 63;
        if (body > end || size > end - body) return {};
        tags.push_back({uint32_t(head >> 6), at, body, size});
        at = body + size;
        if (head >> 6 == kEnd) break;
    }
    if (tags.empty() || tags.back().kind != kEnd || at != end) return {};
    return tags;
}
Bytes TagOf(uint32_t kind, View body)
{
    Bytes tag;
    Add(tag, kind << 6 | std::min<size_t>(body.size(), 63), 2);
    if (body.size() >= 63) Add(tag, body.size(), 4);
    Add(tag, body);
    return tag;
}

// Something put on the stage of a clip: only the plain kind, which is all that the clips here have.
struct Placed {
    uint16_t depth = 0, what = 0;
    Matrix matrix;
    std::string name;
};
std::optional<Placed> ReadPlace(View flash, const Tag& tag)
{
    const View body = flash.subspan(tag.body, tag.size);
    if (tag.kind != kPlace || body.size() < 6 || (body[0] & ~kHasName) != (kHasClip | kHasMatrix)) return {};
    Placed placed{uint16_t(Get(body, 1, 2)), uint16_t(Get(body, 3, 2)), {}, {}};
    BitsIn in{body.subspan(5)};
    const auto matrix = ReadMatrix(in);
    if (!matrix) return {};
    placed.matrix = *matrix;
    size_t at = 5 + in.bit / 8;
    if (body[0] & kHasName) {
        const auto end = std::find(body.begin() + std::ptrdiff_t(at), body.end(), uint8_t(0));
        if (end == body.end()) return {};
        placed.name.assign(body.begin() + std::ptrdiff_t(at), end);
        at += placed.name.size() + 1;
    }
    return at == body.size() ? std::optional(placed) : std::nullopt;
}
Bytes PlaceTag(const Placed& placed)
{
    Bytes body{uint8_t(kHasClip | kHasMatrix | (placed.name.empty() ? 0 : kHasName))};
    Add(body, placed.depth, 2), Add(body, placed.what, 2);
    BitsOut matrix;
    Write(matrix, placed.matrix);
    Add(body, matrix.data);
    if (!placed.name.empty()) Add(body, placed.name), body.push_back(0);
    return TagOf(kPlace, body);
}
// A clip of one frame with these on its stage, the first one lowest.
Bytes ClipOf(uint16_t number, std::initializer_list<Placed> stage)
{
    Bytes body;
    Add(body, number, 2), Add(body, 1, 2);
    uint16_t depth = 0;
    for (Placed placed : stage) {
        placed.depth = ++depth;
        Add(body, PlaceTag(placed));
    }
    Add(body, TagOf(kShowFrame, {})), Add(body, TagOf(kEnd, {}));
    return TagOf(kClip, body);
}

// The game's own note of a picture's file: its number, what kind of file, how large it counts on the stage, its name.
struct Picture {
    uint16_t number = 0, kind = 0, width = 0, height = 0;
    std::string file;
};
std::optional<Picture> ReadPicture(View flash, const Tag& tag)
{
    const size_t at = tag.body;
    if (tag.size < 12 || Get(flash, at, 4) >= 0xFFFF) return {};
    const size_t name = at + 11 + flash[at + 10], length = name <= at + tag.size ? flash[name] : 0;
    if (name + 1 + length != at + tag.size) return {};
    return Picture{uint16_t(Get(flash, at, 2)), uint16_t(Get(flash, at + 4, 2)), uint16_t(Get(flash, at + 6, 2)), uint16_t(Get(flash, at + 8, 2)),
                   std::string(flash.begin() + std::ptrdiff_t(name + 1), flash.begin() + std::ptrdiff_t(name + 1 + length))};
}
Bytes PictureTag(const Picture& picture)
{
    Bytes body;
    Add(body, picture.number, 4), Add(body, picture.kind, 2), Add(body, picture.width, 2), Add(body, picture.height, 2);
    body.push_back(0), body.push_back(uint8_t(picture.file.size()));
    Add(body, picture.file);
    return TagOf(kPicture, body);
}

struct Box {
    int32_t left, right, top, bottom;  // twips
};
// A rectangle filled with a picture, as Flash itself writes one. `fill` says where the picture's first dot is and how large its dots are.
Bytes PictureShape(uint16_t number, const Box& box, uint16_t picture, const Matrix& fill)
{
    Bytes body;
    Add(body, number, 2);
    BitsOut out;
    int bits = BitsFor({box.left, box.right, box.top, box.bottom});
    out.Put(uint32_t(bits), 5);
    for (const int32_t side : {box.left, box.right, box.top, box.bottom}) out.Put(uint32_t(side), bits);
    out.NextByte();
    out.Put(1, 8);  // one fill
    out.Put(kPictureFill, 8), out.Put(picture & 255u, 8), out.Put(picture >> 8, 8);
    Write(out, fill);
    out.Put(0, 8);             // no lines
    out.Put(1, 4), out.Put(0, 4);  // a bit to name the fill, none for lines
    // Go to the top left, with the fill on the right-hand side of the way; then round, clockwise.
    bits = BitsFor({box.left, box.top});
    out.Put(0b000101, 6), out.Put(uint32_t(bits), 5), out.Put(uint32_t(box.left), bits), out.Put(uint32_t(box.top), bits), out.Put(1, 1);
    const int32_t width = box.right - box.left, height = box.bottom - box.top;
    const auto line = [&](int32_t by, bool down) {
        const int count = std::max(2, BitsFor({by}));
        out.Put(0b11, 2), out.Put(uint32_t(count - 2), 4), out.Put(0, 1), out.Put(down, 1), out.Put(uint32_t(by), count);
    };
    line(width, false), line(height, true), line(-width, false), line(-height, true);
    out.Put(0, 6);
    Add(body, out.data);
    return TagOf(kShape, body);
}

// Whether a shape is filled with that picture
bool Uses(View flash, const Tag& tag, uint16_t picture)
{
    const uint8_t fill[] = {kPictureFill, uint8_t(picture), uint8_t(picture >> 8)};
    const auto body = flash.subspan(tag.body, tag.size);
    return !std::ranges::search(body, fill).empty();
}
// A shape's box, and where it puts that picture: it has to be one of the fills that the shape starts with.
struct Filled {
    Box box;
    Matrix fill;
};
std::optional<Filled> ReadShape(View flash, const Tag& tag, uint16_t picture)
{
    const View body = flash.subspan(tag.body, tag.size);
    BitsIn in{body.subspan(2)};
    const int bits = int(in.Take(5));
    Filled filled{};
    filled.box.left = in.Signed(bits), filled.box.right = in.Signed(bits), filled.box.top = in.Signed(bits), filled.box.bottom = in.Signed(bits);
    size_t at = 2 + in.NextByte();
    if (!in.ok || at >= body.size() || body[at] == 0xFF) return {};
    for (size_t left = body[at++]; left; --left) {
        if (at + 3 > body.size() || (body[at] & 0xFC) != 0x40) return {};  // only pictures
        const uint16_t number = uint16_t(Get(body, at + 1, 2));
        BitsIn matrix{body.subspan(at + 3)};
        const auto fill = ReadMatrix(matrix);
        if (!fill) return {};
        at += 3 + matrix.bit / 8;
        if (number == picture) return filled.fill = *fill, filled;
    }
    return {};
}

std::string Hex(uint32_t value)
{
    std::string text;
    for (; value; value >>= 4) text.insert(text.begin(), "0123456789ABCDEF"[value & 15]);
    return text;
}

int32_t Scaled(int32_t value, int32_t scale) { return int32_t((int64_t(value) * scale + kOne / 2) >> 16); }

}  // namespace

void ShowNewName(bool on) { g_new_name = on; }
bool NewNameShown() { return g_new_name; }

uint64_t Fnv(View data)
{
    uint64_t hash = 0xCBF29CE484222325ull;
    for (const uint8_t byte : data) hash = (hash ^ byte) * 0x100000001B3ull;
    return hash;
}

Bytes FromBase64(std::span<const std::string_view> lines)
{
    Bytes out;
    uint32_t held = 0;
    int bits = 0;
    for (const std::string_view line : lines)
        for (const char c : line) {
            const int value = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 :
                              c == '+' ? 62 : c == '/' ? 63 : -1;
            if (value < 0) continue;  // the = at the end
            held = held << 6 | uint32_t(value), bits += 6;
            if (bits >= 8) out.push_back(uint8_t(held >> (bits -= 8)));
        }
    return out;
}

std::optional<NewTitle> TitleWithName(View flash, const TitleLook& look, uint32_t words_width, uint32_t words_height, const char*& why)
{
    const auto no = [&](const char* reason) { return why = reason, std::nullopt; };
    if (flash.size() < 32 || flash[0] != 'G' || flash[1] != 'F' || flash[2] != 'X' || Get(flash, 4, 4) != flash.size()) return no("not a Flash file");
    const size_t first = 8 + (5 + 4 * size_t(flash[8] >> 3) + 7) / 8 + 4;
    const auto tags = TagsIn(flash, first, flash.size());
    if (!tags) return no("its parts don't fit");

    // The three pictures, and the highest number in use: ours come after it.
    Picture logo, words, plate;
    uint32_t last = 0;
    for (const Tag& tag : *tags) {
        static constexpr uint32_t kNumbered[] = {2, 6, 7, 10, 11, 14, 20, 21, 22, 32, 33, 34, 35, 36, 37, 39, 46, 48, 60, 75, 83, 84, 87, 91};
        if (std::ranges::find(kNumbered, tag.kind) != std::end(kNumbered) || (tag.kind > 1000 && tag.kind <= kPicture))
            last = std::max<uint32_t>(last, uint32_t(Get(flash, tag.body, 2)));
        if (tag.kind == kImport || tag.kind == kImport2) {  // where from, then a number and a name for each
            const auto stop = flash.begin() + std::ptrdiff_t(tag.body + tag.size);
            const auto after = [&](size_t at) { return size_t(std::find(flash.begin() + std::ptrdiff_t(at), stop, uint8_t(0)) - flash.begin()) + 1; };
            size_t at = after(tag.body) + (tag.kind == kImport2 ? 2 : 0);
            for (size_t left = Get(flash, at, 2), each = at + 2; left && each + 2 < tag.body + tag.size; --left, each = after(each + 2))
                last = std::max<uint32_t>(last, uint32_t(Get(flash, each, 2)));
        }
        if (tag.kind != kPicture) continue;
        const auto picture = ReadPicture(flash, tag);
        if (!picture) return no("a picture's note isn't as expected");
        for (const auto& [name, which] : {std::pair{kTitleLogo, &logo}, std::pair{kTitleWords, &words}, std::pair{kTitlePlate, &plate}})
            if (picture->file == name) {
                if (which->number) return no("a picture is there twice");
                *which = *picture;
            }
    }
    if (!logo.number || !words.number || !plate.number || !words.width || !words.height) return no("the logo's pictures aren't there");
    if (last + 5 >= 0xFFFF) return no("no numbers are free");
    if (look.words_first_row < 0 || look.words_first_row >= look.words_end_row || uint32_t(look.words_end_row) > words_height || !words_width ||
        words_width > 8192)
        return no("the picture with the words has another size");

    // The shapes that show them, and the clips that hold those shapes.
    const Tag *logo_shape = nullptr, *plate_shape = nullptr, *logo_clip = nullptr, *plate_clip = nullptr, *start_clip = nullptr;
    for (const Tag& tag : *tags) {
        if (tag.kind != kShape && tag.kind != kShape2 && tag.kind != kShape3) continue;
        if (Uses(flash, tag, logo.number)) {
            if (logo_shape) return no("the logo is there twice");
            logo_shape = &tag;
        }
        if (Uses(flash, tag, plate.number) && Uses(flash, tag, words.number)) {
            if (plate_shape) return no("the plate is there twice");
            plate_shape = &tag;
        }
    }
    if (!logo_shape || !plate_shape || logo_shape == plate_shape) return no("the logo's shapes aren't there");
    const uint16_t logo_number = uint16_t(Get(flash, logo_shape->body, 2)), plate_number = uint16_t(Get(flash, plate_shape->body, 2));
    const auto plate_was = ReadShape(flash, *plate_shape, plate.number);
    if (!plate_was) return no("the plate's shape isn't as expected");

    Placed logo_was, tm, r, plate_put;
    std::vector<Tag> start_parts;
    size_t start_place = 0;
    for (const Tag& tag : *tags) {
        if (tag.kind != kClip || tag.size < 4) continue;
        const auto parts = TagsIn(flash, tag.body + 4, tag.body + tag.size);
        if (!parts) return no("a clip's parts don't fit");
        std::vector<Placed> stage;
        std::vector<size_t> places;
        bool plain = Get(flash, tag.body + 2, 2) == 1;  // one frame, and nothing but plain places
        for (size_t i = 0; i < parts->size(); ++i) {
            const Tag& part = (*parts)[i];
            if (const auto placed = ReadPlace(flash, part)) stage.push_back(*placed), places.push_back(i);
            else if (part.kind != kShowFrame && part.kind != kEnd) plain = false;
        }
        const auto named = [&](std::string_view name) { return std::ranges::find(stage, name, &Placed::name); };
        if (std::ranges::find(stage, logo_number, &Placed::what) != stage.end()) {
            const Matrix& put = stage[0].matrix;
            if (logo_clip || !plain || stage.size() != 3 || stage[0].what != logo_number || stage[1].name != "tm" || stage[2].name != "r" ||
                put.across != kOne || put.down != kOne || put.x || put.y)
                return no("the logo's clip isn't as expected");
            logo_clip = &tag, logo_was = stage[0], tm = stage[1], r = stage[2];
        } else if (std::ranges::find(stage, plate_number, &Placed::what) != stage.end()) {
            if (plate_clip || !plain || stage.size() != 1) return no("the plate's clip isn't as expected");
            plate_clip = &tag, plate_put = stage[0];
        } else if (named("mc1") != stage.end() && named("mc2") != stage.end()) {
            if (start_clip) return no("the start button is there twice");
            start_clip = &tag, start_parts = *parts, start_place = places[size_t(named("mc1") - stage.begin())];
        }
    }
    if (!logo_clip || !plate_clip || !start_clip) return no("the logo's clips aren't there");
    if (!(plate_shape < plate_clip)) return no("the plate's clip comes before its shape");

    // Our parts. Our pictures count one stage dot for each of theirs, so a shape is as many twips as the picture has dots times 20.
    const uint16_t name_picture = uint16_t(last + 1), name_shape = uint16_t(last + 2), online_picture = uint16_t(last + 3),
                   online_shape = uint16_t(last + 4), words_shape = uint16_t(last + 5);
    NewTitle title;
    title.name_file = "startscreen_I" + Hex(name_picture) + ".dds", title.online_file = "startscreen_I" + Hex(online_picture) + ".dds";
    const auto ours = [&](uint16_t picture, uint16_t shape, const std::string& file, const TitlePicture& art) {
        Bytes both = PictureTag({picture, logo.kind, art.width, art.height, file});
        Add(both, PictureShape(shape, {0, art.used_width * kTwips, 0, art.used_height * kTwips}, picture, {kTwips * kOne, kTwips * kOne, 0, 0}));
        return both;
    };
    const auto put = [](uint16_t what, const TitlePlace& place) { return Placed{0, what, {place.scale, place.scale, place.x, place.y}, {}}; };
    // The game counts the words' picture smaller than it is, so one of its dots isn't one stage dot: the fill makes up for that.
    const int64_t dot = int64_t(kTwips) * kOne;
    const Matrix words_fill{int32_t(dot * words_width / words.width), int32_t(dot * words_height / words.height), 0, 0};
    const Box words_box{0, int32_t(words_width) * kTwips, look.words_first_row * kTwips, look.words_end_row * kTwips};
    TitlePlace words_place = look.words;
    words_place.y -= Scaled(words_box.top, look.words.scale);  // the first row kept, not the picture's first, goes to y

    // The marks beside the logo stay at their places on it.
    const auto mark = [&](Placed placed) {
        placed.matrix = {look.logo.scale, look.logo.scale, look.logo.x + Scaled(placed.matrix.x, look.logo.scale),
                         look.logo.y + Scaled(placed.matrix.y, look.logo.scale)};
        return placed;
    };
    const Placed name = put(name_shape, look.name.place), game_logo = put(logo_number, look.logo);

    Bytes& out = title.flash;
    out.reserve(flash.size() + 512);
    Add(out, flash.first(first));
    for (const Tag& tag : *tags) {
        const View whole = flash.subspan(tag.at, tag.body + tag.size - tag.at);
        if (&tag == logo_clip) {
            Add(out, ours(name_picture, name_shape, title.name_file, look.name));
            const uint16_t number = uint16_t(Get(flash, tag.body, 2));
            Add(out, look.name_behind ? ClipOf(number, {name, game_logo, mark(tm), mark(r)}) : ClipOf(number, {game_logo, mark(tm), mark(r), name}));
        } else if (&tag == plate_shape) {  // the plate alone, without ONLINE EDITION on it
            Add(out, PictureShape(plate_number, plate_was->box, plate.number, plate_was->fill));
            Add(out, ours(online_picture, online_shape, title.online_file, look.online));
            Add(out, PictureShape(words_shape, words_box, words.number, words_fill));
        } else if (&tag == plate_clip) {
            plate_put.name.clear();
            Add(out, ClipOf(uint16_t(Get(flash, tag.body, 2)), {plate_put, put(online_shape, look.online.place), put(words_shape, words_place)}));
        } else if (&tag == start_clip) {
            Bytes body(flash.begin() + std::ptrdiff_t(tag.body), flash.begin() + std::ptrdiff_t(tag.body + 4));
            for (size_t i = 0; i < start_parts.size(); ++i) {
                const Tag& part = start_parts[i];
                if (i == start_place) {
                    Placed text = *ReadPlace(flash, part);
                    text.matrix.x += look.start_shift;
                    Add(body, PlaceTag(text));
                } else {
                    Add(body, flash.subspan(part.at, part.body + part.size - part.at));
                }
            }
            Add(out, TagOf(kClip, body));
        } else {
            Add(out, whole);
        }
    }
    for (int i = 0; i < 4; ++i) out[4 + size_t(i)] = uint8_t(out.size() >> (8 * i));
    return title;
}

std::optional<Bytes> AddToZip(View zip, std::string_view name, View packed, uint32_t crc, uint32_t size)
{
    constexpr size_t kEndSize = 22;
    if (zip.size() < kEndSize || Get(zip, zip.size() - kEndSize, 4) != 0x06054B50 || name.empty() || name.size() > 0xFFFF) return {};
    const size_t end = zip.size() - kEndSize, count = Get(zip, end + 10, 2), list = Get(zip, end + 16, 4), list_size = Get(zip, end + 12, 4);
    if (list > end || list_size != end - list || count == 0xFFFF || Get(zip, end + 8, 2) != count) return {};
    size_t files = 0;
    for (size_t at = list; at + 46 <= end && Get(zip, at, 4) == 0x02014B50; ++files) {
        const size_t length = Get(zip, at + 28, 2);
        const bool same = length == name.size() && at + 46 + length <= end;
        if (same && std::equal(name.begin(), name.end(), zip.begin() + std::ptrdiff_t(at + 46))) return {};
        at += 46 + length + Get(zip, at + 30, 2) + Get(zip, at + 32, 2);
    }
    if (files != count) return {};

    // The same numbers twice: in front of the file, and in the list at the end.
    const auto describe = [&](Bytes& to) {
        Add(to, 20, 2), Add(to, 0, 2), Add(to, 8, 2);  // the zip version it needs, no extras, deflated
        Add(to, 0, 2), Add(to, 0x21, 2);               // no time; the first day a zip can name
        Add(to, crc, 4), Add(to, packed.size(), 4), Add(to, size, 4), Add(to, name.size(), 2), Add(to, 0, 2);
    };
    Bytes out(zip.begin(), zip.begin() + std::ptrdiff_t(list));
    Add(out, 0x04034B50, 4), describe(out), Add(out, name), Add(out, packed);
    const size_t new_list = out.size();
    Add(out, zip.subspan(list, list_size));
    Add(out, 0x02014B50, 4), Add(out, 20, 2), describe(out);
    Add(out, 0, 2), Add(out, 0, 2), Add(out, 0, 2), Add(out, 0, 4), Add(out, list, 4), Add(out, name);  // no note, first disk, nothing special
    const size_t new_size = out.size() - new_list;
    Add(out, zip.subspan(end));
    const size_t new_end = out.size() - kEndSize;
    for (const size_t at : {new_end + 8, new_end + 10})
        for (int i = 0; i < 2; ++i) out[at + size_t(i)] = uint8_t((count + 1) >> (8 * i));
    for (size_t i = 0; i < 4; ++i) out[new_end + 12 + i] = uint8_t(new_size >> (8 * i)), out[new_end + 16 + i] = uint8_t(new_list >> (8 * i));
    return out;
}

std::optional<Bytes> ZipWithName(View zip, const TitleLook& look, const TitleFile& name, const TitleFile& online, const char*& why)
{
    const auto no = [&](const char* reason) { return why = reason, std::nullopt; };
    const std::string folder(kTitleFlash.substr(0, kTitleFlash.find('/') + 1));
    const auto flash = lobby::FromZip(zip, kTitleFlash);
    const auto logo = lobby::FromZip(zip, folder + std::string(kTitleLogo)), words = lobby::FromZip(zip, folder + std::string(kTitleWords));
    if (!flash || !logo || !words) return no("a file is missing");
    // The places were measured on these two pictures: on others the words could be cut through.
    if ((look.logo_picture && Fnv(*logo) != look.logo_picture) || (look.words_picture && Fnv(*words) != look.words_picture))
        return no("the logo's pictures are other ones");
    if (words->size() < 128 || Get(*words, 0, 4) != 0x20534444) return no("the picture with the words isn't a DDS file");
    const auto title = TitleWithName(*flash, look, uint32_t(Get(*words, 16, 4)), uint32_t(Get(*words, 12, 4)), why);
    if (!title) return {};
    auto whole = colours::ReplaceInZip(zip, kTitleFlash, title->flash);
    for (const auto& [file, art] : {std::pair{&title->name_file, &name}, std::pair{&title->online_file, &online}}) {
        const Bytes packed = FromBase64(art->base64);
        if (packed.size() != art->packed) return no("our own picture is damaged");
        if (whole) whole = AddToZip(*whole, folder + *file, packed, art->crc, art->size);
    }
    if (!whole) return no("the zip isn't as expected");
    return whole;
}

std::optional<Bytes> ZipWithNewName(View zip, const char*& why)
{
    return ZipWithName(zip, title_art::kLook, title_art::kNameFile, title_art::kOnlineFile, why);
}

}  // namespace sf3tsoereborn::menu
