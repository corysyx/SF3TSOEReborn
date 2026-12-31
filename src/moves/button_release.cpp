#include "moves/button_release.h"

namespace sf3tsoereborn::moves {
namespace {

constexpr uint32_t kInputs = 0x83437420, kInputSize = 0x406;                         // what the game made of each player's buttons
constexpr uint32_t kHeldBefore = 4, kPressed = 6, kReleased = 8, kEither = 0x0A;     // of that; two bytes each
constexpr uint32_t kPunches = 0x70, kKicks = 0x700, kTwoPunches = 0x80, kTwoKicks = 0x800;
constexpr uint32_t kUserList = 0x83358608, kUsers = 0x18, kUserSide = 0x04, kUserNumber = 0x28, kMostUsers = 8;
constexpr uint32_t kGame = 0x82F043DC, kSignedIn = 0x44;
constexpr uint32_t kSwitchSets = 0x83440320, kSwitchSet = 0x83431072, kSetSize = 72, kUnused = 69;
constexpr uint32_t kRecording = 0x83438980, kItsSwitches = 0x328, kWhence = 0x83436008;
constexpr uint8_t kFromRecording = 3;

uint32_t Half(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 8 | base[at + 1]; }
uint32_t Word(const uint8_t* base, uint32_t at) { return Half(base, at) << 16 | Half(base, at + 2); }
void PutHalf(uint8_t* base, uint32_t at, uint32_t value) { base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value); }
bool Two(uint32_t buttons) { return (buttons & (buttons - 1)) != 0; }

}  // namespace

// The special moves (0x82358F90) and Super Arts (0x82358718, 0x82357B78, 0x82358110) look at kEither, and nothing else does. Two buttons at once
// have a bit of their own there, which EX moves ask for. It's there for two frames: as they go down, or both up, and in the next one.
void OnlyPresses(uint8_t* base, int player)
{
    const uint32_t input = kInputs + kInputSize * uint32_t(player & 1);
    const uint32_t pressed = Half(base, input + kPressed) & (kPunches | kKicks), before = Half(base, input + kHeldBefore);
    const uint32_t games = Half(base, input + kEither);
    uint32_t either = (games & ~(kPunches | kKicks | kTwoPunches | kTwoKicks)) | pressed;
    const auto two = [&](uint32_t buttons, uint32_t both) {
        if (Two(pressed & buttons) || ((before & both) && Two(before & buttons))) either |= both;
    };
    two(kPunches, kTwoPunches);
    two(kKicks, kTwoKicks);
    PutHalf(base, input + kEither, either & games);  // never more than the game has
}

NoReleases::NoReleases(uint8_t* base, int player)
    : base_(base), at_(kInputs + kInputSize * uint32_t(player & 1) + kReleased), own_{base[at_], base[at_ + 1]}
{
    base[at_] = base[at_ + 1] = 0;
}

NoReleases::~NoReleases() { base_[at_] = own_[0], base_[at_ + 1] = own_[1]; }

void MarkInput(uint8_t* base, uint32_t at, bool off) { base[at] = uint8_t((base[at] & ~(kReleaseOff >> 24)) | (off ? kReleaseOff >> 24 : 0)); }

bool TakeMark(uint8_t* base, uint32_t at)
{
    const bool off = (base[at] & (kReleaseOff >> 24)) != 0;
    MarkInput(base, at, false);
    return off;
}

int UserOf(const uint8_t* base, int side)
{
    const uint32_t list = Word(base, kUserList);
    for (uint32_t place = 0; list && place < kMostUsers; ++place) {
        const uint32_t user = Word(base, list + kUsers + 4 * place);
        if (!user || Word(base, user + kUserSide) != uint32_t(side)) continue;
        const uint32_t number = Word(base, user + kUserNumber);
        return number < 2 ? int(number) : side;
    }
    return side;  // nobody who's known: a second controller in training
}

int OwnUser(const uint8_t* base)
{
    const uint32_t game = Word(base, kGame);
    return game && Word(base, game + kSignedIn) == 1 ? 1 : 0;
}

MarkRecording::MarkRecording(uint8_t* base, bool first, bool second)
    : base_(base), at_(kSwitchSets + kSetSize * base[kSwitchSet] + kUnused), own_(base[at_])
{
    base[at_] = uint8_t((first ? 1 : 0) | (second ? 2 : 0));
}

MarkRecording::~MarkRecording() { base_[at_] = own_; }

bool PlaysRecording(const uint8_t* base, int side) { return base[kWhence + uint32_t(side)] == kFromRecording; }
bool OffInRecording(const uint8_t* base, int side) { return (base[kRecording + kItsSwitches + kUnused] >> side & 1) != 0; }

}  // namespace sf3tsoereborn::moves
