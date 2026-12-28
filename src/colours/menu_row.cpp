#include "colours/menu_row.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <utility>

#include "lobby/game_font.h"

namespace sf3tsoereborn::colours {
namespace {

using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;

uint32_t Get(View data, size_t at, int bytes)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= at + size_t(i) < data.size() ? uint32_t(data[at + size_t(i)]) << (8 * i) : 0;
    return value;
}
void Set(Bytes& data, size_t at, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) data[at + size_t(i)] = uint8_t(value >> (8 * i));
}
void Put(Bytes& data, uint32_t value, int bytes)
{
    data.resize(data.size() + size_t(bytes));
    Set(data, data.size() - size_t(bytes), value, bytes);
}

// Flash's instructions, as far as the row needs them.
class Code {
public:
    enum Step : uint8_t {
        kSubtract = 0x0B, kNot = 0x12, kPop = 0x17, kGetVariable = 0x1C, kSetVariable = 0x1D, kCallFunction = 0x3D, kReturn = 0x3E,
        kNewArray = 0x42, kLess = 0x48, kEquals = 0x49, kCallMethod = 0x52,
    };
    Code& Do(std::initializer_list<Step> steps)
    {
        bytes.insert(bytes.end(), steps.begin(), steps.end());
        return *this;
    }
    Code& Push(std::string_view text)
    {
        bytes.push_back(0x96);
        Put(bytes, uint32_t(text.size() + 2), 2);
        bytes.push_back(0);
        bytes.insert(bytes.end(), text.begin(), text.end());
        bytes.push_back(0);
        return *this;
    }
    Code& Push(int number)
    {
        bytes.push_back(0x96);
        Put(bytes, 5, 2);
        bytes.push_back(7);
        Put(bytes, uint32_t(number), 4);
        return *this;
    }
    Code& PushVariable(std::string_view name) { return Push(name).Do({kGetVariable}); }
    // Goes past `rest` when the value on top is true.
    Code& SkipIf(const Code& rest)
    {
        bytes.push_back(0x9D);
        Put(bytes, 2, 2);
        Put(bytes, uint32_t(rest.bytes.size()), 2);
        return Add(rest);
    }
    Code& Function(std::string_view name, std::string_view parameter, const Code& body)
    {
        bytes.push_back(0x9B);
        Put(bytes, uint32_t(name.size() + 1 + 2 + parameter.size() + 1 + 2), 2);
        bytes.insert(bytes.end(), name.begin(), name.end());
        bytes.push_back(0);
        Put(bytes, 1, 2);
        bytes.insert(bytes.end(), parameter.begin(), parameter.end());
        bytes.push_back(0);
        Put(bytes, uint32_t(body.bytes.size()), 2);
        return Add(body);
    }
    Code& Add(const Code& more)
    {
        bytes.insert(bytes.end(), more.bytes.begin(), more.bytes.end());
        return *this;
    }
    Bytes bytes;
};

// The menu's list of rows, with ours in places 5 and 6, and its "row number was picked" function, which now knows those places. A word
// with % comes from the game's lists of words. The last row of a list is the one at the top.
Bytes RowCode()
{
    constexpr int kPlace = 5;
    using enum Code::Step;
    Code code;
    const auto rows = [&](std::string_view list, std::initializer_list<std::string_view> names) {
        code.Push(list);
        for (const std::string_view row : names) code.Push(row);
        code.Push(int(names.size())).Do({kNewArray, kSetVariable});
    };
    rows("mmArrXBOX", {"%exitGame", "CONTENT", "MOVE EDIT", "COLOUR & PROJECTILE", "%helpOptions", "%achievements", "%leaderboards", "%multiplayer",
                       "%singlePlayer"});
    rows("dlArrayXBOX", {"MUSIC PACKS", "MATCH PACKS", "DLC CONTENT"});
    // Without "Join Xbox LIVE Party", which was the last row
    rows("multiplayerArrXBOX", {"%challenges", "%replays", "%tournament", "%playerMatch", "%rankedMatch", "%localMatch"});

    Code later, main_menu, content, body;
    const auto tell = [](std::string_view message) {
        Code ours;
        ours.Push(message).Push(1).PushVariable("_global").Push("sendGameMessage").Do({kCallMethod, kReturn});
        return ours;
    };
    later.Push("id").PushVariable("id").Push(2).Do({kSubtract, kSetVariable});
    for (const auto& [place, message] : {std::pair{kPlace, kRowPicked}, std::pair{kPlace + 1, kMovesPicked}}) {
        main_menu.PushVariable("id").Push(place).Do({kEquals, kNot}).SkipIf(tell(message));
    }
    main_menu.Push(kPlace).PushVariable("id").Do({kLess, kNot}).SkipIf(later);
    body.PushVariable("menuID").Push("mainMenu").Do({kEquals, kNot}).SkipIf(main_menu);
    content.PushVariable("id").Push(2).Do({kEquals, kNot}).SkipIf(tell(kMusicPicked));  // the third one in CONTENT, from the top
    body.PushVariable("menuID").Push("downloadableContent").Do({kEquals, kNot}).SkipIf(content);
    body.PushVariable("id").Push(1).Push("menuCheckBefore").Do({kCallFunction, kPop});
    code.Push("menuCheckBefore").PushVariable("menuCheck").Do({kSetVariable});
    code.Function("menuCheck", "id", body);
    return code.bytes;
}

struct Tag { size_t start, body, size; uint32_t kind; };
std::vector<Tag> Tags(View flash, size_t at, size_t end)
{
    std::vector<Tag> tags;
    while (at + 2 <= end) {
        const uint32_t head = Get(flash, at, 2);
        Tag tag{at, at + 2, head & 63, head >> 6};
        if (tag.size == 63) tag.size = Get(flash, at + 2, 4), tag.body += 4;
        if (tag.body > end || tag.size > end - tag.body) return {};
        tags.push_back(tag);
        at = tag.body + tag.size;
    }
    return tags;
}

uint32_t Crc(View data)
{
    uint32_t crc = ~0u;
    for (const uint8_t byte : data) {
        crc ^= byte;
        for (int i = 0; i < 8; ++i) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0);
    }
    return ~crc;
}

// "Deflate" data that isn't made any smaller: allowed, and short to write.
Bytes Deflated(View data)
{
    Bytes out;
    for (size_t at = 0; at < data.size();) {
        const size_t size = std::min(data.size() - at, size_t(0xFFFF));
        out.push_back(at + size == data.size());
        Put(out, uint32_t(size), 2);
        Put(out, uint32_t(~size) & 0xFFFF, 2);
        out.insert(out.end(), data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + size));
        at += size;
    }
    return out;
}

}  // namespace

std::optional<Bytes> AddMenuRow(View flash) { return AddBeforeInit(flash, "mmArrXBOX", RowCode()); }

std::optional<Bytes> AddBeforeInit(View flash, std::string_view marker, View steps)
{
    if (flash.size() < 32 || (flash[0] != 'G' && flash[0] != 'F') || Get(flash, 4, 4) != flash.size()) return {};
    const size_t first = 8 + (5 + 4 * size_t(flash[8] >> 3) + 7) / 8 + 4;
    constexpr uint32_t kCode = 12;
    for (const Tag& code : Tags(flash, first, flash.size())) {
        if (code.kind != kCode || code.body - code.start != 6) continue;
        const View own = flash.subspan(code.body, code.size);
        if (std::ranges::search(own, marker, {}, {}, [](char c) { return uint8_t(c); }).empty()) continue;
        size_t at = 0, push = 0;
        while (at < own.size() && own[at]) {
            if (own[at] == 0x96) push = at;
            size_t next = at + 1 + (own[at] & 0x80 ? 2 + Get(own, at + 1, 2) : 0);
            if (own[at] == 0x8E || own[at] == 0x9B) next += Get(own, next - 2, 2);  // a function: its steps come after it
            at = next;
        }
        if (at + 1 != own.size() || at - push != size_t(3 + Get(own, push + 1, 2) + 2) || own[at - 2] != Code::kCallFunction ||
            own[at - 1] != Code::kPop)
            return {};
        Bytes out(flash.begin(), flash.end());
        out.insert(out.begin() + std::ptrdiff_t(code.body + push), steps.begin(), steps.end());
        Set(out, 4, uint32_t(out.size()), 4);
        Set(out, code.start + 2, uint32_t(code.size + steps.size()), 4);
        return out;
    }
    return {};
}

std::optional<Bytes> AddMenuRowToZip(View zip)
{
    constexpr std::string_view kName = "flash/mainMenu.gfx";
    const auto packed = lobby::FromZip(zip, kName);
    const auto menu = packed ? AddMenuRow(*packed) : std::nullopt;
    return menu ? ReplaceInZip(zip, kName, *menu) : std::nullopt;
}

std::optional<Bytes> ReplaceInZip(View zip, std::string_view name, View file)
{
    constexpr size_t kEnd = 22;
    if (zip.size() < kEnd || Get(zip, zip.size() - kEnd, 4) != 0x06054B50) return {};
    const Bytes data = Deflated(file);

    const size_t list = Get(zip, zip.size() - kEnd + 16, 4);
    size_t local = 0, size = 0, row = 0;
    std::vector<size_t> rows;
    for (size_t at = list; at + 46 <= zip.size() && Get(zip, at, 4) == 0x02014B50;) {
        rows.push_back(at);
        const size_t length = Get(zip, at + 28, 2);
        if (length == name.size() && std::equal(name.begin(), name.end(), zip.begin() + std::ptrdiff_t(at + 46)))
            row = at, local = Get(zip, at + 42, 4), size = Get(zip, at + 20, 4);
        at += 46 + length + Get(zip, at + 30, 2) + Get(zip, at + 32, 2);
    }
    if (!row || local + 30 > list || Get(zip, local, 4) != 0x04034B50) return {};
    const size_t start = local + 30 + Get(zip, local + 26, 2) + Get(zip, local + 28, 2);
    if (start + size > list) return {};

    Bytes out(zip.begin(), zip.begin() + std::ptrdiff_t(start));
    out.insert(out.end(), data.begin(), data.end());
    out.insert(out.end(), zip.begin() + std::ptrdiff_t(start + size), zip.end());
    const size_t more = data.size() - size;  // may go below 0: sums wrap around the same way
    const uint32_t crc = Crc(file);
    const auto describe = [&](size_t at) {  // checksum, packed size, real size: in the same order in both places
        Set(out, at, crc, 4);
        Set(out, at + 4, uint32_t(data.size()), 4);
        Set(out, at + 8, uint32_t(file.size()), 4);
    };
    describe(local + 14);
    describe(row + more + 16);
    for (const size_t at : rows)
        if (const uint32_t offset = Get(zip, at + 42, 4); offset > local) Set(out, at + more + 42, uint32_t(offset + more), 4);
    Set(out, out.size() - kEnd + 16, uint32_t(list + more), 4);
    return out;
}

}  // namespace sf3tsoereborn::colours
