#include "skills/skill_set.h"

#include <algorithm>

namespace sf3tsoereborn::skills {
namespace {

// The numbers are those of the game's command lists (docs/skills.md).
std::array<std::vector<Skill>, kFighters> Make()
{
    constexpr bool kSuper = true;
    return {{
        {},  // Gill can't be picked
        {{"FLASH CHOP", false, {0x10}}, {"AIR KNEE SMASH", false, {0x11}}, {"POWER BOMB", false, {0x12}}, {"SPIRAL DDT", false, {0x18}},
         {"SLASH ELBOW", false, {0x1A}}, {"AIR STAMPEDE", false, {0x16, 0x19}}, {"HYPER BOMB", kSuper, {0x13}},
         {"BOOMERANG RAID", kSuper, {0x14}}, {"STUN GUN HEADBUTT", kSuper, {0x15}}},
        {{"HADOKEN", false, {0x10}}, {"SHORYUKEN", false, {0x11}}, {"TATSUMAKI", false, {0x12}}, {"JOUDAN KICK", false, {0x17}},
         {"AIR TATSUMAKI", false, {0x16}}, {"SHINKUU HADOKEN", kSuper, {0x13}}, {"SHIN SHORYUKEN", kSuper, {0x15}},
         {"DENJIN HADOKEN", kSuper, {0x14}}},
        {{"ZESSHOU HOHOU", false, {0x12}}, {"TETSUZAN KOU", false, {0x18}}, {"NISHOU KYAKU", false, {0x11}}, {"KOBOKUSHI", false, {0x10}},
         {"ZENPOU TENSHIN", false, {0x16}}, {"YOU HOU", kSuper, {0x13}}, {"SOURAI RENGEKI", kSuper, {0x14}}, {"GENEI JIN", kSuper, {0x15}}},
        {{"JET UPPER", false, {0x10}}, {"MACHINE GUN BLOW", false, {0x11}}, {"CROSS COUNTER", false, {0x12}},
         {"SHORT SWING BLOW", false, {0x16}}, {"ROCKET UPPER", kSuper, {0x13}}, {"ROLLING THUNDER", kSuper, {0x14}},
         {"CORKSCREW BLOW", kSuper, {0x15}}},
        {{"TORNADO HOOK", false, {0x10}}, {"DENJI BLAST", false, {0x11}}, {"FLYING VIPER", false, {0x15, 0x19}},
         {"RISING COBRA", false, {0x18, 0x1A}}, {"SNAKE FANG", false, {0x13}}, {"MAGNETIC STORM", kSuper, {0x12}},
         {"SLAM DANCE", kSuper, {0x14}}, {"ELECTRIC SNAKE", kSuper, {0x16}}},
        {{"GIANT PALM BOMBER", false, {0x10}}, {"MONSTER LARIAT", false, {0x12, 0x19}}, {"SHOOTDOWN", false, {0x14}},
         {"ULTRA THROW", false, {0x13}}, {"MOONSAULT PRESS", false, {0x11}}, {"MEAT SQUASHER", false, {0x18}},
         {"GIGAS BREAKER", kSuper, {0x16}}, {"MEGATON PRESS", kSuper, {0x17}}, {"HAMMER FRENZY", kSuper, {0x15}}},
        {{"KUBIORI", false, {0x11}}, {"KAZEKIRI", false, {0x10}}, {"TSUMUJI", false, {0x14}}, {"HIEN", false, {0x16, 0x1A}},
         {"RAIDA", false, {0x12}}, {"KUNAI", false, {0x17}}, {"KASUMI SUZAKU", kSuper, {0x18}}, {"YOROI DOOSHI", kSuper, {0x13}},
         {"YAMI SHIGURE", kSuper, {0x15}}},
        {{"SCRATCH WHEEL", false, {0x10}}, {"RHINO HORN", false, {0x11}}, {"MALLET SMASH", false, {0x12}}, {"SPIN SIDES", false, {0x17}},
         {"LYNX TAIL", false, {0x18}}, {"SPINNING BEAT", kSuper, {0x13}}, {"BRAVE DANCE", kSuper, {0x14}}, {"HEALING", kSuper, {0x15}}},
        {{"NICHIRIN SHOU", false, {0x10}}, {"ONIYANMA", false, {0x11}}, {"JINCHUU WATARI", false, {0x17, 0x18, 0x19}},
         {"NIOURIKI", false, {0x13}}, {"KISHIN RIKI", kSuper, {0x14}}, {"YAGYOU DAMA", kSuper, {0x15, 0x1A}},
         {"TENGU STONE", kSuper, {0x16}}},
        {{"TOUROU ZAN", false, {0x12}}, {"SENKYUUTAI", false, {0x11}}, {"BYAKKO", false, {0x10}}, {"KAIHOU", false, {0x17}},
         {"ZENPOU TENSHIN", false, {0x16}}, {"RAISHIN MAHHAKEN", kSuper, {0x13}}, {"TENSHIN SENKYUUTAI", kSuper, {0x14}},
         {"SEIEI ENBU", kSuper, {0x15}}},
        {{"HADOKEN", false, {0x10}}, {"SHORYUKEN", false, {0x11}}, {"TATSUMAKI", false, {0x12}}, {"AIR TATSUMAKI", false, {0x16}},
         {"SHOURYUU REPPA", kSuper, {0x13}}, {"SHINRYUUKEN", kSuper, {0x14}}, {"SHIPPUU JINRAIKYAKU", kSuper, {0x15}}},
        {{"SEAN TACKLE", false, {0x16}}, {"DRAGON SMASH", false, {0x18}}, {"TORNADO", false, {0x15}}, {"RYUUBI KYAKU", false, {0x13, 0x19}},
         {"ROLL", false, {0x14}}, {"HADOU BURST", kSuper, {0x10}}, {"SHOURYUU CANNON", kSuper, {0x11}}, {"HYPER TORNADO", kSuper, {0x12}}},
        {{"METALLIC SPHERE", false, {0x10}}, {"CHARIOT TACKLE", false, {0x17}}, {"DANGEROUS HEADBUTT", false, {0x13}},
         {"VIOLENCE KNEE DROP", false, {0x18, 0x11}}, {"TYRANT PUNISH", kSuper, {0x14}}, {"JUPITER THUNDER", kSuper, {0x15}},
         {"AEGIS REFLECTOR", kSuper, {0x16}}},
        {{"GOU HADOKEN", false, {0x10}}, {"GOU SHORYUKEN", false, {0x11}}, {"TATSUMAKI", false, {0x12}}, {"HYAKKISHUU", false, {0x1B}},
         {"AIR HADOKEN", false, {0x19}}, {"AIR TATSUMAKI", false, {0x16}}, {"MESSATSU GOU HADOU", kSuper, {0x10, 0x19, 0x13}},
         {"MESSATSU GOU SHOURYUU", kSuper, {0x14}}, {"MESSATSU GOU RASEN", kSuper, {0x11}}, {"SHUN GOKU SATSU", kSuper, {0x18}},
         {"KONGOU KOKURETSU ZAN", kSuper, {0x1A}}},
        {{"KIKOKEN", false, {0x13}}, {"LIGHTNING LEGS", false, {0x11}}, {"HAZAN SHUU", false, {0x15}}, {"SPINNING BIRD KICK", false, {0x10}},
         {"KIKOU SHOU", kSuper, {0x12}}, {"HOUYOKU SEN", kSuper, {0x14}}, {"TENSEI RANKA", kSuper, {0x16}}},
        {{"HAYATE AND KARAKUSA", false, {0x10}}, {"FUKIAGE AND OROSHI", false, {0x12}}, {"TSURUGI", false, {0x14}},
         {"SEICHUUSEN GODANZUKI", kSuper, {0x13, 0x12}}, {"ABARE TOSANAMI", kSuper, {0x11}}},
        {{"DASHING HEAD ATTACK", false, {0x10}}, {"DASHING LEG ATTACK", false, {0x11}}, {"HIGH SPEED BARRAGE", false, {0x12}},
         {"DEADLY BLOW", false, {0x13}}, {"CRITICAL COMBO", kSuper, {0x14}}, {"DEADLY DOUBLE", kSuper, {0x15}},
         {"TOTAL DESTRUCTION", kSuper, {0x16, 0x17, 0x18}}},
        {{"N.D.L.", false, {0x13}}, {"A.X.E.", false, {0x10, 0x17}}, {"D.R.A.", false, {0x12}}, {"X.N.D.L.", kSuper, {0x14}},
         {"X.F.L.A.T.", kSuper, {0x1B}}, {"X.C.O.P.Y.", kSuper, {0x16}}},
        {{"LIGHT OF VIRTUE", false, {0x10}}, {"RISING RAGE FLASH", false, {0x11}}, {"COLD BLUE KICK", false, {0x12}},
         {"LIGHT OF JUSTICE", kSuper, {0x10}}, {"SUPREME RAGE FLASH", kSuper, {0x14}}, {"BLUE NOCTURNE", kSuper, {0x11}}},
    }};
}

}  // namespace

const std::vector<Skill>& SkillsOf(int fighter)
{
    static const auto all = Make();
    return all[size_t(std::clamp(fighter, 0, kFighters - 1))];
}

Element ElementOf(const SkillSet& set, int fighter, bool super, int number)
{
    if (!set.empty())
        for (const Skill& skill : SkillsOf(fighter))
            if (skill.super == super && std::ranges::find(skill.numbers, number) != skill.numbers.end())
                if (const auto found = set.find(skill.name); found != set.end()) return found->second;
    return Element::kNone;
}

std::string ToText(const SkillSet& set)
{
    std::string text;
    for (const auto& [name, element] : set)
        if (element != Element::kNone) text += name + " = " + NameOf(element) + "\n";
    return text;
}

std::optional<SkillSet> FromText(std::string_view text, int fighter, std::string* problem)
{
    SkillSet set;
    for (int number = 1; !text.empty(); ++number) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        if (line.empty() || line[0] == '#') continue;
        const size_t equals = line.find(" = ");
        const std::string_view name = line.substr(0, equals), value = equals == std::string_view::npos ? "" : line.substr(equals + 3);
        auto element = Element::kCount;
        for (int i = 0; i < int(Element::kCount); ++i)
            if (value == NameOf(Element(i))) element = Element(i);
        const auto& skills = SkillsOf(fighter);
        const bool known = std::ranges::any_of(skills, [&](const Skill& skill) { return skill.name == name; });
        if (!known || element == Element::kCount) {
            if (problem) *problem = "line " + std::to_string(number);
            return std::nullopt;
        }
        if (element != Element::kNone) set[std::string(name)] = element;
    }
    return set;
}

std::array<colours::Colour, colours::kColours> Painted(const std::array<colours::Colour, colours::kColours>& own, Element element, int frame)
{
    using colours::Colour;
    struct Point { int at; Colour colour; };  // dark to light: 0 to 31, and colours of 0 to 31
    static constexpr Point kFire[] = {{0, {7, 0, 0}}, {9, {23, 4, 0}}, {16, {31, 13, 1}}, {23, {31, 25, 5}}, {31, {31, 31, 26}}};
    static constexpr Point kLightning[] = {{0, {2, 0, 9}}, {9, {8, 5, 26}}, {16, {9, 17, 31}}, {23, {21, 28, 31}}, {31, {31, 31, 31}}};
    static constexpr Point kIce[] = {{0, {0, 4, 11}}, {9, {4, 13, 22}}, {16, {9, 22, 29}}, {24, {22, 29, 31}}, {31, {31, 31, 31}}};
    auto out = own;
    if (element == Element::kNone || element == Element::kCount) return out;
    const Point* const points = element == Element::kFire ? kFire : element == Element::kLightning ? kLightning : kIce;
    const bool strike = element == Element::kLightning && frame / 3 % 3 == 0;  // light and dark turned around, like the game's own
    const int more = element == Element::kFire ? (frame / 3 % 2 ? 4 : 0) : element == Element::kIce ? 3 : 0;
    int lowest = 31, highest = 0;
    const auto light = [](Colour c) { return (5 * c.red + 9 * c.green + 2 * c.blue) / 16; };
    for (size_t i = 1; i < own.size(); ++i) lowest = std::min(lowest, light(own[i])), highest = std::max(highest, light(own[i]));
    for (size_t i = 1; i < own.size(); ++i) {
        int at = highest > lowest ? 3 + 28 * (light(own[i]) - lowest) / (highest - lowest) : 16;  // dark ones glow a little too
        at = std::min(31, (strike ? 34 - at : at) + more);
        size_t k = 0;
        while (points[k + 1].at < at) ++k;
        const Point &from = points[k], &to = points[k + 1];
        const auto mix = [&](int a, int b) { return uint8_t(a + (b - a) * (at - from.at) / (to.at - from.at)); };
        out[i] = {mix(from.colour.red, to.colour.red), mix(from.colour.green, to.colour.green), mix(from.colour.blue, to.colour.blue)};
    }
    return out;
}

}  // namespace sf3tsoereborn::skills
