#include "moves/versions.h"

#include <algorithm>
#include <bit>

#include "moves/new_moves.h"
#include "moves/plates.h"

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
constexpr uint32_t kHasEx = 0x400;                         // of the flags: two buttons for the EX one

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

namespace {

// Whether what's done for the one also does the other, so that the game has to look for the one first.
bool Covers(const Input& one, const Input& other)
{
    if (one.kick != other.kick || one.motion < 0 || other.motion < 0 || one.motion == other.motion) return false;
    switch (one.motion) {
    case kFullCircle: return true;
    case kHalfForward: return other.motion == kQuarterForward || other.motion == kChargeForward;
    case kHalfBack: return other.motion == kQuarterBack;
    case kDragon: return other.motion == kQuarterForward;
    case kBackDragon: return other.motion == kQuarterBack;
    case kQuarterForward: return other.motion == kChargeForward;
    default: return false;
    }
}
int RankOf(const Input& input)
{
    constexpr int kRanks[kMotions] = {3, 3, 2, 2, 1, 1, 4, 4, 0};
    return input.motion < 0 ? 5 : kRanks[input.motion];
}

// The game goes through a fighter's places in turn and takes the first command that's done. Its own order is right for its own inputs; with
// others it may have to be another one.
void PutInOrder(int fighter, const Custom& custom, std::vector<const Move*> group, std::vector<Plan::Change>& out)
{
    const auto input = [&](const Move* move) { return InputOf(fighter, custom, *move); };
    std::erase_if(group, [&](const Move* move) { return input(move).motion < 0; });  // those stay where they are
    const auto place = [&](const Move* move) { return PlaceOf(fighter, *move); };
    std::ranges::sort(group, {}, place);
    std::vector<int> slots;
    for (const Move* move : group) slots.push_back(place(move));
    bool wrong = false;
    for (size_t i = 0; i < group.size(); ++i)
        for (size_t j = i + 1; j < group.size(); ++j)
            wrong |= Covers(input(group[j]), input(group[i])) && !(HasOwnInput(fighter, custom, *group[i]) && HasOwnInput(fighter, custom, *group[j]));
    if (wrong) std::ranges::stable_sort(group, {}, [&](const Move* move) { return RankOf(input(move)); });
    for (size_t i = 0; i < group.size(); ++i)
        out.push_back({place(group[i]), slots[i], 0, 0, HasOwnInput(fighter, custom, *group[i]) ? Input{} : input(group[i])});
}

}  // namespace

Plan PlanOf(int fighter, const Custom& custom)
{
    Plan plan;
    plan.off = custom.off;
    std::vector<const Move*> groups[2];
    for (const Move* move : Movable(fighter))
        if (Has(custom, *move)) groups[InTheAir(fighter, *move)].push_back(move);
    std::vector<Plan::Change> all;
    for (auto& group : groups) {
        for (const Move* move : group)  // the ones that PutInOrder leaves out
            if (InputOf(fighter, custom, *move).motion < 0) all.push_back({PlaceOf(fighter, *move), PlaceOf(fighter, *move), 0, 0, {}});
        for (const bool kick : {false, true}) {  // a punch is never in a kick's way
            std::vector<const Move*> same;
            for (const Move* move : group)
                if (InputOf(fighter, custom, *move).kick == kick) same.push_back(move);
            PutInOrder(fighter, custom, same, all);
        }
    }
    const auto movable = Movable(fighter);
    for (Plan::Change& change : all) {
        const Move* const move = *std::ranges::find_if(movable, [&](const Move* each) { return PlaceOf(fighter, *each) == change.place; });
        change.donor = DonorOf(fighter, custom, *move);
        change.ex = ExOf(fighter, custom, *move);
        if (change.input.motion >= 0) plan.off |= move->places & ~(uint64_t(1) << change.place);  // a second command for the same
        if (change.slot != change.place || change.donor || change.ex || change.input.motion >= 0) plan.changes.push_back(change);
    }
    std::ranges::sort(plan.changes, {}, &Plan::Change::place);
    return plan;
}

namespace {

constexpr uint32_t kCommandLists[] = {0x82E3E598, 0x82E3E5E8};  // for each fighter's number; the second with All Super Arts
constexpr uint32_t kCommandButtons = 16, kButtons = 0x246, kButtonsSize = 8;  // of a command, and of a fighter's inputs: a half for each strength

// A command of somebody's with the motion, wherever in the game there is one. What it does is put right by Arrange.
constexpr uint32_t kWithMotion[kMotions] = {0x82106804, 0x8210687C, 0x8210678C, 0x821075A4, 0x82108154, 0x82106CCC, 0x82108E74, 0x8210850C, 0x821071FC};
bool IsRead(const Plan::Change& change) { return change.slot != change.place || change.input.motion >= 0; }

}  // namespace

OwnInputs::OwnInputs(uint8_t* base, uint32_t fighter, const Plan& plan) : base_(base), player_(Half(base, fighter + 8))
{
    const int number = int(Half(base, fighter + kNumber));
    for (const Plan::Change& change : plan.changes)
        if (IsRead(change)) read_.push_back({change.slot, change.input.motion >= 0 ? kWithMotion[change.input.motion] : CommandAt(base, number, change.place)});
    for (const uint32_t lists : kCommandLists)
        for (const Start& each : read_) {
            const uint32_t at = Word(base, lists + 4 * uint32_t(number)) + 4 * uint32_t(each.place);
            put_.push_back({at, Word(base, at)});
            PutWord(base, at, each.command);
        }
}
OwnInputs::~OwnInputs()
{
    for (size_t i = put_.size(); i-- > 0;) PutWord(base_, put_[i].at, put_[i].own);
}
std::vector<OwnInputs::Start> OwnInputs::ToStart()
{
    // The game remembers for each place how far it is in the command.
    constexpr uint32_t kReading = 0x83436720, kReadingSize = 28, kPlaces = 56, kHowFar = 8, kLongest = 80;
    std::vector<Start> start;
    for (const Start& each : read_) {
        const uint32_t reading = kReading + kReadingSize * (kPlaces * player_ + uint32_t(each.place)), at = Word(base_, reading + kHowFar);
        if (at >= each.command && at < each.command + kLongest) continue;
        PutHalf(base_, reading, 0);  // the step that it's at: none
        start.push_back(each);
    }
    return start;
}

void Arrange(uint8_t* base, uint32_t fighter, const Plan& plan)
{
    if (plan.changes.empty()) return;
    const int number = int(Half(base, fighter + kNumber));
    const uint32_t input = Word(base, fighter + kInput);
    for (const Plan::Change& change : plan.changes) {
        const uint32_t move = CommandAt(base, number, change.place), slot = uint32_t(change.slot);
        for (uint32_t strength = 0; strength < 4; ++strength) {
            constexpr uint32_t kPunches[] = {0, 1, 2, 0x13}, kKicks[] = {4, 5, 6, 0x17};
            base[input + kMoves + 4 * slot + strength] = uint8_t(Half(base, move + kCommandMoves + 2 * strength));
            const uint32_t button = change.input.motion < 0 ? Half(base, move + kCommandButtons + 2 * strength) : change.input.kick ? kKicks[strength] : kPunches[strength];
            PutHalf(base, input + kButtons + kButtonsSize * slot + 2 * strength, button);
        }
        uint32_t flags = Half(base, move + kCommandFlags);
        if (change.donor == kAkuma) flags &= ~kHasEx;  // he has no EX ones, so nobody pays for one
        if (change.ex) flags |= kHasEx;
        PutHalf(base, input + kFlags + 2 * slot, flags);
    }
    // Akuma's Teleport is a Shoryuken with two punches, which is his EX one now. With all three it's still the Teleport, and with kicks.
    if (std::ranges::any_of(plan.changes, [](const Plan::Change& change) { return change.ex != 0; })) {
        constexpr uint32_t kTeleport = 28, kAllPunches = 0x70, kTwoPunches = 0x13, kTwoKicks = 0x17;
        const bool all = (Half(base, input) & kAllPunches) == kAllPunches;  // held
        for (uint32_t strength = 0; strength < 2; ++strength) PutHalf(base, input + kButtons + kButtonsSize * kTeleport + 2 * strength, all ? kTwoPunches : kTwoKicks);
    }
}

void Settle(uint8_t* base, uint32_t fighter, const Plan& plan)
{
    const uint32_t line = Word(base, fighter + kLine), number = Half(base, fighter + kNumber);
    for (const Plan::Change& change : plan.changes) {
        const uint32_t lines = Word(base, kSteps + 16 * number + 4 * GroupOf(change.slot)), first = lines + kLinesSize * uint32_t(change.slot - FirstOf(change.slot));
        if (line < first || line >= first + kLinesSize) continue;
        uint32_t to = lines + kLinesSize * uint32_t(change.place - FirstOf(change.place));
        const bool ex = change.ex && line - first == 3 * kLineSize;
        if (const Donor* const donor = DonorOf(ex ? change.ex : change.donor))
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
