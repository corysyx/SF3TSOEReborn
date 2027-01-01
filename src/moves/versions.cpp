#include "moves/versions.h"

#include <algorithm>
#include <bit>

#include "colours/redrawn.h"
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
constexpr uint32_t kAttacking = 4, kThrowing = 2;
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

// Moves that somebody has none of. The places are after his own and those of the other new moves (new_moves.cpp).
constexpr Taken kTaken[] = {
    {kRyu, kDiveFlip, 32, kAkuma, 35},     {kRyu, kTornado, 33, kSean, 32},
    {kKen, kDiveFlip, 31, kAkuma, 35},     {kKen, kTornado, 32, kSean, 32},  {kKen, kRyuubikyaku, 33, kSean, 30}, {kKen, kDragonSmash, 34, kSean, 29},
    {kSean, kDiveFlip, 35, kAkuma, 35},    {kSean, kSpinKick, 36, kRyu, 30},
    {kAkuma, kTornado, 36, kSean, 32},
    // Super Arts. The game has eight places for those, of which they have some themselves, so others are among the ones for the air. See LentSuper.
    {kRyu, kShoryuReppa, 24, kKen, 20},    {kRyu, kHadouBurst, 25, kSean, 20},   {kRyu, kShoryuCannon, 26, kSean, 21}, {kRyu, kGoushoryu, 27, kAkuma, 21},
    {kKen, kShinShoryuken, 23, kRyu, 22},  {kKen, kDenjin, 24, kRyu, 21},        {kKen, kHadouBurst, 25, kSean, 20},   {kKen, kShoryuCannon, 26, kSean, 21}, {kKen, kGoushoryu, 27, kAkuma, 21},
    {kSean, kShinShoryuken, 23, kRyu, 22}, {kSean, kDenjin, 24, kRyu, 21},       {kSean, kShoryuReppa, 25, kKen, 20},  {kSean, kGoushoryu, 26, kAkuma, 21},  {kSean, kShinSmash, 27, kRyu, 22},
    {kAkuma, kShinShoryuken, 23, kRyu, 22}, {kAkuma, kDenjin, 26, kRyu, 21},     {kAkuma, kShoryuReppa, 27, kKen, 20}, {kAkuma, kHadouBurst, 40, kSean, 20}, {kAkuma, kShoryuCannon, 41, kSean, 21},
    {kRyu, kShinryuKen, 40, kKen, 21},     {kRyu, kGouhadou, 41, kAkuma, 20},    {kRyu, kGourasen, 42, kAkuma, 22},
    {kKen, kShinkuu, 40, kRyu, 20},        {kKen, kGouhadou, 41, kAkuma, 20},    {kKen, kGourasen, 42, kAkuma, 22},
    {kSean, kShinkuu, 40, kRyu, 20},       {kSean, kShinryuKen, 41, kKen, 21},   {kSean, kGouhadou, 42, kAkuma, 20},   {kSean, kGourasen, 43, kAkuma, 22},
    {kAkuma, kShinkuu, 42, kRyu, 20},      {kAkuma, kShinryuKen, 43, kKen, 21},
};
constexpr int kFirstSuper = 20, kFirstSpecial = kFirstMove;

// Moves that go by a button while they run, by whose they are and their place: held, or pressed fast. Found by doing every move of every
// fighter with the other kind of button: tapped, held and pressed fast.
constexpr struct { int fighter, place; } kGoByButtons[] = {
    {kRyu, 21}, {4, 21}, {5, 20}, {5, 29}, {6, 22}, {6, 32}, {7, 38}, {kKen, 21}, {kSean, 21}, {kSean, 28}, {13, 30}, {15, 29}, {16, 30}, {17, 28}, {18, 28}, {18, 48}};
constexpr int kTackle = 28;  // Sean's
bool GoesByButtons(int fighter, int place)
{
    return std::ranges::any_of(kGoByButtons, [&](const auto& each) { return each.fighter == fighter && each.place == place; });
}
// The four's own lines for the moves on the ground, also while ours are in their place
uint32_t LinesOf(int fighter) { return fighter == kSean ? 0x82DF424C : DonorOf(fighter)->moves; }
uint32_t SupersOf(int fighter) { return fighter == kRyu ? 0x82DF3A6C : fighter == kKen ? 0x82DF4174 : fighter == kSean ? 0x82DF4204 : 0x82DF436C; }
uint32_t LineOf(const Taken& taken) { return taken.own < kFirstMove ? SupersOf(taken.donor) + kLinesSize * uint32_t(taken.own - kFirstSuper) : LinesOf(taken.donor) + kLinesSize * uint32_t(taken.own - kFirstMove); }
// The four lines of the Shin Shoryuken are the same, and the last one is never used: that's how Sean's new one is told from it.
constexpr uint32_t kSmashLine = 3 * kLineSize;

constexpr uint32_t kAnimation = 0x200, kStep = 0x204, kStepSize = 0x20C, kLeftOfStep = 0x214;  // of a fighter: where its steps are; the step, in halves
constexpr uint32_t kSeansAttacks = 0x82DC37D0, kSeansAttacksEnd = 0x82DC6260, kSeansLandings = 0x82D95980, kSeansLandingsEnd = 0x82D973A0;
// The Shin Dragon Smash becomes this move of his own at its last hit (StepSmash): from there on nothing is borrowed.
constexpr uint32_t kSmashMove = 24;

// The one that a fighter is in the middle of, up to its landing: its line stays the same through all that can follow, also the throw that the
// Dive Flip can become. A throw of his own has a line of its own.
const Taken* TakenNow(const uint8_t* base, uint32_t fighter)
{
    if (const uint32_t state = Half(base, fighter + kState); state != kAttacking && state != kThrowing) return nullptr;
    const uint32_t line = Word(base, fighter + kLine), number = Half(base, fighter + kNumber);
    const auto found = std::ranges::find_if(kTaken, [&](const Taken& each) { return uint32_t(each.fighter) == number && line >= LineOf(each) && line < LineOf(each) + kLinesSize && (each.choice == kShinSmash) == (each.choice >= kShinShoryuken && line - LineOf(each) == kSmashLine); });
    return found == std::end(kTaken) ? nullptr : &*found;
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
bool StaysInPlace(const Input& input) { return input.motion < 0 || input.motion == kOwnMotion; }
bool IsTaken(int fighter, const Move& move) { return TakenAt(fighter, PlaceOf(fighter, move)) != nullptr; }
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
    std::erase_if(group, [&](const Move* move) { return StaysInPlace(input(move)); });
    const auto place = [&](const Move* move) { return PlaceOf(fighter, *move); };
    std::ranges::sort(group, {}, place);
    std::vector<int> slots;
    for (const Move* move : group) slots.push_back(place(move));
    bool wrong = false;
    for (size_t i = 0; i < group.size(); ++i)
        for (size_t j = i + 1; j < group.size(); ++j)
            wrong |= Covers(input(group[j]), input(group[i])) && !(HasOwnInput(fighter, custom, *group[i]) && HasOwnInput(fighter, custom, *group[j]) && !IsTaken(fighter, *group[i]) && !IsTaken(fighter, *group[j]));
    if (wrong) std::ranges::stable_sort(group, {}, [&](const Move* move) { return RankOf(input(move)); });
    for (size_t i = 0; i < group.size(); ++i)
        out.push_back({place(group[i]), slots[i], 0, 0, HasOwnInput(fighter, custom, *group[i]) ? Input{} : input(group[i])});
}

}  // namespace

const Taken* TakenAt(int fighter, int place)
{
    const auto found = std::ranges::find_if(kTaken, [&](const Taken& each) { return each.fighter == fighter && each.place == place; });
    return found == std::end(kTaken) ? nullptr : &*found;
}
const Taken* TakenFor(int fighter, uint32_t choice)
{
    const auto found = std::ranges::find_if(kTaken, [&](const Taken& each) { return each.fighter == fighter && each.choice == choice; });
    return found == std::end(kTaken) ? nullptr : &*found;
}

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
            if (const Input input = InputOf(fighter, custom, *move); StaysInPlace(input)) all.push_back({PlaceOf(fighter, *move), PlaceOf(fighter, *move), 0, 0, input.motion < 0 ? Input{} : input});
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
        if (change.slot != change.place || change.donor || change.ex || IsTaken(fighter, *move) || change.input.motion >= 0) plan.changes.push_back(change);
    }
    std::ranges::sort(plan.changes, {}, &Plan::Change::place);
    for (const Move& move : MovesOf(fighter))
        if (IsShared(move) && Has(custom, move)) plan.supers.push_back({PlaceOf(fighter, move), InputOf(fighter, custom, move)});
    for (const Move& move : MovesOf(fighter)) {
        if (!Has(custom, move) || move.kind == Move::kEffect) continue;
        const Input input = InputOf(fighter, custom, move);
        const int place = PlaceOf(fighter, move);
        if (CanChangeOwn(move) && !HasOwnInput(fighter, custom, move))
            for (int each = 0; each < 64; ++each)
                if (move.places >> each & 1) plan.own_supers.push_back({each, input});
        const Taken* const taken = TakenAt(fighter, place);
        // Somebody else's Super Art has a kick as its own input here and there, so it's what the other one does it with that counts.
        const auto theirs = [&](const Move& own) { return own.places >> taken->own & 1; };
        const Move& original = taken ? *std::ranges::find_if(MovesOf(taken->donor), theirs) : move;
        if (input.kick != OwnInput(original).kick && GoesByButtons(taken ? taken->donor : fighter, taken ? taken->own : place)) plan.turned |= uint64_t(1) << place;
    }
    plan.two_fireballs = fighter == kAkuma && (custom.added & kTwoFireballs);
    return plan;
}

namespace {

constexpr uint32_t kCommandLists[] = {0x82E3E598, 0x82E3E5E8};  // for each fighter's number; the second with All Super Arts
constexpr uint32_t kCommandButtons = 16, kButtons = 0x246, kButtonsSize = 8;  // of a command, and of a fighter's inputs: a half for each strength

// A command of somebody's with the motion, wherever in the game there is one. What it does is put right by Arrange.
constexpr uint32_t kWithMotion[] = {0x82106804, 0x8210687C, 0x8210678C, 0x821075A4, 0x82108154, 0x82106CCC, 0x82108E74, 0x8210850C, 0x821071FC, 0x82106748, 0x82106930};
// The command of a move at a place of a fighter's: his own, or the one it's taken from. Those lists don't change.
uint32_t CommandOf(const uint8_t* base, int fighter, int place)
{
    const Taken* const taken = TakenAt(fighter, place);
    return taken ? CommandAt(base, taken->donor, taken->own) : CommandAt(base, fighter, place);
}
uint32_t WithMotion(const uint8_t* base, int fighter, int place, const Input& input) { return input.motion >= 0 && input.motion < kAllMotions ? kWithMotion[input.motion] : CommandOf(base, fighter, place); }
bool IsRead(int fighter, const Plan::Change& change) { return change.slot != change.place || change.input.motion >= 0 || TakenAt(fighter, change.place); }

}  // namespace

OwnInputs::OwnInputs(uint8_t* base, uint32_t fighter, const Plan& plan) : base_(base), player_(Half(base, fighter + 8)), states_(Word(base, fighter + kInput) + 0x16)
{
    const int number = int(Half(base, fighter + kNumber));
    for (const Plan::Change& change : plan.changes)
        if (IsRead(number, change)) read_.push_back({change.slot, WithMotion(base, number, change.place, change.input)});
    for (const Plan::Super& super : plan.supers) read_.push_back({super.place, kWithMotion[super.input.motion]});
    if (!HasAllSupers(base, fighter))
        for (const Plan::Super& super : plan.own_supers)
            if (super.input.motion == kDoubleBack) read_.push_back({super.place, kWithMotion[kDoubleBack]});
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
        // A place that the game leaves free is turned off each time that it sets the fighter up.
        const bool off = Half(base_, states_ + 2 * uint32_t(each.place)) == 0xFFFF;
        if (!off && at >= each.command && at < each.command + kLongest) continue;
        PutHalf(base_, reading, 0);  // the step that it's at: none
        start.push_back(each);
    }
    return start;
}

namespace {
constexpr uint32_t kPunches[] = {0, 1, 2, 0x13}, kKicks[] = {4, 5, 6, 0x17};  // the buttons for each strength
constexpr uint32_t kStates = 0x16, kSuperOfGauge = 0x02, kGauge = 0x3CC;       // of his inputs: whether a command is done; of his gauge; of a fighter
}  // namespace

LentSuper::LentSuper(uint8_t* base, uint32_t fighter, const Plan::Super& super)
    : base_(base), fighter_(fighter), input_(Word(base, fighter + kInput)), gauge_(Word(base, fighter + kGauge)), place_(super.place), at_(super.place < kFirstSpecial ? super.place : 23), own_(base[gauge_ + kSuperOfGauge])
{
    const uint32_t move = CommandOf(base, int(Half(base, fighter + kNumber)), place_), place = uint32_t(place_);
    for (uint32_t strength = 0; strength < 4; ++strength) {
        base[input_ + kMoves + 4 * place + strength] = uint8_t(Half(base, move + kCommandMoves + 2 * strength));
        PutHalf(base, input_ + kButtons + kButtonsSize * place + 2 * strength, super.input.kick ? kKicks[strength] : kPunches[strength]);
    }
    PutHalf(base, input_ + kFlags + 2 * place, Half(base, move + kCommandFlags));
    Swap();
    base[gauge_ + kSuperOfGauge] = uint8_t(at_);
}
LentSuper::~LentSuper()
{
    base_[gauge_ + kSuperOfGauge] = own_;
    Swap();
}
void LentSuper::Swap()
{
    if (at_ == place_) return;
    struct Part { uint32_t at, size; };
    for (const Part part : {Part{kStates, 2}, Part{kMoves, 4}, Part{kFlags, 2}, Part{kButtons, kButtonsSize}})
        std::swap_ranges(base_ + input_ + part.at + part.size * uint32_t(at_), base_ + input_ + part.at + part.size * uint32_t(at_ + 1), base_ + input_ + part.at + part.size * uint32_t(place_));
}
void LentSuper::CameOut()
{
    constexpr uint32_t kSuperArt = 0x08, kSuperArtNow = 0x13;  // of a gauge; the second is what the game writes when it goes through all three
    base_[gauge_ + kSuperArtNow] = base_[gauge_ + kSuperArt];
    const uint32_t number = Half(base_, fighter_ + kNumber), lines = Word(base_, kSteps + 16 * number) + kLinesSize * uint32_t(at_ - kFirstSuper);
    const Taken* const taken = TakenAt(int(number), place_);
    const uint32_t strength = std::min((Word(base_, fighter_ + kLine) - lines) / kLineSize, 2u);
    PutWord(base_, fighter_ + kLine, LineOf(*taken) + (taken->choice == kShinSmash ? kSmashLine : strength * kLineSize));
    for (int place = kFirstSuper; place < kFirstAirMove; ++place)
        if ((place < kFirstSpecial || place >= 38) && Half(base_, input_ + kStates + 2 * uint32_t(place)) != 0xFFFF) PutHalf(base_, input_ + kStates + 2 * uint32_t(place), 0);
}

bool HasAllSupers(const uint8_t* base, uint32_t fighter)
{
    constexpr uint32_t kAllSupers = 0x8342FF60;  // a byte for each player
    return base[kAllSupers + (Half(base, fighter + 8) & 1)] != 0;
}

void ArrangeSupers(uint8_t* base, uint32_t fighter, const Plan& plan)
{
    if (plan.own_supers.empty() || HasAllSupers(base, fighter)) return;
    const int number = int(Half(base, fighter + kNumber));
    const uint32_t input = Word(base, fighter + kInput);
    for (const Plan::Super& super : plan.own_supers) {
        const uint32_t command = CommandAt(base, number, super.place), place = uint32_t(super.place);
        for (uint32_t strength = 0; strength < 4; ++strength) {
            base[input + kMoves + 4 * place + strength] = uint8_t(Half(base, command + kCommandMoves + 2 * strength));
            // The number of a button, or of two: a kick is four after the same punch.
            constexpr uint32_t kIsKick = 4;
            const uint32_t own = Half(base, command + kCommandButtons + 2 * strength);
            PutHalf(base, input + kButtons + kButtonsSize * place + 2 * strength, super.input.kick ? own | kIsKick : own & ~kIsKick);
        }
        PutHalf(base, input + kFlags + 2 * place, Half(base, command + kCommandFlags));
    }
}

namespace {
constexpr uint32_t kHeld = 0x182, kPressed = 0x184;  // copies that a fighter has himself
uint32_t Traded(uint32_t buttons) { return (buttons & ~0x770u) | (buttons & 0x70) << 4 | (buttons & 0x700) >> 4; }

// The place of the move that a fighter is in the middle of, when it's one of these
int PlaceNow(const uint8_t* base, uint32_t fighter, uint64_t places)
{
    if (!places || Half(base, fighter + kState) != kAttacking) return 0;
    if (const Taken* const taken = TakenNow(base, fighter)) return places >> taken->place & 1 ? taken->place : 0;
    const uint32_t number = Half(base, fighter + kNumber), line = Word(base, fighter + kLine);
    for (int place = kFirstSuper; place < 64; ++place) {
        if (!(places >> place & 1)) continue;
        // Four lists: Super Arts, moves, and each in the air
        constexpr int kStarts[] = {kFirstSuper, kFirstMove, 38, kFirstAirMove};
        const uint32_t group = place >= kFirstAirMove ? 3 : place >= 38 ? 2 : place >= kFirstMove ? 1 : 0;
        const uint32_t first = Word(base, kSteps + 16 * number + 4 * group) + kLinesSize * uint32_t(place - kStarts[group]);
        if (line >= first && line < first + kLinesSize) return place;
    }
    return 0;
}
}  // namespace

TurnedButtons::TurnedButtons(uint8_t* base, uint32_t fighter, const Plan& plan) : base_(base), fighter_(fighter)
{
    if (!PlaceNow(base, fighter, plan.turned)) return;
    input_ = Word(base, fighter + kInput);
    Trade();
}
TurnedButtons::~TurnedButtons()
{
    if (input_) Trade();
}
void TurnedButtons::Trade()
{
    for (uint32_t at = input_; at < input_ + 12; at += 2) PutHalf(base_, at, Traded(Half(base_, at)));
    for (const uint32_t at : {kHeld, kPressed}) PutHalf(base_, fighter_ + at, Traded(Half(base_, fighter_ + at)));
    // Everybody has the same four commands for pressing fast, slower and faster: punches at 8 and 9, kicks at 10 and 11.
    constexpr uint32_t kFastPunches = kStates + 2 * 8, kFastKicks = kStates + 2 * 10;
    std::swap_ranges(base_ + input_ + kFastPunches, base_ + input_ + kFastPunches + 4, base_ + input_ + kFastKicks);
}

void KeepButtons(uint8_t* base, uint32_t fighter, const Plan& plan)
{
    constexpr uint32_t kDoneWith = 0x16A, kAllPunches = 0x70;
    if (Half(base, fighter + kNumber) != uint32_t(kSean) || PlaceNow(base, fighter, plan.turned) != kTackle) return;
    const uint32_t held = Half(base, fighter + kHeld);
    if (Half(base, fighter + kDoneWith) == (held & kAllPunches)) PutHalf(base, fighter + kDoneWith, Traded(held) & kAllPunches);
}

void Arrange(uint8_t* base, uint32_t fighter, const Plan& plan)
{
    if (plan.changes.empty()) return;
    const int number = int(Half(base, fighter + kNumber));
    const uint32_t input = Word(base, fighter + kInput);
    for (const Plan::Change& change : plan.changes) {
        const uint32_t move = CommandOf(base, number, change.place), slot = uint32_t(change.slot);
        for (uint32_t strength = 0; strength < 4; ++strength) {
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
        if (const Taken* const taken = TakenAt(int(number), change.place)) to = LineOf(*taken);
        PutWord(base, fighter + kLine, to + line - first);
        return;
    }
}

int DonorNow(const uint8_t* base, uint32_t fighter)
{
    // It goes by the move and not by whose animation he's in: right out of a landing or a special move of his own he's still in one of his own
    // animations as the Super Art starts, and his own code then started it with his own animation of that number, in which he hung in the air.
    if (const Taken* const taken = TakenNow(base, fighter)) return taken->choice == kShinSmash && Half(base, fighter + kMove) == kSmashMove ? 0 : taken->donor;
    const Doing now = DoingNow(base, fighter);
    return now.donor && uint32_t(now.donor->fighter) != Half(base, fighter + kNumber) ? now.donor->fighter : 0;
}

namespace {

// Whose list of attacks or landings an animation is in: the four who can have each other's moves
int ListOwner(uint32_t animation)
{
    struct Range { int fighter; uint32_t from, to; };
    static constexpr Range kRanges[] = {  // attacks, landings; of Ryu's scripts, some have poses for the Denjin Hadoken
        {kRyu, 0x82D83880, 0x82D84380},
        {kRyu, 0x82DE69E0, 0x82DE9130}, {kRyu, 0x82D84670, 0x82D865A0}, {kKen, 0x82DD14D0, 0x82DD3B80}, {kKen, 0x82DE9130, 0x82DEA8E0},
        {kAkuma, 0x82D79070, 0x82D7C5D0}, {kAkuma, 0x82CC1580, 0x82CC3AD0}, {kAkuma, 0x82CE685C, 0x82CE6A8C}, {kSean, kSeansAttacks, kSeansAttacksEnd}, {kSean, kSeansLandings, kSeansLandingsEnd}};
    const auto found = std::ranges::find_if(kRanges, [&](const Range& each) { return animation >= each.from && animation < each.to; });
    return found == std::end(kRanges) ? 0 : found->fighter;
}

}  // namespace

int AnimationOwner(const uint8_t* base, uint32_t fighter)
{
    const uint32_t number = Half(base, fighter + kNumber);
    if (!PicturesOf(int(number))) return 0;
    const int owner = ListOwner(Word(base, fighter + kAnimation));
    return uint32_t(owner) == number ? 0 : owner;
}

int GoesOnAs(const uint8_t* base, uint32_t fighter)
{
    const uint32_t number = Half(base, fighter + kNumber);
    if (PicturesOf(int(number)))
        if (const int owner = ListOwner(Word(base, fighter + kAnimation))) return uint32_t(owner) == number ? 0 : owner;
    return DonorNow(base, fighter);
}

int AttackOwner(const uint8_t* base, uint32_t attacker)
{
    constexpr uint32_t kKind = 6, kFighterKind = 1, kThrower = 0x390, kRecord = 0x330, kRecords = 0x820CCCF0, kRecordSize = 0x1C, kRecordCount = 243;
    if (Half(base, attacker + kKind) == kFighterKind) {
        if (const int donor = DonorNow(base, attacker)) return donor;
        return InUppercut(base, attacker) ? kKen : 0;
    }
    struct Thrown { int fighter; uint32_t first, last; };
    static constexpr Thrown kThrown[] = {{kRyu, 0, 11}, {kKen, 40, 43}, {kRyu, 52, 52}, {kSean, 56, 56}, {kAkuma, 105, 105}, {kAkuma, 114, 121}, {kAkuma, 128, 131}};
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

Look LookOf(int fighter, int donor, int picture)
{
    struct Close { int fighter, donor, from, to, own; };  // `own` for all of them, or 2000 more than what's added to each
    constexpr int kAnyone = 0, kAdded = 2000;
    static constexpr Close kClose[] = {
        // Akuma's Dive Flip. The flip itself is the same for all four.
        {kAnyone, kAkuma, 956, 958, 627}, {kSean, kAkuma, 960, 964, 643}, {kAnyone, kAkuma, 960, 964, 803}, {kAnyone, kAkuma, 965, 965, 541}, {kAnyone, kAkuma, 966, 966, 542},
        {kAnyone, kAkuma, 967, 968, 543}, {kAnyone, kAkuma, 969, 970, 548}, {kAnyone, kAkuma, 971, 971, 549}, {kAnyone, kAkuma, 973, 973, 626}, {kAnyone, kAkuma, 974, 975, 578},
        {kAnyone, kAkuma, 976, 977, 580}, {kAnyone, kAkuma, 978, 978, 582}, {kAnyone, kAkuma, 979, 979, 583}, {kAnyone, kAkuma, 980, 980, 86}, {kAnyone, kAkuma, 982, 984, 619},
        {kAnyone, kAkuma, 988, 988, 582}, {kAnyone, kAkuma, 944, 944, 549}, {kAnyone, kAkuma, 945, 946, 47},
        // Its throw: over the other one as in a jump, and down with him as in a throw over the shoulder.
        {kAnyone, kAkuma, 989, 995, kAdded - 912}, {kAnyone, kAkuma, 996, 996, 642}, {kAnyone, kAkuma, 997, 999, kAdded - 351}, {kAnyone, kAkuma, 1000, 1001, 649},
        {kAnyone, kAkuma, 1002, 1004, kAdded - 352}, {kAnyone, kAkuma, 1005, 1005, 329}, {kAnyone, kAkuma, 1006, 1007, 330},
        // Sean's Tornado. Ryu has it all; Akuma has his Tatsumaki Senpukyaku.
        {kKen, kSean, 432, 432, 700}, {kKen, kSean, 704, 704, 703}, {kKen, kSean, 705, 706, 801}, {kKen, kSean, 707, 707, 803}, {kKen, kSean, 708, 709, 802},
        {kAkuma, kSean, 704, 704, 800}, {kAkuma, kSean, 705, 706, 801}, {kAkuma, kSean, 707, 707, 803}, {kAkuma, kSean, 708, 709, 802}, {kAkuma, kSean, 710, 710, 805},
        // His Ryuubikyaku and his Dragon Smash as Ken
        {kKen, kSean, 473, 473, 642}, {kKen, kSean, 474, 474, 643}, {kKen, kSean, 475, 475, 645}, {kKen, kSean, 476, 477, 702}, {kKen, kSean, 478, 478, 264}, {kKen, kSean, 479, 480, 263},
        {kKen, kSean, 481, 483, 261}, {kKen, kSean, 484, 484, 265}, {kKen, kSean, 485, 486, 262}, {kKen, kSean, 960, 963, 688}, {kKen, kSean, 964, 966, 689}, {kKen, kSean, 967, 974, 696},
        {kKen, kSean, 975, 975, 699}, {kKen, kSean, 976, 979, 42}, {kKen, kSean, 980, 980, 75}, {kKen, kSean, 926, 927, 47},
        // As the Shoryu-Cannon ends
        {kKen, kSean, 444, 444, 811},
        // The Shin Shoryuken when it lands: only Ryu has the poses for its hits. The others strike as in a punch close up, and rise as in a Shoryuken.
        {kAnyone, kRyu, 815, 815, 690}, {kAnyone, kRyu, 843, 843, 687}, {kAnyone, kRyu, 844, 844, 713}, {kAnyone, kRyu, 845, 845, 515}, {kAnyone, kRyu, 846, 847, kAdded - 155},
        // While he holds the Denjin Hadoken. Ryu's arm is a picture of its own there, so that it can shake.
        {kAnyone, kRyu, 849, 849, 674},
        // Ryu's Tatsumaki Senpukyaku as Sean, and Akuma's
        {kSean, kRyu, 800, 805, kAdded - 97}, {kSean, kAkuma, 800, 805, kAdded - 97},
        // The Shinkuu Hadoken as he gets ready: Ryu glows. The Messatsu Super Arts: Akuma's own ways to do that.
        {kAnyone, kRyu, 835, 842, 673}, {kAnyone, kAkuma, 762, 764, 456}, {kAnyone, kAkuma, 816, 823, 456},
        // The Shinryu-Ken turns with both arms up; the others turn as in a Shoryuken.
        {kAnyone, kKen, 806, 806, 692}, {kAnyone, kKen, 807, 807, 693}, {kAnyone, kKen, 808, 808, 696}, {kAnyone, kKen, 809, 809, 697}, {kAnyone, kKen, 810, 810, 691}, {kAnyone, kKen, 813, 813, 694},
    };
    if (!PicturesOf(fighter) || fighter == donor) return {picture, false};
    const bool redrawn = colours::WhichRedrawn(fighter, donor, picture) >= 0;
    const auto found = std::ranges::find_if(kClose, [&](const Close& each) { return (each.fighter == fighter || !each.fighter) && each.donor == donor && picture >= each.from && picture <= each.to; });
    if (found == std::end(kClose)) return {picture, redrawn};
    return {found->own > kAdded / 2 ? picture + found->own - kAdded : found->own, redrawn};
}

int RedrawnNow(const uint8_t* base, uint32_t fighter)
{
    constexpr uint32_t kPictureOfStep = 6;
    const int number = int(Half(base, fighter + kNumber)), owner = AnimationOwner(base, fighter);
    if (!owner) return -1;
    const uint32_t at = Word(base, fighter + kAnimation) + 4 * Half(base, fighter + kStep) + kPictureOfStep;
    const int picture = int(Half(base, at)) - int(PicturesOf(owner)), now = int(Half(base, fighter + kPicture)) - int(PicturesOf(number));
    const int which = colours::WhichRedrawn(number, owner, picture);
    return which >= 0 && LookOf(number, owner, picture).own == now ? which : -1;  // the step can be a command, and then it's still drawn as before
}

int PictureOf(int fighter, int donor, int picture)
{
    if (const Look look = LookOf(fighter, donor, picture); look.own != picture || look.redrawn) return look.own;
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

namespace {

// Sean's drawing for one of Ryu's in the Shin Shoryuken, at a step of the animation
int SmashPicture(uint32_t step, int picture)
{
    struct Pose { int from, to, own; };
    static constexpr Pose kPoses[] = {{688, 688, 963}, {689, 689, 964}, {691, 691, 967}, {692, 692, 968}, {693, 693, 970}, {694, 694, 971}, {695, 695, 972}, {696, 696, 973},
                                      {697, 698, 974}, {715, 715, 974}, {699, 699, 975}, {486, 486, 977}, {487, 487, 978}, {147, 147, 979}, {843, 843, 963}, {844, 844, 964},
                                      {845, 845, 967}, {846, 846, 968}, {847, 847, 970}};
    constexpr uint32_t kFirstPose = 1, kSecondHit = 3;  // steps: the first of the animations has him ready himself; those from here on belong to the second hit
    if (picture == 687) return step == kFirstPose ? 960 : 961;
    if (picture == 690 || picture == 815) return step >= kSecondHit && step < 8 ? 966 : 965;
    const auto found = std::ranges::find_if(kPoses, [&](const Pose& each) { return picture >= each.from && picture <= each.to; });
    return found == std::end(kPoses) ? picture : found->own;
}
uint32_t StepNow(const uint8_t* base, uint32_t fighter)
{
    const uint32_t size = Half(base, fighter + kStepSize);
    return size ? Half(base, fighter + kStep) / size : 0;
}

}  // namespace

void StepSmash(uint8_t* base, uint32_t fighter, const std::function<void(int animation, int step)>& go)
{
    const Taken* const taken = TakenNow(base, fighter);
    if (!taken || taken->choice != kShinSmash) return;
    constexpr uint32_t kOther = 0x0C, kPhase = 0x2A, kStop = 0x44, kHeight = 0x68, kAlong = 0x7C, kUp = 0x80, kAlongMore = 0x84, kUpMore = 0x88, kUpStops = 0x8E, kTimer = 0x215;  // speeds: for each frame, in 65536ths of a dot
    constexpr uint32_t kAnimationNumber = 0x208;
    constexpr int kPoses = 66, kStrikes = 67;                                            // Sean's Dragon Smash, heavy and EX
    constexpr uint32_t kGettingReady = 0x82DE8C90, kHits = 0x82DE8F28;                    // two of Ryu's animations
    constexpr uint32_t kHurt = 1, kInTheAir = 2, kDragonSmash = kSmashMove;               // a state, a phase, a move
    constexpr int kFrames = 38, kSlower = 10432, kFastFall = -44564, kThrownDown = -14 * 65536, kStopFrames = 6;  // 115 dots up
    const uint32_t other = Word(base, fighter + kOther), animation = Word(base, fighter + kAnimation), step = StepNow(base, fighter);
    const auto draw = [&](uint32_t picture) { PutHalf(base, fighter + kPicture, kSeansPictures + picture); };
    const bool hurt = Half(base, other + kState) == kHurt && int16_t(Half(base, other + kHeight)) > 0;
    if (animation == kGettingReady && step == 2) {
        constexpr int kSecondPose = 34;  // frames left
        draw(base[fighter + kLeftOfStep] > kSecondPose ? 961 : 962);
        return;
    }
    if (animation == kHits) {
        // The last hit: it stops them both for long. From here he does it his own way.
        constexpr uint32_t kLastHit = 12;
        if (step != kLastHit || int16_t(Half(base, fighter + kStop)) <= kStopFrames || !hurt) return;
        PutHalf(base, fighter + kMove, kDragonSmash), PutHalf(base, fighter + kPhase, kInTheAir);
        go(kPoses, 1), go(kPoses, 10);  // what he lands with, and then the pose
        base[fighter + kTimer] = 0;
        PutWord(base, fighter + kUp, uint32_t(kFrames * kSlower)), PutWord(base, fighter + kUpMore, uint32_t(-kSlower));
        PutHalf(base, fighter + kUpStops, 0);  // or he'd hang in the air once he's up
        PutHalf(base, fighter + kStop, kStopFrames), PutHalf(base, other + kStop, kStopFrames);
    }
    if (Half(base, fighter + kMove) != kDragonSmash || Half(base, fighter + kPhase) != kInTheAir) return;
    const int up = int(Word(base, fighter + kUp)), more = int(Word(base, fighter + kUpMore));
    if (more == -kSlower) {  // carries him up
        for (const uint32_t at : {kAlong, kAlongMore}) PutWord(base, fighter + at, 0), PutWord(base, other + at, 0);
        if (hurt) PutHalf(base, other + kStop, Half(base, fighter + kStop));  // they stop and go together
        if (up > 0) {
            const int frame = kFrames - up / kSlower, wanted = frame < 12 ? 9 : frame < 21 ? 10 : frame < 30 ? 11 : 12;
            if (int(StepNow(base, fighter)) != wanted) go(kPoses, wanted + 1);
            base[fighter + kLeftOfStep] = 2;  // it doesn't go on by itself
            if (hurt) PutWord(base, other + kUp, uint32_t(up)), PutWord(base, other + kUpMore, uint32_t(more));
            return;
        }
        go(kStrikes, 11);  // the step with a hit in it, in the air
        base[fighter + kTimer] = 0, base[fighter + kLeftOfStep] = 4;
        draw(974);
        PutWord(base, fighter + kUp, 0), PutWord(base, fighter + kUpMore, uint32_t(kFastFall));
        return;
    }
    if (Half(base, fighter + kAnimationNumber) == kStrikes) {
        if (int16_t(Half(base, fighter + kStop)) == 0 && base[fighter + kLeftOfStep] <= 1) go(kPoses, 14);
        else draw(974);
    }
    // Down he goes, whichever way the hit would send him.
    if (hurt && int(Word(base, other + kUp)) > kThrownDown) PutWord(base, other + kUp, uint32_t(kThrownDown)), PutWord(base, other + kUpMore, 0);
}

void OwnDrawing(uint8_t* base, uint32_t fighter, int donor)
{
    const int number = int(Half(base, fighter + kNumber));
    const uint32_t picture = Half(base, fighter + kPicture), first = PicturesOf(donor), own = PicturesOf(number);
    if (!first || !own || picture < first || picture >= first + uint32_t(kFirstPictureAfter)) return;
    const Taken* const taken = TakenNow(base, fighter);
    const bool smash = taken && taken->choice == kShinSmash;
    PutHalf(base, fighter + kPicture, own + uint32_t(smash ? SmashPicture(StepNow(base, fighter), int(picture - first)) : PictureOf(number, donor, int(picture - first))));
    PutHalf(base, fighter + kOverlay, 0);
    for (uint32_t i = 0; i < 4; ++i) PutHalf(base, fighter + kOverlays + 2 * i, 0);
}

bool IsAirFireball(int fighter, uint32_t record) { return fighter == kAkuma && record >= 114 && record <= 116; }

namespace {
constexpr uint32_t kThings = 0x8338B680, kThingSize = 0x700, kThingCount = 128, kFireball = 13;  // everything in a fight but the fighters
constexpr uint32_t kThere = 0, kWhat = 8, kPhase = 0x24, kRecordOf = 0x330, kThrownBy = 0x390, kLeft = 0x98;  // the last: frames that it can still fly
}  // namespace

bool IsSecondFireball(const uint8_t* base, uint32_t object)
{
    constexpr uint32_t kRecords = 0x820CCCF0, kRecordSize = 0x1C;
    const uint32_t record = Word(base, object + kRecordOf), thrower = Word(base, object + kThrownBy), left = Word(base, object + kLeft);
    if (record < kRecords || !IsAirFireball(int(Half(base, object + 0x398)), (record - kRecords) / kRecordSize)) return false;
    // The game gives out the place that came free last, so the second one can be in front of the first or behind it.
    for (uint32_t at = kThings; at < kThings + kThingCount * kThingSize; at += kThingSize)
        if (at != object && base[at + kThere] && Half(base, at + kWhat) == kFireball && Half(base, at + kPhase) && Word(base, at + kThrownBy) == thrower && Word(base, at + kRecordOf) == record && Word(base, at + kLeft) == left) return true;
    return false;
}

void FlyFurther(uint8_t* base, uint32_t object)
{
    constexpr uint32_t kForward = 0x7C, kUp = 0x80;                             // for each frame, in 65536ths of a dot. The game's own: 5 and -4.5
    PutWord(base, object + kForward, 0x00064000), PutWord(base, object + kUp, 0xFFFD8000);  // 6.25 and -2.5
}

uint32_t OwnVoice(const uint8_t* base, uint32_t fighter, int donor, uint32_t sound)
{
    const int number = int(Half(base, fighter + kNumber));
    if (const Taken* const taken = TakenNow(base, fighter); taken && taken->donor == donor) {
        if (taken->choice >= kShinShoryuken) {
            // In a Super Art: as the flash is over him, as he strikes, and the last strike; or as he throws a fireball. Ryu, Ken, Sean, Akuma
            enum Shout : size_t { kReady, kStrike, kLast, kReadyToThrow, kThrow };
            static constexpr uint32_t kTheirs[][4] = {{0x205, 0x18B, 0x1EA, 0x2CB}, {0x20C, 0x18A, 0x1EE, 0x2C5}, {0x20C, 0x18A, 0x1EF, 0x2C6}, {0x212, 0x18B, 0x1F4, 0x2CB}, {0x20D, 0x189, 0x1F5, 0x2C6}};
            struct Said { uint32_t sound; Shout what; };
            static constexpr Said kSaid[] = {{0x205, kReady}, {0x18B, kReady}, {0x1EA, kReady}, {0x2CB, kReady}, {0x211, kStrike}, {0x18C, kStrike}, {0x1EE, kStrike}, {0x2C5, kStrike}, {0x18D, kStrike},
                                             {0x20C, kLast}, {0x1EF, kLast}, {0x2C6, kLast}, {0x2CA, kLast}, {0x212, kReadyToThrow}, {0x213, kReadyToThrow}, {0x1F4, kReadyToThrow}, {0x20D, kThrow}, {0x1F5, kThrow}};
            const auto said = std::ranges::find(kSaid, sound, &Said::sound);
            const size_t who = number == kRyu ? 0 : number == kKen ? 1 : number == kSean ? 2 : 3;
            if (said == std::end(kSaid)) return sound;
            const bool throws = taken->choice == kGouhadou;  // Akuma says the same for all of his
            return kTheirs[throws && said->what == kReady ? kReadyToThrow : throws && said->what == kLast ? kThrow : said->what][who];
        }
        // What the other one shouts; his own as he kicks or punches
        constexpr uint32_t kShouts[] = {0x1F0, 0x1E5, 0x1F3, 0x2C4, 0x2C7, 0x20E, 0x210};
        if (std::ranges::find(kShouts, sound) == std::end(kShouts)) return sound;
        const bool punch = taken->choice == kDragonSmash;
        return number == kRyu ? 0x20E : number == kKen ? (punch ? 0x18A : 0x192) : number == kSean ? 0x1F3 : 0x2C5;
    }
    const Doing now = DoingNow(base, fighter);
    if (!now.donor || now.donor->fighter != donor) return sound;
    const size_t i = size_t(now.version);
    if (sound != now.donor->voices[i] && sound != now.donor->ex_voices[i]) return sound;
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
