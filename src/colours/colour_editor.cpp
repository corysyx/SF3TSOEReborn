#include "colours/colour_editor.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <utility>

#include "colours/fighters.h"
#include "colours/gis.h"
#include "colours/part_names.h"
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

LikeChoice ReadLikeChoice(const ProjectileLook& look, std::span<const uint8_t> file, const Palette& colours)
{
    LikeChoice choice{colours, nullptr, nullptr};
    auto first = ReadPicture(file, size_t(look.show));
    if (!first) return choice;
    auto second = look.second ? ReadPicture(file, size_t(look.second)) : std::nullopt;
    const auto shared = [](const Picture& a, const Picture& b) {
        int both = 0;
        for (size_t i = 1; i < kColours; ++i) both += a.dots[i] && b.dots[i];
        return both;
    };
    std::array<bool, kColours> lower{}, upper{};
    for (int number = look.first; number <= look.last; ++number) {
        const auto picture = ReadPicture(file, size_t(number));
        if (!picture) continue;
        auto& of = second && shared(*picture, *second) > shared(*picture, *first) ? lower : upper;
        for (size_t i = 1; i < kColours; ++i)
            if (picture->dots[i]) of[i] = choice.more[i] = true;
    }
    for (int number = look.ends; look.ends && number <= look.to_end; ++number)
        if (const auto picture = ReadPicture(file, size_t(number)))
            for (size_t i = 1; i < kColours; ++i) choice.more[i] |= picture->dots[i] > 0;
    if (!second) {
        choice.picture = choice.alone = std::make_shared<const Picture>(std::move(*first));
        return choice;
    }
    // A colour that both have goes with the upper one.
    Piece top{"TOP PICTURE", {}}, bottom{"BOTTOM PICTURE", {}};
    for (int i = 1; i < kColours; ++i)
        if (upper[size_t(i)]) top.colours.push_back(i);
        else if (lower[size_t(i)]) bottom.colours.push_back(i);
    if (!top.colours.empty() && !bottom.colours.empty()) choice.drawings = {std::move(top), std::move(bottom)};
    const std::array both{std::move(*first), std::move(*second)};
    choice.picture = std::make_shared<const Picture>(Stack(both));
    choice.alone = std::make_shared<const Picture>(both[0]);
    return choice;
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
    look.drawings = choices[size_t(like)].drawings;
    look.more = choices[size_t(like)].more;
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
    // Start and Back together open the Esc menu, so Back pressed alone only counts once it's let go.
    const bool back_was = held_ & kBack;
    if (held & ~uint32_t(kBack)) only_back_ = false;
    else if (pressed & kBack) only_back_ = true;
    tapped_ = back_was && !held && only_back_;
    held_ = held;
    return pressed;
}

void Editor::Loaded(FighterFiles files)
{
    files_ = std::move(files);
    if (files_.looks.empty()) files_.looks.emplace_back();
    PickButton(0);
}

// The list for one of the buttons: his colours with it, his projectiles as it makes them, and what's the same for all.
void Editor::PickButton(int button)
{
    button_ = button;
    order_.clear();
    const bool fighter = fighter_ < kFighters;
    for (const int kind : {0, 1, 2}) {
        for (int i = 0; i < int(files_.looks.size()); ++i) {
            Look& look = files_.looks[size_t(i)];
            if ((look.thrown >= 0 ? 1 : look.IsEffect() || !fighter ? 2 : 0) != kind || (kind == 0 && fighter && look.row != RowOfLook(button))) continue;
            if (kind == 1) {
                const auto found = Swapped().looks.find(look.thrown);
                MakeLike(look, found == Swapped().looks.end() ? -1 : found->second, files_.choices);
            }
            order_.push_back(i);
        }
    }
    if (order_.empty()) order_.push_back(0);
    look_ = order_[0];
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
    if (const auto found = ChangesOf(Row()).find(Row()); found != ChangesOf(Row()).end())
        for (const auto& [number, colour] : found->second) own_[size_t(number)] = colour;
    saved_ = own_;
    before_.clear();
    FindPieces();
}

void Editor::FindPieces()
{
    pieces_.clear();
    const Look& look = Current();
    const auto add = [&](std::string name, std::initializer_list<Part> ranges) {
        Piece piece{std::move(name), {}};
        for (const Part& range : ranges)
            for (int i = range.first; i <= range.last; ++i)
                if (look.Has(i)) piece.colours.push_back(i);
        if (!piece.colours.empty()) pieces_.push_back(std::move(piece));
    };
    if (!look.IsEffect() && WearsGi(fighter_)) {  // these four have the same drawings under their clothes
        add("WHOLE SUIT", {{2, 15}, {18, 31}});
        add("TOP", {{2, 15}});
        add("TROUSERS", {{18, 31}});
        add("SKIN", {{34, 47}});
        if (fighter_ == 2) {
            std::erase(pieces_.back().colours, kBelt);
            add("HAIR", {{kBlack, kBlack}, {48, 51}});
            add("BELT", {{kBelt, kBelt}, {52, 53}});
            add("GLOVES", {{54, 60}});
            add("HEADBAND", {{61, 63}});
        } else if (fighter_ == 11) {
            add("HAIR", {{48, 51}});
            add("BELT", {{kBlack, kBlack}, {52, 53}});
            add("GLOVES", {{54, 63}});
        } else if (fighter_ == 12) {
            add("HAIR AND BELT", {{kBlack, kBlack}, {48, 53}});
            add("GLOVES", {{54, 63}});
        } else {
            add("HAIR", {{48, 51}});
            add("GLOVES AND BELT", {{52, 63}});
        }
        return;
    }
    if (!look.IsEffect())
        for (const NamedPart& part : NamedParts(fighter_)) {
            Piece piece{part.name, {}};
            for (const auto& range : part.ranges)
                for (int i = std::max(range.first, 1); i <= range.last; ++i)
                    if (look.Has(i)) piece.colours.push_back(i);
            if (!piece.colours.empty()) pieces_.push_back(std::move(piece));
        }
    if (!pieces_.empty()) return;
    const bool named = std::ranges::any_of(parts_, [](const Part& part) { return *part.name; });
    if (look.IsEffect() || (fighter_ >= kFighters && !named)) add("EVERYTHING", {{1, kColours - 1}});
    if (!look.drawings.empty()) pieces_.insert(pieces_.end(), look.drawings.begin(), look.drawings.end());
    else if (parts_.size() > 1)
        for (size_t i = 0; i < parts_.size(); ++i) add(*parts_[i].name ? parts_[i].name : "PART " + std::to_string(i + 1), {parts_[i]});
    if (pieces_.empty()) add("EVERYTHING", {{1, kColours - 1}});
}

void Editor::PickPiece(int piece)
{
    piece_ = piece;
    piece_from_ = -1;
    on_shadow_ = false;
    piece_start_.clear();
    std::vector<Colour> original;
    for (const int i : pieces_[size_t(piece)].colours) piece_start_.push_back(own_[size_t(i)]), original.push_back(Original()[size_t(i)]);
    const auto dye = FindDye(original, piece_start_, Current().glows);
    tones_ = dye ? Tones{dye->light, dye->shadow} : Tones{-2, -2};
    adjust_ = dye ? dye->adjust : Adjust{};
    column_ = tones_.light < 0 ? 0 : tones_.light % kTintColumns + 1;
    line_ = tones_.light < 0 ? kBrightRow : tones_.light / kTintColumns;
}

// Always from the original colours, so that trying many loses nothing. Colours that were made shade by shade are only made brighter or stronger.
void Editor::DyePiece()
{
    const Piece& piece = pieces_[size_t(piece_)];
    std::vector<Colour> shades;
    for (const int i : piece.colours) shades.push_back(Original()[size_t(i)]);
    if (tones_.light == -2) shades = piece_start_;
    shades = Dyed(shades, {std::max(tones_.light, -1), std::max(tones_.shadow, -1), adjust_}, Current().glows);
    for (size_t i = 0; i < shades.size(); ++i) own_[size_t(piece.colours[i])] = shades[i];
    piece_from_ = -100;  // no more blinking
}

bool Editor::CanWearGi() const { return WearsGi(fighter_) && !Current().IsEffect(); }

bool Editor::HasCopy() const { return copy_ && (copy_->fighter == fighter_ || (WearsGi(copy_->fighter) && WearsGi(fighter_))); }

// Each one shows on him right away.
Editor::Wish Editor::PressGi(uint32_t buttons)
{
    const int count = int(std::size(kGis));
    if (buttons & Presses::kLeft) gi_ = (gi_ + count - 1) % count;
    if (buttons & Presses::kRight) gi_ = (gi_ + 1) % count;
    if (buttons & Presses::kUp) gi_ = (gi_ + count - kGiColumns) % count;
    if (buttons & Presses::kDown) gi_ = (gi_ + kGiColumns) % count;
    own_ = InGi(Original(), saved_, kGis[size_t(gi_)]);
    if (buttons & Presses::kB) {
        TakeLook();
        screen_ = Screen::kPick;
    } else if (buttons & Presses::kA) {
        asked_from_ = Screen::kGi;
        leave_after_save_ = true;
        return Save();
    }
    return Wish::kNothing;
}

bool Editor::Differs(int piece, const Palette& from) const
{
    const auto& colours = pieces_[size_t(piece)].colours;
    const auto other = [&](int i) { return own_[size_t(i)] != from[size_t(i)]; };
    std::vector<int> rest = colours;  // without those of the parts in it
    bool holds = false;
    for (int i = 0; i < int(pieces_.size()); ++i) {
        const auto& inside = pieces_[size_t(i)].colours;
        if (i == piece || inside.size() >= colours.size() || !std::ranges::all_of(inside, [&](int c) { return std::ranges::contains(colours, c); })) continue;
        holds = true;
        if (std::ranges::none_of(inside, other)) return false;
        std::erase_if(rest, [&](int c) { return std::ranges::contains(inside, c); });
    }
    return holds ? rest.empty() || std::ranges::any_of(rest, other) : std::ranges::any_of(colours, other);
}

std::vector<std::string> Editor::NotSaved() const
{
    std::vector<int> changed;
    for (int i = 0; i < int(pieces_.size()); ++i) {
        // A whole suit comes before its parts, and then those needn't be said too.
        const auto& colours = pieces_[size_t(i)].colours;
        const bool said = std::ranges::any_of(changed, [&](int k) { return std::ranges::all_of(colours, [&](int c) { return std::ranges::contains(pieces_[size_t(k)].colours, c); }); });
        if (!said && Differs(i, saved_)) changed.push_back(i);
    }
    std::vector<std::string> names;
    for (const int i : changed) names.push_back(pieces_[size_t(i)].name);
    return names;
}

// Around the edges, and to the last part when there is none in that place.
void Editor::MovePiece(uint32_t buttons)
{
    const int count = int(pieces_.size()), rows = (count + kPiecesAcross - 1) / kPiecesAcross;
    int row = piece_ / kPiecesAcross, column = piece_ % kPiecesAcross;
    if (buttons & Presses::kUp) row = (row + rows - 1) % rows;
    if (buttons & Presses::kDown) row = (row + 1) % rows;
    if (buttons & Presses::kLeft) column = (column + kPiecesAcross - 1) % kPiecesAcross;
    if (buttons & Presses::kRight) column = (column + 1) % kPiecesAcross;
    const int to = std::min(row * kPiecesAcross + column, count - 1);
    if (to != piece_) PickPiece(to);
}

// The first step: a part. Everything about the whole look is here too.
Editor::Wish Editor::PressPieces(uint32_t buttons)
{
    if (buttons & kDirections) {
        MovePiece(buttons);
    } else if (buttons & Presses::kA) {
        PickPiece(piece_);
        before_piece_ = own_;
        tones_before_ = tones_;
        on_adjust_ = 0;
        screen_ = Screen::kColour;
    } else if (buttons & Presses::kStart) {
        if (!Unsaved()) {
            screen_ = Screen::kPick;
            return Wish::kNothing;
        }
        asked_from_ = Screen::kPieces;
        leave_after_save_ = true;
        return Save();
    } else if (buttons & Presses::kB) {
        screen_ = Unsaved() ? Screen::kLeave : Screen::kPick;
        asked_from_ = Screen::kPieces;
        leaving_ = 0;
    } else if (buttons & Presses::kX) {
        if (own_ == Original()) notice_ = "ALL PARTS ARE ORIGINAL";
        else screen_ = Screen::kReset, leaving_ = 0;
    } else if (buttons & Presses::kY) {
        screen_ = Screen::kBoxes;
        box_ = pieces_[size_t(piece_)].colours[0];
        if (!Current().stands && Drawing()) {  // the first part that the picture shows
            const auto& dots = Drawing()->dots;
            const auto shown = std::ranges::find_if(pieces_[size_t(piece_)].colours, [&](int i) { return dots[size_t(i)] > 0; });
            if (shown != pieces_[size_t(piece_)].colours.end()) box_ = *shown;
        }
        whole_part_ = true;
        before_.clear();
    }
    return Wish::kNothing;
}

void Editor::PressReset(uint32_t buttons)
{
    if (buttons & (Presses::kUp | Presses::kDown)) leaving_ = 1 - leaving_;
    if (buttons & Presses::kB) screen_ = Screen::kPieces;
    else if (buttons & Presses::kA) {
        screen_ = Screen::kPieces;
        if (leaving_ == 0) return;
        own_ = Original();
        PickPiece(piece_);
        notice_ = "ORIGINAL COLOURS BACK";
    }
}

// The second step: the part's colour, which shows right away. A button for each of the sliders goes to it, and back to the chart.
void Editor::PressColour(uint32_t buttons)
{
    if (buttons & (Presses::kA | Presses::kStart)) {
        PickPiece(piece_);
        screen_ = Screen::kPieces;
    } else if (buttons & Presses::kB) {
        own_ = before_piece_;
        PickPiece(piece_);
        screen_ = Screen::kPieces;
    } else if (buttons & Presses::kX) {
        for (const int i : pieces_[size_t(piece_)].colours) own_[size_t(i)] = Original()[size_t(i)];
        PickPiece(piece_);
    } else if (buttons & Presses::kLB) {
        on_adjust_ = on_adjust_ == 1 ? 0 : 1;
    } else if (buttons & Presses::kRB) {
        on_adjust_ = on_adjust_ == 2 ? 0 : 2;
    } else if ((buttons & Presses::kRT) && !on_adjust_) {  // the same chart, for the shadows only
        if (tones_.light < 0) {
            notice_ = "PICK A COLOUR FIRST";
            return;
        }
        on_shadow_ = !on_shadow_;
        const int tint = on_shadow_ ? tones_.shadow : tones_.light;
        column_ = tint % kTintColumns + 1, line_ = tint / kTintColumns;
    } else if (on_adjust_ && (buttons & (Presses::kLeft | Presses::kRight))) {
        int& at = on_adjust_ == 1 ? adjust_.brightness : adjust_.saturation;
        at = std::clamp(at + (buttons & Presses::kRight ? 1 : -1), -kMostAdjust, kMostAdjust);
        DyePiece();
    } else if (!on_adjust_ && (buttons & kDirections)) {
        MoveInChart(buttons);
    }
}

// Left and right go around, by way of ORIGINAL, which is as high as the chart. Up and down stop at its edges.
void Editor::MoveInChart(uint32_t buttons)
{
    constexpr int kWide = kTintColumns + 1;
    const int column = column_, line = line_;
    if (column_) line_ = std::clamp(line_ + (buttons & Presses::kDown ? 1 : 0) - (buttons & Presses::kUp ? 1 : 0), 0, kTintRows - 1);
    if (buttons & Presses::kLeft) column_ = (column_ + kWide - 1) % kWide;
    if (buttons & Presses::kRight) column_ = (column_ + 1) % kWide;
    if (column == column_ && line == line_) return;
    const int tint = line_ * kTintColumns + column_ - 1;
    if (column_ == 0) tones_ = on_shadow_ ? Tones{tones_.light, tones_.light} : Tones{-1, -1};  // for the shadows: as the rest
    else if (on_shadow_) tones_.shadow = tint;
    else tones_ = {tint, tones_.light >= 0 && tones_.shadow != tones_.light ? tones_.shadow : tint};
    DyePiece();
}

bool Editor::HasOwn(const Look& look) const
{
    const auto found = ChangesOf(look.row).find(look.row);
    return found != ChangesOf(look.row).end() && std::ranges::any_of(found->second, [&](const auto& each) { return look.Has(each.first); });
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
        colour = Adjusted(colour, {0, moved_[kSaturation]});
        own_[size_t(i)] = colour;
    }
}

std::string Editor::SliderText(int slider) const
{
    if (slider == kTint) return tint_ < 0 ? "" : TintName(tint_);
    const Part part = Selected();
    if (part.first == part.last && slider < kShade) {
        const Colour colour = own_[size_t(part.first)];
        return std::to_string(slider == kRed ? colour.red : slider == kGreen ? colour.green : colour.blue);
    }
    const int moved = moved_[size_t(slider)];
    return (moved > 0 ? "+" : "") + std::to_string(moved);
}

float Editor::SliderPlace(int slider) const
{
    const Part part = Selected();
    if (part.first == part.last && slider < kShade) {
        const Colour colour = own_[size_t(part.first)];
        return float(slider == kRed ? colour.red : slider == kGreen ? colour.green : colour.blue) / 31.0f;
    }
    const int most = slider == kSaturation ? kMostAdjust : 31;
    return float(moved_[size_t(slider)] + most) / float(2 * most);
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
    const auto look = [this](int place) {
        look_ = order_[size_t(place)];
        TakeLook();
    };
    const bool buttons_first = fighter_ < kFighters;  // the life bars and such have no buttons
    if (step_ == Step::kFighter) {
        if (buttons & Presses::kB) return Wish::kClose;
        if (buttons & (Presses::kUp | Presses::kDown)) {
            const int count = kEntries - kFirstFighter;
            fighter_ = kFirstFighter + (fighter_ - kFirstFighter + (buttons & Presses::kDown ? 1 : count - 1)) % count;
            return Wish::kLoad;
        }
        if (buttons & (Presses::kA | Presses::kRight)) step_ = buttons_first ? Step::kButton : Step::kThing;
        return Wish::kNothing;
    }
    if (buttons & Presses::kB) {
        step_ = step_ == Step::kThing && buttons_first ? Step::kButton : Step::kFighter;
        PickButton(button_);
        return Wish::kNothing;
    }
    // Whole looks are copied where they are picked, so that it can't happen while colouring.
    if ((buttons & Presses::kBack) && step_ == Step::kButton) {
        copy_ = WholeLook{fighter_, files_.looks[size_t(button_)].original, Swapped()};
        if (const auto changed = files_.changes.find(RowOfLook(button_)); changed != files_.changes.end())
            for (const auto& [number, colour] : changed->second) copy_->colours[size_t(number)] = colour;
        notice_ = std::string("COPIED THE WHOLE LOOK OF ") + LookName(fighter_, button_);
        return Wish::kNothing;
    }
    if ((buttons & Presses::kStart) && step_ == Step::kButton && HasCopy()) {
        // What differs from the colours that this one had. For another fighter only the suit goes over.
        const int row = RowOfLook(button_);
        const bool all = copy_->fighter == fighter_;
        auto& to = files_.changes[row];
        const Palette& original = files_.looks[size_t(button_)].original;
        for (int i = 1; i < kColours; ++i) {
            if (!all && !(i >= kTopFirst && i <= kTopLast) && !(i >= kTrousersFirst && i <= kTrousersLast)) continue;
            if (copy_->colours[size_t(i)] == original[size_t(i)]) to.erase(i);
            else to[i] = copy_->colours[size_t(i)];
        }
        if (all && fighter_ == 2 && to.contains(kBlack)) to.try_emplace(kBelt, copy_->colours[size_t(kBelt)]);
        if (to.empty()) files_.changes.erase(row);
        if (all) files_.swaps[size_t(button_)] = copy_->swaps;
        PickButton(button_);
        return Wish::kSaveLook;
    }
    if (step_ == Step::kButton) {
        // A row for the original, for each colour pack and for the custom ones; up and down go to the next one that there is.
        int to = button_;
        if (buttons & (Presses::kLeft | Presses::kRight)) {
            const int first = to / kLooksEach * kLooksEach, count = LooksOf(fighter_, to / kLooksEach);
            to = first + (to - first + (buttons & Presses::kRight ? 1 : count - 1)) % count;
        }
        if (buttons & (Presses::kUp | Presses::kDown))
            for (int row = button_ / kLooksEach, tries = kLookRows; tries > 0; --tries) {
                row = (row + (buttons & Presses::kDown ? 1 : kLookRows - 1)) % kLookRows;
                to = row * kLooksEach + std::min(button_ % kLooksEach, std::max(LooksOf(fighter_, row) - 1, 0));  // Gill has only two of his own
                if (HasLook(to)) break;
            }
        if (to != button_ && HasLook(to)) PickButton(to);
        if (buttons & Presses::kA) step_ = Step::kThing;
        return Wish::kNothing;
    }
    if (buttons & (Presses::kUp | Presses::kDown)) {
        const int count = int(order_.size()), at = int(std::ranges::find(order_, look_) - order_.begin());
        look((at + (buttons & Presses::kDown ? 1 : count - 1)) % count);
        return Wish::kNothing;
    }
    if (buttons & (Presses::kLB | Presses::kRB)) return PressSize(buttons);
    if ((buttons & Presses::kRT) && CanLookLike()) return Wish::kTry;
    if ((buttons & Presses::kY) && CanWearGi()) {
        screen_ = Screen::kGi;
        return PressGi(0);
    }
    // A is for the colours, whatever it is. A projectile can also be another one.
    if (buttons & Presses::kA) OpenPieces();
    else if ((buttons & Presses::kY) && CanLookLike()) screen_ = Screen::kLikes, like_at_ = Current().like;
    return Wish::kNothing;
}

void Editor::OpenPieces()
{
    // A projectile's colours belong to the button, also when it looks like itself.
    Look& look = files_.looks[size_t(look_)];
    if (look.thrown >= 0 && look.like < 0) {
        const int itself = AllThrown()[size_t(look.thrown)].looks;
        if (itself >= 0 && itself < int(files_.choices.size()) && files_.choices[size_t(itself)].picture) {
            const Palette before = own_;
            MakeLike(look, itself, files_.choices);
            TakeLook();
            for (int i = 1; i < kColours; ++i)
                if (look.Has(i)) own_[size_t(i)] = before[size_t(i)];
            saved_ = own_;
        }
    }
    if (pieces_.empty()) return;
    screen_ = Screen::kPieces;
    on_adjust_ = 0;
    PickPiece(0);
}

Editor::Wish Editor::Save()
{
    if (const Look& look = Current(); look.like >= 0) files_.swaps[size_t(button_)].looks[look.thrown] = look.like;
    std::map<int, Colour> changed;
    for (int i = 1; i < kColours; ++i)
        if (own_[size_t(i)] != Original()[size_t(i)]) changed[i] = own_[size_t(i)];
    // Without one of its own, Ryu's belt goes with his hair.
    if (fighter_ == 2 && !Current().IsEffect() && changed.contains(kBlack)) changed.try_emplace(kBelt, own_[size_t(kBelt)]);
    if (const int also = Current().also; also >= 0) {
        auto& other = files_.changes[also];
        for (int i = 1; i < kColours; ++i) {
            if (!Current().Has(i)) continue;
            if (changed.contains(i)) other[i] = changed[i];
            else other.erase(i);
        }
        if (other.empty()) files_.changes.erase(also);
    }
    if (changed.empty()) ChangesOf(Row()).erase(Row());
    else ChangesOf(Row())[Row()] = std::move(changed);
    return Wish::kSave;
}

void Editor::Saved(bool worked)
{
    notice_ = worked ? "SAVED" : "IT COULDN'T BE SAVED";
    if (worked) saved_ = own_;
    if (worked && leave_after_save_) screen_ = Screen::kPick;
    else if (!worked && leave_after_save_) screen_ = asked_from_;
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
        screen_ = Screen::kPieces;  // that one asks
        PickPiece(piece_);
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
    if (part.first == part.last && slider_ < kShade) {
        // One box shows the colour's own numbers, so stop where they do.
        const Colour colour = own_[size_t(part.first)];
        const int value = slider_ == kRed ? colour.red : slider_ == kGreen ? colour.green : colour.blue;
        if (value + step >= 0 && value + step <= 31) moved += step;
    } else {
        const int most = slider_ == kSaturation ? kMostAdjust : 31;
        moved = std::clamp(moved + step, -most, most);
    }
    ApplySliders();
}

Editor::Wish Editor::PressSize(uint32_t buttons)
{
    if (Current().like < 0) return Wish::kNothing;
    const int size = std::clamp(Size() + (buttons & Presses::kRB ? kSizeStep : -kSizeStep), kSmallest, kBiggest);
    if (size == Size()) return Wish::kNothing;
    files_.swaps[size_t(button_)].sizes[Row()] = size;
    return Wish::kSaveLike;
}

void Editor::Try(TryOut out)
{
    if (out.poses.empty() || out.flies.empty() || out.burst.empty()) return;
    try_ = std::move(out);
    try_from_ = -1;
    screen_ = Screen::kTry;
}

bool Editor::HasLook(int look) const
{
    return look >= 0 && look < int(files_.looks.size()) && files_.looks[size_t(look)].there && files_.looks[size_t(look)].row == RowOfLook(look);
}

bool Editor::HasOwnLook(int button) const
{
    return files_.changes.contains(RowOfLook(button)) || files_.swaps[size_t(button)] != Swaps{};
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
    Look& look = files_.looks[size_t(look_)];
    MakeLike(look, like_at_, files_.choices);
    if (look.like >= 0) files_.swaps[size_t(button_)].looks[look.thrown] = look.like;
    else files_.swaps[size_t(button_)].looks.erase(look.thrown);
    TakeLook();
    screen_ = Screen::kPick;
    return Wish::kSaveLikeAndTry;
}

Editor::Wish Editor::PressLeave(uint32_t buttons)
{
    const int count = int(kLeaving.size());
    if (buttons & Presses::kUp) leaving_ = (leaving_ + count - 1) % count;
    if (buttons & Presses::kDown) leaving_ = (leaving_ + 1) % count;
    if (buttons & Presses::kB) screen_ = asked_from_;
    else if (buttons & Presses::kA) {
        if (leaving_ == 0) {
            leave_after_save_ = true;
            return Save();
        }
        if (leaving_ == 1) TakeLook();
        screen_ = leaving_ == 1 ? Screen::kPick : asked_from_;
    }
    return Wish::kNothing;
}

Editor::Wish Editor::Press(uint32_t buttons, uint32_t held)
{
    const bool tap = buttons & Presses::kBackTap;
    buttons &= ~uint32_t(Presses::kBackTap);
    // Only on the first page: Back copies a look on the next one, and X, which this was before, is "original" on those after it.
    if (tap && screen_ == Screen::kPick && step_ == Step::kFighter && fighter_ < kFighters) {
        show_other_ = !show_other_;
        return Wish::kSaveShow;
    }
    if (buttons) notice_.clear();
    comparing_ = (screen_ == Screen::kBoxes || screen_ == Screen::kSliders) && (held & Presses::kRB);
    if (screen_ == Screen::kPick) return PressPick(buttons);
    if (screen_ == Screen::kLeave) return PressLeave(buttons);
    if (screen_ == Screen::kLikes) return PressLikes(buttons);
    if (screen_ == Screen::kPieces) return PressPieces(buttons);
    if (screen_ == Screen::kColour || screen_ == Screen::kReset) {
        screen_ == Screen::kColour ? PressColour(buttons) : PressReset(buttons);
        return Wish::kNothing;
    }
    if (screen_ == Screen::kGi) return PressGi(buttons);
    if (screen_ == Screen::kTry) {
        if (buttons & Presses::kB) screen_ = Screen::kPick;
        if (buttons & Presses::kA) OpenPieces();
        else if (buttons & Presses::kY) screen_ = Screen::kLikes, like_at_ = Current().like;
        return buttons & (Presses::kLB | Presses::kRB) ? PressSize(buttons) : Wish::kNothing;
    }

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
