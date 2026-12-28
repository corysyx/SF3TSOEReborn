#include "moves/plates.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <map>

namespace sf3tsoereborn::moves {
namespace {

constexpr Plate kOriginals{"ORIGINAL MOVES", Plate::kOriginal}, kGo{"READY", Plate::kReady};
constexpr Plate kRyus[] = {{"AIR HADOU-KEN", Plate::kMove, kFirstMove, true}, {"ELECTRICITY", Plate::kEffect, kSecondMove},
                          {"AIR SHINKUU", Plate::kMove, kAirSuper}, {"SUPER TATSUMAKI", Plate::kMove, kSpin}, kOriginals, kGo};
constexpr Plate kKens[] = {{"AIR HADOU-KEN", Plate::kMove, kFirstMove, true}, {"FIRE", Plate::kEffect, kSecondMove}, kOriginals, kGo};
constexpr Plate kSeans[] = {{"HADOU-KEN", Plate::kMove, kFirstMove, true}, {"SHORYU-KEN", Plate::kMove, kSecondMove}, kOriginals, kGo};

constexpr uint16_t kOursBit = 0x4000;

// Where the letters are in the game's pictures of the names: sheet, left, width, top. Each has its shadow three dots around it.
struct Letter { char letter; int sheet, x, wide, y; };
constexpr Letter kLetters[] = {
    {'-', 1, 648, 9, 500},
    {'A', 0, 735, 23, 500},
    {'B', 0, 567, 18, 500},
    {'C', 0, 793, 19, 500},
    {'D', 0, 710, 18, 500},
    {'E', 0, 673, 14, 500},
    {'F', 1, 187, 14, 375},
    {'G', 1, 73, 22, 375},
    {'H', 1, 102, 17, 375},
    {'I', 1, 1217, 3, 0},
    {'J', 1, 216, 10, 375},
    {'K', 1, 1358, 19, 0},
    {'L', 1, 1090, 15, 0},
    {'M', 1, 651, 22, 0},
    {'N', 0, 766, 18, 500},
    {'O', 1, 158, 22, 375},
    {'P', 0, 112, 17, 125},
    {'R', 0, 594, 17, 500},
    {'S', 1, 1272, 17, 0},
    {'T', 1, 1164, 17, 0},
    {'U', 1, 233, 19, 375},
    {'V', 0, 645, 19, 500},
    {'W', 0, 754, 29, 625},
    {'Y', 0, 84, 20, 125},
};
constexpr int kAround = 3, kLetterHigh = 42, kBetween = 5, kSpace = 12;
constexpr Piece kMotion{1, 174, 542, 152, 56, 0, 0, 1, kWhite};  // down, forward, a plus and a fist
constexpr float kNameSize = 1.0f, kSmall = 0.72f;

float Wide(std::string_view text)
{
    float wide = 0;
    for (const char c : text) {
        const auto found = std::ranges::find(kLetters, c, &Letter::letter);
        wide += found == std::end(kLetters) ? kSpace : found->wide + kBetween;
    }
    return text.empty() ? 0 : wide - kBetween;
}

void Write(std::vector<Piece>& out, std::string_view text, float left, float top, float size, uint32_t colour)
{
    for (const char c : text) {
        const auto found = std::ranges::find(kLetters, c, &Letter::letter);
        if (found == std::end(kLetters)) {
            left += kSpace * size;
            continue;
        }
        out.push_back({found->sheet, found->x - kAround, found->y, found->wide + 2 * kAround, kLetterHigh, left - kAround * size, top, size, colour});
        left += float(found->wide + kBetween) * size;
    }
}

std::map<int, uint32_t> ReadAll(const std::filesystem::path& file)
{
    std::map<int, uint32_t> all;
    std::ifstream in(file);
    int fighter = 0;
    for (uint32_t chosen = 0; in >> fighter >> chosen;) all[fighter] = chosen & kEveryMove;
    return all;
}

}  // namespace

std::span<const Plate> PlatesOf(int fighter)
{
    switch (fighter) {
    case 2: return kRyus;
    case 11: return kKens;
    case 12: return kSeans;
    default: return {};
    }
}

bool IsOurs(uint16_t kept) { return kept < 0x8000 && (kept & kOursBit); }
uint16_t Keep(const Choosing& now) { return uint16_t(kOursBit | now.row | now.art << 2 | now.plate << 4 | int(now.chosen) << 8); }
Choosing Kept(uint16_t kept) { return {kept >> 2 & 3, kept & 3, kept >> 4 & 7, uint32_t(kept >> 8 & 15)}; }

bool HasChoice(uint8_t kept) { return kept < 0x80 && (kept & 0x40); }
uint8_t KeepChoice(int art, uint32_t chosen) { return uint8_t(0x40 | art | int(chosen) << 2); }
int ArtOf(uint8_t kept) { return HasChoice(kept) ? kept & 3 : kept; }
uint32_t ChoiceOf(uint8_t kept) { return uint32_t(kept >> 2 & 15); }

bool Press(Choosing& now, std::span<const Plate> plates)
{
    const Plate& plate = plates[size_t(now.plate) % plates.size()];
    switch (plate.kind) {
    case Plate::kOriginal: now.chosen = 0; return true;
    case Plate::kReady: return true;
    default: now.chosen ^= plate.choice; return false;
    }
}

void Moved(Choosing& now, int row, std::span<const Plate> plates)
{
    const int all = int(plates.size()), steps = (row - now.row + 3) % 3;
    now.plate = (now.plate + (steps == 1 ? 1 : steps == 2 ? all - 1 : 0)) % all;
    now.row = row;
}

const Plate& PlateAt(const Choosing& now, int row, std::span<const Plate> plates)
{
    Choosing there = now;
    Moved(there, row, plates);
    return plates[size_t(there.plate)];
}

std::vector<Piece> Words(const Plate& plate, uint32_t chosen, bool secret)
{
    std::vector<Piece> out;
    const auto middle = [&](std::string_view text, float top) { Write(out, text, -Wide(text) * kNameSize / 2, top, kNameSize, kWhite); };
    if (secret) return middle("NEW MOVES", -21), out;
    if (plate.kind == Plate::kOriginal || plate.kind == Plate::kReady) return middle(plate.name, -21), out;
    middle(plate.name, -42);
    const bool on = chosen & plate.choice;
    const std::string_view state = plate.kind == Plate::kMove ? (on ? "SELECTED" : "NOT SELECTED") : (on ? "ACTIVATED" : "NOT ACTIVATED");
    const float motion = plate.motion ? float(kMotion.wide) * kSmall + 8 : 0;
    float left = -(motion + Wide(state) * kSmall) / 2;
    if (plate.motion) {
        Piece piece = kMotion;
        piece.left = left, piece.top = 2, piece.size = kSmall;
        out.push_back(piece);
        left += motion;
    }
    Write(out, state, left, 8, kSmall, on ? kYellow : kGrey);
    return out;
}

uint32_t SavedChoice(const std::filesystem::path& file, int fighter)
{
    const auto all = ReadAll(file);
    const auto found = all.find(fighter);
    return found == all.end() ? uint32_t(kEveryMove) : found->second;
}

void SaveChoice(const std::filesystem::path& file, int fighter, uint32_t chosen)
{
    auto all = ReadAll(file);
    all[fighter] = chosen;
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::trunc);
    for (const auto& [each, choice] : all) out << each << " " << choice << "\n";
}

}  // namespace sf3tsoereborn::moves
