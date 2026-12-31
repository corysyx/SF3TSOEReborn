// The parts that need neither the game nor the engine. The options screen is a Flash file, flash/options.gfx in screens.zip.
#include "video/crt_filter.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <string>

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
constexpr uint8_t kGetVariable = 0x1C, kMember = 0x4E, kSetMember = 0x4F, kCallMethod = 0x52, kNot = 0x12, kSame = 0x49, kLess = 0x48, kAdd = 0x47;
constexpr uint8_t kSubtract = 0x0B, kMultiply = 0x0C, kIncrease = 0x50, kLocal = 0x3C, kReturn = 0x3E, kNew = 0x40, kJump = 0x99, kIf = 0x9D;
constexpr uint8_t kUndefined = 0x03;  // a kind of value in a push

void PushText(Bytes& code, std::string_view text)
{
    code.insert(code.end(), {kPush, uint8_t(text.size() + 2), 0, 0});
    code.insert(code.end(), text.begin(), text.end());
    code.push_back(0);
}

// Writes steps, as menu/tidy_screens.cpp does. A place to jump to is known by a number, and can come before or after the jumps to it.
class Steps {
public:
    Steps& Do(std::initializer_list<uint8_t> steps)
    {
        bytes_.insert(bytes_.end(), steps);
        return *this;
    }
    Steps& Text(std::string_view text)
    {
        PushText(bytes_, text);
        return *this;
    }
    Steps& Number(int number)
    {
        bytes_.insert(bytes_.end(), {kPush, 5, 0, 7});
        for (int shift = 0; shift < 32; shift += 8) bytes_.push_back(uint8_t(uint32_t(number) >> shift));
        return *this;
    }
    Steps& Variable(std::string_view name) { return Text(name).Do({kGetVariable}); }
    Steps& Of(std::string_view member) { return Text(member).Do({kMember}); }
    // name(the values put before); what it gives isn't kept
    Steps& Run(std::string_view name, int values = 0) { return Number(values).Text(name).Do({kCallFunction, kPop}); }
    // The same for something that the object put before can do
    Steps& Ask(std::string_view name) { return Text(name).Do({kCallMethod, kPop}); }
    Steps& Here(int place)
    {
        places_.push_back({place, bytes_.size()});
        return *this;
    }
    Steps& Go(int place, uint8_t step = kJump)
    {
        bytes_.insert(bytes_.end(), {step, 2, 0, 0, 0});
        jumps_.push_back({place, bytes_.size()});
        return *this;
    }
    Steps& GoIf(int place) { return Go(place, kIf); }
    // function name(parameter) { these steps }
    void AsFunction(Bytes& to, std::string_view name, std::string_view parameter) const
    {
        Bytes body = bytes_;
        for (const auto& [place, after] : jumps_)
            for (const auto& [name_of, at] : places_)
                if (name_of == place) body[after - 2] = uint8_t(at - after), body[after - 1] = uint8_t((at - after) >> 8);
        Bytes head{kDefineFunction, 0, 0};
        head.insert(head.end(), name.begin(), name.end());
        head.insert(head.end(), {0, uint8_t(parameter.empty() ? 0 : 1), 0});
        if (!parameter.empty()) head.insert(head.end(), parameter.begin(), parameter.end()), head.push_back(0);
        head.insert(head.end(), {uint8_t(body.size()), uint8_t(body.size() >> 8)});
        head[1] = uint8_t(head.size() - 3);
        to.insert(to.end(), head.begin(), head.end());
        to.insert(to.end(), body.begin(), body.end());
    }
    const Bytes& Plain() const { return bytes_; }  // without jumps

private:
    struct Place { int name; size_t at; };
    Bytes bytes_;
    std::vector<Place> places_, jumps_;
};

// The screen makes its rows from lists, objNames and objArr, and its steps know the rows by their numbers: 8 is ADJUST SCREEN in the main menu
// and 4 in a fight's pause menu, 7 the last one with values, and so on. So ours is one more at the END of objArr, where no number changes, and
// only shown under `after`. Going up and down follows what's shown; that is ours. All else stays the screen's own, which is called "...Before".
// It tells the game `kCurvePicked` and the value's number as one word, which no part of the game knows, and is told `kCurveShown`.
Bytes CurveRowSteps(std::string_view after)
{
    constexpr std::string_view kChanged[] = {"createButtons", "setToggles", "navMenu", "btnPress", "sendToggleMessage"};
    constexpr int kX = 34, kFirstY = -30, kFromRowToRow = 40, kLastWithValues = 7;  // as createButtons() has them
    enum Place { kNext, kEnd, kSkip, kPlaced, kNextRow, kLastRow, kMove, kFound, kDown, kNotBelow, kInside, kNoSelect, kOwn };
    Steps all;
    for (const std::string_view name : kChanged) all.Text(std::string(name) + "Before").Variable(name).Do({kSetVariable});
    all.Text("curveRow").Number(-1).Do({kSetVariable}).Text("curveOrder").Number(0).Do({kSetVariable}).Text("curveArr");
    for (size_t i = kCurves.size(); i-- > 0;) all.Text(kCurves[i].row);
    all.Number(int(kCurves.size())).Do({kNewArray, kSetVariable});
    Bytes out = all.Plain();

    const auto row = [](Steps& steps) -> Steps& { return steps.Variable("objArr").Variable("curveRow").Do({kMember}); };
    const auto add = [](Steps& steps, std::string_view what) -> Steps& { return steps.Variable(what).Number(1).Variable("curveOrder").Ask("push"); };
    const auto next = [](Steps& steps, int place) -> Steps& { return steps.Text("n").Variable("n").Do({kIncrease, kSetVariable}).Go(place); };

    Steps create;
    create.Run("createButtonsBefore").Text("curveRow").Variable("objArr").Of("length").Do({kSetVariable});
    create.Variable("objArr").Variable("curveRow").Variable("curveRow").Text("btnToggle").Variable("curveRow").Do({kAdd}).Text("toggleBtn").Number(3);
    create.Variable("mcMain").Text("attachMovie").Do({kCallMethod, kSetMember});
    row(create.Variable("curveArr").Number(1)).Ask("initData");
    row(create.Text(kCurveRowName).Number(1)).Ask("init");
    row(create).Text("_x").Number(kX).Do({kSetMember});
    // The order they're shown in: ours comes after `after`, or last where that isn't there
    create.Text("curveOrder").Number(0).Text("Array").Do({kNew, kSetVariable}).Text("n").Number(0).Do({kLocal});
    create.Here(kNext).Variable("n").Variable("curveRow").Do({kLess, kNot}).GoIf(kEnd);
    add(create, "n").Variable("objNames").Variable("n").Do({kMember}).Text(after).Do({kSame, kNot}).GoIf(kSkip);
    next(add(create, "curveRow").Here(kSkip), kNext).Here(kEnd);
    create.Variable("curveOrder").Of("length").Variable("curveRow").Do({kSame, kNot}).GoIf(kPlaced);
    add(create, "curveRow").Here(kPlaced).Text("n").Number(0).Do({kSetVariable});
    create.Here(kNextRow).Variable("n").Variable("curveOrder").Of("length").Do({kLess, kNot}).GoIf(kLastRow);
    create.Variable("objArr").Variable("curveOrder").Variable("n").Do({kMember, kMember}).Text("_y");
    create.Variable("n").Number(kFromRowToRow).Do({kMultiply}).Number(-kFirstY).Do({kSubtract, kSetMember});
    next(create, kNextRow).Here(kLastRow);
    create.AsFunction(out, "createButtons", "");

    Steps fill;  // what the game says is set
    fill.Variable("args").Run("setTogglesBefore", 1).Variable("args").Of(kCurveShown).Do({kPush, 1, 0, kUndefined, kSame}).GoIf(kEnd);
    row(fill.Variable("args").Of(kCurveShown).Number(1)).Ask("setToggleInfo").Here(kEnd);
    fill.AsFunction(out, "setToggles", "args");

    Steps move;  // left and right are the screen's own: they change the value and call sendToggleMessage()
    for (const char* way : {"up", "down"}) move.Variable("dir").Text(way).Do({kSame}).GoIf(kMove);
    move.Variable("dir").Run("navMenuBefore", 1).Do({kPush, 1, 0, kUndefined, kReturn});
    move.Here(kMove).Text("at").Number(0).Do({kLocal}).Text("old").Variable("btnLoc").Do({kLocal});
    move.Here(kNext).Variable("curveOrder").Variable("at").Do({kMember}).Variable("btnLoc").Do({kSame}).GoIf(kFound);
    move.Text("at").Variable("at").Do({kIncrease, kSetVariable}).Variable("at").Variable("curveOrder").Of("length").Do({kLess}).GoIf(kNext);
    move.Text("at").Number(0).Do({kSetVariable}).Here(kFound);
    move.Text("at").Variable("at").Do({kIncrease, kSetVariable}).Variable("dir").Text("down").Do({kSame}).GoIf(kDown);
    move.Text("at").Variable("at").Number(2).Do({kSubtract, kSetVariable}).Here(kDown);
    move.Variable("at").Number(0).Do({kLess, kNot}).GoIf(kNotBelow);
    move.Text("at").Variable("curveOrder").Of("length").Number(1).Do({kSubtract, kSetVariable}).Here(kNotBelow);
    move.Variable("at").Variable("curveOrder").Of("length").Do({kLess}).GoIf(kInside).Text("at").Number(0).Do({kSetVariable}).Here(kInside);
    move.Text("btnLoc").Variable("curveOrder").Variable("at").Do({kMember, kSetVariable});
    move.Number(1).Number(1).Variable("_global").Ask("playSound");
    move.Number(0).Variable("objArr").Variable("old").Do({kMember}).Ask("deactivate");
    move.Number(0).Variable("objArr").Variable("btnLoc").Do({kMember}).Ask("activate");
    // "SELECT" with its button on the rows that open something: those after the last one with values, but not ours
    move.Text("at").Number(0).Do({kSetVariable}).Number(kLastWithValues).Variable("btnLoc").Do({kLess, kNot}).GoIf(kNoSelect);
    move.Variable("btnLoc").Variable("curveRow").Do({kLess, kNot}).GoIf(kNoSelect).Text("at").Number(1).Do({kSetVariable}).Here(kNoSelect);
    move.Variable("at").Run("setNavData", 1);
    move.Variable("objArr").Variable("btnLoc").Do({kMember}).Of("disabled").Do({kNot}).GoIf(kEnd).Variable("dir").Run("navMenu", 1).Here(kEnd);
    move.AsFunction(out, "navMenu", "dir");

    Steps press;  // the main menu's steps would take A on a row 10 for the dip switches
    press.Variable("btnLoc").Variable("curveRow").Do({kSame, kNot}).GoIf(kOwn).Variable("args").Of("button").Text("A").Do({kSame, kNot}).GoIf(kOwn);
    press.Do({kPush, 1, 0, kUndefined, kReturn}).Here(kOwn).Variable("args").Run("btnPressBefore", 1);
    press.AsFunction(out, "btnPress", "args");

    Steps tell;
    tell.Variable("loc").Variable("curveRow").Do({kSame, kNot}).GoIf(kOwn);
    row(tell.Text(kCurvePicked).Number(0)).Text("getLoc").Do({kCallMethod, kAdd}).Number(1).Variable("_global").Ask("sendGameMessage");
    tell.Do({kPush, 1, 0, kUndefined, kReturn}).Here(kOwn).Variable("loc").Run("sendToggleMessageBefore", 1);
    tell.AsFunction(out, "sendToggleMessage", "loc");
    return out;
}

}  // namespace

size_t RowOf(std::string_view value)
{
    const auto at = std::ranges::find_if(kFilters, [&](const Filter& filter) { return value == filter.value; });
    return at == kFilters.end() ? 0 : size_t(at - kFilters.begin());
}

size_t DrawRowOf(std::string_view value, uint8_t games)
{
    const auto at = std::ranges::find_if(kDrawFilters, [&](const DrawFilter& filter) { return value == filter.value; });
    if (at != kDrawFilters.end()) return size_t(at - kDrawFilters.begin());
    return games == 1 ? 1 : games == 2 ? kDrawFilters.size() - 1 : 0;
}

size_t CurveRowOf(std::string_view value)
{
    const auto at = std::ranges::find_if(kCurves, [&](const CurveChoice& curve) { return value == curve.value; });
    return at == kCurves.end() ? 0 : size_t(at - kCurves.begin());
}

float ForShader(int kind, int percent, int draw, int curve)
{
    return float(512 * curve) + float(32 * draw) + float(kind) + (kind ? float(std::clamp(percent, 0, 100)) * 0.00499f : 0.0f);
}

std::optional<Bytes> AddFilterRow(View flash)
{
    // The rows' names come from the game's lists of words in each language; one of our own has no "%". They're equally long, with spaces at the end.
    constexpr std::string_view kName{"\0%scanLines\0", 12}, kNewName{"\0CRT FILTER\0", 12}, kList = "btnArr6";
    constexpr std::string_view kDrawName{"\0%screenFilter\0", 15}, kNewDrawName{"\0DRAW FILTER  \0", 15}, kDrawList = "btnArr5";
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
        const size_t name = Find(own, kName), draw_name = Find(own, kDrawName);
        if (name == own.size() || draw_name == own.size() || Find(own, kDrawList) == own.size()) return {};
        // The last steps are init(), which makes the rows: push, call, pop, end. The longer lists go in before them.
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
        const auto add = [&](std::string_view variable, const auto& filters) {
            PushText(list, variable);
            for (size_t i = filters.size(); i-- > 0;) PushText(list, filters[i].row);  // the last one is the first of the list
            list.insert(list.end(), {kPush, 5, 0, 7, uint8_t(filters.size()), 0, 0, 0, kNewArray, kSetVariable});
        };
        add(kDrawList, kDrawFilters);
        add(kList, kFilters);
        const Bytes curve = CurveRowSteps(kNewName.substr(1, kNewName.size() - 2));
        list.insert(list.end(), curve.begin(), curve.end());

        Bytes out(flash.begin(), flash.end());
        std::copy(kNewName.begin(), kNewName.end(), out.begin() + std::ptrdiff_t(body + name));
        std::copy(kNewDrawName.begin(), kNewDrawName.end(), out.begin() + std::ptrdiff_t(body + draw_name));
        out.insert(out.begin() + std::ptrdiff_t(body + last_push), list.begin(), list.end());
        Set(out, 4, uint32_t(out.size()));
        Set(out, at + 2, uint32_t(size + list.size()));
        return out;
    }
    return {};
}

}  // namespace sf3tsoereborn::video
