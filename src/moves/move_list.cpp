#include "moves/move_list.h"

#include <algorithm>
#include <bit>
#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>

#include "moves/new_moves.h"
#include "moves/plates.h"
#include "moves/versions.h"

namespace sf3tsoereborn::moves {
namespace {

constexpr uint64_t At(int place) { return uint64_t(1) << place; }
#include "moves/move_table.inc"

std::string Hex(uint32_t value)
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

bool SameMotion(int fighter, const Custom& custom, const Move& one, const Move& other)
{
    return CanMove(fighter, one) && CanMove(fighter, other) && std::string_view(MotionOf(fighter, custom, one).motion) == MotionOf(fighter, custom, other).motion;
}
void SetMotion(int fighter, Custom& custom, const Move& move, const Move& motion)
{
    const auto movable = Movable(fighter);
    const auto at = [&](const Move& which) { return uint32_t(std::ranges::find(movable, &which) - movable.begin()); };
    const uint32_t shift = 4 * at(move);
    custom.motions = (custom.motions & ~(15u << shift)) | (&move == &motion ? 0 : at(motion) + 1) << shift;
}
// A new move that goes takes its motion with it: whoever has that gets the one that the new move had.
void GiveBack(int fighter, Custom& custom, const Move& move)
{
    if (!CanMove(fighter, move)) return;
    const Move& had = MotionOf(fighter, custom, move);
    for (const Move* const other : Movable(fighter))
        if (other != &move && &MotionOf(fighter, custom, *other) == &move) SetMotion(fighter, custom, *other, had);
    SetMotion(fighter, custom, move, move);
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

    // Everybody's motion has to be somebody's, once.
    const auto movable = Movable(fighter);
    uint32_t taken = 0, motions = 0;
    bool good = true;
    for (size_t i = 0; i < 8; ++i) {
        const uint32_t said = custom.motions >> (4 * i) & 15, to = said ? said - 1 : uint32_t(i);
        if (i >= movable.size()) {
            good = good && !said;
            continue;
        }
        good = good && to < movable.size() && !(taken >> to & 1) && (to == i || CanTrade(fighter, custom, *movable[i], *movable[to]));
        taken |= 1u << to;
        if (to != i) motions |= (to + 1) << (4 * i);
    }
    custom.motions = good ? motions : 0;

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
    if (on) return TakeOffSame(fighter, custom, move);
    if (!move.choice) return;
    // What had to go for it comes back: Sean's Shoryuken has the motion of his Dragon Smash.
    const std::string motion = CanMove(fighter, move) ? MotionOf(fighter, custom, move).motion : "";
    GiveBack(fighter, custom, move);
    for (const Move& other : MovesOf(fighter))
        if (!other.choice && !Has(custom, other) && CanMove(fighter, other) && other.motion == motion && MotionOf(fighter, custom, other).motion == motion) {
            const Custom before = custom;
            custom.off &= ~other.places;
            if (std::ranges::any_of(MovesOf(fighter), [&](const Move& each) { return &each != &other && Has(custom, each) && SameMotion(fighter, custom, each, other); })) custom = before;
        }
}

int PlaceOf(int fighter, const Move& move) { return move.places ? std::countr_zero(move.places) : NewCommand(fighter, std::countr_zero(move.choice)); }

bool CanMove(int, const Move& move) { return move.kind == Move::kSpecial && (move.choice || std::has_single_bit(move.places)); }

std::vector<const Move*> Movable(int fighter)
{
    std::vector<const Move*> all;
    for (const Move& move : MovesOf(fighter))
        if (CanMove(fighter, move)) all.push_back(&move);
    return all;
}

bool CanTrade(int fighter, const Custom& custom, const Move& one, const Move& other)
{
    constexpr int kFirstAirMove = 46;
    const auto there = [&](const Move& move) { return CanMove(fighter, move) && (!move.choice || Has(custom, move)); };
    return &one != &other && there(one) && there(other) && (PlaceOf(fighter, one) < kFirstAirMove) == (PlaceOf(fighter, other) < kFirstAirMove);
}

const Move& MotionOf(int fighter, const Custom& custom, const Move& move)
{
    if (!custom.motions || !CanMove(fighter, move)) return move;
    const auto movable = Movable(fighter);
    const size_t at = size_t(std::ranges::find(movable, &move) - movable.begin());
    const uint32_t to = at < movable.size() ? custom.motions >> (4 * at) & 15 : 0;
    return to && to <= movable.size() ? *movable[to - 1] : move;
}

void Trade(int fighter, Custom& custom, const Move& one, const Move& other)
{
    if (!CanTrade(fighter, custom, one, other)) return;
    const Move &ones = MotionOf(fighter, custom, one), &others = MotionOf(fighter, custom, other);
    SetMotion(fighter, custom, one, others);
    SetMotion(fighter, custom, other, ones);
    for (const Move* const move : {&other, &one})
        if (Has(custom, *move)) TakeOffSame(fighter, custom, *move);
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
    std::string about = kAbout[owner == kRyu ? 0 : owner == kKen ? 1 : 2][int(*VersionOf(fighter, PlaceOf(fighter, move)))];
    // Akuma has no EX moves, with anybody's version.
    if (const size_t ex = about.find(",  EX"); fighter == kAkuma && ex != std::string::npos) about.replace(ex, std::string::npos, ",  NO EX");
    return about;
}

std::vector<Shot> ShotsOf(int fighter, const Custom& custom, const Move& move)
{
    std::vector<Shot> shots(move.shots.begin(), move.shots.end());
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
        if (!Has(custom, move) || !CanMove(fighter, move)) continue;
        changed.motions += &MotionOf(fighter, custom, move) != &move;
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
            if (move.choice && !Has(first, move)) Toggle(fighter, first, move);
    }
    return all;
}

// A line each: fighter, slot, what's off, what's added, =motions:versions when there are any, name.
std::string ToText(const Customs& customs)
{
    std::ostringstream out;
    for (int fighter = 0; fighter < kFighterCount; ++fighter)
        for (int slot = 0; slot < kSlots; ++slot)
            if (const Custom& each = customs[size_t(fighter)][size_t(slot)]; each.used)
                out << fighter << ' ' << slot + 1 << ' ' << std::hex << each.off << ' ' << each.added
                    << (each.motions || each.versions ? " =" + Hex(each.motions) + ":" + Hex(each.versions) : "") << std::dec << ' ' << each.name << '\n';
    return out.str();
}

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
        if (const size_t at = name.find_first_not_of(' '); at != std::string::npos && name[at] == '=') {
            std::istringstream more(name.substr(at + 1));
            uint32_t versions = 0;
            char between = 0;
            more >> std::hex >> custom.motions >> between >> versions;
            custom.versions = uint8_t(versions);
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

// Nine bytes each: which one, which of his moves are off (two bytes), what's added, versions, motions (four).
std::string Pack(const Customs& customs)
{
    std::string out;
    for (size_t i = 0; i < size_t(kFighterCount * kSlots); ++i) {
        const Custom& each = customs[i / kSlots][i % kSlots];
        if (!each.used) continue;
        out.push_back(char(i));
        const auto moves = MovesOf(int(i) / kSlots);
        uint32_t off = 0;
        for (size_t move = 0; move < moves.size(); ++move) off |= uint32_t(!moves[move].choice && !Has(each, moves[move])) << move;
        for (const uint32_t byte : {off, off >> 8, each.added, uint32_t(each.versions), each.motions, each.motions >> 8, each.motions >> 16, each.motions >> 24}) out.push_back(char(byte));
    }
    return out;
}

Customs Unpack(std::string_view packed)
{
    Customs all;
    for (size_t at = 0; at + 9 <= packed.size(); at += 9) {
        const size_t i = uint8_t(packed[at]);
        if (i >= size_t(kFighterCount * kSlots) || MovesOf(int(i / kSlots)).empty()) continue;
        Custom custom;
        custom.used = true;
        const auto byte = [&](size_t which) { return uint32_t(uint8_t(packed[at + which])); };
        const auto moves = MovesOf(int(i / kSlots));
        for (size_t move = 0; move < moves.size(); ++move)
            if ((byte(1) | byte(2) << 8) >> move & 1) custom.off |= moves[move].places;
        custom.added = byte(3), custom.versions = uint8_t(byte(4));
        for (int j = 0; j < 4; ++j) custom.motions |= byte(size_t(5 + j)) << (8 * j);
        all[i / kSlots][i % kSlots] = Checked(int(i / kSlots), custom);
    }
    return all;
}

}  // namespace sf3tsoereborn::moves
