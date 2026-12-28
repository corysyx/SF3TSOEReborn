#include "rules/custom_combo.h"

#include <iterator>

namespace sf3tsoereborn::rules {
namespace {

// Of a fighter
constexpr uint32_t kPlayer = 0x08, kMode = 0x24, kState = 0x26, kMove = 0x28, kHeight = 0x68, kInput = 0x390, kFlags = 0x398,
                   kGauge = 0x3CC, kTrail = 0x400, kTrailStyle = 0x402, kInSuper = 0x44D, kLeft = 0x468, kOwnTimed = 0x46A;
constexpr uint32_t kFighting = 4;                                      // kMode
constexpr uint32_t kHit = 1, kCaught = 3;              // kState
constexpr uint32_t kFirstGuard = 4, kLastGuard = 7;                    // kMove, while kHit
constexpr uint32_t kBothMediums = 0x11;                                // of the input: pressed together
// Of a Super Arts Gauge
constexpr uint32_t kReady = 0x0A, kSpeed = 0x0D, kStep = 0x10, kPart = 0x11, kExStep = 0x12, kTimed = 0x13, kStart = 0x14, kLength = 0x16,
                   kFilled = 0x18, kFraction = 0x1A, kStocks = 0x22, kFilledBefore = 0x2A;
constexpr uint8_t kInUse = 0xFF;  // kReady

constexpr uint32_t kSwitches = 0x833C3F58;  // the switches at kFlags as the fight started with them, for each player
// A set bit is a switch that's off: special to special, cancel all normals, ground and air chains, high jump from all moves.
constexpr uint32_t kFree = 0x00000002 | 0x00000004 | 0x00100000 | 0x00200000 | 0x01000000;

// What the gauges on screen have to look at, for each player: 1 it grew, 2 an EX move, 4 a Super Art.
constexpr uint32_t kGaugeNews = 0x8343514C;
constexpr uint32_t kStopped = 0x8343552C;       // the fight stands still, as a Super Art starts
constexpr uint32_t kGaugeDisplay = 0x82F07CA8;  // 0x34 for each player
constexpr uint32_t kGaugeFlash = 0x833C3EA4;    // 2 for each player
constexpr uint16_t kShadows = 1;                // a style in 0x820F7FB8: Genei Jin's, for as long as the gauge is in use
constexpr int kSamePress = 10;                  // frames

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

void EndCombo(uint8_t* base, uint32_t fighter)
{
    const uint32_t player = Half(base, fighter + kPlayer) & 1, before = Word(base, kSwitches + 4 * player);
    const uint32_t gauge = Word(base, fighter + kGauge);
    PutHalf(base, fighter + kLeft, 0);
    PutWord(base, fighter + kFlags, (Word(base, fighter + kFlags) & ~kFree) | (before & kFree));
    // As when Genei Jin runs out (0x82342298): what was in the gauge before comes back.
    base[gauge + kReady] = base[gauge + kStep] = 0;
    base[gauge + kSpeed] = 1;
    PutHalf(base, gauge + kFilled, Half(base, gauge + kFilledBefore));
    PutHalf(base, gauge + kFraction, 0);
    base[gauge + kTimed] = base[fighter + kOwnTimed];
    PutHalf(base, kGaugeFlash + 2 * player, 0x14);
}

}  // namespace

int ComboFrames(uint8_t value)
{
    constexpr int kFrames[] = {0, 240, 360, 600};
    return value < std::size(kFrames) ? kFrames[value] : 0;
}

int ComboLeft(const uint8_t* base, uint32_t fighter) { return Half(base, fighter + kLeft); }

void ResetCombo(uint8_t* base, uint32_t fighter)
{
    if (ComboLeft(base, fighter)) EndCombo(base, fighter);
}

void StepCombo(uint8_t* base, uint32_t fighter, int frames)
{
    const int left = ComboLeft(base, fighter);
    if (!left) return;
    const uint32_t state = Half(base, fighter + kState), move = Half(base, fighter + kMove);
    const bool hit = (state == kHit && (move < kFirstGuard || move > kLastGuard)) || state == kCaught;
    if (hit || Half(base, fighter + kMode) != kFighting) return EndCombo(base, fighter);
    if (!base[kStopped]) PutHalf(base, fighter + kLeft, uint32_t(left - 1));
    if (!ComboLeft(base, fighter)) return EndCombo(base, fighter);
    PutWord(base, fighter + kFlags, Word(base, fighter + kFlags) & ~kFree);
    const uint32_t gauge = Word(base, fighter + kGauge);
    PutHalf(base, gauge + kFilled, uint32_t(Half(base, gauge + kLength) * ComboLeft(base, fighter) / frames));
    // Some moves have shadows of their own; those stay.
    if (!Half(base, fighter + kTrail)) {
        PutHalf(base, fighter + kTrail, 2);
        PutHalf(base, fighter + kTrailStyle, kShadows);
    }
}

bool PressCombo(uint8_t* base, uint32_t fighter, int frames)
{
    const uint32_t input = Word(base, fighter + kInput), gauge = Word(base, fighter + kGauge);
    if (!frames || !input || !gauge || !base[input + kBothMediums]) return false;
    // The same press can be there for a few frames. Later in a combo it's an overhead again.
    if (const int left = ComboLeft(base, fighter)) return frames - left < kSamePress;
    const uint32_t stocks = Half(base, gauge + kStocks);
    const bool ready = stocks && base[gauge + kStep] == 1 && base[gauge + kReady] == 1 && base[gauge + kExStep] < 2;
    if (!ready || base[fighter + kInSuper] || int16_t(Half(base, fighter + kHeight)) > 0) return false;

    // The gauge does what it does for Genei Jin (0x8234234C): one stock less, full, and in use, so that no Super Art or EX move can
    // start and nothing fills it. We empty it ourselves, for our own time.
    const uint32_t player = Half(base, fighter + kPlayer) & 1;
    PutHalf(base, gauge + kStocks, stocks - 1);
    PutHalf(base, gauge + kFilledBefore, Half(base, gauge + kFilled));
    PutHalf(base, gauge + kFilled, Half(base, gauge + kLength));
    PutHalf(base, gauge + kFraction, 0xFFFF);
    base[fighter + kOwnTimed] = base[gauge + kTimed];
    base[gauge + kTimed] = 1;  // the screen asks this
    base[gauge + kStep] = 2;
    base[gauge + kPart] = 1;
    base[gauge + kStart] = 0;
    base[gauge + kReady] = kInUse;
    base[kGaugeNews + player] |= 4;
    for (const uint32_t at : {0x21u, 0x22u, 0x23u}) base[kGaugeDisplay + 0x34 * player + at] = 0;

    PutHalf(base, fighter + kLeft, uint32_t(frames));
    PutWord(base, fighter + kFlags, Word(base, fighter + kFlags) & ~kFree);
    return true;
}

}  // namespace sf3tsoereborn::rules
