// Skill Edit: pick a fighter, then what each special move and Super Art is made of. Standard library only; drawing is in
// skill_editor_draw.cpp, and skill_screen.cpp ties it to the game.
#pragma once

#include <cstdint>
#include <memory>

#include "colours/colour_editor.h"
#include "skills/skill_set.h"

namespace sf3tsoereborn::skills {

using Presses = colours::Presses;

class Editor {
public:
    enum class Wish { kNothing, kClose, kLoad, kSave };  // what the caller has to do now

    explicit Editor(int fighter) : fighter_(fighter) {}
    void Loaded(SkillSet set, std::shared_ptr<const colours::Picture> picture, const colours::Palette& palette);  // after kLoad
    void Saved(bool worked) { notice_ = worked ? "SAVED" : "COULDN'T SAVE"; }
    Wish Press(uint32_t buttons);

    int Fighter() const { return fighter_; }
    bool OnSkills() const { return on_skills_; }  // or on the fighters
    size_t RowAt() const { return row_; }
    const SkillSet& Set() const { return set_; }
    Element Of(const Skill& skill) const;
    const char* Notice() const { return notice_; }
    const colours::Picture* Picture() const { return picture_.get(); }
    const colours::Palette& Colours() const { return palette_; }

private:
    int fighter_;
    bool on_skills_ = false;
    size_t row_ = 0;
    SkillSet set_;
    std::shared_ptr<const colours::Picture> picture_;
    colours::Palette palette_{};
    const char* notice_ = "";
};

}  // namespace sf3tsoereborn::skills
