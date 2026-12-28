// What each fighter can do, move by move, and the versions of him that a player makes of it in Move Edit: some moves taken off, new ones
// added, special moves done with another one's motion, and Ryu's, Ken's or Akuma's version of the moves that they share. The moves are the game's own commands, by their place among a fighter's 56 (new_moves.h). Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::moves {

struct Shot { uint16_t picture; uint8_t time; };  // of his own pictures, for so many frames of 60 a second

struct Move {
    const char *name, *motion;  // the motion in words with a space between: d df f db b u 360 720 CHARGE JUMP P K PP PPP
    uint64_t places;            // bits: which commands it is. None for a new one
    uint32_t choice;            // a new one: the bit of Choice (plates.h)
    enum Kind : uint8_t { kSpecial, kSuper, kEffect } kind;
    const char* from;           // a new one: whose it was
    std::span<const Shot> shots;
};
inline constexpr int kFighterCount = 20;
std::span<const Move> MovesOf(int fighter);  // by the game's number; none for Gill

struct Custom {
    bool used = false;
    uint64_t off = 0;    // places of commands that are taken off
    uint32_t added = 0;  // bits of Choice
    uint32_t motions = 0;  // four bits for each of his moves that can change (Movable): 0 its own motion, or 1 more than which one's
    uint8_t versions = 0;  // two bits for each Version: 0 his own, 1 Ryu's, 2 Ken's, 3 Akuma's
    std::string name;    // may be empty: then it's called by its number
    bool operator==(const Custom&) const = default;
};
inline constexpr int kSlots = 5;
inline constexpr size_t kLongestName = 10;
using Customs = std::array<std::array<Custom, kSlots>, size_t(kFighterCount)>;

bool Has(const Custom& custom, const Move& move);
// On or off. Two moves with the same motion can't both be on: turning on the one turns off the other.
void Toggle(int fighter, Custom& custom, const Move& move);
int CountOf(int fighter, const Custom& custom);  // his moves, without the effects
struct Changed { int added = 0, off = 0, motions = 0, versions = 0; };
Changed ChangesOf(int fighter, const Custom& custom);

// Motions. Special moves can trade theirs, on the ground or in the air; Super Arts keep them.
int PlaceOf(int fighter, const Move& move);  // of its command
bool CanMove(int fighter, const Move& move);
std::vector<const Move*> Movable(int fighter);
bool CanTrade(int fighter, const Custom& custom, const Move& one, const Move& other);
void Trade(int fighter, Custom& custom, const Move& one, const Move& other);
const Move& MotionOf(int fighter, const Custom& custom, const Move& move);  // the one whose motion it's done with, or itself

// Whose version. The moves that Ryu, Ken and Akuma each have their own of; Sean has Ken's of the two that are new for him.
enum class Version : uint8_t { kHadoken, kShoryuken, kTatsumaki, kAirTatsumaki };
inline constexpr int kVersions = 4;
std::optional<Version> VersionOf(int fighter, int place);
int OwnerOf(int fighter, const Custom& custom, const Move& move);  // whose it is now, by the game's number, or 0 when there's only one
int DonorOf(int fighter, const Custom& custom, const Move& move);  // the same, but 0 as well when it's his own
void NextVersion(int fighter, Custom& custom, const Move& move);
std::string AboutVersion(int fighter, const Custom& custom, const Move& move);  // what's different about it, or nothing
std::vector<Shot> ShotsOf(int fighter, const Custom& custom, const Move& move);  // how it looks

std::string Clean(std::string_view name);  // capitals, digits, spaces and -, no longer than fits
std::string NameOf(const Custom& custom, int slot);  // or CUSTOM 1 to 5

// Everything a player has made. The first time there's one ready-made version for each fighter with new moves.
Customs ReadyMade();
std::string ToText(const Customs& customs);
Customs FromText(std::string_view text);  // leaves out what it doesn't know
Customs LoadCustoms(const std::filesystem::path& file);
bool SaveCustoms(const std::filesystem::path& file, const Customs& customs);

// For the other PC, without the names. Anything that isn't one of a fighter's moves is dropped, the same on both sides.
std::string Pack(const Customs& customs);
Customs Unpack(std::string_view packed);

}  // namespace sf3tsoereborn::moves
