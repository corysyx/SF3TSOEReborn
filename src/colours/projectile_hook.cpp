// Draws one projectile as another. The projectile itself, with its animation, hits and speed, never knows: it only has another
// picture and other colours while it's being drawn, and its own again right after. So nothing here can change a fight. Online
// both PCs draw both players' (PackLook in projectiles.h).

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include "colours/projectile_hook.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <tuple>
#include <mutex>
#include <optional>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "colours/colour_screen.h"
#include "colours/effects.h"
#include "colours/fighter_picture.h"
#include "colours/fighters.h"
#include "colours/projectiles.h"
#include "colours/redrawn.h"
#include "moves/new_moves_hook.h"
#include "moves/plates.h"
#include "moves/versions.h"

REX_EXTERN(sub_8230B1B0);  // a two-byte colour with the game's brightness setting
REX_EXTERN(sub_8230B5A0);  // (row, count) sends rows of the table to the graphics card
REX_EXTERN(__imp__sub_822EF440);

namespace sf3tsoereborn::colours {
namespace {

// Of any object of the fight
constexpr uint32_t kDrawn = 0x01, kType = 0x08, kGroupRow = 0x20A, kAnimation = 0x208, kStep = 0x204, kStepSize = 0x20C, kPicture = 0x21A,
                   kOwnRow = 0x23A, kRow = 0x23E, kFlashRow = 0x346, kOtherRow = 0x348, kSized = 0x24E, kWide = 0x250, kHigh = 0x252;
constexpr int kWhole = 64;                                                            // kWide and kHigh, one less: as big as the picture
constexpr int kProjectile = 13;                                                     // kType
constexpr uint32_t kRecord = 0x330, kPlayer = 0x396, kFighter = 0x398;              // of a projectile

constexpr uint32_t kRecords = 0x820CCCF0, kRecordSize = 0x1C, kRecordCount = 243;   // +8: the animation while it flies, +9 to +12: how it ends
constexpr uint32_t kAnimations = 0x82C19D60, kAnimationCount = 226;                 // offsets from here
constexpr uint32_t kFiles = 0x820D7038, kFileSize = 0x14;                           // of pictures: +0 the first number, +8 bytes, +12 where the squares start
constexpr uint32_t kLoaded = 0x83376200, kLoadedSize = 12;                          // +0 there, +4 the squares, +8 the pictures
constexpr uint32_t kFrames = 0x83436222;                                            // counts frames
constexpr uint32_t kTable = 0x833771A0, kRowSize = 0x80;

// default.bin has 29 rows of plain black from 462 on that nothing uses. Each projectile that looks like another one takes the one to three that it needs.
constexpr int kFreeRows = 462, kFreeForPlayer = 14;
constexpr int kNewRows = 2;  // the last ones, for a new move
constexpr int kSwapRows = kFreeForPlayer - kNewRows;
constexpr int kOwnRows = 2;  // the last ones of these, for a fighter with things in shared rows (OwnShared); his swaps never need all

uint16_t Half(const uint8_t* base, uint32_t at) { return uint16_t(base[at] << 8 | base[at + 1]); }
uint32_t Word(const uint8_t* base, uint32_t at) { return uint32_t(Half(base, at)) << 16 | Half(base, at + 2); }
void PutHalf(uint8_t* base, uint32_t at, uint32_t value) { base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value); }
void PutWord(uint8_t* base, uint32_t at, uint32_t value) { PutHalf(base, at, value >> 16), PutHalf(base, at + 2, value); }

// Pictures of our own, turned the way that a projectile flies. The game keeps what it has drawn by the numbers of the picture and of
// the squares, so ours have numbers that nothing else in a fight uses: Gill's last pictures, and squares after all of his.
struct Turn { uint32_t pictures = 0, squares = 0; int first = 0; };
constexpr int kLentFile = 1, kFirstTurned = 1380, kLastTurned = 1547;
constexpr uint32_t kFirstTurnedSquare = 0x7000;
std::map<std::tuple<int, int, int>, Turn> g_turned;  // by the look, which way, and the size in percent
int g_next_turned = kFirstTurned;
uint32_t g_next_square = kFirstTurnedSquare;

struct Swapped { const Thrown* thrown; const ProjectileLook* look; int row, size; const Turn* turn; };  // `row`: what to draw with; `size` in percent
struct Ready { int fighter = 0; std::vector<Swapped> swaps; };
constexpr int kKen = 11;
struct NewReady { const NewThrown* thrown = nullptr; int row = 0; };
std::array<NewReady, 2> g_new;
std::array<Ready, 2> g_ready;            // only the game's own thread uses these
std::map<int, uint32_t> g_pictures;      // files that we've read ourselves, by number: where they are

constexpr int kRyuPictures = 3;
std::array<bool, 2> g_belt{};
uint32_t g_ryu = 0;           // his pictures with a belt of its own
uint32_t g_ryu_as_loaded = 0;  // and the game's, while ours are in their place

// Ours take the place of the game's as soon as those are there, and only the pointers change: the game keeps and frees its own.
void KeepBelt(uint8_t* base)
{
    const uint32_t loaded = kLoaded + kLoadedSize * uint32_t(kRyuPictures), now = Word(base, loaded + 8);
    if (!g_ryu || !base[loaded]) return;
    const uint32_t squares = Word(base, kFiles + kFileSize * uint32_t(kRyuPictures) + 12);
    const bool ours = now == g_ryu, wanted = g_belt[0] || g_belt[1];
    if (ours == wanted) return;
    if (wanted) g_ryu_as_loaded = now;
    const uint32_t to = wanted ? g_ryu : g_ryu_as_loaded;
    PutWord(base, loaded + 4, to + squares);
    PutWord(base, loaded + 8, to);
}

std::vector<uint8_t> ReadGameFile(const std::string& name)
{
    std::ifstream in(GameFiles() / name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The game only has the pictures of the two fighters. Those of another one are lent to it while it draws.
bool HavePictures(uint8_t* base, int file)
{
    if (g_pictures.contains(file)) return true;
    char name[32];
    std::snprintf(name, sizeof(name), "Player/pl%02d.bin", file == kSharedPictures ? 0 : kRoster[size_t(file - 1)].file);
    const auto bytes = ReadGameFile(file == kSharedPictures ? "Effect/ef07_A.bin" : name);
    const uint32_t size = Word(base, kFiles + kFileSize * uint32_t(file) + 8);
    if (bytes.empty() || bytes.size() < size) return false;
    const uint32_t at = rex::system::kernel_state()->memory()->SystemHeapAlloc(uint32_t(bytes.size()), 0x1000);
    if (!at) return false;
    std::memcpy(rex::memory::GuestPtr<uint8_t*>(base, at), bytes.data(), bytes.size());
    g_pictures[file] = at;
    return true;
}

uint32_t Lend(uint8_t* base, const std::vector<uint8_t>& bytes)
{
    const uint32_t at = rex::system::kernel_state()->memory()->SystemHeapAlloc(uint32_t(bytes.size()), 0x1000);
    if (at) std::memcpy(rex::memory::GuestPtr<uint8_t*>(base, at), bytes.data(), bytes.size());
    return at;
}

// Pictures of our own, with numbers for them.
std::optional<Turn> LendPictures(uint8_t* base, const std::vector<Picture>& pictures, uint32_t row, const std::vector<Picture>& in_front = {}, uint32_t their_row = 0)
{
    if (pictures.empty() || g_next_turned + int(pictures.size()) - 1 > kLastTurned) return {};
    const PictureParts parts = MakePictures(pictures, uint32_t(g_next_turned), g_next_square, row, in_front, their_row);
    const uint32_t at = Lend(base, parts.pictures), squares = at ? Lend(base, parts.squares) : 0;
    if (!squares) return {};
    // Where the lists would begin if ours weren't the first in them.
    const Turn turn{at - 4 * uint32_t(g_next_turned), squares - 4 * g_next_square, g_next_turned};
    g_next_turned += int(pictures.size());
    for (const auto* all : {&pictures, &in_front})
        for (const Picture& picture : *all) g_next_square += uint32_t((picture.width + 31) / 32 * ((picture.height + 31) / 32));  // at most
    return turn;
}

// Made once, when a fighter first needs them. Nothing: he's drawn with the ones that there are.
const Turn* TurnedPictures(uint8_t* base, int thrown, int which, double size = 1)
{
    const double degrees = TurnFor(thrown, which);
    if (degrees == 0) return nullptr;
    const std::tuple key{which, degrees < 0 ? -1 : 1, int(size * 100)};
    if (const auto found = g_turned.find(key); found != g_turned.end()) return &found->second;
    const ProjectileLook& look = ProjectileLooks()[size_t(which)];
    char name[32];
    std::snprintf(name, sizeof(name), "Player/pl%02d.bin", kRoster[size_t(look.fighter)].file);
    const auto file = ReadGameFile(look.file == kSharedPictures ? "Effect/ef07_A.bin" : name);
    std::vector<Picture> pictures;
    for (int i = look.first; i <= look.last; ++i) {
        const auto picture = ReadPicture(file, size_t(i));
        if (!picture) return nullptr;
        const auto mid = [&](int from, int length) { return int((from + length / 2) * size); };
        pictures.push_back(Turned(size == 1 ? *picture : Shrunk(*picture, size, mid(picture->left, picture->width), mid(picture->top, picture->height)), degrees));
    }
    const auto turn = LendPictures(base, pictures, RowOf(file, size_t(look.first)));
    return turn ? &g_turned.emplace(key, *turn).first->second : nullptr;
}

// Puts a set of 64 colours from a file, with the player's changes, into a row of the table.
void PaintRow(PPCContext& ctx, uint8_t* base, int row, const std::vector<uint8_t>& file, int from, const std::map<int, Colour>* changes)
{
    const uint32_t to = kTable + uint32_t(row) * kRowSize;
    for (size_t i = 0; i < size_t(kColours); ++i) {
        const size_t at = 2 * (size_t(from) * kColours + i);
        uint16_t value = at + 2 <= file.size() ? uint16_t(file[at] | file[at + 1] << 8) : uint16_t(0);
        if (changes)
            if (const auto found = changes->find(int(i)); found != changes->end()) value = ToGame(found->second);
        ctx.r3.u64 = value;
        sub_8230B1B0(ctx, base);
        PutHalf(base, to + 2 * uint32_t(i), ctx.r3.u32);
    }
    ctx.r3.u64 = uint32_t(row);
    ctx.r4.u64 = 1;
    sub_8230B5A0(ctx, base);
}

// The picture for step `n` of how another projectile ends.
std::optional<uint32_t> EndPicture(const uint8_t* base, uint32_t animation, uint32_t n)
{
    if (animation >= kAnimationCount) return {};
    const uint32_t at = kAnimations + (Word(base, kAnimations + 4 * animation) & ~3u), size = 4 * uint32_t(Half(base, at - 8));
    if (size < 8 || size > 32) return {};
    std::optional<uint32_t> picture;
    for (uint32_t i = 0; i <= n && i < 32 && base[at + size * i]; ++i) picture = Half(base, at + size * i + 6);  // 0 first: not a picture
    return picture;
}

// The same for an object as it is now, when it's a projectile that ends.
std::optional<uint32_t> EndOf(const uint8_t* base, uint32_t object, const ProjectileLook& look)
{
    const uint32_t record = Word(base, object + kRecord), looks_like = kRecords + kRecordSize * uint32_t(look.record);
    for (int end = kRunsOut; end <= kLastEnd; ++end) {
        if (base[record + uint32_t(end)] != Half(base, object + kAnimation)) continue;
        const uint32_t size = Half(base, object + kStepSize), step = size ? uint32_t(std::max<int>(int16_t(Half(base, object + kStep)), 0)) / size : 0;
        if (const auto picture = EndPicture(base, base[looks_like + uint32_t(EndShown(look, end))], step)) return picture;
    }
    return {};
}

// The shared rows that things of this fighter are drawn with, at most kOwnRows.
std::vector<int> OwnShared(int fighter)
{
    std::vector<int> rows;
    for (const Effect& effect : AllEffects())
        if (effect.fighter == fighter && effect.row >= kFirstShared && std::ranges::find(rows, effect.row) == rows.end()) rows.push_back(effect.row);
    return rows;
}
struct OwnRows { int fighter = -1; std::map<int, int> rows; };  // the shared row, and the one to draw with
std::array<OwnRows, 2> g_own_rows;

struct Drawing { uint32_t picture; int row, file, size; const Turn* turn = nullptr; };

std::optional<Drawing> DrawnAs(const uint8_t* base, uint32_t object)
{
    const Ready& ready = g_ready[Half(base, object + kPlayer) & 1];
    if (ready.swaps.empty() || Half(base, object + kFighter) != ready.fighter || !base[object + kDrawn] || !Half(base, object + kPicture)) return {};
    const uint32_t record = Word(base, object + kRecord);
    if (record < kRecords || record >= kRecords + kRecordCount * kRecordSize) return {};
    const uint8_t flies = base[record + 8];
    const auto swap = std::ranges::find_if(ready.swaps, [&](const Swapped& each) { return std::ranges::find(each.thrown->animations, flies) != each.thrown->animations.end(); });
    if (swap == ready.swaps.end()) return {};
    const ProjectileLook& look = *swap->look;
    const uint32_t animation = Half(base, object + kAnimation);
    if (animation == flies) {
        const uint32_t count = uint32_t(look.last - look.first + 1), first = Half(base, kFiles + kFileSize * uint32_t(look.file));
        const uint32_t now = Half(base, kFrames) / 2u % count;
        if (swap->turn) return Drawing{Half(base, kFiles + kFileSize * uint32_t(kLentFile)) + uint32_t(swap->turn->first) + now, swap->row - look.above, kLentFile, swap->size, swap->turn};
        return Drawing{first + uint32_t(look.first) + now, swap->row - look.above, look.file, swap->size};
    }
    if (look.record < 0) return {};
    if (const auto picture = EndOf(base, object, look)) return Drawing{*picture, swap->row - look.above, look.file, swap->size};
    return {};
}

// The projectile of a new move. Its pictures and how it ends are as in its own animation; only the colours are ours.
std::optional<Drawing> DrawnNew(const uint8_t* base, uint32_t object)
{
    const NewReady& ready = g_new[Half(base, object + kPlayer) & 1];
    if (!ready.thrown || Half(base, object + kFighter) != ready.thrown->fighter || !base[object + kDrawn] || !Half(base, object + kPicture)) return {};
    const uint32_t record = Word(base, object + kRecord);
    if (record < kRecords || record >= kRecords + kRecordCount * kRecordSize) return {};
    const auto& flies = ready.thrown->flies;
    if (std::ranges::find(flies, base[record + 8]) == std::end(flies)) return {};
    // Ken's fire is in the row before, and the pictures add one.
    const bool fire = Half(base, object + kFighter) == kKen && moves::HasNewMoves(Half(base, object + kPlayer) & 1, moves::kSecondMove);
    return Drawing{Half(base, object + kPicture), fire ? ready.row - 1 : ready.row, ProjectileLooks()[size_t(ready.thrown->look)].file, 100};
}

// His sphere, junk or ball in rows of his own. A picture says in its squares how many rows further on its colours are, the same in all squares of
// one that uses the shared rows (checked for all pictures of Oro, Sean and Urien).
std::optional<Drawing> DrawnInOwnRow(uint8_t* base, uint32_t object)
{
    constexpr uint16_t kRowBits = 0x1FF, kAddBits = 0x3FFF;
    const OwnRows& own = g_own_rows[Half(base, object + kPlayer) & 1];
    if (own.rows.empty() || !base[object + kDrawn] || !Half(base, object + kPicture) ||
        Half(base, object + kFlashRow) || Half(base, object + kOtherRow))
        return {};
    const int file = own.fighter + 1, picture = Half(base, object + kPicture) - Half(base, kFiles + kFileSize * uint32_t(file));
    const uint32_t loaded = kLoaded + kLoadedSize * uint32_t(file), size = Word(base, kFiles + kFileSize * uint32_t(file) + 8);
    if (!base[loaded] || picture < 0) return {};
    const uint8_t* const pictures = rex::memory::GuestPtr<uint8_t*>(base, Word(base, loaded + 8));  // low byte first in there
    const auto word = [&](uint32_t at) { return uint32_t(pictures[at]) | uint32_t(pictures[at + 1]) << 8 | uint32_t(pictures[at + 2]) << 16 | uint32_t(pictures[at + 3]) << 24; };
    if (uint32_t(picture) >= word(0) / 4) return {};
    const uint32_t at = word(4 * uint32_t(picture));
    if (at + 10 > size || !(pictures[at] | pictures[at + 1])) return {};
    const int adds = (pictures[at + 6] | pictures[at + 7] << 8) & kAddBits;
    const auto found = own.rows.find((Half(base, object + kRow) & kRowBits) + adds);
    if (found == own.rows.end()) return {};
    return Drawing{Half(base, object + kPicture), found->second - adds, file, 100};
}

// Ryu's and Ken's air Hadoken with an open hand. By fighter, and whether it's Ryu with a belt of its own; nothing if they couldn't be made.
std::map<std::pair<int, bool>, std::optional<Turn>> g_hands;

const Turn* OpenHands(uint8_t* base, int fighter)
{
    constexpr int kRyu = 2, kAkuma = 14;
    const bool belt = fighter == kRyu && (g_belt[0] || g_belt[1]);
    const auto [found, first] = g_hands.try_emplace({fighter, belt});
    if (first) {
        const auto player = [](int whose) {
            char name[32];
            std::snprintf(name, sizeof(name), "Player/pl%02d.bin", kRoster[size_t(whose)].file);
            return ReadGameFile(name);
        };
        const auto file = belt ? RyuWithOwnBelt() : player(fighter), akumas = player(kAkuma);
        std::vector<Picture> pictures;
        for (int i = kFirstOpenHand; i <= kLastOpenHand; ++i)
            if (auto picture = WithOpenHand(file, akumas, i)) pictures.push_back(std::move(*picture));
        if (int(pictures.size()) == kLastOpenHand - kFirstOpenHand + 1) found->second = LendPictures(base, pictures, RowOf(file, kFirstOpenHand));
        REXLOG_INFO("[moves] fighter {}: open hand {}", fighter, found->second ? "ready" : "couldn't be made");
    }
    return found->second ? &*found->second : nullptr;
}

// The poses that a fighter doesn't have, for a move that he took from another one. By whose move and for whom, and as above for Ryu's belt.
// All of a pair together, as one move needs most of them. Nothing: he's drawn with the close ones that he has.
std::map<std::tuple<int, int, bool>, std::optional<Turn>> g_redrawn;

const Turn* RedrawnPictures(uint8_t* base, int fighter, int from)
{
    constexpr int kRyu = 2;
    const bool belt = fighter == kRyu && (g_belt[0] || g_belt[1]);
    const auto [found, first] = g_redrawn.try_emplace({fighter, from, belt});
    if (first) {
        std::map<int, std::vector<uint8_t>> files;
        const auto file = [&](int whose) -> std::span<const uint8_t> {
            auto& bytes = files[whose];
            char name[32];
            std::snprintf(name, sizeof(name), "Player/pl%02d.bin", kRoster[size_t(whose)].file);
            if (bytes.empty()) bytes = ReadGameFile(name);
            return bytes;
        };
        std::vector<Picture> pictures;
        size_t wanted = 0;
        for (const Redrawn& each : AllRedrawn()) {
            if (each.fighter != fighter || each.from != from) continue;
            ++wanted;
            auto picture = Redraw(each, file);
            if (!picture) break;
            if (belt) OwnBelt(*picture, each);
            pictures.push_back(std::move(*picture));
        }
        constexpr size_t kPunchInAJump = 582;
        if (wanted && pictures.size() == wanted) found->second = LendPictures(base, pictures, RowOf(file(fighter), kPunchInAJump));
        REXLOG_INFO("[moves] fighter {}: {} poses for moves of fighter {} {}", fighter, wanted, from, found->second ? "ready" : "couldn't be made");
    }
    return found->second ? &*found->second : nullptr;
}

// Draws a fighter with a picture of ours instead of his own, in the moves that have one. His colours stay as they are.
bool DrewFighter(PPCContext& ctx, uint8_t* base, uint32_t object)
{
    constexpr uint32_t kFighters = 0x82F073C0, kSize = 0x474, kState = 0x26, kMove = 0x28, kNumber = 0x39C;
    constexpr int kAttacks = 4, kAirHadoken = 25;
    if (object != kFighters && object != kFighters + kSize) return false;
    const int fighter = Half(base, object + kNumber), move = Half(base, object + kMove);
    const uint16_t picture = Half(base, object + kPicture);
    const int redrawn = moves::RedrawnNow(base, object);
    const bool hands = (fighter == 2 || fighter == 11) && Half(base, object + kState) == kAttacks && moves::HasNewMoves(object != kFighters, moves::kFirstMove | moves::kAirSuper);
    if (redrawn < 0 && !hands) return false;
    const int shown = picture - Half(base, kFiles + kFileSize * uint32_t(fighter + 1));
    const Turn* ours = nullptr;
    int which = 0;
    if (redrawn >= 0) {
        const auto all = AllRedrawn();
        const Redrawn& it = all[size_t(redrawn)];
        which = int(std::ranges::count_if(all.first(size_t(redrawn)), [&](const Redrawn& each) { return each.fighter == it.fighter && each.from == it.from; }));
        ours = RedrawnPictures(base, fighter, it.from);
    } else if (move == kAirHadoken && shown >= kFirstOpenHand && shown <= kLastOpenHand) {
        which = shown - kFirstOpenHand;
        ours = OpenHands(base, fighter);
    }
    if (!ours) return false;
    const uint32_t loaded = kLoaded + kLoadedSize * uint32_t(kLentFile);
    std::array<uint8_t, kLoadedSize> as_it_was;
    std::copy_n(base + loaded, kLoadedSize, as_it_was.begin());
    PutWord(base, loaded + 4, ours->squares);
    PutWord(base, loaded + 8, ours->pictures);
    base[loaded] = 1;
    PutHalf(base, object + kPicture, Half(base, kFiles + kFileSize * uint32_t(kLentFile)) + uint32_t(ours->first + which));
    __imp__sub_822EF440(ctx, base);
    PutHalf(base, object + kPicture, picture);
    std::ranges::copy(as_it_was, base + loaded);
    return true;
}

std::vector<uint8_t> ColoursOf(int fighter)
{
    char name[32];
    std::snprintf(name, sizeof(name), "Colors/pl%02dpl.bin", kRoster[size_t(fighter)].file);
    return ReadGameFile(name);
}

// A look's colours in the shades of a fighter's projectiles. Light to dark they're the first ones of a row.
std::map<int, Colour> InShades(const ProjectileLook& look, int fighter, int row)
{
    constexpr int kLightToDark = 28;
    const auto shades = [](const std::vector<uint8_t>& from, int row) {
        std::map<int, Colour> out;
        for (int i = 1; i <= kLightToDark; ++i)
            if (const size_t at = 2 * (size_t(row) * kColours + size_t(i)); at + 2 <= from.size()) out[i] = FromGame(uint16_t(from[at] | from[at + 1] << 8));
        return out;
    };
    return InShadesOf(shades(ColoursOf(look.fighter), look.row), shades(ColoursOf(fighter), row));
}
std::map<int, Colour> InBlue(const ProjectileLook& look) { return InShades(look, 2, 19); }  // Ryu's Hadoken

// The fireballs that are lightning or fire with the new moves on. The colours are the fighter's own: his row stays.
std::optional<Drawing> DrawnLively(uint8_t* base, uint32_t object)
{
    if (!moves::HasNewMoves(Half(base, object + kPlayer) & 1, moves::kSecondMove) || !base[object + kDrawn] || !Half(base, object + kPicture)) return {};
    const uint32_t at = Word(base, object + kRecord) - kRecords;
    if (at >= kRecordCount * kRecordSize) return {};
    const int fighter = Half(base, object + kFighter), record = int(at / kRecordSize);
    const auto all = AllLivened();
    const auto found = std::ranges::find_if(all, [&](const Livened& each) { return each.fighter == fighter && record >= each.first && record <= each.last; });
    if (found == all.end()) return {};
    const ProjectileLook& look = ProjectileLooks()[size_t(found->look)];
    if (!HavePictures(base, look.file)) return {};
    const int row = Half(base, object + kRow) & 0x1FF;
    const uint32_t animation = Half(base, object + kAnimation), own = Word(base, object + kRecord);
    if (animation == base[own + 8]) {
        const uint32_t now = Half(base, kFrames) / 2u % uint32_t(look.last - look.first + 1);
        if (found->down) {
            const auto all_thrown = AllThrown();
            const auto from_the_air = std::ranges::find_if(all_thrown, [](const Thrown& each) { return each.fighter == 14 && each.looks == 4; });
            if (const Turn* turn = TurnedPictures(base, int(from_the_air - all_thrown.begin()), found->look, found->size))
                return Drawing{Half(base, kFiles + kFileSize * uint32_t(kLentFile)) + uint32_t(turn->first) + now, row, kLentFile, 100, turn};
        }
        return Drawing{Half(base, kFiles + kFileSize * uint32_t(look.file)) + uint32_t(look.first) + now, row, look.file, 100};
    }
    if (const auto picture = EndOf(base, object, look)) return Drawing{*picture, row, look.file, 100};
    return {};
}

}  // namespace

void PrepareRedrawn(uint8_t* base, int fighter, int from) { RedrawnPictures(base, fighter, from); }

void PrepareNewThrown(PPCContext& ctx, uint8_t* base, int player, int fighter)
{
    NewReady& ready = g_new[size_t(player)];
    ready = {};
    const auto all = AllNewThrown();
    const auto found = std::ranges::find(all, fighter, &NewThrown::fighter);
    if (found == all.end()) return;
    if (fighter == 2 || fighter == 11) OpenHands(base, fighter);  // now, as reading the files takes a moment
    const ProjectileLook& look = ProjectileLooks()[size_t(found->look)];
    if (!HavePictures(base, look.file)) {
        REXLOG_WARN("[projectiles] no pictures for the new move of fighter {}", fighter);
        return;
    }
    constexpr int kRyu = 2, kFirstRow = 19;  // his Hadoken's, and the next one, which one of the ways it ends uses
    const auto ryus = ColoursOf(kRyu);
    const int first = kFreeRows + kFreeForPlayer * player + kSwapRows;
    for (int i = 0; i < kNewRows; ++i) PaintRow(ctx, base, first + i, ryus, kFirstRow + i, nullptr);
    if (look.blue) {
        const auto painted = InBlue(look);
        PaintRow(ctx, base, first + look.row - kFirstRow, ryus, kFirstRow, &painted);
    }
    if (fighter == kKen) {
        constexpr int kFire = 21;
        const auto painted = InShades(look, kKen, kFire);
        PaintRow(ctx, base, first, ColoursOf(kKen), kFire, &painted);
    }
    ready = {&*found, first};
}

void PrepareBelt(uint8_t* base, int player, bool own)
{
    g_belt[size_t(player)] = own;
    if (!own || g_ryu) return;
    const auto file = RyuWithOwnBelt();
    if (file.size() <= Word(base, kFiles + kFileSize * uint32_t(kRyuPictures) + 8)) return;  // it couldn't be made
    g_ryu = rex::system::kernel_state()->memory()->SystemHeapAlloc(uint32_t(file.size()), 0x1000);
    if (g_ryu) std::memcpy(rex::memory::GuestPtr<uint8_t*>(base, g_ryu), file.data(), file.size());
    REXLOG_INFO("[colours] Ryu's belt has its own colour{}", g_ryu ? "" : ", but there's no memory for it");
}

void PrepareOwnRows(PPCContext& ctx, uint8_t* base, int player, int fighter, const Changes& rows)
{
    OwnRows& own = g_own_rows[size_t(player)];
    own = {fighter, {}};
    if (rows.empty()) return;
    const auto shared = ReadGameFile("Colors/default.bin");
    int to = kFreeRows + kFreeForPlayer * player + kSwapRows - kOwnRows;
    for (const int row : OwnShared(fighter)) {
        const auto changes = rows.find(row);
        if (changes == rows.end()) continue;
        PaintRow(ctx, base, to, shared, row - kFirstShared, &changes->second);
        own.rows[row] = to++;
    }
    REXLOG_INFO("[projectiles] player {}: {} shared effects in colours of his own", player + 1, own.rows.size());
}

void PrepareProjectiles(PPCContext& ctx, uint8_t* base, int player, int fighter, const Swaps& swaps)
{
    const int room = OwnShared(fighter).empty() ? kSwapRows : kSwapRows - kOwnRows;
    Ready& ready = g_ready[size_t(player)];
    ready = {fighter, {}};
    int used = 0;
    for (const auto& [thrown, which] : swaps.looks) {
        const ProjectileLook& look = ProjectileLooks()[size_t(which)];
        // As it is anyway, so the new moves can still make lightning or fire of it.
        if (AllThrown()[size_t(thrown)].looks == which && !swaps.colours.contains(SwapRow(thrown, which)) && SizeOf(swaps.sizes, thrown, which) == 100) continue;
        const int needs = look.to_rows - look.rows + 1;
        if (used + needs > room) {
            REXLOG_WARN("[projectiles] no room left for {} as {}", AllThrown()[size_t(thrown)].name, look.FullName());
            continue;
        }
        if (!HavePictures(base, look.file)) {
            REXLOG_WARN("[projectiles] no pictures for {}", look.FullName());
            continue;
        }
        const int first = kFreeRows + kFreeForPlayer * player + used - look.rows;  // where its row 0 would be
        used += needs;
        const bool shared = look.row >= kFirstShared;
        const auto file = shared ? ReadGameFile("Colors/default.bin") : ColoursOf(look.fighter);
        const int from = shared ? look.row : 19;  // 19 to 21 are a fighter's projectiles
        const auto changes = swaps.colours.find(SwapRow(thrown, which));
        std::map<int, Colour> painted = look.blue ? InBlue(look) : std::map<int, Colour>{};
        if (changes != swaps.colours.end())
            for (const auto& [number, colour] : changes->second) painted[number] = colour;
        for (int i = look.rows; i <= look.to_rows; ++i)
            PaintRow(ctx, base, first + i, file, from + i - (shared ? kFirstShared : 0), from + i == look.row ? &painted : nullptr);
        ready.swaps.push_back({&AllThrown()[size_t(thrown)], &look, first, SizeOf(swaps.sizes, thrown, which), TurnedPictures(base, thrown, which)});
        REXLOG_INFO("[projectiles] player {}: {} looks like {}, {}%{}", player + 1, AllThrown()[size_t(thrown)].name, look.FullName(),
                    ready.swaps.back().size, ready.swaps.back().turn ? ", turned" : "");
    }
    // The Messatsu-Gouhadou as one of the other three throws it. Its pictures are in Akuma's file and its colours are his.
    static const Thrown kGouhadou{14, "SUPER HADOKEN", 5, {0x6B}};
    const ProjectileLook& akumas = ProjectileLooks()[size_t(kGouhadou.looks)];
    const int needs = akumas.to_rows - akumas.rows + 1;
    if ((fighter != 2 && fighter != 11 && fighter != 12) || used + needs > room || !HavePictures(base, akumas.file)) return;
    const int first = kFreeRows + kFreeForPlayer * player + used - akumas.rows;
    const auto file = ColoursOf(akumas.fighter);
    for (int i = akumas.rows; i <= akumas.to_rows; ++i) PaintRow(ctx, base, first + i, file, 19 + i, nullptr);
    ready.swaps.push_back({&kGouhadou, &akumas, first, 100, nullptr});
}

}  // namespace sf3tsoereborn::colours

// Draws an object of the fight: 2 when it did.
REX_HOOK_RAW(sub_822EF440)
{
    using namespace sf3tsoereborn::colours;
    const uint32_t object = ctx.r3.u32;
    KeepBelt(base);
    if (constexpr uint32_t kFirstFighter = 0x82F073C0; object == kFirstFighter && Half(base, kFrames) % 64 == 0) SeeLateColours(base);
    if (DrewFighter(ctx, base, object)) return;
    auto as = Half(base, object + kType) == kProjectile ? DrawnAs(base, object) : std::nullopt;
    if (!as && Half(base, object + kType) == kProjectile) as = DrawnLively(base, object);
    if (!as && Half(base, object + kType) == kProjectile) as = DrawnNew(base, object);
    if (!as) as = DrawnInOwnRow(base, object);
    if (!as) return __imp__sub_822EF440(ctx, base);

    // The pictures, for as long as this takes
    const uint32_t loaded = kLoaded + kLoadedSize * uint32_t(as->file);
    std::array<uint8_t, kLoadedSize> as_it_was;
    std::copy_n(base + loaded, kLoadedSize, as_it_was.begin());
    const bool lent = as->turn || !base[loaded];
    if (as->turn) {
        PutWord(base, loaded + 4, as->turn->squares);
        PutWord(base, loaded + 8, as->turn->pictures);
        base[loaded] = 1;
    } else if (lent) {
        const uint32_t at = g_pictures.at(as->file);
        PutWord(base, loaded + 4, at + Word(base, kFiles + kFileSize * uint32_t(as->file) + 12));
        PutWord(base, loaded + 8, at);
        base[loaded] = 1;
    }
    const uint16_t picture = Half(base, object + kPicture), row = Half(base, object + kRow), flash = Half(base, object + kFlashRow),
                   other = Half(base, object + kOtherRow), own_row = Half(base, object + kOwnRow);
    constexpr uint16_t kRowBits = 0x1FF;
    const uint16_t ours = uint16_t((row & ~kRowBits) | as->row);
    PutHalf(base, object + kPicture, as->picture);
    PutHalf(base, object + kRow, ours);
    PutHalf(base, object + kFlashRow, 0);
    PutHalf(base, object + kOtherRow, 0);
    // The game's own way to draw something smaller. It shrinks towards the point that the projectile is at, which is in the middle of
    // these pictures.
    constexpr uint32_t kChanged[] = {kSized, kWide, kHigh};
    std::array<uint16_t, std::size(kChanged)> before;
    for (size_t i = 0; i < before.size(); ++i) before[i] = Half(base, object + kChanged[i]);
    if (as->size != 100) {
        const bool sized = Half(base, object + kSized) != 0;
        for (const uint32_t at : {kWide, kHigh}) {
            const int now = sized ? int16_t(Half(base, object + at)) + 1 : kWhole;
            PutHalf(base, object + at, uint32_t(std::max(now * as->size / 100 - 1, 0)));
        }
        PutHalf(base, object + kSized, 1);
    }
    __imp__sub_822EF440(ctx, base);
    for (size_t i = 0; i < before.size(); ++i) PutHalf(base, object + kChanged[i], before[i]);
    // All as if the game had drawn its own, also what drawing leaves behind.
    PutHalf(base, object + kPicture, picture);
    PutHalf(base, object + kRow, row);
    PutHalf(base, object + kFlashRow, flash);
    PutHalf(base, object + kOtherRow, other);
    const uint16_t leaves = flash ? flash : other ? other : row;
    const bool drawn = Half(base, object + kOwnRow) == as->row && Half(base, object + kGroupRow) == as->row;
    PutHalf(base, object + kGroupRow, drawn ? leaves & kRowBits : leaves);
    PutHalf(base, object + kOwnRow, drawn ? leaves & kRowBits : own_row);
    if (lent) std::ranges::copy(as_it_was, base + loaded);
}

#endif
