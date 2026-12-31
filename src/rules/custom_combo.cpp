#include "rules/custom_combo.h"

#include <cstring>
#include <iterator>

namespace sf3tsoereborn::rules {
namespace {

// Of a fighter
constexpr uint32_t kPlayer = 0x08, kOther = 0x0C, kMode = 0x24, kState = 0x26, kMove = 0x28, kHeight = 0x68, kInput = 0x390, kFlags = 0x398,
                   kGauge = 0x3CC, kFrozen = 0x3F8, kTrail = 0x400, kTrailStyle = 0x402, kInSuper = 0x44D;
// Of a fighter too: of the bytes from 0x468 to 0x473, which the game never uses.
// kTouch: what his attack has got to somebody with. kAsked: for how long both mediums still count, pressed during an attack.
constexpr uint32_t kLeft = 0x468, kOwnTimed = 0x46A, kTouch = 0x46B, kAsked = 0x46C;
constexpr uint8_t kByHimself = 1, kByShot = 2;                         // kTouch
constexpr uint8_t kAskedAtOnce = 0xFF;                                 // kAsked: in the first frames of a normal, touched or not
constexpr uint32_t kFighting = 4;                                      // kMode
constexpr uint32_t kNeutral = 0, kHit = 1, kCaught = 3, kAttacking = 4;  // kState
constexpr uint32_t kStanding = 1, kFirstSpecial = 0x10;                // kMove
constexpr uint32_t kFirstGuard = 4, kLastGuard = 7;                    // kMove, while kHit
constexpr uint32_t kBothMediums = 0x11;                                // of the input: pressed together
constexpr uint32_t kKind = 0x06, kType = 0x08, kSetUp = 0x2A, kStop = 0x44, kStepsDone = 0x215, kCancels = 0x221, kContact = 0x2E3,
                   kNextStop = 0x314, kClass = 0x350, kNumber = 0x39C, kHealth = 0x9E;
constexpr uint8_t kIntoSpecials = 0x20, kIntoSupers = 0x40;            // kCancels
constexpr uint8_t kSuperArt = 0x60;                                    // kClass: either of these bits
// The things that a fighter has out, newest first: numbers of objects, -1 for none.
constexpr uint32_t kThings = 0x334, kObjects = 0x8338B680, kObjectSize = 0x700;
constexpr int kMostThings = 8, kObjectCount = 128;
constexpr uint32_t kFireball = 13;                                     // kType
constexpr uint32_t kFlight = 0x24, kFate = 0x26, kSort = 0x05, kCommand = 0x34A, kThrower = 0x390, kNoLonger = 0x39D,
                   kVictim = 0x10;                                     // of a fireball
constexpr uint32_t kFades = 2;                                         // kFate: it has hit or has flown far enough. No attack any more
constexpr uint32_t kFading = 1 << 0 | 1 << 1 | 1 << 8 | 1 << 13;       // the sorts of fireballs where kFate is known to mean that
// A special move is done once until the next normal, unless it's marked here as not done yet. One byte for each command from 20 on.
constexpr uint32_t kDone = 0x8338AB20, kDoneSize = 36, kFirstCommand = 20, kFirstSpecialCommand = 28, kFirstInAir = 46;
// Of the input, two bytes for each command: for how many frames it can still come out, or -1 when the fighter doesn't have it, and what it is.
constexpr uint32_t kReadyFor = 0x0B, kAbout = 0xEB;
constexpr uint32_t kOneAtATime = 0x0800, kDuringSuper = 0x1000;        // kAbout: throws a fireball; only while a Super Art with a timer runs
constexpr uint32_t kRoundOver = 0x833C3E50;                            // no moves start any more
// Of a Super Arts Gauge
constexpr uint32_t kReady = 0x0A, kSpeed = 0x0D, kStep = 0x10, kPart = 0x11, kExStep = 0x12, kTimed = 0x13, kStart = 0x14, kLength = 0x16,
                   kFilled = 0x18, kFraction = 0x1A, kStocks = 0x22, kSerial = 0x24, kFilledBefore = 0x2A;
constexpr uint8_t kInUse = 0xFF;  // kReady

constexpr uint32_t kSwitches = 0x833C3F58;  // the switches at kFlags as the fight started with them, for each player
// A set bit is a switch that's off: special to special, cancel all normals, ground and air chains, high jump from all moves.
constexpr uint32_t kFree = 0x00000002 | 0x00000004 | 0x00100000 | 0x00200000 | 0x01000000;

constexpr uint32_t kGaugeDisplay = 0x82F07CA8, kDisplaySize = 0x34;  // two of them
constexpr uint32_t kShowsTime = 0x24, kShowStep = 0x25;               // of what's on screen (0x822C6598)
constexpr uint8_t kCountsDown = 2, kTimeIsUp = 4;                     // kShowStep
constexpr uint32_t kGaugeFlash = 0x833C3EA4;    // 2 for each player
constexpr uint16_t kShadows = 0x10;             // a style in 0x820F7FB8: Seiei Enbu's, which do the fighter's moves again and hit
constexpr int kSamePress = 10;                  // frames
constexpr uint8_t kPatience = 10;               // the same, from both mediums to the hit; about what the game gives a special move

uint16_t Half(const uint8_t* base, uint32_t at) { return uint16_t(base[at] << 8 | base[at + 1]); }
uint32_t Word(const uint8_t* base, uint32_t at) { return uint32_t(Half(base, at)) << 16 | Half(base, at + 2); }
void PutHalf(uint8_t* base, uint32_t at, uint32_t value)
{
    base[at] = uint8_t(value >> 8);
    base[at + 1] = uint8_t(value);
}
void PutWord(uint8_t* base, uint32_t at, uint32_t value)
{
    PutHalf(base, at, value >> 16);
    PutHalf(base, at + 2, value);
}

bool Pressed(const uint8_t* base, uint32_t fighter)
{
    const uint32_t input = Word(base, fighter + kInput);
    return input && base[input + kBothMediums];
}

// A stock is stored, and the gauge isn't busy with something else.
bool Ready(const uint8_t* base, uint32_t fighter)
{
    const uint32_t gauge = Word(base, fighter + kGauge);
    return gauge && Half(base, gauge + kStocks) && base[gauge + kStep] == 1 && base[gauge + kReady] == 1 && base[gauge + kExStep] < 2 &&
           !base[fighter + kInSuper];
}

void BeginCombo(uint8_t* base, uint32_t fighter, int frames)
{
    const uint32_t gauge = Word(base, fighter + kGauge);
    // The gauge does what it does for Genei Jin (0x8234234C): one stock less, full, and in use, so that no Super Art or EX move can
    // start and nothing fills it. We empty it ourselves, for our own time. The gauge on screen hears of it from the flash (0x8343514C); if it's
    // told twice it doesn't go back to normal at the end.
    const uint32_t player = Half(base, fighter + kPlayer) & 1;
    PutHalf(base, gauge + kStocks, Half(base, gauge + kStocks) - 1u);
    PutHalf(base, gauge + kFilledBefore, Half(base, gauge + kFilled));
    PutHalf(base, gauge + kFilled, Half(base, gauge + kLength));
    PutHalf(base, gauge + kFraction, 0xFFFF);
    base[fighter + kOwnTimed] = base[gauge + kTimed];
    base[gauge + kTimed] = 1;  // the screen asks this
    base[gauge + kStep] = 2;
    base[gauge + kPart] = 1;
    base[gauge + kStart] = 0;
    base[gauge + kReady] = kInUse;
    for (const uint32_t at : {0x21u, 0x22u, 0x23u}) base[kGaugeDisplay + kDisplaySize * player + at] = 0;

    PutHalf(base, fighter + kLeft, uint32_t(frames));
    PutWord(base, fighter + kFlags, Word(base, fighter + kFlags) & ~kFree);
}

void EndCombo(uint8_t* base, uint32_t fighter)
{
    const uint32_t player = Half(base, fighter + kPlayer) & 1, before = Word(base, kSwitches + 4 * player);
    const uint32_t gauge = Word(base, fighter + kGauge);
    PutHalf(base, fighter + kLeft, 0);
    PutWord(base, fighter + kFlags, (Word(base, fighter + kFlags) & ~kFree) | (before & kFree));
    // As when Genei Jin runs out (0x82342298): what was in the gauge before comes back.
    base[gauge + kReady] = base[gauge + kStep] = base[gauge + kStart] = 0;
    base[gauge + kSpeed] = 1;
    PutHalf(base, gauge + kFilled, Half(base, gauge + kFilledBefore));
    PutHalf(base, gauge + kFraction, 0);
    base[gauge + kTimed] = base[fighter + kOwnTimed];
    PutHalf(base, kGaugeFlash + 2 * player, 0x14);
}

// The fireball at this place among the things that he has out, or 0.
uint32_t FireballAt(const uint8_t* base, uint32_t fighter, int place)
{
    const uint32_t number = Half(base, fighter + kThings + 2 * uint32_t(place));
    return number < uint32_t(kObjectCount) ? kObjects + kObjectSize * number : 0;
}

}  // namespace

int ComboFrames(uint8_t value)
{
    constexpr int kFrames[] = {0, 240, 360, 600};
    return value < std::size(kFrames) ? kFrames[value] : 0;
}

bool InAir(const uint8_t* base, uint32_t fighter) { return int16_t(Half(base, fighter + kHeight)) > 0; }

int ComboLeft(const uint8_t* base, uint32_t fighter) { return Half(base, fighter + kLeft); }

void ResetCombo(uint8_t* base, uint32_t fighter)
{
    if (ComboLeft(base, fighter)) EndCombo(base, fighter);
    base[fighter + kTouch] = base[fighter + kAsked] = 0;
}

void Touched(uint8_t* base, uint32_t attack)
{
    const bool himself = Half(base, attack + kKind) == 1;
    if (!himself && Half(base, attack + kType) != kFireball) return;
    const uint32_t fighter = himself ? attack : Word(base, attack + kThrower);
    if (fighter != kFighters && fighter != kFighters + kFighterSize) return;
    // Only now: a frame later somebody who guards is free as far as this number goes. After a parry he is at once, and that's no hit.
    if (Half(base, Word(base, fighter + kOther) + kState) != kHit || Half(base, fighter + kState) != kAttacking) return;
    // Two fireballs that meet come by here too, but only one that got to a fighter has him as the one it touched. And it doesn't make a hit of
    // a normal that he misses with meanwhile.
    if (!himself && (Word(base, attack + kVictim) != Word(base, fighter + kOther) || Half(base, fighter + kMove) < kFirstSpecial)) return;
    base[fighter + kTouch] |= himself ? kByHimself : kByShot;
}

bool StillOut(const uint8_t* base, uint32_t fighter, uint32_t command)
{
    constexpr uint32_t kAkuma = 14;
    const bool akuma = Half(base, fighter + kNumber) == kAkuma;
    for (int place = 0; place < kMostThings; ++place) {
        const uint32_t thing = FireballAt(base, fighter, place);
        if (!thing) break;
        const uint32_t made_by = Half(base, thing + kCommand);
        // As the game does it (0x822CC590): any of Akuma's three counts for the others.
        if (base[thing + kNoLonger] || !(akuma ? made_by == 0x1F || made_by == 0x21 || made_by == 0x2E : made_by == command)) continue;
        const bool fades = Half(base, thing + kType) == kFireball && Half(base, thing + kFlight) && Half(base, thing + kFate) == kFades &&
                           base[thing + kSort] < 32 && (kFading >> base[thing + kSort] & 1);
        if (!fades) return true;
    }
    return false;
}

bool CancelCombo(uint8_t* base, uint32_t fighter, int frames)
{
    // A move that's about to begin, or none: what the last one did is over. Pressed too early doesn't count for it either.
    if (Half(base, fighter + kState) != kAttacking || !Half(base, fighter + kSetUp)) base[fighter + kTouch] = 0;
    if (Half(base, fighter + kState) != kAttacking || !frames || ComboLeft(base, fighter)) {
        base[fighter + kAsked] = 0;
        return false;
    }
    uint8_t& asked = base[fighter + kAsked];
    if (asked != kAskedAtOnce && Pressed(base, fighter)) asked = kPatience;
    if (!asked) return false;
    // Not while a hit stops the fight, or a Super Art: until then the press waits.
    const uint32_t other = Word(base, fighter + kOther);
    if (Half(base, fighter + kStop) || Half(base, fighter + kNextStop) || base[fighter + kFrozen] || base[other + kFrozen]) return false;
    const bool at_once = asked == kAskedAtOnce;
    asked = at_once ? 0 : uint8_t(asked - 1);
    if (!at_once && !base[fighter + kTouch]) return false;
    if (Half(base, fighter + kMode) != kFighting || Half(base, other + kMode) != kFighting || base[kRoundOver] ||
        int16_t(Half(base, other + kHealth)) < 0)
        return false;
    // Not out of a Super Art, and on the ground only: he'd have to fall from there.
    if (!Ready(base, fighter) || (base[fighter + kClass] & kSuperArt) || InAir(base, fighter)) return false;
    asked = base[fighter + kTouch] = 0;
    PutHalf(base, fighter + kState, kNeutral);  // as the game has him stand (0x82399960)
    PutHalf(base, fighter + kMove, kStanding);
    PutHalf(base, fighter + kSetUp, 0);
    base[fighter + kStepsDone] = base[fighter + kCancels] = 0;
    BeginCombo(base, fighter, frames);
    return true;
}

void StepCombo(uint8_t* base, uint32_t fighter, int frames)
{
    const int left = ComboLeft(base, fighter);
    if (!left) return;
    const uint32_t state = Half(base, fighter + kState), move = Half(base, fighter + kMove);
    const bool hit = (state == kHit && (move < kFirstGuard || move > kLastGuard)) || state == kCaught;
    if (hit || Half(base, fighter + kMode) != kFighting) return EndCombo(base, fighter);
    // Nothing runs out while the fight stands still, as this or a Super Art starts.
    if (!base[fighter + kFrozen] && !base[Word(base, fighter + kOther) + kFrozen]) PutHalf(base, fighter + kLeft, uint32_t(left - 1));
    if (!ComboLeft(base, fighter)) return EndCombo(base, fighter);
    PutWord(base, fighter + kFlags, Word(base, fighter + kFlags) & ~kFree);
    const uint32_t gauge = Word(base, fighter + kGauge);
    base[gauge + kStart] = 0;  // the flash at the start asks for a stock, as it does for a Super Art; that one is paid
    PutHalf(base, gauge + kFilled, uint32_t(Half(base, gauge + kLength) * ComboLeft(base, fighter) / frames));
    const bool special = state == kAttacking && move >= kFirstSpecial;
    // Throwing a fireball can be cancelled for a few frames after it's thrown, mostly before it gets anywhere. Now also from when it hits.
    if (special && (base[fighter + kTouch] & kByShot)) {
        base[fighter + kCancels] |= kIntoSpecials | kIntoSupers;
        base[fighter + kContact] = 1;
    }
    // And there can be another one straight after the first. Not in the air, where the game itself doesn't count them.
    const uint32_t input = Word(base, fighter + kInput), player = Half(base, fighter + kPlayer) & 1;
    for (uint32_t command = kFirstSpecialCommand; input && command < kFirstInAir; ++command) {
        const uint32_t about = Half(base, input + 2 * (command + kAbout)), ready = input + 2 * (command + kReadyFor);
        if (about & kOneAtATime) base[kDone + kDoneSize * player + command - kFirstCommand] = 0;
        // Q's two that belong to his Total Destruction ask whether the gauge is in use, and that's what a combo makes of it.
        if ((about & kDuringSuper) && int16_t(Half(base, ready)) > 0) PutHalf(base, ready, 0);
    }
    // Some moves have shadows of their own; those stay.
    if (!Half(base, fighter + kTrail)) {
        PutHalf(base, fighter + kTrail, 2);
        PutHalf(base, fighter + kTrailStyle, kShadows);
    }
}

Press PressCombo(uint8_t* base, uint32_t fighter, int frames)
{
    if (!frames || !Pressed(base, fighter)) return Press::kNothing;
    // The same press can be there for a few frames. Later in a combo it's an overhead again.
    if (const int left = ComboLeft(base, fighter)) return frames - left < kSamePress ? Press::kSwallowed : Press::kNothing;
    // In the air only while jumping: the stop at the start would play an attack to its end.
    const uint32_t state = Half(base, fighter + kState);
    if (!Ready(base, fighter) || (InAir(base, fighter) && state != kNeutral)) return Press::kNothing;
    // On the ground it's asked in the first frames of a normal too, as one of the buttons can be a frame early. Its first frame is being
    // done right now, so CancelCombo does the rest before the next one.
    if (state == kAttacking) {
        base[fighter + kAsked] = kAskedAtOnce;
        return Press::kSwallowed;
    }
    BeginCombo(base, fighter, frames);
    return Press::kStarted;
}

SuperInCombo::SuperInCombo(uint8_t* base, uint32_t fighter) : base_(base)
{
    const uint32_t gauge = Word(base, fighter + kGauge);
    if (!ComboLeft(base, fighter) || !gauge || !Half(base, gauge + kStocks)) return;
    fighter_ = fighter, gauge_ = gauge, flash_ = kGaugeFlash + 2 * (Half(base, fighter + kPlayer) & 1);
    std::memcpy(own_gauge_, base + gauge, kGaugeSize);
    std::memcpy(own_flags_, base + fighter + kFlags, sizeof(own_flags_));
    std::memcpy(own_left_, base + fighter + kLeft, sizeof(own_left_));
    std::memcpy(own_flash_, base + flash_, sizeof(own_flash_));
    std::memcpy(own_trail_, base + fighter + kTrail, sizeof(own_trail_));
    EndCombo(base, fighter);
    // What the game does in the next frame, when a stock is left (0x82342570). The shadows would stay as long as the gauge is in use.
    base[gauge + kStep] = base[gauge + kReady] = 1;
    PutHalf(base, gauge + kSerial, Half(base, gauge + kSerial) + 1u);
    PutHalf(base, fighter + kTrail, 0);
}

void SuperInCombo::CameOut()
{
    if (!fighter_) return;
    // The gauge on screen shows the time that's left until the gauge isn't in use any more. The Super Art uses it from now on, so it wouldn't
    // see the end, and it would never get to what the Super Art's flash tells it.
    const uint32_t display = kGaugeDisplay + kDisplaySize * (Half(base_, fighter_ + kPlayer) & 1);
    if (base_[display + kShowsTime] == 1 && base_[display + kShowStep] == kCountsDown) base_[display + kShowStep] = kTimeIsUp;
    fighter_ = 0;
}

SuperInCombo::~SuperInCombo()
{
    if (!fighter_) return;
    std::memcpy(base_ + gauge_, own_gauge_, kGaugeSize);
    std::memcpy(base_ + fighter_ + kFlags, own_flags_, sizeof(own_flags_));
    std::memcpy(base_ + fighter_ + kLeft, own_left_, sizeof(own_left_));
    std::memcpy(base_ + flash_, own_flash_, sizeof(own_flash_));
    std::memcpy(base_ + fighter_ + kTrail, own_trail_, sizeof(own_trail_));
}

}  // namespace sf3tsoereborn::rules
