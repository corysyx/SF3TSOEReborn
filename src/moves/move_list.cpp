#include "moves/move_list.h"

#include <algorithm>
#include <bit>
#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>

#include "colours/redrawn.h"
#include "moves/new_moves.h"
#include "moves/plates.h"
#include "moves/versions.h"

namespace sf3tsoereborn::moves {
namespace {

constexpr int kGill = 0;
constexpr uint64_t At(int place) { return uint64_t(1) << place; }
#include "moves/move_table.inc"

std::string Hex(uint64_t value)
{
    std::ostringstream out;
    out << std::hex << value;
    return out.str();
}
uint32_t NewOf(int fighter)
{
    uint32_t all = 0;
    for (const Move& move : MovesOf(fighter)) all |= move.choice;
    return all;
}

constexpr int kInputBits = 5;
size_t PlaceIn(const std::vector<const Move*>& movable, const Move& move) { return size_t(std::ranges::find(movable, &move) - movable.begin()); }
bool SameMotion(int fighter, const Custom& custom, const Move& one, const Move& other)
{
    // Super Arts: of his own ones only the one that he picks is there, so they can share an input (but Gill has both). One of his own and an
    // added one can both be on too; see HiddenBy.
    const auto counts = [&](const Move& move) { return CanMove(fighter, move) || (move.kind == Move::kSuper && (move.choice || fighter == kGill)); };
    return counts(one) && counts(other) && MotionOf(fighter, custom, one) == MotionOf(fighter, custom, other);
}
// Of two Super Arts with the same input, one of his own and one that was added: the one that never comes out, or none. The others' are looked
// for before his own, Ryu's new ones after.
const Move* HiddenBy(int fighter, const Custom& custom, const Move& one, const Move& other)
{
    if (one.kind != Move::kSuper || other.kind != Move::kSuper || !one.choice == !other.choice) return nullptr;
    const Move &own = one.choice ? other : one, &added = one.choice ? one : other;
    if (MotionOf(fighter, custom, own) != MotionOf(fighter, custom, added)) return nullptr;
    return IsShared(added) ? &own : &added;
}
constexpr int kSuperBits = 3, kFirstShared = std::countr_zero(uint32_t(kShinShoryuken));
int SuperShift(const Move& move) { return kSuperBits * (std::countr_zero(move.choice) - kFirstShared); }
// The Super Arts of his own that can change have two bits each, in the order of the table.
int OwnShift(int fighter, const Move& move)
{
    int shift = 0;
    for (const Move& each : MovesOf(fighter)) {
        if (&each == &move) return shift;
        shift += 2 * CanChangeOwn(each);
    }
    return shift;
}
enum : uint8_t { kOtherButton = 1, kTwiceBack = 2 };
void PutInput(int fighter, Custom& custom, const Move& move, Input input)
{
    if (const Input own = OwnInput(move); input.motion == kOwnMotion && input.kick == own.kick) input = own;
    if (CanChangeOwn(move)) {
        const int shift = OwnShift(fighter, move);
        const int value = input.motion < 0 ? 0 : (input.kick != OwnInput(move).kick ? kOtherButton : 0) | (input.motion == kDoubleBack ? kTwiceBack : 0);
        custom.own_supers = uint8_t((custom.own_supers & ~(3 << shift)) | value << shift);
        return;
    }
    if (IsShared(move)) {
        const uint64_t value = input.motion < kDoubleForward || input == OwnInput(move) ? 0 : uint64_t(1 + 2 * (input.motion - kDoubleForward) + input.kick);
        custom.super_inputs = (custom.super_inputs & ~(uint64_t(7) << SuperShift(move))) | value << SuperShift(move);
        return;
    }
    const int shift = kInputBits * int(PlaceIn(Movable(fighter), move));
    const uint64_t value = input.motion < 0 || input == OwnInput(move) ? 0 : uint64_t(1 + 2 * input.motion + input.kick);
    custom.inputs = (custom.inputs & ~(uint64_t(31) << shift)) | value << shift;
}
// A new move that goes leaves nothing behind.
void GiveBack(int fighter, Custom& custom, const Move& move)
{
    if (!CanChange(fighter, move)) return;
    PutInput(fighter, custom, move, {});
    if (const auto version = VersionOf(fighter, PlaceOf(fighter, move))) custom.versions &= uint8_t(~(3 << (2 * int(*version))));
}
void TakeOffSame(int fighter, Custom& custom, const Move& move)
{
    // A new one that goes gives its motion back, and so one that was fine before can be the next to have the same. Each time one goes.
    for (bool again = true; again;) {
        again = false;
        for (const Move& other : MovesOf(fighter)) {
            if (&other == &move || !Has(custom, other) || !SameMotion(fighter, custom, move, other)) continue;
            again = true;
            if (other.choice) {
                custom.added &= ~other.choice;
                GiveBack(fighter, custom, other);
            } else {
                custom.off |= other.places;
            }
        }
    }
}

Custom Checked(int fighter, Custom custom)
{
    uint64_t off = 0;
    for (const Move& move : MovesOf(fighter))
        if (!move.choice && (custom.off & move.places)) off |= move.places;
    custom.off = off;
    custom.added &= NewOf(fighter);
    if (fighter == kAkuma && (custom.added & (kRyusExMoves | kKensExMoves)) == (kRyusExMoves | kKensExMoves)) custom.added &= ~uint32_t(kKensExMoves);

    const auto movable = Movable(fighter);
    uint64_t inputs = custom.inputs;
    custom.inputs = 0;
    for (size_t i = 0; i < movable.size(); ++i) {
        const int said = int(inputs >> (kInputBits * i) & 31) - 1;
        const Input input{said >> 1, (said & 1) != 0};
        if (said >= 0 && CanHave(fighter, *movable[i], input.motion) && (!movable[i]->choice || Has(custom, *movable[i]))) PutInput(fighter, custom, *movable[i], input);
    }

    const uint64_t super_inputs = custom.super_inputs;
    custom.super_inputs = 0;
    for (const Move& move : MovesOf(fighter)) {
        if (!IsShared(move) || !Has(custom, move)) continue;
        const int said = int(super_inputs >> SuperShift(move) & 7) - 1;
        if (said >= 0 && said < 4) PutInput(fighter, custom, move, {kDoubleForward + (said >> 1), (said & 1) != 0});
    }

    const uint8_t own_supers = custom.own_supers;
    custom.own_supers = 0;
    for (const Move& move : MovesOf(fighter)) {
        if (!CanChangeOwn(move)) continue;
        const int said = own_supers >> OwnShift(fighter, move) & 3;
        const Input own = OwnInput(move);
        const Input input{said & kTwiceBack ? int(kDoubleBack) : own.motion < 0 ? kOwnMotion : own.motion, own.kick != ((said & kOtherButton) != 0)};
        if (said && CanHave(fighter, move, input.motion)) PutInput(fighter, custom, move, input);
    }

    uint8_t versions = 0;
    for (const Move* move : movable) {
        const auto version = VersionOf(fighter, PlaceOf(fighter, *move));
        if (version && Has(custom, *move) && DonorOf(fighter, custom, *move)) versions |= uint8_t(custom.versions & 3 << (2 * int(*version)));
    }
    custom.versions = versions;

    // One motion, one move. A new one goes before one of his own, as when it was added.
    const auto moves = MovesOf(fighter);
    for (size_t i = moves.size(); i-- > 0;)
        if (Has(custom, moves[i])) TakeOffSame(fighter, custom, moves[i]);
    return custom;
}

}  // namespace

std::span<const Move> MovesOf(int fighter)
{
    static constexpr std::array<std::span<const Move>, size_t(kFighterCount)> kAll{
        kMoves0, kMoves1, kMoves2, kMoves3, kMoves4, kMoves5, kMoves6, kMoves7, kMoves8, kMoves9,
        kMoves10, kMoves11, kMoves12, kMoves13, kMoves14, kMoves15, kMoves16, kMoves17, kMoves18, kMoves19};
    return fighter >= 0 && fighter < kFighterCount ? kAll[size_t(fighter)] : std::span<const Move>{};
}

bool Has(const Custom& custom, const Move& move) { return move.choice ? (custom.added & move.choice) != 0 : (custom.off & move.places) == 0; }

void Toggle(int fighter, Custom& custom, const Move& move)
{
    const bool on = !Has(custom, move);
    if (move.choice) custom.added = on ? custom.added | move.choice : custom.added & ~move.choice;
    else custom.off = on ? custom.off & ~move.places : custom.off | move.places;
    if (on && fighter == kAkuma && move.choice & (kRyusExMoves | kKensExMoves)) custom.added = (custom.added & ~(kRyusExMoves | kKensExMoves)) | move.choice;  // one or the other
    if (on && IsShared(move)) {
        // The first input that nothing else has. If there's none, one that only his own ones have.
        const Input inputs[] = {OwnInput(move), {kDoubleBack, false}, {kDoubleBack, true}, {kDoubleForward, true}, {kDoubleForward, false}};
        const auto free = [&](const Input& input) { return !UserOf(fighter, custom, move, input); };
        const auto of_added = [&](const Input& input) { const Move* const user = UserOf(fighter, custom, move, input); return !user || !user->choice; };
        auto found = std::ranges::find_if(inputs, free);
        if (found == std::end(inputs)) found = std::ranges::find_if(inputs, of_added);
        if (found != std::end(inputs)) PutInput(fighter, custom, move, *found);
    }
    if (on) return TakeOffSame(fighter, custom, move);
    if (!move.choice) return;
    // What had to go for it comes back: Sean's Shoryuken has the motion of his Dragon Smash.
    if (IsShared(move)) return GiveBack(fighter, custom, move);
    const std::string motion = CanMove(fighter, move) ? MotionOf(fighter, custom, move) : "";
    GiveBack(fighter, custom, move);
    for (const Move& other : MovesOf(fighter))
        if (!other.choice && !Has(custom, other) && CanMove(fighter, other) && other.motion == motion && MotionOf(fighter, custom, other) == motion) {
            const Custom before = custom;
            custom.off &= ~other.places;
            if (std::ranges::any_of(MovesOf(fighter), [&](const Move& each) { return &each != &other && Has(custom, each) && SameMotion(fighter, custom, each, other); })) custom = before;
        }
}

int PlaceOf(int fighter, const Move& move) { return move.places ? std::countr_zero(move.places) : NewCommand(fighter, std::countr_zero(move.choice)); }

// Akuma's Teleport is two commands that go different ways, so it keeps them. Twelve's N.D.L. is two that do the same.
bool CanMove(int fighter, const Move& move)
{
    constexpr int kTwelve = 18;
    return move.kind == Move::kSpecial && (move.choice || std::has_single_bit(move.places) || fighter == kTwelve);
}

bool IsShared(const Move& move) { return move.kind == Move::kSuper && move.choice >= kShinShoryuken; }
namespace {
// One button at the end, and none before it
bool HasOneButton(const Move& move)
{
    std::string_view words = move.motion;
    if (words.starts_with("JUMP ")) words.remove_prefix(5);
    return words.size() > 2 && words.find_first_of("PK") == words.size() - 1;
}
bool IsInJump(const Move& move) { return std::string_view(move.motion).starts_with("JUMP"); }
}  // namespace

bool CanChangeOwn(const Move& move) { return move.kind == Move::kSuper && !move.choice && HasOneButton(move); }
bool CanChange(int fighter, const Move& move) { return CanMove(fighter, move) || IsShared(move) || CanChangeOwn(move); }
std::vector<int> MotionsOf(int fighter, const Move& move)
{
    const int own = OwnInput(move).motion;
    if (IsShared(move) || (CanChangeOwn(move) && own == kDoubleForward && !IsInJump(move))) return {kDoubleForward, kDoubleBack};
    if (CanChangeOwn(move)) return {own < 0 ? kOwnMotion : own};
    std::vector<int> all;
    if (!CanMove(fighter, move)) return all;
    if (own < 0 && HasOneButton(move)) all.push_back(kOwnMotion);
    for (int motion = 0; motion < (InTheAir(fighter, move) ? kAirMotions : kMotions); ++motion) all.push_back(motion);
    return all;
}
bool CanHave(int fighter, const Move& move, int motion) { return motion < 0 ? CanChange(fighter, move) : std::ranges::contains(MotionsOf(fighter, move), motion); }

std::vector<const Move*> Movable(int fighter)
{
    std::vector<const Move*> all;
    for (const Move& move : MovesOf(fighter))
        if (CanMove(fighter, move)) all.push_back(&move);
    return all;
}

bool InTheAir(int fighter, const Move& move)
{
    constexpr int kFirstAirMove = 46;
    return PlaceOf(fighter, move) >= kFirstAirMove;
}

namespace {
constexpr struct { const char *title, *words; } kInputs[kAllMotions] = {
    {"HADOUKEN MOTION", "d df f"}, {"TATSUMAKI MOTION", "d db b"}, {"SHORYUKEN MOTION", "f d df"}, {"BACK SHORYUKEN MOTION", "b d db"},
    {"HALF CIRCLE FORWARD", "b db d df f"}, {"HALF CIRCLE BACK", "f df d db b"}, {"HOLD BACK, THEN FORWARD", "CHARGE b f"},
    {"HOLD DOWN, THEN UP", "CHARGE d u"}, {"FULL CIRCLE", "360"},
    {"TWICE FORWARD", "d df f d df f"}, {"TWICE BACK", "d db b d db b"}};
}  // namespace

std::string_view TitleOf(int motion) { return motion >= 0 && motion < kAllMotions ? kInputs[motion].title : "ITS OWN MOTION"; }
std::string WordsOf(const Input& input, bool air)
{
    if (input.motion < 0 || input.motion >= kAllMotions) return "";
    return std::string(air ? "JUMP " : "") + kInputs[input.motion].words + (input.kick ? " K" : " P");
}

Input OwnInput(const Move& move)
{
    const std::string_view own = move.motion;
    for (int motion = 0; motion < kAllMotions; ++motion)
        for (const bool kick : {false, true})
            if (own == WordsOf({motion, kick}, false) || own == WordsOf({motion, kick}, true)) return {motion, kick};
    return {-1, own.ends_with('K')};
}

Input InputOf(int fighter, const Custom& custom, const Move& move)
{
    if (IsShared(move)) {
        const int said = int(custom.super_inputs >> SuperShift(move) & 7) - 1;
        return said < 0 ? OwnInput(move) : Input{kDoubleForward + (said >> 1), (said & 1) != 0};
    }
    if (CanChangeOwn(move)) {
        Input input = OwnInput(move);
        const int said = custom.own_supers >> OwnShift(fighter, move) & 3;
        if (said && input.motion < 0) input.motion = kOwnMotion;
        if (said & kOtherButton) input.kick = !input.kick;
        if (said & kTwiceBack) input.motion = kDoubleBack;
        return input;
    }
    if (!custom.inputs || !CanMove(fighter, move)) return OwnInput(move);
    const size_t at = PlaceIn(Movable(fighter), move);
    const int said = int(custom.inputs >> (kInputBits * at) & 31) - 1;
    return said < 0 ? OwnInput(move) : Input{said >> 1, (said & 1) != 0};
}
bool HasOwnInput(int fighter, const Custom& custom, const Move& move) { return InputOf(fighter, custom, move) == OwnInput(move); }
std::string MotionOf(int fighter, const Custom& custom, const Move& move)
{
    const Input input = InputOf(fighter, custom, move);
    if (input == OwnInput(move)) return move.motion;
    if (input.motion != kOwnMotion) return WordsOf(input, IsInJump(move) || InTheAir(fighter, move));
    std::string words = move.motion;
    words.back() = input.kick ? 'K' : 'P';
    return words;
}

const Move* UserOf(int fighter, const Custom& custom, const Move& move, const Input& input)
{
    Custom would = custom;
    PutInput(fighter, would, move, input);
    const Move* own = nullptr;
    for (const Move& other : MovesOf(fighter)) {
        if (&other == &move || !Has(custom, other)) continue;
        if (SameMotion(fighter, would, move, other)) return &other;
        if (!own && HiddenBy(fighter, would, move, other)) own = &other;
    }
    return own;
}

void SetInput(int fighter, Custom& custom, const Move& move, const Input& input)
{
    if (!Has(custom, move) || !CanHave(fighter, move, input.motion)) return;
    PutInput(fighter, custom, move, input);
    TakeOffSame(fighter, custom, move);
}

Clash ClashOf(int fighter, const Custom& before, const Custom& after, const Move& changed)
{
    Clash clash;
    for (const Move& other : MovesOf(fighter)) {
        if (&other == &changed) continue;
        if (other.kind != Move::kEffect && Has(before, other) && !Has(after, other) && !clash.off) clash.off = &other;
        if (!Has(after, other) || !Has(after, changed)) continue;
        const Move* const lost = HiddenBy(fighter, after, changed, other);
        if (!lost || (Has(before, changed) && Has(before, other) && HiddenBy(fighter, before, changed, other))) continue;
        clash.hidden.push_back(lost);
        clash.wins = lost == &changed ? &other : &changed;
    }
    return clash;
}

std::optional<Version> VersionOf(int fighter, int place)
{
    struct Places { int fighter, at[kVersions]; };
    static constexpr Places kAll[] = {{kRyu, {29, 28, 30, 46}}, {kKen, {29, 28, 30, 46}}, {kSean, {34, 33, 0, 0}}, {kAkuma, {31, 30, 32, 47}}};
    for (const Places& each : kAll)
        for (int i = 0; i < kVersions; ++i)
            if (each.fighter == fighter && place && each.at[i] == place) return Version(i);
    return std::nullopt;
}

namespace {
constexpr int kOwners[] = {0, kRyu, kKen, kAkuma};
int OwnOwner(int fighter) { return fighter == kSean ? kKen : fighter; }
}  // namespace

int OwnerOf(int fighter, const Custom& custom, const Move& move)
{
    const auto version = CanMove(fighter, move) ? VersionOf(fighter, PlaceOf(fighter, move)) : std::nullopt;
    if (!version) return 0;
    const int owner = kOwners[custom.versions >> (2 * int(*version)) & 3];
    return owner ? owner : OwnOwner(fighter);
}

int DonorOf(int fighter, const Custom& custom, const Move& move)
{
    const int owner = OwnerOf(fighter, custom, move);
    return owner == OwnOwner(fighter) ? 0 : owner;
}

int ExOf(int fighter, const Custom& custom, const Move& move)
{
    if (fighter != kAkuma || !(custom.added & (kRyusExMoves | kKensExMoves)) || !OwnerOf(fighter, custom, move)) return 0;
    const int donor = DonorOf(fighter, custom, move);
    return donor ? donor : custom.added & kKensExMoves ? kKen : kRyu;  // a version brings its own
}

void NextVersion(int fighter, Custom& custom, const Move& move)
{
    const int owner = OwnerOf(fighter, custom, move);
    if (!owner) return;
    const int next = owner == kRyu ? kKen : owner == kKen ? kAkuma : kRyu, shift = 2 * int(*VersionOf(fighter, PlaceOf(fighter, move)));
    const int value = next == OwnOwner(fighter) ? 0 : int(std::ranges::find(kOwners, next) - kOwners);
    custom.versions = uint8_t((custom.versions & ~(3 << shift)) | value << shift);
}

std::string AboutVersion(int fighter, const Custom& custom, const Move& move)
{
    // Read from the game: how often each strength can hit, and how long until the fireball is there.
    static constexpr const char* kAbout[][kVersions] = {
        {"FIREBALL AFTER 9 FRAMES", "UP TO 1 - 1 - 2 HITS,  EX 2", "UP TO 1 - 3 - 3 HITS,  EX 5", "UP TO 4 - 6 - 8 HITS,  EX 6"},
        {"FIREBALL AFTER 10 FRAMES", "UP TO 1 - 2 - 3 HITS,  EX 4", "UP TO 3 - 6 - 8 HITS,  EX 10", "UP TO 2 - 3 - 4 HITS,  EX 10"},
        {"FIREBALL AFTER 7 FRAMES,  NO EX", "UP TO 1 - 2 - 3 HITS,  NO EX", "UP TO 1 - 4 - 7 HITS,  NO EX", "UP TO 1 - 2 - 4 HITS,  NO EX"},
    };
    const int owner = OwnerOf(fighter, custom, move);
    if (!owner) return "";
    const auto about_of = [&](int of) { return std::string(kAbout[of == kRyu ? 0 : of == kKen ? 1 : 2][int(*VersionOf(fighter, PlaceOf(fighter, move)))]); };
    std::string about = about_of(owner);
    if (fighter != kAkuma) return about;
    // Akuma's EX moves go by a choice of their own.
    const int ex = ExOf(fighter, custom, move);
    if (const size_t at = about.find(",  "); at != std::string::npos) about.erase(at);
    if (!ex) return about + ",  NO EX";
    const std::string whose = about_of(ex);
    if (const size_t at = whose.find(",  EX"); at != std::string::npos) about += whose.substr(at);
    return about;
}

std::vector<Shot> ShotsOf(int fighter, const Custom& custom, const Move& move)
{
    std::vector<Shot> shots(move.shots.begin(), move.shots.end());
    if (const Taken* const taken = move.choice ? TakenFor(fighter, move.choice) : nullptr) {
        for (Shot& shot : shots) {
            const Look look = LookOf(fighter, taken->donor, shot.picture);
            shot.picture = look.redrawn ? uint16_t(kRedrawnShot + colours::WhichRedrawn(fighter, taken->donor, shot.picture)) : uint16_t(PictureOf(fighter, taken->donor, shot.picture));
        }
        return shots;
    }
    const int donor = DonorOf(fighter, custom, move);
    if (!donor) return shots;
    const auto version = VersionOf(fighter, PlaceOf(fighter, move));
    for (const Move& other : MovesOf(donor)) {
        if (!CanMove(donor, other) || VersionOf(donor, PlaceOf(donor, other)) != version) continue;
        shots.assign(other.shots.begin(), other.shots.end());
        for (Shot& shot : shots) shot.picture = uint16_t(PictureOf(fighter, donor, shot.picture));
    }
    return shots;
}

int CountOf(int fighter, const Custom& custom)
{
    return int(std::ranges::count_if(MovesOf(fighter), [&](const Move& move) { return move.kind != Move::kEffect && Has(custom, move); }));
}

Changed ChangesOf(int fighter, const Custom& custom)
{
    Changed changed;
    for (const Move& move : MovesOf(fighter)) {
        if (move.choice) changed.added += Has(custom, move);
        else changed.off += !Has(custom, move);
        if (!Has(custom, move) || !CanChange(fighter, move)) continue;
        changed.motions += !HasOwnInput(fighter, custom, move);
        changed.versions += DonorOf(fighter, custom, move) != 0;
    }
    return changed;
}

std::string Clean(std::string_view name)
{
    std::string out;
    for (const char c : name) {
        const char big = c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
        const bool good = (big >= 'A' && big <= 'Z') || (big >= '0' && big <= '9') || big == '-' || (big == ' ' && !out.empty());
        if (good && out.size() < kLongestName) out.push_back(big);
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::string NameOf(const Custom& custom, int slot) { return custom.name.empty() ? "CUSTOM " + std::to_string(slot + 1) : custom.name; }

Customs ReadyMade()
{
    Customs all;
    for (const int fighter : {kRyu, kKen, kSean}) {
        Custom& first = all[size_t(fighter)][0];
        first.used = true, first.name = "NEW MOVES";
        for (const Move& move : MovesOf(fighter))
            if (move.choice & kEveryMove && !Has(first, move)) Toggle(fighter, first, move);
    }
    return all;
}

// A line each: fighter, slot, what's off, what's added, ~inputs:versions[:inputs of added Super Arts[:of his own]] when there are any, name.
std::string ToText(const Customs& customs)
{
    std::ostringstream out;
    for (int fighter = 0; fighter < kFighterCount; ++fighter)
        for (int slot = 0; slot < kSlots; ++slot)
            if (const Custom& each = customs[size_t(fighter)][size_t(slot)]; each.used)
                out << fighter << ' ' << slot + 1 << ' ' << std::hex << each.off << ' ' << each.added
                    << (each.inputs || each.versions || each.super_inputs || each.own_supers ? " ~" + Hex(each.inputs) + ":" + Hex(each.versions) : "")
                    << (each.super_inputs || each.own_supers ? ":" + Hex(each.super_inputs) : "") << (each.own_supers ? ":" + Hex(each.own_supers) : "") << std::dec << ' ' << each.name << '\n';
    return out.str();
}

namespace {
// Before there was a list, moves traded with each other: four bits for each, 0 or 1 more than whose it had.
uint64_t FromTrades(int fighter, uint32_t trades)
{
    Custom custom;
    const auto movable = Movable(fighter);
    for (size_t i = 0; i < movable.size() && i < 8; ++i)
        if (const uint32_t whose = trades >> (4 * i) & 15; whose && whose <= movable.size()) PutInput(fighter, custom, *movable[i], OwnInput(*movable[whose - 1]));
    return custom.inputs;
}
}  // namespace

Customs FromText(std::string_view text)
{
    Customs all;
    std::istringstream in{std::string(text)};
    for (std::string line; std::getline(in, line);) {
        std::istringstream words(line);
        int fighter = 0, slot = 0;
        Custom custom;
        if (!(words >> fighter >> slot >> std::hex >> custom.off >> custom.added)) continue;
        if (MovesOf(fighter).empty() || slot < 1 || slot > kSlots) continue;
        std::string name;
        std::getline(words, name);
        if (const size_t at = name.find_first_not_of(' '); at != std::string::npos && (name[at] == '~' || name[at] == '=')) {
            std::istringstream more(name.substr(at + 1));
            uint32_t versions = 0, own_supers = 0;
            uint64_t inputs = 0;
            char between = 0;
            more >> std::hex >> inputs >> between >> versions;
            custom.inputs = name[at] == '~' ? inputs : FromTrades(fighter, uint32_t(inputs));
            custom.versions = uint8_t(versions);
            if (more >> between) more >> custom.super_inputs;
            if (more >> between) more >> own_supers;
            custom.own_supers = uint8_t(own_supers);
            const size_t end = name.find(' ', at);
            name = end == std::string::npos ? "" : name.substr(end);
        }
        custom.used = true, custom.name = Clean(name);
        all[size_t(fighter)][size_t(slot - 1)] = Checked(fighter, std::move(custom));
    }
    return all;
}

Customs LoadCustoms(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) return ReadyMade();
    return FromText(std::string{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()});
}

// First to a file next to it, so that a crash or a full disk can't cost the player what he had.
bool SaveCustoms(const std::filesystem::path& file, const Customs& customs)
{
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    auto fresh = file;
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::binary);
        out << "# Made with Move Edit on the main menu\n" << ToText(customs);
        out.close();
        if (!out) return false;
    }
    std::filesystem::rename(fresh, file, error);
    return !error;
}

// Eleven bytes each: which one, which of his moves are off (two bytes), what's added, versions, inputs (six). The fighters who can have each other's
// Super Arts have seven more: what's added, two higher bytes, and those inputs, five. How his own Super Arts are done takes no room: only
// those four have versions, so the others have it in that byte, and they have it in the last six bits.
namespace {
constexpr size_t kPacked = 11, kPackedMore = 7;
constexpr int kOwnSupersAt = 34;
bool HasShared(int fighter) { return std::ranges::any_of(MovesOf(fighter), IsShared); }
}  // namespace
std::string Pack(const Customs& customs)
{
    std::string out;
    for (size_t i = 0; i < size_t(kFighterCount * kSlots); ++i) {
        const Custom& each = customs[i / kSlots][i % kSlots];
        if (!each.used) continue;
        out.push_back(char(i));
        const auto moves = MovesOf(int(i) / kSlots);
        const bool shared = HasShared(int(i) / kSlots);
        const uint64_t supers = each.super_inputs | uint64_t(each.own_supers) << kOwnSupersAt;
        uint32_t off = 0;
        for (size_t move = 0; move < moves.size(); ++move) off |= uint32_t(!moves[move].choice && !Has(each, moves[move])) << move;
        for (const uint32_t byte : {off, off >> 8, each.added, uint32_t(shared ? each.versions : each.own_supers)}) out.push_back(char(byte));
        for (int byte = 0; byte < 6; ++byte) out.push_back(char(each.inputs >> (8 * byte)));
        if (shared) {
            for (const uint32_t byte : {each.added >> 8, each.added >> 16}) out.push_back(char(byte));
            for (int byte = 0; byte < 5; ++byte) out.push_back(char(supers >> (8 * byte)));
        }
    }
    return out;
}

Customs Unpack(std::string_view packed)
{
    Customs all;
    for (size_t at = 0, next = 0; at < packed.size(); at = next) {
        const size_t i = uint8_t(packed[at]);
        const bool more = i < size_t(kFighterCount * kSlots) && HasShared(int(i / kSlots));
        next = at + kPacked + (more ? kPackedMore : 0);
        if (next > packed.size()) break;
        if (i >= size_t(kFighterCount * kSlots) || MovesOf(int(i / kSlots)).empty()) continue;
        Custom custom;
        custom.used = true;
        const auto byte = [&](size_t which) { return uint32_t(uint8_t(packed[at + which])); };
        const auto moves = MovesOf(int(i / kSlots));
        for (size_t move = 0; move < moves.size(); ++move)
            if ((byte(1) | byte(2) << 8) >> move & 1) custom.off |= moves[move].places;
        custom.added = byte(3), (more ? custom.versions : custom.own_supers) = uint8_t(byte(4));
        for (int j = 0; j < 6; ++j) custom.inputs |= uint64_t(byte(size_t(5 + j))) << (8 * j);
        if (more) {
            custom.added |= byte(11) << 8 | byte(12) << 16;
            for (int j = 0; j < 5; ++j) custom.super_inputs |= uint64_t(byte(size_t(13 + j))) << (8 * j);
            custom.own_supers = uint8_t(custom.super_inputs >> kOwnSupersAt), custom.super_inputs &= (uint64_t(1) << kOwnSupersAt) - 1;
        }
        all[i / kSlots][i % kSlots] = Checked(int(i / kSlots), custom);
    }
    return all;
}

}  // namespace sf3tsoereborn::moves
