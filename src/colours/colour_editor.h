// The colour menu: which fighter and button, the boxes of colour, and what each press does. Standard library only; drawing is
// in colour_editor_draw.cpp, and colour_screen.cpp ties it to the game.
#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "colours/colour_set.h"
#include "colours/fighter_picture.h"
#include "colours/projectiles.h"
#include "colours/tints.h"
#include "lobby/switch_menu.h"

namespace sf3tsoereborn::colours {

using Palette = std::array<Colour, kColours>;  // 0 is see-through and isn't used

// The boxes that belong together: a run of shades of one thing, such as skin. Found from the colours, by where a run starts over.
struct Part { int first, last; const char* name = ""; };
std::vector<Part> FindParts(const Palette& palette, int fighter = 0);

// What the menu offers to colour in one go, by the numbers of its colours.
struct Piece {
    std::string name;
    std::vector<int> colours;
};

// One set of colours that can be edited: what a button gives the fighter, or one of the effects.
struct Look {
    int row = 0;               // in the fighter's colour file, and in Changes
    std::string button, what;  // effects have no button
    Palette original{};
    std::shared_ptr<const Picture> picture;  // null when it couldn't be read
    bool stands = true;                      // on the ground; otherwise it's drawn in the middle
    bool glows = false;                      // tints leave it white in the middle
    std::vector<Part> parts;                 // empty: found from the colours
    int also = -1;                           // another row that gets the same changes
    bool only_shown = false;                 // only the colours that are in the picture; others in this row belong to something else
    int thrown = -1, like = -1;              // a projectile that can look like another one, and which it does (projectiles.h)
    std::shared_ptr<const Look> normal;      // the same without that
    bool there = true;                       // false: an outfit that he doesn't have, such as a colour pack's without the pack
    std::vector<Piece> drawings;             // of a projectile that is two in turn: the colours of each
    std::array<bool, kColours> more{};       // colours that it has at other times than in the picture
    bool IsEffect() const { return IsEffectRow(row); }
    bool Has(int colour) const { return colour > 0 && (!only_shown || !picture || picture->dots[size_t(colour)] > 0 || more[size_t(colour)]); }
};

// Another projectile, for the menu to pick from; in the order of ProjectileLooks.
struct LikeChoice {
    Palette colours{};
    std::shared_ptr<const Picture> picture;
    std::shared_ptr<const Picture> alone;    // only the first of two drawings, where many are shown at once
    std::vector<Piece> drawings{};
    std::array<bool, kColours> more{};
};
// With all the colours that it has while it flies and when it ends. `file`: of its pictures; no picture when that can't be read.
LikeChoice ReadLikeChoice(const ProjectileLook& look, std::span<const uint8_t> file, const Palette& colours);
// Makes a projectile look like that one, or like itself again (-1).
void MakeLike(Look& look, int like, const std::vector<LikeChoice>& choices);

// Everything for seeing a projectile thrown.
struct TryOut {
    std::vector<Picture> poses;  // as in ThrowOf, then how he stands
    Palette fighter{};
    std::vector<Picture> flies;
    Picture stands, hurt;        // the other one
    Palette target{};
    std::vector<Picture> burst;  // as in kBurst
    Palette sparks{};
};

// What the menu needs of a fighter, from the player's own files.
struct FighterFiles {
    std::vector<Look> looks;  // the outfits, each at its number of the kLooks, then the effects
    Changes changes;                         // the player's own, as saved
    std::vector<LikeChoice> choices;         // when he has projectiles
    ButtonSwaps swaps;                       // what each button does to his projectiles
};

// A shade as its brightness, 0 to 31.
int Brightness(Colour colour);

class Presses {
public:
    using Time = std::chrono::steady_clock::time_point;
    enum Button : uint32_t {
        kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kA = 16, kB = 32, kX = 64, kY = 128, kLB = 256, kRB = 512, kLT = 1024,
        kRT = 2048, kStart = 4096, kBack = 8192,
        kBackTap = 16384,  // never from Read: see BackTapped
    };
    uint32_t Read(const lobby::Pad& pad, Time now);  // what was pressed just now; a held direction repeats, faster after a while
    uint32_t Held() const { return held_; }
    bool BackTapped() const { return tapped_; }  // as of the last Read: Back was pressed and let go, with no other button in between
    void Forget() { only_back_ = false; }        // the buttons are somebody else's from now on

private:
    bool only_back_ = false, tapped_ = false;
    uint32_t held_ = 0;
    int repeats_ = 0;
    Time repeat_{};
};

class Editor {
public:
    // kPieces is the first step of changing colours: a part. kColour is the second: its colour. kReset asks before all of them go back.
    enum class Screen { kPick, kBoxes, kSliders, kLeave, kLikes, kTry, kPieces, kColour, kReset, kGi };
    enum class Wish { kNothing, kClose, kLoad, kSave, kSaveShow, kSaveLike, kSaveLikeAndTry, kSaveLook, kTry };  // what the caller has to do now
    enum Slider { kTint, kRed, kGreen, kBlue, kShade, kSaturation, kSliders_ };
    static constexpr int kLikeColumns = 5, kGiColumns = 2;
    static constexpr std::array<const char*, 3> kLeaving{"SAVE AND EXIT", "EXIT WITHOUT SAVING", "KEEP EDITING"};
    static constexpr std::array<const char*, 2> kResetting{"KEEP MY COLOURS", "ALL PARTS TO ORIGINAL"};
    static constexpr int kPiecesAcross = 2;

    explicit Editor(int fighter, bool show_other = true) : fighter_(fighter), show_other_(show_other) {}

    void Loaded(FighterFiles files);  // after kLoad
    void Saved(bool worked);          // after kSave
    void Try(TryOut out);             // after kTry
    Wish Press(uint32_t buttons, uint32_t held);

    // An outfit is a whole look: his colours, and his projectiles with theirs. By its number of the kLooks: its button, and its colour pack.
    int Button() const { return button_; }
    bool HasLook(int look) const;
    const Swaps& Swapped() const { return files_.swaps[size_t(button_)]; }
    const ButtonSwaps& AllSwaps() const { return files_.swaps; }
    // Between Ryu, Ken, Sean and Akuma only the suit goes over: each keeps his own skin, hair and projectiles.
    bool HasCopy() const;
    // Picking goes in steps, and only one thing can change in each: a fighter, the button whose look it is, then what of that look.
    // `Order` is the list of the last step from top to bottom, as places in Looks.
    enum class Step { kFighter, kButton, kThing };
    Step PickStep() const { return step_; }
    bool OnList() const { return step_ == Step::kThing; }
    bool HasOwnLook(int button) const;  // anything of the player's on that button
    const std::vector<int>& Order() const { return order_; }
    // A part, and its colour in the chart, which has the original colours as its first column.
    const std::vector<Piece>& Pieces() const { return pieces_; }
    int PieceAt() const { return piece_; }
    int ChartColumn() const { return column_; }
    int ChartRow() const { return line_; }
    struct Tones { int light, shadow; bool operator==(const Tones&) const = default; };  // -1: the original colours, -2: some others
    const Tones& PieceTones() const { return tones_; }  // of the piece that's picked
    bool OnShadow() const { return on_shadow_; }    // the chart is for the shadows only
    // How that part was when its colour was opened: what B goes back to.
    const Tones& TonesBefore() const { return tones_before_; }
    const Palette& Before() const { return before_piece_; }
    // Whether the part isn't as in `from`. One that has others in it, such as a whole suit, only when all of those aren't.
    bool Differs(int piece, const Palette& from) const;
    std::vector<std::string> NotSaved() const;  // the names of the parts that were changed since
    // What the arrows are on: 0 the chart, 1 brightness, 2 saturation.
    int OnAdjust() const { return on_adjust_; }
    Adjust PieceAdjust() const { return adjust_; }
    double PieceFor(double now) const { return now - (piece_from_ < 0 ? piece_from_ = now : piece_from_); }  // since it was picked

    Screen On() const { return screen_; }
    int Fighter() const { return fighter_; }
    const std::vector<Look>& Looks() const { return files_.looks; }  // never empty after Loaded
    int LookAt() const { return look_; }
    const Look& Current() const { return files_.looks[size_t(look_)]; }
    int Row() const { return Current().row; }
    const Palette& Original() const { return Current().original; }
    const Palette& Own() const { return own_; }
    const std::shared_ptr<const Picture>& Drawing() const { return Current().picture; }
    const Changes& AllChanges() const { return files_.changes; }  // what to save after kSave
    bool HasOwn() const { return HasOwn(Current()); }
    bool HasOwn(const Look& look) const;
    bool Unsaved() const { return own_ != saved_; }
    bool Comparing() const { return comparing_; }
    bool WholePart() const { return whole_part_; }
    const std::vector<Part>& Parts() const { return parts_; }
    Part Selected() const;  // one box, or all of its part
    int Box() const { return box_; }
    int SliderAt() const { return slider_; }
    std::string SliderText(int slider) const;
    float SliderPlace(int slider) const;  // 0 to 1; not for the tints
    int Tint() const { return tint_; }        // in the chart; -1: none yet
    bool ShowsOther() const { return show_other_; }  // the other player's colours and projectiles, online
    void SetShowsOther(bool show) { show_other_ = show; }  // it was switched in the Esc menu
    const TryOut& Trying() const { return try_; }
    double TryingFor(double now) const { return now - (try_from_ < 0 ? try_from_ = now : try_from_); }  // since the first time it's asked
    bool CanLookLike() const { return Current().thrown >= 0 && !files_.choices.empty(); }
    bool HasSize() const { return Swapped().sizes.contains(Row()); }  // the player's own, not the one that fits
    int Size() const { return Current().like < 0 ? 100 : SizeOf(Swapped().sizes, Current().thrown, Current().like); }  // of the projectile, in percent
    int LikeAt() const { return like_at_; }  // on kLikes; -1: like itself
    const std::vector<LikeChoice>& Choices() const { return files_.choices; }
    bool CanWearGi() const;  // the look that's picked
    int GiAt() const { return gi_; }
    int LeavingAt() const { return leaving_; }  // also on kReset
    bool CanPaste() const { return !copied_.empty(); }
    bool CanUndo() const { return !before_.empty(); }
    const std::string& Notice() const { return notice_; }

private:
    void TakeLook();
    void FindPieces();
    void PickButton(int button);
    void OpenPieces();
    Changes& ChangesOf(int row) { return row >= kFirstSwap ? files_.swaps[size_t(button_)].colours : files_.changes; }
    const Changes& ChangesOf(int row) const { return row >= kFirstSwap ? Swapped().colours : files_.changes; }
    void PickPiece(int piece);
    void DyePiece();
    void MovePiece(uint32_t buttons);
    Wish PressPieces(uint32_t buttons);
    void PressColour(uint32_t buttons);
    void MoveInChart(uint32_t buttons);
    void PressReset(uint32_t buttons);
    Wish PressGi(uint32_t buttons);
    void Remember();
    void StartSliders();
    void ApplySliders();
    void MoveBox(uint32_t buttons);
    Wish PressPick(uint32_t buttons);
    Wish PressBoxes(uint32_t buttons);
    void PressChart(uint32_t buttons);
    void PressSliders(uint32_t buttons);
    Wish PressLeave(uint32_t buttons);
    Wish PressLikes(uint32_t buttons);
    Wish PressSize(uint32_t buttons);
    Wish Save();

    Screen screen_ = Screen::kPick;
    int fighter_, look_ = 0;
    FighterFiles files_;
    Palette own_{}, saved_{};
    std::vector<Part> parts_;
    std::vector<Palette> before_;  // for Undo
    std::vector<Colour> copied_;
    int box_ = 1, slider_ = 0, leaving_ = 0, tint_ = -1, like_at_ = -1;
    bool show_other_ = true, whole_part_ = true, comparing_ = false, leave_after_save_ = false, slider_moved_ = false;
    Palette slider_start_{};
    std::array<int, kSliders_> moved_{};  // how far each slider is from where it started
    std::string notice_;
    TryOut try_;
    Step step_ = Step::kFighter;
    int button_ = 0;
    struct WholeLook { int fighter; Palette colours; Swaps swaps; };
    std::optional<WholeLook> copy_;
    Tones tones_{-1, -1};
    bool on_shadow_ = false;
    Adjust adjust_;
    int on_adjust_ = 0;
    Tones tones_before_{-1, -1};
    Palette before_piece_{};
    std::vector<Colour> piece_start_;  // what the sliders start from when it's in colours of the player's own
    int gi_ = 0;
    std::vector<int> order_;
    std::vector<Piece> pieces_;
    int piece_ = 0, column_ = 0, line_ = 0;
    mutable double piece_from_ = -1;
    Screen asked_from_ = Screen::kBoxes;  // kLeave
    mutable double try_from_ = -1;
};

}  // namespace sf3tsoereborn::colours
