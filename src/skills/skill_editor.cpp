#include "skills/skill_editor.h"

#include <utility>

namespace sf3tsoereborn::skills {

void Editor::Loaded(SkillSet set, std::shared_ptr<const colours::Picture> picture, const colours::Palette& palette)
{
    set_ = std::move(set);
    picture_ = std::move(picture);
    palette_ = palette;
    row_ = 0;
    notice_ = "";
}

Element Editor::Of(const Skill& skill) const
{
    const auto found = set_.find(skill.name);
    return found == set_.end() ? Element::kNone : found->second;
}

Editor::Wish Editor::Press(uint32_t buttons)
{
    if (!buttons) return Wish::kNothing;
    notice_ = "";
    if (!on_skills_) {
        if (buttons & Presses::kB) return Wish::kClose;
        if (buttons & (Presses::kUp | Presses::kDown)) {
            constexpr int kFirst = 1, kCount = kFighters - kFirst;  // without Gill
            fighter_ = kFirst + (fighter_ - kFirst + (buttons & Presses::kDown ? 1 : kCount - 1)) % kCount;
            return Wish::kLoad;
        }
        on_skills_ = buttons & (Presses::kA | Presses::kRight);
        return Wish::kNothing;
    }
    const auto& skills = SkillsOf(fighter_);
    if (buttons & Presses::kB) {
        on_skills_ = false;
        return Wish::kNothing;
    }
    if (buttons & Presses::kDown) row_ = (row_ + 1) % skills.size();
    if (buttons & Presses::kUp) row_ = (row_ + skills.size() - 1) % skills.size();
    constexpr int kKinds = int(Element::kCount);
    const Skill& skill = skills[row_];
    const int now = int(Of(skill));
    int next = now;
    if (buttons & (Presses::kRight | Presses::kA)) next = (now + 1) % kKinds;
    if (buttons & Presses::kLeft) next = (now + kKinds - 1) % kKinds;
    if (buttons & Presses::kX) {  // all of them like this one
        for (const Skill& each : skills) set_[each.name] = Element(now);
    } else if (buttons & Presses::kY) {
        set_.clear();
    } else if (next == now) {
        return Wish::kNothing;
    } else {
        set_[skill.name] = Element(next);
    }
    std::erase_if(set_, [](const auto& entry) { return entry.second == Element::kNone; });
    return Wish::kSave;  // each change is saved at once, there's nothing to lose
}

}  // namespace sf3tsoereborn::skills
