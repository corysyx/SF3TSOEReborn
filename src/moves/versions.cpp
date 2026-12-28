#include "moves/versions.h"

#include <algorithm>
#include <bit>

#include "moves/new_moves.h"

namespace sf3tsoereborn::moves {
namespace {

uint32_t Half(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 8 | base[at + 1]; }
uint32_t Word(const uint8_t* base, uint32_t at) { return Half(base, at) << 16 | Half(base, at + 2); }
void PutHalf(uint8_t* base, uint32_t at, uint32_t value) { base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value); }
void PutWord(uint8_t* base, uint32_t at, uint32_t value) { PutHalf(base, at, value >> 16), PutHalf(base, at + 2, value); }

// Of a fighter
constexpr uint32_t kState = 0x26, kMove = 0x28, kOverlays = 0x1F0, kOverlay = 0x218, kPicture = 0x21A, kInput = 0x390, kNumber = 0x39C, kLine = 0x3C8;
constexpr uint32_t kAttacking = 4;
// Of his inputs, by a command's place: what is done with four strengths, a byte each, and how it's asked for
constexpr uint32_t kMoves = 0xF6, kFlags = 0x1D6;
constexpr uint32_t kCommandMoves = 6, kCommandFlags = 14;  // the same in a command
constexpr uint32_t kHow = 0xFF, kHasEx = 0x400;            // of the flags: which buttons are looked at; two of them for the EX one

constexpr int kFirstMove = 28, kFirstAirMove = 46;
constexpr uint32_t kSteps = 0x82DF4984, kFighterData = 0x820F92B0, kDataSize = 100, kLineSize = 6, kLinesSize = 4 * kLineSize;
uint32_t GroupOf(int place) { return place >= kFirstAirMove ? 3 : 1; }
int FirstOf(int place) { return place >= kFirstAirMove ? kFirstAirMove : kFirstMove; }

struct Donor {
    int fighter;
    uint32_t pictures;           // number of his first one
    uint32_t moves, air_moves;   // his own lines, also while ours are in their place
    int hadoken, shoryuken, tatsumaki, air_tatsumaki;  // places
    uint32_t voices[4], ex_voices[4];
    int landing;                 // pictures: down on both feet after a Shoryuken, two of them
    int air_start;               // the first three of the Tatsumaki in the air
    int Place(Version version) const
    {
        const int places[] = {hadoken, shoryuken, tatsumaki, air_tatsumaki};
        return places[int(version)];
    }
    uint32_t Line(Version version) const { return (version == Version::kAirTatsumaki ? air_moves : moves) + kLinesSize * uint32_t(Place(version) - FirstOf(Place(version))); }
};
constexpr Donor kDonors[] = {
    {kRyu, 0x0A20, 0x82DF3AB4, 0x82DF4804, 29, 28, 30, 46, {0x20D, 0x20C, 0x20E, 0x20E}, {0x20F, 0x20C, 0x210, 0x210}, 486, 864},
    {kKen, 0x3940, 0x82DF41BC, 0x82DF487C, 29, 28, 30, 46, {0x189, 0x18A, 0x192, 0x192}, {0x189, 0x18A, 0x192, 0x192}, 811, 880},
    {kAkuma, 0x4760, 0x82DF43FC, 0x82DF48C4, 31, 30, 32, 47, {0x2C5, 0x2C4, 0x2C5, 0x2C5}, {0x2C5, 0x2C4, 0x2C5, 0x2C5}, 486, 912},
};
constexpr uint32_t kNumbers[] = {0x10, 0x11, 0x12, 0x16};  // of the moves, for all three
constexpr uint32_t kSeansPictures = 0x3D60, kSeansVoices[] = {0x1F5, 0x1EE};
constexpr int kFirstPictureAfter = 0x500;  // more than any of them has

const Donor* DonorOf(int fighter)
{
    const auto found = std::ranges::find(kDonors, fighter, &Donor::fighter);
    return found == std::end(kDonors) ? nullptr : &*found;
}
uint32_t PicturesOf(int fighter)
{
    const Donor* const donor = DonorOf(fighter);
    return donor ? donor->pictures : fighter == kSean ? kSeansPictures : 0;
}

// Which of the four a fighter is doing, and how hard
struct Doing { const Donor* donor = nullptr; Version version{}; int strength = 0; };
Doing DoingNow(const uint8_t* base, uint32_t fighter)
{
    if (Half(base, fighter + kState) != kAttacking) return {};
    const uint32_t line = Word(base, fighter + kLine), move = Half(base, fighter + kMove);
    for (const Donor& donor : kDonors)
        for (int i = 0; i < kVersions; ++i) {
            const uint32_t first = donor.Line(Version(i));
            if (move == kNumbers[i] && line >= first && line < first + kLinesSize) return {&donor, Version(i), int((line - first) / kLineSize)};
        }
    return {};
}

// Where the game copies a fighter's 25 addresses to, in the order that it has them (sub_8232F210).
constexpr uint32_t kTableAt[Borrowed::kTables] = {0x1AC, 0x1B0, 0x1C4, 0x1B4, 0x1B8, 0x1BC, 0x1C0, 0x1C8, 0x1CC, 0x1D0, 0x1E0, 0x1E4,
                                                 0x1DC, 0x1E8, 0x1EC, 0x1F8, 0x26C, 0x280, 0x288, 0x298, 0x2A0, 0x2A8, 0x2B4, 0x2BC};

}  // namespace

Plan PlanOf(int fighter, const Custom& custom)
{
    Plan plan;
    plan.off = custom.off;
    for (const Move& move : MovesOf(fighter))  // these places may be somebody else's motion now
        if (CanMove(fighter, move)) plan.off &= ~(uint64_t(1) << PlaceOf(fighter, move));
    for (const Move& move : MovesOf(fighter)) {
        if (!CanMove(fighter, move)) continue;
        const Move& motion = MotionOf(fighter, custom, move);
        const Plan::Change change{PlaceOf(fighter, move), PlaceOf(fighter, motion), DonorOf(fighter, custom, move)};
        if (!Has(custom, move)) {
            // A new one that he hasn't got isn't in the game's lists either.
            if (!move.choice) plan.off |= uint64_t(1) << change.motion;
            continue;
        }
        if (change.motion != change.place || change.donor) plan.changes.push_back(change);
    }
    return plan;
}

void Arrange(uint8_t* base, uint32_t fighter, const Plan& plan)
{
    if (plan.changes.empty()) return;
    const int number = int(Half(base, fighter + kNumber));
    const uint32_t input = Word(base, fighter + kInput);
    for (const Plan::Change& change : plan.changes) {
        const uint32_t move = CommandAt(base, number, change.place), motion = CommandAt(base, number, change.motion);
        for (uint32_t strength = 0; strength < 4; ++strength)
            base[input + kMoves + 4 * uint32_t(change.motion) + strength] = uint8_t(Half(base, move + kCommandMoves + 2 * strength));
        uint32_t flags = (Half(base, motion + kCommandFlags) & kHow) | (Half(base, move + kCommandFlags) & ~kHow);
        if (change.donor == kAkuma) flags &= ~kHasEx;  // he has no EX ones, so nobody pays for one
        PutHalf(base, input + kFlags + 2 * uint32_t(change.motion), flags);
    }
}

void Settle(uint8_t* base, uint32_t fighter, const Plan& plan)
{
    const uint32_t line = Word(base, fighter + kLine), number = Half(base, fighter + kNumber);
    for (const Plan::Change& change : plan.changes) {
        const uint32_t lines = Word(base, kSteps + 16 * number + 4 * GroupOf(change.motion)), first = lines + kLinesSize * uint32_t(change.motion - FirstOf(change.motion));
        if (line < first || line >= first + kLinesSize) continue;
        uint32_t to = lines + kLinesSize * uint32_t(change.place - FirstOf(change.place));
        if (const Donor* const donor = DonorOf(change.donor))
            if (const auto version = VersionOf(int(number), change.place)) to = donor->Line(*version);
        PutWord(base, fighter + kLine, to + line - first);
        return;
    }
}

int DonorNow(const uint8_t* base, uint32_t fighter)
{
    const Doing now = DoingNow(base, fighter);
    return now.donor && uint32_t(now.donor->fighter) != Half(base, fighter + kNumber) ? now.donor->fighter : 0;
}

int AnimationOwner(const uint8_t* base, uint32_t fighter)
{
    constexpr uint32_t kAnimation = 0x200;
    struct Range { int fighter; uint32_t from, to; };
    static constexpr Range kRanges[] = {  // attacks, landings
        {kRyu, 0x82DE69E0, 0x82DE9130}, {kRyu, 0x82D84670, 0x82D865A0}, {kKen, 0x82DD14D0, 0x82DD3B80}, {kKen, 0x82DE9130, 0x82DEA8E0},
        {kAkuma, 0x82D79070, 0x82D7C5D0}, {kAkuma, 0x82CC1580, 0x82CC3AD0}};
    const uint32_t at = Word(base, fighter + kAnimation), number = Half(base, fighter + kNumber);
    if (!PicturesOf(int(number))) return 0;
    for (const Range& range : kRanges)
        if (at >= range.from && at < range.to) return uint32_t(range.fighter) == number ? 0 : range.fighter;
    return 0;
}

int AttackOwner(const uint8_t* base, uint32_t attacker)
{
    constexpr uint32_t kKind = 6, kFighterKind = 1, kThrower = 0x390, kRecord = 0x330, kRecords = 0x820CCCF0, kRecordSize = 0x1C, kRecordCount = 243;
    if (Half(base, attacker + kKind) == kFighterKind) {
        if (const int donor = DonorNow(base, attacker)) return donor;
        return InUppercut(base, attacker) ? kKen : 0;
    }
    struct Thrown { int fighter; uint32_t first, last; };
    static constexpr Thrown kThrown[] = {{kRyu, 0, 7}, {kKen, 40, 43}, {kAkuma, 114, 121}, {kAkuma, 128, 131}};
    const uint32_t thrower = Word(base, attacker + kThrower), record = (Word(base, attacker + kRecord) - kRecords) / kRecordSize;
    if (record >= kRecordCount || !thrower) return 0;
    const int number = int(Half(base, thrower + kNumber));
    if (!PicturesOf(number)) return 0;
    for (const Thrown& each : kThrown)
        if (record >= each.first && record <= each.last) return each.fighter == number ? 0 : each.fighter;
    return 0;
}

void BringFlightPaths(uint8_t* base, int owner)
{
    constexpr uint32_t kFlightPaths = 0x83372CC0, kInData = 96;  // the 25th address of a fighter's; filled by sub_822BFFD0
    const uint32_t at = kFlightPaths + 4 * uint32_t(owner);
    if (!Word(base, at)) PutWord(base, at, Word(base, kFighterData + kDataSize * uint32_t(owner) + kInData));
}

Borrowed::Borrowed(uint8_t* base, uint32_t fighter, int donor) : base_(base), fighter_(fighter)
{
    for (size_t i = 0; i < kTables; ++i) {
        own_[i] = Word(base, fighter + kTableAt[i]);
        PutWord(base, fighter + kTableAt[i], Word(base, kFighterData + kDataSize * uint32_t(donor) + 4 * uint32_t(i)));
    }
}

Borrowed::~Borrowed()
{
    for (size_t i = 0; i < kTables; ++i) PutWord(base_, fighter_ + kTableAt[i], own_[i]);
}

int PictureOf(int fighter, int donor, int picture)
{
    const Donor* const from = DonorOf(donor);
    if (!from) return picture;
    if (picture >= from->landing && picture < from->landing + 2) {
        constexpr int kSeansLanding[] = {330, 409};
        const Donor* const to = DonorOf(fighter);
        return fighter == kSean ? kSeansLanding[picture - from->landing] : to ? picture - from->landing + to->landing : picture;
    }
    if (picture >= from->air_start && picture < from->air_start + 3)
        if (const Donor* const to = DonorOf(fighter)) return picture - from->air_start + to->air_start;
    return picture;
}

void OwnDrawing(uint8_t* base, uint32_t fighter, int donor)
{
    const int number = int(Half(base, fighter + kNumber));
    const uint32_t picture = Half(base, fighter + kPicture), first = PicturesOf(donor), own = PicturesOf(number);
    if (!first || !own || picture < first || picture >= first + uint32_t(kFirstPictureAfter)) return;
    PutHalf(base, fighter + kPicture, own + uint32_t(PictureOf(number, donor, int(picture - first))));
    PutHalf(base, fighter + kOverlay, 0);
    for (uint32_t i = 0; i < 4; ++i) PutHalf(base, fighter + kOverlays + 2 * i, 0);
}

uint32_t OwnVoice(const uint8_t* base, uint32_t fighter, int donor, uint32_t sound)
{
    const Doing now = DoingNow(base, fighter);
    if (!now.donor || now.donor->fighter != donor) return sound;
    const size_t i = size_t(now.version);
    if (sound != now.donor->voices[i] && sound != now.donor->ex_voices[i]) return sound;
    const int number = int(Half(base, fighter + kNumber));
    if (number == kSean) return i < std::size(kSeansVoices) ? kSeansVoices[i] : sound;
    const Donor* const own = DonorOf(number);
    return !own ? sound : now.strength == 3 ? own->ex_voices[i] : own->voices[i];
}

bool DoesNotBurn(const uint8_t* base, uint32_t fighter)
{
    const Doing now = DoingNow(base, fighter);
    return now.donor && now.donor->fighter == kKen && now.version == Version::kShoryuken && Half(base, fighter + kNumber) != uint32_t(kKen);
}

}  // namespace sf3tsoereborn::moves
