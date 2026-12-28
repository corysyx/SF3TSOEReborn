#include "colours/colour_editor.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <utility>

#include "colours/fighters.h"
#include "colours/tints.h"

namespace sf3tsoereborn::colours {
namespace {

constexpr int kColumns = 16;  // boxes in a row on the screen
constexpr uint32_t kDirections = Presses::kUp | Presses::kDown | Presses::kLeft | Presses::kRight;

uint8_t Limit(int part) { return uint8_t(std::clamp(part, 0, 31)); }

}  // namespace

int Brightness(Colour colour)
{
    return (colour.red * 5 + colour.green * 9 + colour.blue * 2 + 8) / 16;
}

std::vector<Part> FindParts(const Palette& palette, int fighter)
{
    // Ryu's, Ken's, Sean's and Akuma's suits have the same shades twice each for the top and the trousers. By number: fighters.h.
    if (fighter == 2 || fighter == 11 || fighter == 12)
        return {{1, 1}, {2, 15}, {16, 17}, {18, 31}, {32, 33}, {34, 47}, {48, 51}, {52, 53}, {54, 63}};
    if (fighter == 14) return {{1, 1}, {2, 15}, {16, 17}, {18, 31}, {32, 33}, {34, 47}, {48, 51}, {52, 63}};
    std::vector<Part> parts;
    for (int i = 1; i < kColours; ++i) {
        const Colour now = palette[size_t(i)], before = palette[size_t(i - 1)];
        const int up = i > 1 ? Brightness(now) - Brightness(before) : 99;
        const int apart = std::abs(now.red - before.red - up) + std::abs(now.green - before.green - up) + std::abs(now.blue - before.blue - up);
        // Shades go from light to dark, so a clear step up starts a new part, and so does a very different colour. One box on its own stays with the next.
        if (parts.empty() || ((up >= 4 || apart >= 24) && i - parts.back().first >= 2)) {
            parts.push_back({i, i});
        } else {
            parts.back().last = i;
        }
    }
    return parts;
}

void MakeLike(Look& look, int like, const std::vector<LikeChoice>& choices)
{
    const auto normal = look.normal ? look.normal : std::make_shared<const Look>(look);
    look = *normal;
    look.normal = normal;
    look.like = like >= 0 && like < int(choices.size()) && choices[size_t(like)].picture ? like : -1;
    if (look.like < 0) return;
    look.original = choices[size_t(like)].colours;
    look.picture = choices[size_t(like)].picture;
    look.row = SwapRow(look.thrown, like);
    look.parts.clear();
    look.also = -1;
    look.only_shown = true;
}

uint32_t Presses::Read(const lobby::Pad& pad, Time now)
{
    constexpr int kStick = 16000;
    constexpr uint8_t kTrigger = 100;
    uint32_t held = pad.buttons & kDirections;  // the same four bits as the game's
    if (pad.stick_y > kStick) held |= kUp;
    if (pad.stick_y < -kStick) held |= kDown;
    if (pad.stick_x < -kStick) held |= kLeft;
    if (pad.stick_x > kStick) held |= kRight;
    constexpr std::pair<uint16_t, uint32_t> kButtons[] = {{0x1000, kA}, {0x2000, kB}, {0x4000, kX}, {0x8000, kY},
                                                          {0x0100, kLB}, {0x0200, kRB}, {0x0010, kStart}, {0x0020, kBack}};
    for (const auto& [bit, button] : kButtons)
        if (pad.buttons & bit) held |= button;
    if (pad.left_trigger >= kTrigger) held |= kLT;
    if (pad.right_trigger >= kTrigger) held |= kRT;

    uint32_t pressed = held & ~held_;
    if (pressed & kDirections) {
        repeats_ = 0;
        repeat_ = now + std::chrono::milliseconds(350);
    } else if ((held & kDirections) && now >= repeat_) {
        pressed |= held & kDirections;
        repeat_ = now + std::chrono::milliseconds(++repeats_ > 8 ? 45 : 90);
    }
    held_ = held;
    return pressed;
}

void Editor::Loaded(FighterFiles files)
{
    files_ = std::move(files);
    if (files_.looks.empty()) files_.looks.emplace_back();
    if (look_ >= int(files_.looks.size()) || look_ >= int(kPicked.size())) look_ = 0;  // every fighter has other effects
    TakeLook();
}

void Editor::TakeLook()
{
    // A button's parts are the same for all of them, so that a part keeps its place.
    const Look& look = Current();
    parts_ = !look.parts.empty()                            ? look.parts
             : look.IsEffect() || fighter_ >= kFighters ? FindParts(Original())
                                                               : FindParts(files_.looks[0].original, fighter_);
    std::erase_if(parts_, [&](const Part& part) {
        for (int i = part.first; i <= part.last; ++i)
            if (look.Has(i)) return false;
        return true;
    });
    for (Part& part : parts_) {  // without the ends that it doesn't have
        while (!look.Has(part.first)) ++part.first;
        while (!look.Has(part.last)) --part.last;
    }
    own_ = Original();
    if (const auto found = files_.changes.find(Row()); found != files_.changes.end())
        for (const auto& [number, colour] : found->second) own_[size_t(number)] = colour;
    saved_ = own_;
    before_.clear();
}

bool Editor::HasOwn(const Look& look) const
{
    const auto found = files_.changes.find(look.row);
    return found != files_.changes.end() && std::ranges::any_of(found->second, [&](const auto& each) { return look.Has(each.first); });
}

Part Editor::Selected() const
{
    if (whole_part_)
        for (const Part& part : parts_)
            if (box_ >= part.first && box_ <= part.last) return part;
    return {box_, box_};
}

void Editor::Remember()
{
    constexpr size_t kMost = 100;
    if (!before_.empty() && before_.back() == own_) return;
    if (before_.size() == kMost) before_.erase(before_.begin());
    before_.push_back(own_);
}

void Editor::StartSliders()
{
    slider_start_ = own_;
    moved_ = {};
    tint_ = -1;
    slider_moved_ = false;
}

void Editor::ApplySliders()
{
    const Part part = Selected();
    for (int i = part.first; i <= part.last; ++i) {
        Colour colour = slider_start_[size_t(i)];
        if (tint_ >= 0) colour = Tinted(colour, tint_, Current().glows);
        colour = {Limit(colour.red + moved_[kRed] + moved_[kShade]), Limit(colour.green + moved_[kGreen] + moved_[kShade]),
                  Limit(colour.blue + moved_[kBlue] + moved_[kShade])};
        own_[size_t(i)] = colour;
    }
}

std::string Editor::SliderText(int slider) const
{
    if (slider == kTint) return tint_ < 0 ? "" : TintName(tint_);
    const Part part = Selected();
    if (part.first == part.last && slider != kShade) {
        const Colour colour = own_[size_t(part.first)];
        return std::to_string(slider == kRed ? colour.red : slider == kGreen ? colour.green : colour.blue);
    }
    const int moved = moved_[size_t(slider)];
    return (moved > 0 ? "+" : "") + std::to_string(moved);
}

float Editor::SliderPlace(int slider) const
{
    const Part part = Selected();
    if (part.first == part.last && slider != kShade) {
        const Colour colour = own_[size_t(part.first)];
        return float(slider == kRed ? colour.red : slider == kGreen ? colour.green : colour.blue) / 31.0f;
    }
    return float(moved_[size_t(slider)] + 31) / 62.0f;
}

void Editor::MoveBox(uint32_t buttons)
{
    if (whole_part_) {
        const int count = int(parts_.size());
        int at = 0;
        while (at < count - 1 && box_ > parts_[size_t(at)].last) ++at;
        if (buttons & (Presses::kRight | Presses::kDown)) at = (at + 1) % count;
        else at = (at + count - 1) % count;
        box_ = parts_[size_t(at)].first;
        return;
    }
    if (Current().only_shown) {  // few boxes: just the next one
        const int step = buttons & (Presses::kRight | Presses::kDown) ? 1 : kColours - 1;
        do box_ = (box_ + step) % kColours;
        while (!Current().Has(box_));
        return;
    }
    int row = box_ / kColumns, column = box_ % kColumns;
    if (buttons & Presses::kUp) row = (row + 3) % 4;
    if (buttons & Presses::kDown) row = (row + 1) % 4;
    if (buttons & Presses::kLeft) column = (column + kColumns - 1) % kColumns;
    if (buttons & Presses::kRight) column = (column + 1) % kColumns;
    const int to = row * kColumns + column;
    if (to) box_ = to;
    else box_ = buttons & Presses::kLeft ? kColumns - 1 : 1;  // box 0 is see-through
}

Editor::Wish Editor::PressPick(uint32_t buttons)
{
    if (buttons & Presses::kB) return Wish::kClose;
    if (buttons & (Presses::kUp | Presses::kDown)) {
        const int count = kEntries - kFirstFighter;
        fighter_ = kFirstFighter + (fighter_ - kFirstFighter + (buttons & Presses::kDown ? 1 : count - 1)) % count;
        return Wish::kLoad;
    }
    if (buttons & (Presses::kLeft | Presses::kRight)) {
        const int count = int(files_.looks.size());
        look_ = (look_ + (buttons & Presses::kRight ? 1 : count - 1)) % count;
        TakeLook();
    }
    if ((buttons & Presses::kX) && fighter_ < kFighters) {
        show_other_ = !show_other_;
        return Wish::kSaveShow;
    }
    if ((buttons & Presses::kY) && CanLookLike()) {
        screen_ = Screen::kLikes;
        like_at_ = Current().like;
        return Wish::kNothing;
    }
    if ((buttons & Presses::kA) && !parts_.empty()) {
        screen_ = Screen::kBoxes;
        box_ = parts_.size() > 1 && parts_[0].first == parts_[0].last ? parts_[1].first : parts_[0].first;
        if (!Current().stands && Drawing()) {  // the first part that the picture shows
            const auto shown = std::ranges::find_if(parts_, [this](const Part& part) {
                const auto& dots = Drawing()->dots;
                return std::any_of(dots.begin() + part.first, dots.begin() + part.last + 1, [](uint32_t n) { return n > 0; });
            });
            if (shown != parts_.end()) box_ = shown->first;
        }
        whole_part_ = true;
    }
    return Wish::kNothing;
}

Editor::Wish Editor::Save()
{
    std::map<int, Colour> changed;
    for (int i = 1; i < kColours; ++i)
        if (own_[size_t(i)] != Original()[size_t(i)]) changed[i] = own_[size_t(i)];
    if (const int also = Current().also; also >= 0) {
        auto& other = files_.changes[also];
        for (int i = 1; i < kColours; ++i) {
            if (!Current().Has(i)) continue;
            if (changed.contains(i)) other[i] = changed[i];
            else other.erase(i);
        }
        if (other.empty()) files_.changes.erase(also);
    }
    if (changed.empty()) files_.changes.erase(Row());
    else files_.changes[Row()] = std::move(changed);
    return Wish::kSave;
}

void Editor::Saved(bool worked)
{
    notice_ = worked ? "SAVED" : "IT COULDN'T BE SAVED";
    if (worked) saved_ = own_;
    if (worked && leave_after_save_) screen_ = Screen::kPick;
    else if (!worked && leave_after_save_) screen_ = Screen::kBoxes;
    leave_after_save_ = false;
}

Editor::Wish Editor::PressBoxes(uint32_t buttons)
{
    if (buttons & kDirections) MoveBox(buttons);
    if (buttons & (Presses::kLT | Presses::kRT)) whole_part_ = !whole_part_;
    if (buttons & Presses::kA) {
        screen_ = Screen::kSliders;
        slider_ = kTint;
        StartSliders();
    } else if (buttons & Presses::kB) {
        screen_ = Unsaved() ? Screen::kLeave : Screen::kPick;
        leaving_ = 0;
    }
    return Wish::kNothing;
}

// The chart of ready-made colours. Down from its last row goes on to the sliders.
void Editor::PressChart(uint32_t buttons)
{
    if (tint_ >= 0) {
        int row = tint_ / kTintColumns, column = tint_ % kTintColumns;
        if (buttons & Presses::kLeft) column = (column + kTintColumns - 1) % kTintColumns;
        if (buttons & Presses::kRight) column = (column + 1) % kTintColumns;
        if (buttons & Presses::kUp) row = std::max(row - 1, 0);
        if ((buttons & Presses::kDown) && ++row == kTintRows) {
            slider_ = kRed;
            return;
        }
        if (row * kTintColumns + column == tint_) return;
        if (!slider_moved_) Remember();
        tint_ = row * kTintColumns + column;
    } else {
        if (buttons & Presses::kDown) {  // straight to the sliders, without a tint
            slider_ = kRed;
            return;
        }
        Remember();
        tint_ = 0;
    }
    slider_moved_ = true;
    ApplySliders();
}

void Editor::PressSliders(uint32_t buttons)
{
    if (buttons & (Presses::kA | Presses::kB)) {
        screen_ = Screen::kBoxes;
        return;
    }
    if (slider_ == kTint) {
        if (buttons & kDirections) PressChart(buttons);
        return;
    }
    if (buttons & Presses::kUp) --slider_;  // from RED: back to the chart
    if (buttons & Presses::kDown) slider_ = (slider_ + 1) % kSliders_;
    if (!(buttons & (Presses::kLeft | Presses::kRight))) return;
    if (!slider_moved_) Remember();
    slider_moved_ = true;
    int& moved = moved_[size_t(slider_)];
    const int step = buttons & Presses::kRight ? 1 : -1;
    const Part part = Selected();
    if (part.first == part.last && slider_ != kShade) {
        // One box shows the colour's own numbers, so stop where they do.
        const Colour colour = own_[size_t(part.first)];
        const int value = slider_ == kRed ? colour.red : slider_ == kGreen ? colour.green : colour.blue;
        if (value + step >= 0 && value + step <= 31) moved += step;
    } else {
        moved = std::clamp(moved + step, -31, 31);
    }
    ApplySliders();
}

// A grid of all projectiles, the fighter's own first.
Editor::Wish Editor::PressLikes(uint32_t buttons)
{
    const int count = int(files_.choices.size()) + 1, rows = (count + kLikeColumns - 1) / kLikeColumns;
    int at = like_at_ + 1;
    const auto there = [&](int place) { return place < count && (place == 0 || files_.choices[size_t(place - 1)].picture); };
    if (buttons & (Presses::kLeft | Presses::kRight)) {
        do at = (at + (buttons & Presses::kRight ? 1 : count - 1)) % count;
        while (!there(at));
    } else if (buttons & (Presses::kUp | Presses::kDown)) {
        const int places = rows * kLikeColumns;
        do at = (at + (buttons & Presses::kDown ? kLikeColumns : places - kLikeColumns)) % places;
        while (!there(at));
    }
    like_at_ = at - 1;
    if (buttons & Presses::kB) screen_ = Screen::kPick;
    if (!(buttons & Presses::kA)) return Wish::kNothing;
    MakeLike(files_.looks[size_t(look_)], like_at_, files_.choices);
    TakeLook();
    screen_ = Screen::kPick;
    return Wish::kSaveLike;
}

Editor::Wish Editor::PressLeave(uint32_t buttons)
{
    const int count = int(kLeaving.size());
    if (buttons & Presses::kUp) leaving_ = (leaving_ + count - 1) % count;
    if (buttons & Presses::kDown) leaving_ = (leaving_ + 1) % count;
    if (buttons & Presses::kB) screen_ = Screen::kBoxes;
    else if (buttons & Presses::kA) {
        if (leaving_ == 0) {
            leave_after_save_ = true;
            return Save();
        }
        if (leaving_ == 1) TakeLook();
        screen_ = leaving_ == 1 ? Screen::kPick : Screen::kBoxes;
    }
    return Wish::kNothing;
}

Editor::Wish Editor::Press(uint32_t buttons, uint32_t held)
{
    if (buttons) notice_.clear();
    comparing_ = (screen_ == Screen::kBoxes || screen_ == Screen::kSliders) && (held & Presses::kRB);
    if (screen_ == Screen::kPick) return PressPick(buttons);
    if (screen_ == Screen::kLeave) return PressLeave(buttons);
    if (screen_ == Screen::kLikes) return PressLikes(buttons);

    // These work on the boxes and on the sliders.
    const Part part = Selected();
    const size_t count = size_t(part.last - part.first + 1);
    const Palette was = own_;
    if (buttons & Presses::kX) {
        copied_.assign(own_.begin() + part.first, own_.begin() + part.last + 1);
        notice_ = "COPIED";
    } else if (buttons & Presses::kBack) {
        // Back to the game's own colours
        Remember();
        std::copy_n(Original().begin() + part.first, count, own_.begin() + part.first);
        notice_ = "ORIGINAL COLOURS BACK";
    } else if ((buttons & Presses::kY) && !copied_.empty()) {
        Remember();
        for (size_t i = 0; i < count; ++i) own_[size_t(part.first) + i] = copied_[i * copied_.size() / count];
        notice_ = "PASTED";
    } else if ((buttons & Presses::kLB) && !before_.empty()) {
        own_ = before_.back();
        before_.pop_back();
        notice_ = "UNDONE";
    } else if (buttons & Presses::kStart) {
        return Save();
    }
    if (own_ != was) StartSliders();
    if (screen_ == Screen::kSliders) {
        PressSliders(buttons);
        return Wish::kNothing;
    }
    return PressBoxes(buttons);
}

}  // namespace sf3tsoereborn::colours
