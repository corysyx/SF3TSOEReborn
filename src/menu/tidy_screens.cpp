#include "menu/tidy_screens.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <utility>

#include "colours/menu_row.h"
#include "lobby/game_font.h"

namespace sf3tsoereborn::menu {
namespace {

using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;

// Flash's instructions
constexpr uint8_t kPop = 0x17, kNot = 0x12, kGetVariable = 0x1C, kSetVariable = 0x1D, kCallFunction = 0x3D, kEquals = 0x49, kCallMethod = 0x52;
constexpr uint8_t kWords = 0x88, kPush = 0x96, kJump = 0x99, kIf = 0x9D;
constexpr uint8_t kWordNumber = 8, kWordNumber2 = 9;  // in a push: a word by its place in the list, in one byte or two

size_t Get(View data, size_t at, int bytes)
{
    size_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= at + size_t(i) < data.size() ? size_t(data[at + size_t(i)]) << (8 * i) : 0;
    return value;
}
void Set(Bytes& data, size_t at, size_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) data[at + size_t(i)] = uint8_t(value >> (8 * i));
}

// A part of the file with steps in it. Those of a screen start with the list of all words in them.
struct Part {
    size_t start = 0, size = 0;       // of the steps
    size_t words = 0, words_end = 0;  // of the list
};
std::vector<Part> Parts(View flash)
{
    std::vector<Part> parts;
    if (flash.size() < 32 || Get(flash, 4, 4) != flash.size()) return parts;
    size_t at = 8 + (5 + 4 * size_t(flash[8] >> 3) + 7) / 8 + 4;
    while (at + 6 <= flash.size()) {
        const size_t head = Get(flash, at, 2);
        const bool is_long = (head & 63) == 63;
        const size_t body = at + (is_long ? 6 : 2), size = is_long ? Get(flash, at + 2, 4) : head & 63;
        if (size > flash.size() - body) return {};
        if (head >> 6 == 12 && is_long && size > 5 && flash[body] == kWords) {
            const Part part{body, size, body + 5, body + 3 + Get(flash, body + 1, 2)};
            if (part.words_end <= body + size) parts.push_back(part);
        }
        at = body + size;
    }
    return parts;
}

// Where a word is in the list, and which one it is.
struct Word { size_t at, number; };
std::optional<Word> Find(View flash, const Part& part, std::string_view word)
{
    size_t number = 0;
    for (size_t at = part.words; at < part.words_end; ++number) {
        const auto end = std::find(flash.begin() + std::ptrdiff_t(at), flash.begin() + std::ptrdiff_t(part.words_end), uint8_t(0));
        const size_t length = size_t(end - flash.begin()) - at;
        if (length == word.size() && std::equal(word.begin(), word.end(), flash.begin() + std::ptrdiff_t(at))) return Word{at, number};
        at += length + 1;
    }
    return {};
}

// The places where a push starts whose first value is that word.
std::vector<size_t> PushesOf(View flash, const Part& part, size_t number)
{
    std::vector<size_t> places;
    for (size_t at = part.words_end; at + 6 < part.start + part.size; ++at) {
        if (flash[at] != kPush) continue;
        if (number < 256 ? flash[at + 3] == kWordNumber && flash[at + 4] == number : flash[at + 3] == kWordNumber2 && Get(flash, at + 4, 2) == number)
            places.push_back(at);
    }
    return places;
}

void PutText(Bytes& steps, std::string_view text)
{
    steps.insert(steps.end(), {kPush, uint8_t(text.size() + 2), 0, 0});
    steps.insert(steps.end(), text.begin(), text.end());
    steps.push_back(0);
}

}  // namespace

std::optional<Bytes> WithoutGamerCard(View flash)
{
    Bytes out(flash.begin(), flash.end());
    bool done = false;
    for (const Part& part : Parts(flash)) {
        const auto word = Find(flash, part, "%gamercard");
        if (!word) continue;
        for (const size_t at : PushesOf(flash, part, word->number)) {
            // list.push(addNavElement(button, "%gamercard")): jump over all of it.
            const size_t call = at + 3 + Get(flash, at + 1, 2);
            if (call + 6 >= flash.size() || flash[call] != kCallFunction || flash[call + 1] != kPush) return {};
            const size_t end = call + 1 + 3 + Get(flash, call + 2, 2);
            if (end + 2 > part.start + part.size || flash[end] != kCallMethod || flash[end + 1] != kPop) return {};
            std::fill(out.begin() + std::ptrdiff_t(at), out.begin() + std::ptrdiff_t(end + 2), kPop);  // never reached
            out[at] = kJump;
            Set(out, at + 1, 2, 2);
            Set(out, at + 3, end + 2 - (at + 5), 2);
            done = true;
        }
    }
    return done ? std::optional(std::move(out)) : std::nullopt;
}

// The screen has a list of rows for the PlayStation 3 too, without this one, where row 9 goes to the dip switches. This takes that list, and
// that way for row 9.
std::optional<Bytes> WithoutStorageRow(View options)
{
    Bytes out(options.begin(), options.end());
    int found = 0;
    for (const Part& part : Parts(options)) {
        const auto word = Find(options, part, "ChangeStorageDevice");
        if (!word || !Find(options, part, "objNames0") || !Find(options, part, "objNames2")) continue;
        for (const size_t at : PushesOf(options, part, word->number)) {
            // if (platform == "xbox") {: now never
            if (at < part.words_end + 7 || options[at - 7] != kEquals || options[at - 6] != kNot || options[at - 5] != kIf) return {};
            out[at - 6] = kPop;
            out[at - 5] = kJump;
            ++found;
        }
    }
    if (found != 1) return {};
    Bytes steps;
    PutText(steps, "objNames0");
    PutText(steps, "objNames2");
    steps.insert(steps.end(), {kGetVariable, kSetVariable});
    return colours::AddBeforeInit(out, "ChangeStorageDevice", steps);
}

std::optional<Bytes> WithWord(View flash, std::string_view word, std::string_view with)
{
    for (const Part& part : Parts(flash)) {
        const auto found = Find(flash, part, word);
        if (!found) continue;
        Bytes out(flash.begin(), flash.end());
        const auto at = out.begin() + std::ptrdiff_t(found->at);
        out.insert(out.erase(at, at + std::ptrdiff_t(word.size())), with.begin(), with.end());
        const size_t more = with.size() - word.size();  // may go below 0: sums wrap around the same way
        Set(out, 4, out.size(), 4);
        Set(out, part.start - 4, part.size + more, 4);
        Set(out, part.start + 1, Get(flash, part.start + 1, 2) + more, 2);
        return out;
    }
    return {};
}

Bytes TidyScreens(Bytes zip, std::vector<std::string_view>& left)
{
    const auto change = [&](std::string_view name, const std::function<std::optional<Bytes>(View)>& how) {
        const auto file = lobby::FromZip(zip, name);
        const auto changed = file ? how(*file) : std::nullopt;
        auto whole = changed ? colours::ReplaceInZip(zip, name, *changed) : std::nullopt;
        if (whole) zip = std::move(*whole);
        else left.push_back(name);
    };
    for (const std::string_view name : {"flash/matchLobby.gfx", "flash/findMatch.gfx", "flash/rankedMatch.gfx", "flash/endMatchMenu.gfx",
                                        "flash/leaderboards.gfx", "flash/replaybrowser.gfx", "flash/tournamentBrackets.gfx"})
        change(name, WithoutGamerCard);
    change("flash/options.gfx", WithoutStorageRow);
    change("flash/downloadableContent.gfx", [](View flash) { return WithWord(flash, "%downloadableContent", "CONTENT"); });
    return zip;
}

}  // namespace sf3tsoereborn::menu
