// What the player gives each special move and Super Art: fire, lightning or ice. Only how it looks: the move and its hits stay the
// game's. Kept in data/skills/NN.txt. Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "colours/colour_set.h"

namespace sf3tsoereborn::skills {

inline constexpr int kFighters = 20;  // by the game's number, as in colours/fighters.h

enum class Element : uint8_t { kNone, kFire, kLightning, kIce, kCount };
constexpr const char* NameOf(Element element)
{
    constexpr const char* kNames[] = {"NORMAL", "FIRE", "LIGHTNING", "ICE"};
    return kNames[size_t(element)];
}

struct Skill {
    std::string name;
    bool super = false;
    std::vector<int> numbers;  // the game's, while the move goes on; an EX move sometimes has its own
};
// The special moves, then the Super Arts. Moves that the game has under the same number are one.
const std::vector<Skill>& SkillsOf(int fighter);

using SkillSet = std::map<std::string, Element, std::less<>>;  // by name; a normal move isn't in it
Element ElementOf(const SkillSet& set, int fighter, bool super, int number);

std::string ToText(const SkillSet& set);
std::optional<SkillSet> FromText(std::string_view text, int fighter, std::string* problem = nullptr);

// Someone's colours as they burn, are struck by lightning or freeze. `frame` counts from the hit: fire and lightning flicker.
std::array<colours::Colour, colours::kColours> Painted(const std::array<colours::Colour, colours::kColours>& own, Element element, int frame);

}  // namespace sf3tsoereborn::skills
