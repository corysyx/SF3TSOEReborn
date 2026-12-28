#include "skills/skill_fight.h"

namespace sf3tsoereborn::skills {
namespace {

// Of a fighter
constexpr uint32_t kMode = 0x24, kState = 0x26, kMove = 0x28, kStop = 0x44, kFlame = 0x1F0, kKind = 0x20F, kTouched = 0x2E3,
                   kFighter = 0x39C, kTrail = 0x400, kTrailStyle = 0x402;
constexpr int kFighting = 4;                           // kMode
constexpr int kHit = 1, kCaught = 3, kAttacking = 4;   // kState
constexpr int kFirstGuard = 4, kLastGuard = 7;         // kMove, while kHit
constexpr uint8_t kSpecial = 0x08, kSuper = 0x20;      // kKind; normal moves have neither
constexpr uint16_t kWhileAttacking = 0;                // a style in 0x820F7FB8: ends with the attack
constexpr int kKen = 11, kFlames = 34, kFlameCount = 5;  // the flame of Ken's own Shoryuken, in his list of extra pictures

constexpr int kThrownFor = 150, kSuffersFor = 45;

constexpr uint32_t kTable = 0x833771A0;  // the colours in use, 0x80 for a row; a fighter's own are row 0 or 16

int Half(const uint8_t* base, uint32_t at) { return int16_t(base[at] << 8 | base[at + 1]); }
void Put(uint8_t* base, uint32_t at, int value)
{
    base[at] = uint8_t(value >> 8);
    base[at + 1] = uint8_t(value);
}

Row OwnColours(const uint8_t* base, int side)
{
    Row row;
    for (size_t i = 0; i < row.size(); ++i) row[i] = colours::FromGame(uint16_t(Half(base, kTable + 0x800 * uint32_t(side) + 2 * uint32_t(i))));
    return row;
}

}  // namespace

Paint Fight::After(uint8_t* base, uint32_t fighter, const std::array<SkillSet, 2>& sets)
{
    Paint paint;
    const int me = fighter == kFirst ? 0 : 1;
    Side &side = sides_[size_t(me)], &other = sides_[size_t(1 - me)];
    const Side before = side;
    side.state = Half(base, fighter + kState);
    side.move = Half(base, fighter + kMove);
    side.stop = Half(base, fighter + kStop);
    side.touched = base[fighter + kTouched] != 0;
    const bool fights = Half(base, fighter + kMode) == kFighting;

    // His own move
    const uint8_t kind = base[fighter + kKind];
    side.doing = Element::kNone;
    if (fights && side.state == kAttacking && kind & (kSpecial | kSuper))
        side.doing = ElementOf(sets[size_t(me)], Half(base, fighter + kFighter), kind & kSuper, side.move);
    const bool starts = side.doing != Element::kNone && (before.doing == Element::kNone || before.move != side.move || (before.touched && !side.touched));
    side.move_frames = starts ? 0 : side.move_frames + 1;
    if (side.doing != Element::kNone) {
        side.thrown = side.doing;
        side.thrown_for = kThrownFor;
        if (starts && !Half(base, fighter + kTrail)) {
            Put(base, fighter + kTrail, 2);
            Put(base, fighter + kTrailStyle, kWhileAttacking);
        }
        paint.trail = Painted(OwnColours(base, me), side.doing, side.move_frames);
        // Ken has a flame of his own, which only two of his Shoryukens use; now all the rising ones do.
        const int flame = Half(base, fighter + kFlame);
        const bool rises = side.move == 0x11 || side.move == 0x13 || side.move == 0x14;
        if (Half(base, fighter + kFighter) == kKen && side.doing == Element::kFire && rises && side.move_frames > 5 && (!flame || flame == side.flame)) {
            side.flame = kFlames + side.move_frames / 3 % kFlameCount;
            Put(base, fighter + kFlame, side.flame);
        }
    } else if ((fights && side.state == kAttacking && kind & (kSpecial | kSuper)) || (side.thrown_for > 0 && --side.thrown_for == 0)) {
        side.thrown = Element::kNone;  // what flies now is from a normal move, or nothing is
        side.thrown_for = 0;
    }
    if (side.doing == Element::kNone && side.flame) {
        if (Half(base, fighter + kFlame) == side.flame) Put(base, fighter + kFlame, 0);
        side.flame = 0;
    }

    // What hits him
    const bool guards = side.state == kHit && side.move >= kFirstGuard && side.move <= kLastGuard;
    const bool hurt = fights && ((side.state == kHit && !guards) || side.state == kCaught);
    const bool new_hit = hurt && ((side.stop && !before.stop) || !(before.state == kHit || before.state == kCaught));
    if (new_hit) {
        const bool by_hand = other.state == kAttacking && other.touched;
        const Element hit = by_hand ? other.doing : other.thrown;
        if (hit != Element::kNone) {
            if (side.suffers == Element::kNone) side.since_hit = 0;
            side.suffers = hit;
            side.suffers_for = kSuffersFor;
        }
    }
    if (side.suffers != Element::kNone) {
        ++side.since_hit;
        if (!hurt || --side.suffers_for <= 0) {
            side.suffers = Element::kNone;
            paint.own = true;
        } else {
            paint.fighter = Painted(OwnColours(base, me), side.suffers, side.since_hit);
        }
    }
    return paint;
}

}  // namespace sf3tsoereborn::skills
