#include "combos/combo_set.h"

#include <algorithm>
#include <charconv>
#include <iterator>

namespace sf3tsoereborn::combos {
namespace {

constexpr std::string_view kMotionCodes[] = {"5", "2", "6", "4", "8", "236", "214", "623", "421", "41236", "63214", "[4]6", "[2]8",
                                             "360", "720", "mash", "236236", "demon", "66", "9", "7n"};
constexpr std::string_view kButtonCodes[] = {"LP", "MP", "HP", "LK", "MK", "HK", "PP", "KK", "LPLK", "MPMK", ""};
static_assert(std::size(kMotionCodes) == size_t(Motion::kCount) && std::size(kButtonCodes) == size_t(Button::kCount));

using enum Motion;

struct Special {
    std::string_view name;
    Motion motion;
    char kind;            // P or K
    bool in_air = false;
    bool has_ex = true;
};
struct Super {
    std::string_view name;
    char kind;
    Motion motion = kSuper;
    bool in_air = false;
};
struct Fighter {
    std::vector<Special> specials;
    std::vector<Super> supers;
};

// The motions are those of the game's own list, a command table for each fighter at 0x82E3E598; tests with the game's code compare them.
const std::array<Fighter, kFighters>& All()
{
    static const std::array<Fighter, kFighters> all{{
        {},  // Gill can't be picked
        {{{"FLASH CHOP", kFireball, 'P'}, {"AIR KNEE SMASH", kUppercut, 'K'}, {"POWER BOMB", kHalfBack, 'P', false, false},
          {"SPIRAL DDT", kHalfBack, 'K', false, false}, {"SLASH ELBOW", kChargeForward, 'K'}, {"AIR STAMPEDE", kChargeUp, 'K'}},
         {{"HYPER BOMB", 'P', kSpin}, {"BOOMERANG RAID", 'P'}, {"STUN GUN HEADBUTT", 'P'}}},
        {{{"HADOKEN", kFireball, 'P'}, {"SHORYUKEN", kUppercut, 'P'}, {"TATSUMAKI", kKickback, 'K'}, {"JOUDAN KICK", kHalfForward, 'K'},
          {"AIR TATSUMAKI", kKickback, 'K', true}},
         {{"SHINKUU HADOKEN", 'P'}, {"SHIN SHORYUKEN", 'P'}, {"DENJIN HADOKEN", 'P'}}},
        {{{"ZESSHOU HOHOU", kFireball, 'P'}, {"TETSUZAN KOU", kUppercut, 'P'}, {"NISHOU KYAKU", kUppercut, 'K'},
          {"KOBOKUSHI", kKickback, 'P', false, false}, {"ZENPOU TENSHIN", kHalfBack, 'K', false, false}},
         {{"YOU HOU", 'P'}, {"SOURAI RENGEKI", 'P'}, {"GENEI JIN", 'P'}}},
        {{{"JET UPPER", kUppercut, 'P'}, {"MACHINE GUN BLOW", kHalfForward, 'P'}, {"CROSS COUNTER", kHalfBack, 'P'},
          {"SHORT SWING BLOW", kHalfBack, 'K'}, {"DUCKING", kHalfForward, 'K', false, false}},
         {{"ROCKET UPPER", 'P'}, {"ROLLING THUNDER", 'P'}, {"CORKSCREW BLOW", 'P'}}},
        {{{"TORNADO HOOK", kHalfForward, 'P'}, {"DENJI BLAST", kUppercut, 'P', false, false}, {"FLYING VIPER", kKickback, 'P'},
          {"RISING COBRA", kKickback, 'K'}, {"SNAKE FANG", kHalfForward, 'K', false, false}},
         {{"MAGNETIC STORM", 'P'}, {"SLAM DANCE", 'P'}, {"ELECTRIC SNAKE", 'P'}}},
        {{{"GIANT PALM BOMBER", kKickback, 'P'}, {"MONSTER LARIAT", kFireball, 'K'}, {"SHOOTDOWN", kUppercut, 'K', false, false},
          {"ULTRA THROW", kHalfBack, 'K', false, false}, {"MOONSAULT PRESS", kSpin, 'P', false, false},
          {"MEAT SQUASHER", kSpin, 'K', false, false}},
         {{"GIGAS BREAKER", 'P', kTwoSpins}, {"MEGATON PRESS", 'K'}, {"HAMMER FRENZY", 'P'}}},
        {{{"KUBIORI", kFireball, 'P'}, {"KAZEKIRI", kUppercut, 'K'}, {"TSUMUJI", kKickback, 'K'}, {"HIEN", kReverseUppercut, 'K'},
          {"RAIDA", kHalfBack, 'P', false, false}, {"KASUMI GAKE", kFireball, 'K', false, false},
          {"TSUIJI GOE", kUppercut, 'P', false, false}, {"KUNAI", kFireball, 'P', true}},
         {{"KASUMI SUZAKU", 'P', kSuper, true}, {"YOROI DOOSHI", 'P'}, {"YAMI SHIGURE", 'P'}}},
        {{{"SCRATCH WHEEL", kUppercut, 'K'}, {"RHINO HORN", kHalfForward, 'K'}, {"MALLET SMASH", kHalfBack, 'P'},
          {"SPIN SIDES", kKickback, 'K'}, {"LYNX TAIL", kReverseUppercut, 'K'}},
         {{"SPINNING BEAT", 'K'}, {"BRAVE DANCE", 'K'}, {"HEALING", 'P'}}},
        {{{"NICHIRIN SHOU", kChargeForward, 'P'}, {"ONIYANMA", kChargeUp, 'P'}, {"JINCHUU WATARI", kFireball, 'K'},
          {"NIOURIKI", kHalfBack, 'P', false, false}},
         {{"KISHIN RIKI", 'P'}, {"YAGYOU DAMA", 'P'}, {"TENGU STONE", 'P'}}},
        {{{"TOUROU ZAN", kFireball, 'P'}, {"SENKYUUTAI", kFireball, 'K'}, {"BYAKKO", kKickback, 'P', false, false},
          {"KAIHOU", kUppercut, 'K', false, false}, {"ZENPOU TENSHIN", kHalfBack, 'K', false, false}},
         {{"RAISHIN MAHHAKEN", 'P'}, {"TENSHIN SENKYUUTAI", 'P'}, {"SEIEI ENBU", 'K'}}},
        {{{"HADOKEN", kFireball, 'P'}, {"SHORYUKEN", kUppercut, 'P'}, {"TATSUMAKI", kKickback, 'K'}, {"AIR TATSUMAKI", kKickback, 'K', true}},
         {{"SHOURYUU REPPA", 'P'}, {"SHINRYUU KEN", 'K'}, {"SHIPPUU JINRAIKYAKU", 'K'}}},
        {{{"SEAN TACKLE", kHalfForward, 'P'}, {"DRAGON SMASH", kUppercut, 'P'}, {"TORNADO", kKickback, 'K'}, {"RYUUBI KYAKU", kFireball, 'K'},
          {"ROLL", kKickback, 'P', false, false}},
         {{"HADOU BURST", 'P'}, {"SHOURYUU CANNON", 'P'}, {"HYPER TORNADO", 'P'}}},
        {{{"METALLIC SPHERE", kFireball, 'P'}, {"CHARIOT TACKLE", kChargeForward, 'K'}, {"DANGEROUS HEADBUTT", kChargeUp, 'P'},
          {"VIOLENCE KNEE DROP", kChargeUp, 'K'}},
         {{"TYRANT PUNISH", 'P'}, {"JUPITER THUNDER", 'P'}, {"AEGIS REFLECTOR", 'P'}}},
        {{{"GOU HADOKEN", kFireball, 'P', false, false}, {"SHAKUNETSU", kHalfBack, 'P', false, false},
          {"GOU SHORYUKEN", kUppercut, 'P', false, false}, {"TATSUMAKI", kKickback, 'K', false, false},
          {"HYAKKISHUU", kUppercut, 'K', false, false}, {"AIR HADOKEN", kFireball, 'P', true, false},
          {"AIR TATSUMAKI", kKickback, 'K', true, false}},
         {{"MESSATSU GOU HADOU", 'P'}, {"MESSATSU GOU SHOURYUU", 'P'}, {"MESSATSU GOU RASEN", 'K'}, {"SHUN GOKU SATSU", 'P', kDemon}}},
        {{{"KIKOKEN", kHalfForward, 'P'}, {"LIGHTNING LEGS", kMash, 'K'}, {"HAZAN SHUU", kHalfBack, 'K'}, {"SPINNING BIRD KICK", kChargeUp, 'K'}},
         {{"KIKOU SHOU", 'P'}, {"HOUYOKU SEN", 'K'}, {"TENSEI RANKA", 'K'}}},
        {{{"HAYATE", kFireball, 'P'}, {"FUKIAGE", kUppercut, 'P'}, {"OROSHI", kKickback, 'P'}, {"KARAKUSA", kHalfBack, 'K', false, false},
          {"TSURUGI", kKickback, 'K', true}},
         {{"SEICHUUSEN GODANZUKI", 'P'}, {"ABARE TOSANAMI", 'K'}, {"TANDEN RENKI", 'P'}}},
        {{{"DASHING HEAD ATTACK", kChargeForward, 'P'}, {"DASHING LEG ATTACK", kChargeForward, 'K'}, {"HIGH SPEED BARRAGE", kKickback, 'P'},
          {"DEADLY BLOW", kHalfBack, 'K', false, false}},
         {{"CRITICAL COMBO", 'P'}, {"DEADLY DOUBLE", 'P'}, {"TOTAL DESTRUCTION", 'P'}}},
        {{{"N.D.L.", kFireball, 'P'}, {"A.X.E.", kKickback, 'P'}, {"AIR A.X.E.", kKickback, 'P', true}, {"D.R.A.", kKickback, 'K', true}},
         {{"X.N.D.L.", 'P'}, {"X.F.L.A.T.", 'K', kSuper, true}, {"X.C.O.P.Y.", 'P'}}},
        {{{"HIGH LIGHT OF VIRTUE", kChargeForward, 'P'}, {"LOW LIGHT OF VIRTUE", kChargeForward, 'K'},
          {"RISING RAGE FLASH", kChargeUp, 'K'}, {"COLD BLUE KICK", kKickback, 'K'}},
         {{"LIGHT OF JUSTICE", 'P'}, {"SUPREME RAGE FLASH", 'K'}, {"BLUE NOCTURNE", 'K'}}},
    }};
    return all;
}

std::vector<MoveRow> Make(int fighter)
{
    using enum MoveRow::Kind;
    using enum Button;
    const std::vector<Button> six{kLP, kMP, kHP, kLK, kMK, kHK};
    std::vector<MoveRow> rows{{kNormal, "STANDING", kStand, false, six}, {kNormal, "LOW", kLow, false, six},
                              {kNormal, "FORWARD AND", kForward, false, six}, {kNormal, "BACK AND", kBack, false, six},
                              {kNormal, "JUMPING", kJumping, true, six}};
    const Fighter& own = All()[size_t(fighter)];
    for (const Special& each : own.specials) {
        std::vector<Button> buttons = each.kind == 'P' ? std::vector{kLP, kMP, kHP} : std::vector{kLK, kMK, kHK};
        if (each.has_ex) buttons.push_back(each.kind == 'P' ? kPP : kKK);
        rows.push_back({kSpecial, each.name, each.motion, each.in_air, std::move(buttons)});
    }
    for (const Super& each : own.supers) {
        const auto buttons = each.motion == kDemon ? std::vector{kNone} : each.kind == 'P' ? std::vector{kLP, kMP, kHP} : std::vector{kLK, kMK, kHK};
        rows.push_back({MoveRow::Kind::kSuper, each.name, each.motion, each.in_air, buttons});
    }
    rows.push_back({kOther, "THROW", kStand, false, {kThrow}});
    rows.push_back({kOther, "OVERHEAD", kStand, false, {kOverhead}});
    rows.push_back({kOther, "DASH", kDash, false, {kNone}});
    rows.push_back({kOther, "JUMP FORWARD", kJump, false, {kNone}});
    rows.push_back({kOther, "JUMP UP", kJumpUp, false, {kNone}});
    return rows;
}

const MoveRow* RowOf(int fighter, const Move& move)
{
    for (const MoveRow& row : MovesOf(fighter))
        if (row.motion == move.motion && row.in_air == move.in_air && std::ranges::find(row.buttons, move.button) != row.buttons.end())
            return &row;
    return nullptr;
}

}  // namespace

const std::vector<MoveRow>& MovesOf(int fighter)
{
    static const auto all = [] {
        std::array<std::vector<MoveRow>, kFighters> made;
        for (int i = 0; i < kFighters; ++i) made[size_t(i)] = Make(i);
        return made;
    }();
    return all[size_t(std::clamp(fighter, 0, kFighters - 1))];
}

bool IsNormal(Motion motion) { return motion <= kJumping; }
bool IsCharge(Motion motion) { return motion == kChargeForward || motion == kChargeUp; }
bool HasMove(int fighter, const Move& move) { return RowOf(fighter, move) != nullptr; }

std::string NameOf(int fighter, const Move& move)
{
    constexpr std::string_view kStrength[] = {"LIGHT", "MEDIUM", "HEAVY"};
    const MoveRow* const row = RowOf(fighter, move);
    if (!row) return Code(move);
    const size_t button = size_t(move.button);
    if (row->kind == MoveRow::Kind::kNormal)
        return std::string(row->name) + " " + std::string(kStrength[button % 3]) + (button < 3 ? " PUNCH" : " KICK");
    if (move.button == Button::kPP || move.button == Button::kKK) return "EX " + std::string(row->name);
    return std::string(row->name);
}

std::string Code(const Move& move)
{
    return (move.in_air ? "j" : "") + std::string(kMotionCodes[size_t(move.motion)]) + std::string(kButtonCodes[size_t(move.button)]);
}

std::optional<Move> ReadMove(std::string_view code)
{
    for (int air = 0; air < 2; ++air)
        for (size_t motion = 0; motion < size_t(Motion::kCount); ++motion)
            for (size_t button = 0; button < size_t(Button::kCount); ++button)
                if (const Move move{Motion(motion), Button(button), air == 1}; Code(move) == code) return move;
    return std::nullopt;
}

std::string ToText(const ComboSet& combos)
{
    std::string text;
    for (size_t i = 0; i < kCombos; ++i) {
        if (combos[i].empty()) continue;
        text += "combo " + std::to_string(i + 1) + "\n";
        for (const Step& step : combos[i]) text += Code(step.move) + (step.wait ? " +" + std::to_string(step.wait) : "") + "\n";
    }
    return text;
}

std::optional<ComboSet> FromText(std::string_view text, int fighter, std::string* problem)
{
    ComboSet combos;
    Combo* now = nullptr;
    for (int number = 1; !text.empty(); ++number) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        if (line.empty() || line[0] == '#') continue;
        const auto wrong = [&] {
            if (problem) *problem = "line " + std::to_string(number);
            return std::nullopt;
        };
        if (line.starts_with("combo ")) {
            if (line.size() != 7 || line[6] < '1' || line[6] >= char('1' + kCombos)) return wrong();
            now = &combos[size_t(line[6] - '1')];
            now->clear();
            continue;
        }
        Step step;
        if (const size_t plus = line.find(" +"); plus != std::string_view::npos) {
            const std::string_view wait = line.substr(plus + 2);
            const auto [at, error] = std::from_chars(wait.data(), wait.data() + wait.size(), step.wait);
            if (error != std::errc() || at != wait.data() + wait.size() || step.wait < 0 || step.wait > kMostWait) return wrong();
            line = line.substr(0, plus);
        }
        const auto move = ReadMove(line);
        if (!now || !move || !HasMove(fighter, *move) || now->size() >= kMostSteps) return wrong();
        step.move = *move;
        now->push_back(step);
    }
    return combos;
}

}  // namespace sf3tsoereborn::combos
