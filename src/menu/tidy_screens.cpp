#include "menu/tidy_screens.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <string>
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

// Writes steps. A place to jump to is known by a number, and can come before or after the jumps to it.
class Steps {
public:
    enum Step : uint8_t {
        kLess = 0x48, kSame = 0x49, kReturn = 0x3E, kLocal = 0x3C, kNew = 0x40, kObject = 0x43, kMember = 0x4E, kSetMember = 0x4F,
        kIncrease = 0x50, kUndefined = 0x03, kAdd = 0x47, kSubtract = 0x0B, kMultiply = 0x0C,
    };
    Steps& Do(std::initializer_list<uint8_t> steps)
    {
        bytes_.insert(bytes_.end(), steps);
        return *this;
    }
    Steps& Text(std::string_view text)
    {
        PutText(bytes_, text);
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
    // Calls a function with what was put before as its one value.
    Steps& Call(std::string_view name) { return Number(1).Text(name).Do({kCallFunction, kPop}); }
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
    Bytes Done() const
    {
        Bytes out = bytes_;
        for (const auto& [place, after] : jumps_)
            for (const auto& [name, at] : places_)
                if (name == place) Set(out, after - 2, at - after, 2);
        return out;
    }
    // function name(parameter) { these steps }
    Bytes AsFunction(std::string_view name, std::string_view parameter) const
    {
        const Bytes body = Done();
        Bytes out{0x9B, 0, 0};
        out.insert(out.end(), name.begin(), name.end());
        out.insert(out.end(), {0, uint8_t(parameter.empty() ? 0 : 1), 0});
        if (!parameter.empty()) out.insert(out.end(), parameter.begin(), parameter.end()), out.push_back(0);
        out.insert(out.end(), {uint8_t(body.size()), uint8_t(body.size() >> 8)});
        Set(out, 1, out.size() - 3, 2);
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }

private:
    struct Place { int name; size_t at; };
    Bytes bytes_;
    std::vector<Place> places_, jumps_;
};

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

// The game hands the screen a list of kinds of packs, and the screen shows a box for each. dataReceive() gets that list; ours goes on
// to the match packs at once. When a replay from there has ended, the game says so in the list, and the screen opens where it was by itself.
// leaveCategory() went back to the boxes; ours goes to the main menu, as Back did there.
std::optional<Bytes> OnlyMatchPacks(View content)
{
    using S = Steps;
    for (const Part& part : Parts(content))
        if (Find(content, part, "RequestDLCData"))
            for (const char* name : {"dataReceive", "enterCategory", "leaveCategory", "activeCategory", "activeSubCategory", "replays"})
                if (!Find(content, part, name)) return {};

    enum Place { kNext, kNone, kFound, kBefore };
    Steps take;
    take.Text("n").Number(0).Do({S::kLocal});
    take.Here(kNext).Variable("n").Variable("args").Of("entries").Of("length").Do({S::kLess, kNot}).GoIf(kNone);
    take.Variable("args").Of("entries").Variable("n").Do({S::kMember}).Of("entries").Number(0).Do({S::kMember}).Of("type").Text("replays");
    take.Do({S::kSame}).GoIf(kFound);
    take.Text("n").Variable("n").Do({S::kIncrease, kSetVariable}).Go(kNext);
    take.Here(kNone).Variable("args").Text("entries").Number(0).Text("Array").Do({S::kNew, S::kSetMember}).Go(kBefore);
    take.Here(kFound).Variable("args").Of("activeCategory").Variable("n").Do({S::kSame}).GoIf(kBefore);
    for (const char* name : {"activeCategory", "activeSubCategory"}) take.Variable("args").Text(name).Number(-1).Do({S::kSetMember});
    take.Text("myData").Variable("args").Do({kSetVariable});
    take.Variable("args").Of("entries").Variable("n").Do({S::kMember}).Call("enterCategory");
    take.Do({kPush, 1, 0, S::kUndefined, S::kReturn});
    take.Here(kBefore).Variable("args").Call("dataReceiveBefore");

    Steps leave;
    leave.Text("type").Text("transitionSection").Text("args").Text("name").Text("mainMenu").Number(1).Do({S::kObject}).Number(2).Do({S::kObject});
    leave.Number(1).Variable("_root").Text("dispatchEvent").Do({kCallMethod, kPop});

    Steps all;
    all.Text("dataReceiveBefore").Variable("dataReceive").Do({kSetVariable});
    Bytes steps = all.Done();
    for (const Bytes& more : {take.AsFunction("dataReceive", "args"), leave.AsFunction("leaveCategory", "")}) steps.insert(steps.end(), more.begin(), more.end());
    return colours::AddBeforeInit(content, "RequestDLCData", steps);
}

namespace {

// A clip that's in the file under this name for the page's steps, "entryBtn", has clips inside. Which ones are called `txt` and `txtOver`: the
// texts of SAVE and the like, grey and yellow. `end` is where the name's own part of the file ends.
struct ButtonTexts { size_t grey = 0, yellow = 0, end = 0; };
std::optional<ButtonTexts> TextsOf(View flash, std::string_view button)
{
    constexpr size_t kPlace = 26, kSprite = 39, kExport = 56;
    struct Tag { size_t kind, body, size; };
    const auto tags = [&](size_t at, size_t end) {
        std::vector<Tag> all;
        while (at + 2 <= end) {
            const size_t head = Get(flash, at, 2);
            Tag tag{head >> 6, at + 2, head & 63};
            if (tag.size == 63) tag.size = Get(flash, at + 2, 4), tag.body += 4;
            if (tag.body > end || tag.size > end - tag.body) break;
            all.push_back(tag);
            at = tag.body + tag.size;
        }
        return all;
    };
    if (flash.size() < 32 || Get(flash, 4, 4) != flash.size()) return {};
    const auto all = tags(8 + (5 + 4 * size_t(flash[8] >> 3) + 7) / 8 + 4, flash.size());
    const auto named = [&](const Tag& tag, size_t at, std::string_view name) {  // the name is the last thing in it
        const size_t end = tag.body + tag.size;
        return at + name.size() + 1 == end && !flash[end - 1] && std::equal(name.begin(), name.end(), flash.begin() + std::ptrdiff_t(at));
    };
    for (const Tag& given : all) {
        if (given.kind != kExport || given.size < 5 || Get(flash, given.body, 2) != 1 || !named(given, given.body + 4, button)) continue;
        for (const Tag& sprite : all) {
            if (sprite.kind != kSprite || sprite.size < 4 || Get(flash, sprite.body, 2) != Get(flash, given.body + 2, 2)) continue;
            ButtonTexts texts{.end = given.body + given.size};
            for (const Tag& place : tags(sprite.body + 4, sprite.body + sprite.size)) {
                constexpr uint8_t kNewWithName = 0x22;
                if (place.kind != kPlace || place.size < 6 || (flash[place.body] & kNewWithName) != kNewWithName) continue;
                for (const auto& [name, which] : {std::pair{std::string_view("txt"), &texts.grey}, {std::string_view("txtOver"), &texts.yellow}})
                    if (place.size > name.size() + 6 && named(place, place.body + place.size - name.size() - 1, name))
                        *which = Get(flash, place.body + 3, 2);
            }
            if (texts.grey && texts.yellow) return texts;
        }
    }
    return {};
}

}  // namespace

// The page is a list of eight rows, btnObjects[0] to [7], a button for each, and below them SAVE, DEFAULT and CANCEL as [8] to [10]. Its steps have
// these numbers all over, so our row isn't in that list: it's between 7 and 8, and while it's picked the page's own steps get no press.
// Its ON or OFF is the text of those three buttons, as a clip of its own. Like all of the page it only counts with SAVE; CANCEL forgets it.
std::optional<Bytes> WithReleaseRow(View controls)
{
    using S = Steps;
    constexpr int kRows = 8, kFirstY = 25, kNear = 36, kX = 38;  // 38 dots from row to row before. That leaves the ninth two dots short of SAVE
    constexpr int kValueX = 418, kValueY = -1;                    // OFF ends where the pictures of the buttons do
    constexpr int kDepth = 18;                                     // the page's own rows are at 10 to 17
    constexpr std::string_view kChanged[] = {"createConfigMenu", "btnPress", "navMenu", "populateData", "getControllerData"};
    bool right = false;
    for (const Part& part : Parts(controls)) {
        if (!Find(controls, part, "GetConfigData")) continue;
        right = std::ranges::all_of(kChanged, [&](std::string_view name) { return Find(controls, part, name).has_value(); });
        for (const char* name : {"btnObjects", "currentSelection", "setNavData", "mcMain", "configBtn", "%3kick", "%save", "activate", "deactivate", "SaveConfigData"})
            right = right && Find(controls, part, name);
    }
    const auto texts = TextsOf(controls, "entryBtn");
    if (!right || !texts) return {};

    const auto run = [](S& steps, std::string_view name) { steps.Number(0).Text(name).Do({kCallFunction, kPop}); };
    const auto method = [](S& steps, std::string_view object, std::string_view name) { steps.Number(0).Variable(object).Text(name).Do({kCallMethod, kPop}); };
    const auto sound = [](S& steps, int which) { steps.Number(which).Number(1).Variable("_global").Text("playSound").Do({kCallMethod, kPop}); };
    const auto set = [](S& steps, std::string_view object, std::string_view member, int value) { steps.Variable(object).Text(member).Number(value).Do({S::kSetMember}); };
    const auto row_method = [](S& steps, std::string_view name) {  // of the page's own row that's picked
        steps.Number(0).Variable("btnObjects").Variable("currentSelection").Do({S::kMember}).Text(name).Do({kCallMethod, kPop});
    };
    enum Place { kEnd, kOff, kNext, kOwn, kOurs, kUp, kChange };

    S show;  // the word, and yellow while it's picked
    show.Text("releaseWord").Text("OFF").Do({kSetVariable}).Variable("releaseIsOn").Do({kNot}).GoIf(kOff);
    show.Text("releaseWord").Text("ON").Do({kSetVariable}).Here(kOff);
    for (const char* clip : {"releaseGrey", "releaseYellow"})
        show.Variable("releaseWord").Number(1).Variable(clip).Of("txt").Text("localize").Do({kCallMethod, kPop});
    show.Variable("releaseGrey").Text("_visible").Variable("releaseIsPicked").Do({kNot, S::kSetMember});
    show.Variable("releaseYellow").Text("_visible").Variable("releaseIsPicked").Do({S::kSetMember});

    S change;
    change.Text("releaseIsOn").Variable("releaseIsOn").Do({kNot, kSetVariable});
    run(change, "showRelease");

    S create;
    run(create, "createConfigMenuBefore");
    create.Text("n").Number(0).Do({S::kLocal});
    create.Here(kNext).Variable("n").Number(kRows).Do({S::kLess, kNot}).GoIf(kEnd);
    create.Variable("btnObjects").Variable("n").Do({S::kMember}).Text("_y").Variable("n").Number(kNear).Do({S::kMultiply}).Number(kFirstY);
    create.Do({S::kAdd, S::kSetMember}).Text("n").Variable("n").Do({S::kIncrease, kSetVariable}).Go(kNext).Here(kEnd);
    int depth = kDepth;
    for (const auto& [kind, name] : {std::pair{"configBtn", "releaseRow"}, {"releaseGreyText", "releaseGrey"}, {"releaseYellowText", "releaseYellow"}})
        create.Text(name).Number(depth++).Text(name).Text(kind).Number(3).Variable("mcMain").Text("attachMovie").Do({kCallMethod, kSetVariable});
    set(create, "releaseRow", "_x", kX);
    set(create, "releaseRow", "_y", kFirstY + kRows * kNear);
    for (const char* clip : {"releaseGrey", "releaseYellow"}) {
        set(create, clip, "_x", kValueX);
        set(create, clip, "_y", kFirstY + kRows * kNear + kValueY);
    }
    create.Text("BUTTON RELEASE").Number(1).Variable("releaseRow").Text("init").Do({kCallMethod, kPop});
    for (const char* icon : {"mcIcon", "mcIcon2"}) create.Variable("releaseRow").Of(icon).Text("_visible").Number(0).Do({S::kSetMember});
    run(create, "showRelease");

    S fill;  // what the game says; with DEFAULT it says nothing of ours, and that's ON
    fill.Text("releaseIsOn").Variable("args").Of(kReleaseShown).Number(0).Do({S::kSame, kNot, kSetVariable});
    run(fill, "showRelease");
    fill.Variable("args").Call("populateDataBefore");

    S press;
    press.Variable("releaseIsPicked").Do({kNot}).GoIf(kNext);
    for (const char* way : {"up", "down", "left", "right"}) press.Variable("args").Of("button").Text(way).Do({S::kSame}).GoIf(kOwn);
    press.Variable("args").Of("button").Text("A").Do({S::kSame, kNot}).GoIf(kEnd);
    sound(press, 0);
    run(press, "changeRelease");
    press.Go(kEnd).Here(kNext);
    // A button for 3-KICK makes the page go on to SAVE by itself, and past our row: who presses A then means SAVE.
    for (const char* way : {"up", "down", "left", "right"}) press.Variable("args").Of("button").Text(way).Do({S::kSame}).GoIf(kOwn);
    press.Text("releaseIsPassed").Number(1).Do({kSetVariable}).Variable("args").Call("btnPressBefore");
    press.Text("releaseIsPassed").Number(0).Do({kSetVariable}).Go(kEnd);
    press.Here(kOwn).Variable("args").Call("btnPressBefore").Here(kEnd);

    S move;
    move.Variable("releaseIsPassed").GoIf(kOwn).Variable("releaseIsPicked").GoIf(kOurs);
    move.Variable("str").Text("down").Do({S::kSame, kNot}).GoIf(kUp).Variable("currentSelection").Number(kRows - 1).Do({S::kSame}).GoIf(kNext);
    move.Here(kUp).Variable("str").Text("up").Do({S::kSame, kNot}).GoIf(kOwn).Number(kRows - 1).Variable("currentSelection").Do({S::kLess}).GoIf(kNext);
    move.Here(kOwn).Variable("str").Call("navMenuBefore").Go(kEnd);
    move.Here(kNext);  // to our row
    row_method(move, "deactivate");
    method(move, "releaseRow", "activate");
    move.Text("releaseIsPicked").Number(1).Do({kSetVariable});
    run(move, "showRelease");
    move.Number(1).Call("setNavData").Go(kEnd);  // "SELECT" with its button, as on SAVE
    move.Here(kOurs);
    for (const char* way : {"left", "right"}) move.Variable("str").Text(way).Do({S::kSame}).GoIf(kChange);
    method(move, "releaseRow", "deactivate");  // and away from it
    move.Text("releaseIsPicked").Number(0).Do({kSetVariable});
    run(move, "showRelease");
    move.Text("currentSelection").Number(kRows).Do({kSetVariable}).Variable("str").Text("down").Do({S::kSame}).GoIf(kOff);
    move.Text("currentSelection").Number(kRows - 1).Do({kSetVariable}).Here(kOff);
    row_method(move, "activate");
    move.Variable("currentSelection").Number(kRows - 1).Do({S::kSubtract}).Call("setNavData").Go(kEnd);  // 1 on SAVE, 0 on the row above ours
    move.Here(kChange);
    sound(move, 1);
    run(move, "changeRelease");
    move.Here(kEnd);

    S save;  // asked for by SAVE alone
    const auto tell = [&](std::string_view message) { save.Text(message).Number(1).Variable("_global").Text("sendGameMessage").Do({kCallMethod, kPop}); };
    save.Variable("releaseIsOn").GoIf(kOwn);
    tell(kReleaseOff);
    save.Go(kEnd).Here(kOwn);
    tell(kReleaseOn);
    save.Here(kEnd).Number(0).Text("getControllerDataBefore").Do({kCallFunction, S::kReturn});

    S all;
    for (const std::string_view name : kChanged) all.Text(std::string(name) + "Before").Variable(name).Do({kSetVariable});
    all.Text("releaseIsOn").Number(1).Do({kSetVariable});
    for (const char* later : {"releaseIsPicked", "releaseIsPassed", "releaseWord", "releaseRow", "releaseGrey", "releaseYellow"}) all.Text(later).Number(0).Do({kSetVariable});
    Bytes steps = all.Done();
    for (const Bytes& more : {show.AsFunction("showRelease", ""), change.AsFunction("changeRelease", ""), create.AsFunction("createConfigMenu", ""),
                              fill.AsFunction("populateData", "args"), press.AsFunction("btnPress", "args"), move.AsFunction("navMenu", "str"),
                              save.AsFunction("getControllerData", "")})
        steps.insert(steps.end(), more.begin(), more.end());

    // The two texts get names, so that the steps can ask for them.
    Bytes names{2, 0};
    for (const auto& [clip, name] : {std::pair{texts->grey, std::string_view("releaseGreyText")}, {texts->yellow, std::string_view("releaseYellowText")}}) {
        names.insert(names.end(), {uint8_t(clip), uint8_t(clip >> 8)});
        names.insert(names.end(), name.begin(), name.end());
        names.push_back(0);
    }
    names.insert(names.begin(), {uint8_t(56 << 6 | names.size()), uint8_t(56 >> 2)});
    Bytes named(controls.begin(), controls.end());
    named.insert(named.begin() + std::ptrdiff_t(texts->end), names.begin(), names.end());
    Set(named, 4, named.size(), 4);
    return colours::AddBeforeInit(named, "GetConfigData", steps);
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
    change("flash/controlConfig.gfx", WithReleaseRow);
    change("flash/downloadableContent.gfx", [](View flash) {
        const auto named = WithWord(flash, "%downloadableContent", "CONTENT");
        return named ? OnlyMatchPacks(*named) : std::nullopt;
    });
    return zip;
}

}  // namespace sf3tsoereborn::menu
