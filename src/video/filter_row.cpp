// The parts that need neither the game nor the engine. The options screen is a Flash file, flash/options.gfx in screens.zip.
#include "video/crt_filter.h"

#include <algorithm>
#include <cstddef>

namespace sf3tsoereborn::video {
namespace {

using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;

uint32_t Get(View data, size_t at, int bytes)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= at + size_t(i) < data.size() ? uint32_t(data[at + size_t(i)]) << (8 * i) : 0;
    return value;
}
void Set(Bytes& data, size_t at, uint32_t value)
{
    for (size_t i = 0; i < 4; ++i) data[at + i] = uint8_t(value >> (8 * i));
}
size_t Find(View data, std::string_view text)
{
    const auto found = std::ranges::search(data, text, {}, {}, [](char c) { return uint8_t(c); });
    return found.empty() ? data.size() : size_t(found.begin() - data.begin());
}

// Flash's instructions
constexpr uint8_t kPush = 0x96, kSetVariable = 0x1D, kCallFunction = 0x3D, kNewArray = 0x42, kPop = 0x17;
constexpr uint8_t kDefineFunction = 0x9B, kDefineFunction2 = 0x8E;

void PushText(Bytes& code, std::string_view text)
{
    code.insert(code.end(), {kPush, uint8_t(text.size() + 2), 0, 0});
    code.insert(code.end(), text.begin(), text.end());
    code.push_back(0);
}

}  // namespace

size_t RowOf(std::string_view value)
{
    const auto at = std::ranges::find_if(kFilters, [&](const Filter& filter) { return value == filter.value; });
    return at == kFilters.end() ? 0 : size_t(at - kFilters.begin());
}

float ForShader(int kind, int percent) { return float(kind) + float(std::clamp(percent, 0, 100)) * 0.00499f; }

std::optional<Bytes> AddFilterRow(View flash)
{
    // The row's name comes from the game's lists of words in each language; one of our own has no "%". They're equally long.
    constexpr std::string_view kName{"\0%scanLines\0", 12}, kNewName{"\0CRT FILTER\0", 12}, kList = "btnArr6";
    if (flash.size() < 32 || Get(flash, 4, 4) != flash.size()) return {};
    size_t at = 8 + (5 + 4 * size_t(flash[8] >> 3) + 7) / 8 + 4;
    while (at + 6 <= flash.size()) {
        const uint32_t head = Get(flash, at, 2);
        const bool is_long = (head & 63) == 63;
        const size_t body = at + (is_long ? 6 : 2), size = is_long ? Get(flash, at + 2, 4) : head & 63;
        if (size > flash.size() - body) return {};
        const View own = flash.subspan(body, size);
        if (head >> 6 != 12 || !is_long || Find(own, kList) == own.size()) {
            at = body + size;
            continue;
        }
        const size_t name = Find(own, kName);
        if (name == own.size()) return {};
        // The last steps are init(), which makes the rows: push, call, pop, end. The longer list goes in before them.
        size_t step = 0, last_push = 0;
        while (step < own.size() && own[step]) {
            if (own[step] == kPush) last_push = step;
            const size_t next = step + 1 + (own[step] & 0x80 ? 2 + Get(own, step + 1, 2) : 0);
            const bool function = own[step] == kDefineFunction || own[step] == kDefineFunction2;  // its steps come after it
            step = next + (function ? Get(own, next - 2, 2) : 0);
        }
        if (step + 1 != own.size() || step - last_push != 3 + Get(own, last_push + 1, 2) + 2 || own[step - 2] != kCallFunction ||
            own[step - 1] != kPop)
            return {};

        Bytes list;
        PushText(list, kList);
        for (size_t i = kFilters.size(); i-- > 0;) PushText(list, kFilters[i].row);  // the last one is the first of the list
        list.insert(list.end(), {kPush, 5, 0, 7, uint8_t(kFilters.size()), 0, 0, 0, kNewArray, kSetVariable});

        Bytes out(flash.begin(), flash.end());
        std::copy(kNewName.begin(), kNewName.end(), out.begin() + std::ptrdiff_t(body + name));
        out.insert(out.begin() + std::ptrdiff_t(body + last_push), list.begin(), list.end());
        Set(out, 4, uint32_t(out.size()));
        Set(out, at + 2, uint32_t(size + list.size()));
        return out;
    }
    return {};
}

}  // namespace sf3tsoereborn::video
