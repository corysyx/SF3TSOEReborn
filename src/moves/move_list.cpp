#include "moves/move_list.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>

#include "moves/new_moves.h"
#include "moves/plates.h"

namespace sf3tsoereborn::moves {
namespace {

constexpr uint64_t At(int place) { return uint64_t(1) << place; }
#include "moves/move_table.inc"

uint64_t PlacesOf(int fighter)
{
    uint64_t all = 0;
    for (const Move& move : MovesOf(fighter)) all |= move.places;
    return all;
}
uint32_t NewOf(int fighter)
{
    uint32_t all = 0;
    for (const Move& move : MovesOf(fighter)) all |= move.choice;
    return all;
}

Custom Checked(int fighter, Custom custom)
{
    custom.off &= PlacesOf(fighter);
    custom.added &= NewOf(fighter);
    return custom;
}

}  // namespace

std::span<const Move> MovesOf(int fighter)
{
    static constexpr std::array<std::span<const Move>, size_t(kFighterCount)> kAll{
        std::span<const Move>{}, kMoves1, kMoves2, kMoves3, kMoves4, kMoves5, kMoves6, kMoves7, kMoves8, kMoves9,
        kMoves10, kMoves11, kMoves12, kMoves13, kMoves14, kMoves15, kMoves16, kMoves17, kMoves18, kMoves19};
    return fighter >= 0 && fighter < kFighterCount ? kAll[size_t(fighter)] : std::span<const Move>{};
}

bool Has(const Custom& custom, const Move& move) { return move.choice ? (custom.added & move.choice) != 0 : (custom.off & move.places) == 0; }

void Toggle(int fighter, Custom& custom, const Move& move)
{
    const bool on = !Has(custom, move);
    if (move.choice) custom.added = on ? custom.added | move.choice : custom.added & ~move.choice;
    else custom.off = on ? custom.off & ~move.places : custom.off | move.places;
    if (fighter != kSean) return;
    // Sean's Shoryuken takes the motion of his Dragon Smash.
    const uint64_t smash = At(ReplacedCommand(kSean));
    if (move.choice == kSecondMove) custom.off = on ? custom.off | smash : custom.off & ~smash;
    else if ((move.places & smash) && on) custom.added &= ~uint32_t(kSecondMove);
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

// A line each: fighter, slot, what's off, what's added, name.
std::string ToText(const Customs& customs)
{
    std::ostringstream out;
    for (int fighter = 0; fighter < kFighterCount; ++fighter)
        for (int slot = 0; slot < kSlots; ++slot)
            if (const Custom& each = customs[size_t(fighter)][size_t(slot)]; each.used)
                out << fighter << ' ' << slot + 1 << ' ' << std::hex << each.off << ' ' << each.added << std::dec << ' ' << each.name << '\n';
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

// Nine bytes each: which one, what's off (seven bytes, as there are 56 places), what's added.
std::string Pack(const Customs& customs)
{
    std::string out;
    for (size_t i = 0; i < size_t(kFighterCount * kSlots); ++i) {
        const Custom& each = customs[i / kSlots][i % kSlots];
        if (!each.used) continue;
        out.push_back(char(i));
        for (int byte = 0; byte < 7; ++byte) out.push_back(char(each.off >> (8 * byte)));
        out.push_back(char(each.added));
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
        for (int byte = 0; byte < 7; ++byte) custom.off |= uint64_t(uint8_t(packed[at + 1 + size_t(byte)])) << (8 * byte);
        custom.added = uint8_t(packed[at + 8]);
        all[i / kSlots][i % kSlots] = Checked(int(i / kSlots), custom);
    }
    return all;
}

}  // namespace sf3tsoereborn::moves
