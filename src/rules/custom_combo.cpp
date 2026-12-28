#include "rules/custom_combo.h"

#include <iterator>

namespace sf3tsoereborn::rules {
namespace {

// Of a fighter
constexpr uint32_t kPlayer = 0x08, kMode = 0x24, kState = 0x26, kMove = 0x28, kHeight = 0x68, kInput = 0x390, kFlags = 0x398,
                   kGauge = 0x3CC, kTrail = 0x400, kTrailStyle = 0x402, kInSuper = 0x44D, kLeft = 0x468;
constexpr uint32_t kFighting = 4;                                      // kMode
constexpr uint32_t kHit = 1, kCaught = 3, kAttacking = 4;              // kState
constexpr uint32_t kFirstGuard = 4, kLastGuard = 7;                    // kMove, while kHit
constexpr uint32_t kBothMediums = 0x11;                                // of the input: pressed together
// Of a Super Arts Gauge
constexpr uint32_t kReady = 0x0A, kStep = 0x10, kExStep = 0x12, kStart = 0x14, kStocks = 0x22;

constexpr uint32_t kSwitches = 0x833C3F58;  // the switches at kFlags as the fight started with them, for each player
// A set bit is a switch that's off: special to special, cancel all normals, ground and air chains, high jump from all moves.
constexpr uint32_t kFree = 0x00000002 | 0x00000004 | 0x00100000 | 0x00200000 | 0x01000000;

constexpr uint32_t kStopped = 0x8343552C;       // the fight stands still, as a Super Art starts
constexpr uint32_t kGaugeDisplay = 0x82F07CA8;  // 0x34 for each player
constexpr uint32_t kGaugeFlash = 0x833C3EA4;    // 2 for each player
constexpr uint16_t kShadows = 0x0A;             // a style in 0x820F7FB8: two, while attacking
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
    const uint32_t before = Word(base, kSwitches + 4 * (Half(base, fighter + kPlayer) & 1));
    PutHalf(base, fighter + kLeft, 0);
    PutWord(base, fighter + kFlags, (Word(base, fighter + kFlags) & ~kFree) | (before & kFree));
}

}  // namespace

int ComboFrames(uint8_t value)
{
    constexpr int kFrames[] = {0, 240, 360, 600};
    return value < std::size(kFrames) ? kFrames[value] : 0;
}

int ComboLeft(const uint8_t* base, uint32_t fighter) { return Half(base, fighter + kLeft); }

void ResetCombo(uint8_t* base, uint32_t fighter) { PutHalf(base, fighter + kLeft, 0); }

void StepCombo(uint8_t* base, uint32_t fighter)
{
    const int left = ComboLeft(base, fighter);
    if (!left) return;
    const uint32_t state = Half(base, fighter + kState), move = Half(base, fighter + kMove);
    const bool hit = (state == kHit && (move < kFirstGuard || move > kLastGuard)) || state == kCaught;
    // A Super Art ends it as well, so a combo has one at most.
    if (hit || Half(base, fighter + kMode) != kFighting || base[fighter + kInSuper]) return EndCombo(base, fighter);
    if (!base[kStopped]) PutHalf(base, fighter + kLeft, uint32_t(left - 1));
    if (!ComboLeft(base, fighter)) return EndCombo(base, fighter);
    PutWord(base, fighter + kFlags, Word(base, fighter + kFlags) & ~kFree);
    // Some moves have shadows of their own; those stay.
    if (state == kAttacking && !Half(base, fighter + kTrail)) {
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

    // One stock less, the way the game does it at the start of a Super Art (0x82342478).
    const uint32_t player = Half(base, fighter + kPlayer) & 1;
    PutHalf(base, gauge + kStocks, stocks - 1);
    base[gauge + kStart] = base[gauge + kStep] = base[gauge + kReady] = 0;
    for (const uint32_t at : {0x21u, 0x22u, 0x23u}) base[kGaugeDisplay + 0x34 * player + at] = 0;
    PutHalf(base, kGaugeFlash + 2 * player, 0x14);

    PutHalf(base, fighter + kLeft, uint32_t(frames));
    PutWord(base, fighter + kFlags, Word(base, fighter + kFlags) & ~kFree);
    return true;
}

}  // namespace sf3tsoereborn::rules
