#include "rules/custom_combo.h"

#include "rules/combo_finish_look.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace sf3tsoereborn::rules {
namespace {

// Of a fighter
constexpr uint32_t kPlayer = 0x08, kOther = 0x0C, kMode = 0x24, kState = 0x26, kMove = 0x28, kHeight = 0x68, kInput = 0x390, kFlags = 0x398,
                   kGauge = 0x3CC, kFrozen = 0x3F8, kTrail = 0x400, kTrailStyle = 0x402, kInSuper = 0x44D;
// Of a fighter too: of the bytes from 0x468 to 0x473, which the game never uses.
// kTouch: what his attack has got to somebody with. kAsked: for how long both mediums still count, pressed during an attack.
// kOwnShots, kShadowShots: only for the log.
// kSince: 0 but for the 50 frames that the fight stops for at its start: the number of his frames since it began, from 1 on.
constexpr uint32_t kLeft = 0x468, kOwnTimed = 0x46A, kTouch = 0x46B, kAsked = 0x46C, kOwnShots = 0x46D, kShadowShots = 0x46E, kSince = 0x46F;
constexpr uint8_t kJustBegun = 1, kNotYetStopped = 0xFF;               // kSince; the second: out of an attack, before the fight is stopped for it
constexpr uint8_t kByHimself = 1, kByShot = 2;                         // kTouch
constexpr uint8_t kAskedAtOnce = 0xFF;                                 // kAsked: in the first frames of a normal, touched or not
constexpr uint32_t kFighting = 4;                                      // kMode
constexpr uint32_t kNeutral = 0, kHit = 1, kCaught = 3, kAttacking = 4;  // kState
constexpr uint32_t kStanding = 1, kFirstSpecial = 0x10;                // kMove
constexpr uint32_t kFirstGuard = 4, kLastGuard = 7;                    // kMove, while kHit
constexpr uint32_t kBothMediums = 0x11;                                // of the input: pressed together
constexpr uint32_t kKind = 0x06, kType = 0x08, kSetUp = 0x2A, kStop = 0x44, kAttack = 0x21C, kStepsDone = 0x215, kCancels = 0x221, kContact = 0x2E3,
                   kNextStop = 0x314, kHitBy = 0x31E, kClass = 0x350, kNumber = 0x39C, kHealth = 0x9E;
constexpr uint8_t kIntoSpecials = 0x20, kIntoSupers = 0x40;            // kCancels
constexpr uint8_t kSuperArt = 0x60;                                    // kClass: either of these bits
// The things that a fighter has out, newest first: numbers of objects, -1 for none.
constexpr uint32_t kThings = 0x334, kObjects = 0x8338B680, kObjectSize = 0x700;
constexpr int kMostThings = 8, kObjectCount = 128;
constexpr uint32_t kFireball = 13, kFlash = 0x29, kDark = 0xC2;        // kType; the last two: a Super Art's flash, and the dark over the stage
constexpr uint32_t kDarkFor = 0x9A;                                    // of the dark: frames left, 0x7FFF for one that waits to be told
constexpr uint32_t kOver = 0x6F2;                                      // of a flash, in the bytes that the game never uses: ours, and over
constexpr uint32_t kPlace = 0x64, kFacing = 0x0A;                       // of an object; the place is four bytes, and so is the height
constexpr uint32_t kFlight = 0x24, kFate = 0x26, kSort = 0x05, kCommand = 0x34A, kThrower = 0x390, kNoLonger = 0x39D,
                   kVictim = 0x10;                                     // of a fireball
constexpr uint32_t kFades = 2;                                         // kFate: it has hit or has flown far enough. No attack any more
constexpr uint32_t kFading = 1 << 0 | 1 << 1 | 1 << 8 | 1 << 13;       // the sorts of fireballs where kFate is known to mean that
// Where a fighter was in the last 48 frames, the newest first: his shadows are at a place in it. The game writes this byte as 0 with each new
// frame, moves it along with the rest and never looks at it, so it says what he threw then: the record's number, plus one.
constexpr uint32_t kFrames = 0x8342FF80, kFramesSize = 0x300, kFrameSize = 0x10, kFrameSide = 0x0C, kFrameThrew = 0x0E;
constexpr uint32_t kBehind[] = {10, 20};                               // the two shadows: `kShadows` in the table at 0x820F7FB8
// Of a fireball: the last 0x20 bytes of an object are never used, and cleared when it's let go of.
constexpr uint32_t kThrownAs = 0x6F0, kSeeThrough = 0x246;
constexpr uint8_t kByShadow = 1, kOneOfMany = 2;                       // kThrownAs, both together too
constexpr int kFullPower = 8;                                          // so many of his own in one combo; the next ones have half of it, and
                                                                       // those of his shadows none
constexpr uint32_t kFreeObjects = 0x8338B660, kThrownCount = 0x82EF8B94, kThrownCountSize = 0x104;
constexpr int kKeepFree = 48, kMostByShadows = 6;                      // for the rest of the fight; for each player
constexpr uint32_t kPower = 0x2C8, kStuns = 0x2CA, kStopsOther = 0x2CD, kChip = 0x2D4, kGaugeFor = 0x2D6;  // of a hit
// A special move is done once until the next normal, unless it's marked here as not done yet. One byte for each command from 20 on.
constexpr uint32_t kDone = 0x8338AB20, kDoneSize = 36, kFirstCommand = 20, kFirstSpecialCommand = 28, kFirstInAir = 46;
// Of the input, two bytes for each command: for how many frames it can still come out, or -1 when the fighter doesn't have it, and what it is.
constexpr uint32_t kReadyFor = 0x0B, kAbout = 0xEB;
constexpr uint32_t kOneAtATime = 0x0800, kDuringSuper = 0x1000;        // kAbout: throws a fireball; only while a Super Art with a timer runs
// How a round ended: 2 in the first of these when somebody is down; 0 in the second when it's one of them by a usual hit, 1: both; who won; and what sort of hit it was, where any of kSuperFinish has the burst.
constexpr uint32_t kDown = 0x834305C0, kHowDown = 0x834305C2, kWinner = 0x83435DB2, kLastHit = 0x83431098;
constexpr uint32_t kSuperFinish = 0x980, kBurst = 0x85;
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

// Somebody is down, or the time is up. The game lets the winner still press buttons, but nobody can start a Super Art any more.
bool Decided(const uint8_t* base, uint32_t fighter) { return base[kRoundOver] || int16_t(Half(base, Word(base, fighter + kOther) + kHealth)) < 0; }

void BeginCombo(uint8_t* base, uint32_t fighter, int frames, uint8_t start)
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

    base[fighter + kOwnShots] = base[fighter + kShadowShots] = 0;
    for (uint32_t i = 0; i < kFramesSize; i += kFrameSize) base[kFrames + kFramesSize * player + i + kFrameThrew] = 0;  // of a combo just before
    PutHalf(base, fighter + kLeft, uint32_t(frames));
    base[fighter + kSince] = start;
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

bool IsFighter(uint32_t at) { return at == kFighters || at == kFighters + kFighterSize; }

// The stop at the start is taken back, when the combo is over before the stop is: he was hit, or a Super Art came out at once. The game keeps the
// longer of two stops (0x82341828), so he stood in the hit for the rest of the 50 frames, in the dark, while the one who hit him was free after
// his own few: a second hit for nothing. `by_body`: the other fighter's own attack or throw got him, and that one's stop is the hit's by now.
void EndStart(uint8_t* base, uint32_t fighter, bool by_body)
{
    // No stop of ours on him: it ran out, it was never made, or the other one has started a combo too and it's his stop now.
    if (int16_t(Half(base, fighter + kStop)) >= 0) return;
    const uint32_t other = Word(base, fighter + kOther);
    PutHalf(base, fighter + kStop, 0);  // the hit's own waits in kNextStop, and his next frame takes it as after any hit
    if (base[other + kFrozen]) {
        base[other + kFrozen] = 0;
        if (!by_body && int16_t(Half(base, other + kStop)) > 0) PutHalf(base, other + kStop, 0);
    }
    // What both have out was stopped too (0x822CC430), and so were their shadows' fireballs.
    for (const uint32_t whose : {fighter, other}) {
        for (int place = 0; place < kMostThings; ++place) {
            const uint32_t thing = FireballAt(base, whose, place);
            if (!thing || !base[thing] || Half(base, thing + kType) == kFlash) continue;
            if (int16_t(Half(base, thing + kStop)) > 0) PutHalf(base, thing + kStop, 0);
        }
        StopShots(base, whose, 0);
    }
    for (uint32_t object = kObjects; object < kObjects + kObjectSize * uint32_t(kObjectCount); object += kObjectSize) {
        if (!base[object]) continue;
        // The dark ends by itself in its next frame (0x82391BA0), as if its time were up.
        const int dark = int16_t(Half(base, object + kDarkFor));
        const bool counts = Half(base, object + kType) == kDark && Half(base, object + kFlight) <= 1;  // its step
        if (counts && dark > 1 && dark <= kStartStop) PutHalf(base, object + kDarkFor, 1);
        // A Super Art's own flash isn't made yet, so any of his is ours. FlashOver has it end.
        if (Half(base, object + kType) == kFlash && Word(base, object + kThrower) == fighter) base[object + kOver] = 1;
    }
}

// Where the fighter was when his shadow is there now.
uint32_t FrameOf(const uint8_t* base, uint32_t fighter, int shadow)
{
    return kFrames + kFramesSize * (Half(base, fighter + kPlayer) & 1u) + kFrameSize * kBehind[shadow];
}

bool ThrownByShadow(const uint8_t* base, uint32_t object, uint32_t fighter)
{
    return base[object] && (base[object + kThrownAs] & kByShadow) && Word(base, object + kThrower) == fighter;
}

int ThrownByShadows(const uint8_t* base, uint32_t fighter)
{
    int count = 0;
    for (int i = 0; i < kObjectCount; ++i) count += ThrownByShadow(base, kObjects + kObjectSize * uint32_t(i), fighter);
    return count;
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
    base[fighter + kTouch] = base[fighter + kAsked] = base[fighter + kSince] = 0;
}

bool FlashOver(const uint8_t* base, uint32_t flash) { return base[flash + kOver] != 0; }

void Touched(uint8_t* base, uint32_t attack)
{
    const bool himself = Half(base, attack + kKind) == 1;
    if (!himself && Half(base, attack + kType) != kFireball) return;
    if (!himself && (base[attack + kThrownAs] & kByShadow)) return;  // what he does himself goes on by his own
    const uint32_t fighter = himself ? attack : Word(base, attack + kThrower);
    if (!IsFighter(fighter)) return;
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
    if (Half(base, fighter + kMode) != kFighting || Half(base, other + kMode) != kFighting || Decided(base, fighter)) return false;
    // Not out of a Super Art, and on the ground only: he'd have to fall from there.
    if (!Ready(base, fighter) || (base[fighter + kClass] & kSuperArt) || InAir(base, fighter)) return false;
    asked = base[fighter + kTouch] = 0;
    PutHalf(base, fighter + kState, kNeutral);  // as the game has him stand (0x82399960)
    PutHalf(base, fighter + kMove, kStanding);
    PutHalf(base, fighter + kSetUp, 0);
    base[fighter + kStepsDone] = base[fighter + kCancels] = 0;
    BeginCombo(base, fighter, frames, kNotYetStopped);
    return true;
}

End StepCombo(uint8_t* base, uint32_t fighter, int frames)
{
    const int left = ComboLeft(base, fighter);
    if (!left) return End::kNot;
    const uint32_t state = Half(base, fighter + kState), move = Half(base, fighter + kMove);
    const bool hit = (state == kHit && (move < kFirstGuard || move > kLastGuard)) || state == kCaught;
    uint8_t& start = base[fighter + kSince];
    if (hit || Half(base, fighter + kMode) != kFighting) {
        // Hit in the frame that it began in: what was pressed came too late, as for any move, so there was no combo and the stock is his.
        const bool never = hit && start == kJustBegun;
        if (start) EndStart(base, fighter, state == kCaught || (state == kHit && Half(base, fighter + kHitBy) == 1));
        start = 0;
        EndCombo(base, fighter);
        if (never) {
            const uint32_t gauge = Word(base, fighter + kGauge);
            PutHalf(base, gauge + kStocks, Half(base, gauge + kStocks) + 1u);
        }
        return never ? End::kNever : hit ? End::kHit : End::kOver;
    }
    start = start == kNotYetStopped ? kJustBegun : start && start < kStartStop ? uint8_t(start + 1) : 0;
    // Nothing runs out while the fight stands still, as this or a Super Art starts.
    if (!base[fighter + kFrozen] && !base[Word(base, fighter + kOther) + kFrozen]) PutHalf(base, fighter + kLeft, uint32_t(left - 1));
    if (!ComboLeft(base, fighter)) {
        start = 0;
        EndCombo(base, fighter);
        return End::kTime;
    }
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
    return End::kNot;
}

void Threw(uint8_t* base, uint32_t thrower, uint32_t record)
{
    // Not what a Super Art throws, nor what comes out of something that he has out already.
    if (!IsFighter(thrower) || !ComboLeft(base, thrower) || base[thrower + kInSuper] || (base[thrower + kClass] & kSuperArt) || record >= 0xFF) return;
    // This frame isn't noted yet, so it's in the one before. Of two in one frame, as Shin Akuma throws them, the shadows throw one.
    // Throwing nothing but fireballs for ten seconds shouldn't be all that it takes.
    if (base[thrower + kOwnShots] >= kFullPower)
        if (const uint32_t shot = FireballAt(base, thrower, 0)) base[shot + kThrownAs] = kOneOfMany;
    uint8_t& threw = base[kFrames + kFramesSize * (Half(base, thrower + kPlayer) & 1u) + kFrameThrew];
    if (threw) return;
    threw = uint8_t(record + 1);
    if (base[thrower + kOwnShots] < 0xFF) ++base[thrower + kOwnShots];
}

void ThrewAnother(uint8_t* base, uint32_t thrower)
{
    if (!IsFighter(thrower) || !ComboLeft(base, thrower) || base[thrower + kInSuper] || (base[thrower + kClass] & kSuperArt)) return;
    if (base[thrower + kOwnShots] > kFullPower)
        if (const uint32_t shot = FireballAt(base, thrower, 0)) base[shot + kThrownAs] = kOneOfMany;
}

uint32_t ShadowThrows(const uint8_t* base, uint32_t fighter, int shadow)
{
    // The one before again: see Threw.
    const uint32_t threw = base[FrameOf(base, fighter, shadow) + kFrameSize + kFrameThrew];
    if (!threw || !ComboLeft(base, fighter) || !Half(base, fighter + kTrail) || Half(base, fighter + kTrailStyle) != kShadows) return 0;
    const uint32_t other = Word(base, fighter + kOther);
    if (Decided(base, fighter)) return 0;
    // While a Super Art of the other one stops the fight: what's made then isn't stopped, and would fly on into him.
    if (base[fighter + kFrozen] || base[other + kFrozen]) return 0;
    return Half(base, kFreeObjects) > kKeepFree && ThrownByShadows(base, fighter) < kMostByShadows ? threw : 0;
}

ShadowThrow::ShadowThrow(uint8_t* base, uint32_t fighter, int shadow) : base_(base), fighter_(fighter),
    thrown_(kThrownCount + kThrownCountSize * (Half(base, fighter + kPlayer) & 1u)), own_side_(base[fighter + kFacing])
{
    std::memcpy(own_place_, base + fighter + kPlace, sizeof(own_place_));
    std::memcpy(own_things_, base + fighter + kThings, sizeof(own_things_));
    std::memcpy(own_thrown_, base + thrown_, sizeof(own_thrown_));  // the game counts what a player throws
    const uint32_t frame = FrameOf(base, fighter, shadow);
    PutWord(base, fighter + kPlace, uint32_t(Half(base, frame)) << 16);
    PutWord(base, fighter + kHeight, uint32_t(Half(base, frame + 2)) << 16);
    base[fighter + kFacing] = base[frame + kFrameSide];
}

void ShadowThrow::Made()
{
    if (const uint32_t shot = FireballAt(base_, fighter_, 0)) {
        base_[shot + kThrownAs] = kByShadow | (base_[fighter_ + kShadowShots] >= int(std::size(kBehind)) * kFullPower ? kOneOfMany : 0);
        PutHalf(base_, shot + kSeeThrough, 4);  // as our shadows; in its own colours, or those that the player chose for it
        if (base_[fighter_ + kShadowShots] < 0xFF) ++base_[fighter_ + kShadowShots];
    }
}

ShadowThrow::~ShadowThrow()
{
    std::memcpy(base_ + fighter_ + kPlace, own_place_, sizeof(own_place_));
    std::memcpy(base_ + fighter_ + kThings, own_things_, sizeof(own_things_));
    std::memcpy(base_ + thrown_, own_thrown_, sizeof(own_thrown_));
    base_[fighter_ + kFacing] = own_side_;
}

void WeakenHit(uint8_t* base, uint32_t object)
{
    if (Half(base, object + kKind) == 1 || Half(base, object + kType) != kFireball || !base[object + kThrownAs] || !Half(base, object + kAttack)) return;
    const bool many = base[object + kThrownAs] & kOneOfMany;
    if (!(base[object + kThrownAs] & kByShadow)) {
        base[object + kPower] = uint8_t(std::max(base[object + kPower] >> 1, 1));
        return;
    }
    // What the game does to the hits of its shadows (0x8233F174): a quarter of the power, nothing for stun, a block or the gauge, and the one who's
    // hit doesn't stand still for it. So three fireballs close together stop him no longer than one.
    base[object + kPower] = many ? 0 : uint8_t(std::max(base[object + kPower] >> 2, 1));
    base[object + kStuns] = base[object + kStopsOther] = 0;
    PutHalf(base, object + kChip, 0);
    PutHalf(base, object + kGaugeFor, 0);
}

void StopShots(uint8_t* base, uint32_t fighter, uint32_t frames)
{
    for (uint32_t at = kObjects; at < kObjects + kObjectSize * uint32_t(kObjectCount); at += kObjectSize)
        if (ThrownByShadow(base, at, fighter)) PutHalf(base, at + kStop, frames);
}

Shots ShotsOf(const uint8_t* base, uint32_t fighter) { return {base[fighter + kOwnShots], base[fighter + kShadowShots]}; }

bool FinishedByCombo(const uint8_t* base)
{
    return Half(base, kDown) == 2 && !Half(base, kHowDown) && !(Half(base, kLastHit) & kSuperFinish) && base[kWinner] < 2 && ComboLeft(base, kFighters + kFighterSize * base[kWinner]);
}

bool MarkBurst(uint8_t* base)
{
    for (uint32_t object = kObjects; object < kObjects + kObjectSize * uint32_t(kObjectCount); object += kObjectSize) {
        if (!base[object] || Half(base, object + kType) != kBurst || Half(base, object + kFlight)) continue;  // the last: it has begun already
        base[object + kBurstOfCombo] = 1;
        return true;
    }
    return false;
}

Press PressCombo(uint8_t* base, uint32_t fighter, int frames)
{
    if (!frames || !Pressed(base, fighter)) return Press::kNothing;
    // The same press can be there for a few frames. Later in a combo it's an overhead again.
    if (const int left = ComboLeft(base, fighter)) return frames - left < kSamePress ? Press::kSwallowed : Press::kNothing;
    // Without this the winner's buttons after a K.O. started one: the screen went dark, with a Super Art's purple flash, and a stock was gone.
    if (Decided(base, fighter)) return Press::kNothing;
    // In the air only while jumping: the stop at the start would play an attack to its end.
    const uint32_t state = Half(base, fighter + kState);
    if (!Ready(base, fighter) || (InAir(base, fighter) && state != kNeutral)) return Press::kNothing;
    // On the ground it's asked in the first frames of a normal too, as one of the buttons can be a frame early. Its first frame is being
    // done right now, so CancelCombo does the rest before the next one.
    if (state == kAttacking) {
        base[fighter + kAsked] = kAskedAtOnce;
        return Press::kSwallowed;
    }
    BeginCombo(base, fighter, frames, kJustBegun);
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
    own_start_ = base[fighter + kSince];
    base[fighter + kSince] = 0;
    EndCombo(base, fighter);
    // What the game does in the next frame, when a stock is left (0x82342570). The shadows would stay as long as the gauge is in use.
    base[gauge + kStep] = base[gauge + kReady] = 1;
    PutHalf(base, gauge + kSerial, Half(base, gauge + kSerial) + 1u);
    PutHalf(base, fighter + kTrail, 0);
}

bool SuperInCombo::CameOut()
{
    if (!fighter_) return false;
    // The gauge on screen shows the time that's left until the gauge isn't in use any more. The Super Art uses it from now on, so it wouldn't
    // see the end, and it would never get to what the Super Art's flash tells it.
    const uint32_t display = kGaugeDisplay + kDisplaySize * (Half(base_, fighter_ + kPlayer) & 1);
    if (base_[display + kShowsTime] == 1 && base_[display + kShowStep] == kCountsDown) base_[display + kShowStep] = kTimeIsUp;
    // Out of the same press as the combo: the Super Art has its own stop and flash to come, and ours on top held its first frame for 50 more.
    if (own_start_ && own_start_ != kNotYetStopped) EndStart(base_, fighter_, false);
    fighter_ = 0;
    return true;
}

SuperInCombo::~SuperInCombo()
{
    if (!fighter_) return;
    std::memcpy(base_ + gauge_, own_gauge_, kGaugeSize);
    std::memcpy(base_ + fighter_ + kFlags, own_flags_, sizeof(own_flags_));
    std::memcpy(base_ + fighter_ + kLeft, own_left_, sizeof(own_left_));
    std::memcpy(base_ + flash_, own_flash_, sizeof(own_flash_));
    std::memcpy(base_ + fighter_ + kTrail, own_trail_, sizeof(own_trail_));
    base_[fighter_ + kSince] = own_start_;
}

}  // namespace sf3tsoereborn::rules
