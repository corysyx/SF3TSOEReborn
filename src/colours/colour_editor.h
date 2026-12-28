// The colour menu: which fighter and button, the boxes of colour, and what each press does. Standard library only; drawing is
// in colour_editor_draw.cpp, and colour_screen.cpp ties it to the game.
#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "colours/colour_set.h"
#include "colours/fighter_picture.h"
#include "colours/projectiles.h"
#include "lobby/switch_menu.h"

namespace sf3tsoereborn::colours {

using Palette = std::array<Colour, kColours>;  // 0 is see-through and isn't used

// The boxes that belong together: a run of shades of one thing, such as skin. Found from the colours, by where a run starts over.
struct Part { int first, last; const char* name = ""; };
std::vector<Part> FindParts(const Palette& palette, int fighter = 0);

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
    bool IsEffect() const { return row >= kFirstEffect; }
    bool Has(int colour) const { return colour > 0 && (!only_shown || !picture || picture->dots[size_t(colour)] > 0); }
};

// Another projectile, for the menu to pick from; in the order of ProjectileLooks.
struct LikeChoice {
    Palette colours{};
    std::shared_ptr<const Picture> picture;
};
// Makes a projectile look like that one, or like itself again (-1).
void MakeLike(Look& look, int like, const std::vector<LikeChoice>& choices);

// What the menu needs of a fighter, from the player's own files.
struct FighterFiles {
    std::vector<Look> looks;  // the buttons in the game's order, then the effects
    Changes changes;                         // the player's own, as saved
    std::vector<LikeChoice> choices;         // when he has projectiles
};

// A shade as its brightness, 0 to 31.
int Brightness(Colour colour);

class Presses {
public:
    using Time = std::chrono::steady_clock::time_point;
    enum Button : uint32_t {
        kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kA = 16, kB = 32, kX = 64, kY = 128, kLB = 256, kRB = 512, kLT = 1024,
        kRT = 2048, kStart = 4096, kBack = 8192,
    };
    uint32_t Read(const lobby::Pad& pad, Time now);  // what was pressed just now; a held direction repeats, faster after a while
    uint32_t Held() const { return held_; }

private:
    uint32_t held_ = 0;
    int repeats_ = 0;
    Time repeat_{};
};

class Editor {
public:
    enum class Screen { kPick, kBoxes, kSliders, kLeave, kLikes };
    enum class Wish { kNothing, kClose, kLoad, kSave, kSaveShow, kSaveLike };  // what the caller has to do now
    enum Slider { kTint, kRed, kGreen, kBlue, kShade, kSliders_ };
    static constexpr int kLikeColumns = 4;
    static constexpr std::array<const char*, 3> kLeaving{"SAVE", "DISCARD", "KEEP EDITING"};

    explicit Editor(int fighter, bool show_other = true) : fighter_(fighter), show_other_(show_other) {}

    void Loaded(FighterFiles files);  // after kLoad
    void Saved(bool worked);          // after kSave
    Wish Press(uint32_t buttons, uint32_t held);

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
    bool ShowsOther() const { return show_other_; }  // the other player's colours, online
    bool CanLookLike() const { return Current().thrown >= 0 && !files_.choices.empty(); }
    int LikeAt() const { return like_at_; }  // on kLikes; -1: like itself
    const std::vector<LikeChoice>& Choices() const { return files_.choices; }
    int LeavingAt() const { return leaving_; }
    bool CanPaste() const { return !copied_.empty(); }
    bool CanUndo() const { return !before_.empty(); }
    const std::string& Notice() const { return notice_; }

private:
    void TakeLook();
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
};

}  // namespace sf3tsoereborn::colours
