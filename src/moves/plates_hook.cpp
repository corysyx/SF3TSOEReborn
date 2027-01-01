// Choosing a version of the fighter (Move Edit) where a Super Art is picked, on the same plates (plates.h). The game's own steps carry on as they are: its
// arrows, its plates that go round, its timer and its way of saying that a player is done. Only what the plates say is ours, and what
// a button does there. With "All Super Arts" the game leaves that screen out; for a fighter with versions of his own it's shown again.
// Left out, the game counts a player as done from his fighter's pick: that waits here for his colour menu (pick_look_hook.cpp).

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include "moves/plates.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>

#include "colours/colour_screen.h"
#include "colours/pick_look.h"
#include "demo/demo.h"
#include "moves/move_screen.h"
#include "moves/new_moves_hook.h"

REX_EXTERN(sub_822D3CF8);           // "All Super Arts available" (rules_hook.cpp)
REX_EXTERN(sub_822D3D40);           // "Super Arts" are off
REX_EXTERN(__imp__sub_822DC0F0);    // the plates, one frame of each player
REX_EXTERN(__imp__sub_822DC670);    // starts picking
REX_EXTERN(__imp__sub_822DDF18);    // (player, buttons just pressed) one frame of picking a Super Art
REX_EXTERN(__imp__sub_8236C040);    // (object) one frame of a name on a plate
REX_EXTERN(__imp__sub_821FDC60);    // (object, picture) adds a sharp picture to what's drawn this frame

namespace {

using namespace sf3tsoereborn::moves;

// Of picking, two bytes or one for each player
constexpr uint32_t kFighterOf = 0x83430FBC, kRowOf = 0x834357FC, kLastArtOf = 0x8343544C, kArtOf = 0x82F0153C, kDoneOf = 0x834361C0,
                   kStillOf = 0x8343655A, kWaitOf = 0x83436508, kTurningOf = 0x834350C2, kMovingOf = 0x83435878, kPlayerNow = 0x83430F58,
                   kPlatesPlayer = 0x83435115, kTimeIsUp = 0x83431011, kPlayed = 0x8343594E;
constexpr uint32_t kUpOrDown = 3, kSideways = 4, kAnyAttack = 0xFF0, kStart = 0x4000, kLightPunch = 0x10;

// Sharp pictures: how many this frame, whose each is, and each one's corners, part of the sheet and colour
constexpr uint32_t kSharp = 0x82EFC698, kSharpOwners = kSharp + 4, kSharpFirst = kSharp + 0x404, kSharpSize = 0x38, kMostSharp = 230;
constexpr uint32_t kLeft = 0x00, kTop = 0x04, kRight = 0x0C, kBottom = 0x10, kPartLeft = 0x18, kPartTop = 0x1C, kPartRight = 0x20, kPartBottom = 0x24;
constexpr uint32_t kNames = 0x82E59D40, kNameSize = 0x8C;  // the names: +0x44 where in the sheet, +0x54 what's copied for drawing
constexpr float kUnitWide = 0.300030023f, kUnitHigh = 0.311138779f;  // the game's 384 x 224 for a dot of 1280 x 720, as it does it
constexpr float kPlateMiddle = -2, kPlateHeight = 15.5f;             // of an object that's on a plate

uint32_t Half(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 8 | base[at + 1]; }
uint32_t Word(const uint8_t* base, uint32_t at) { return Half(base, at) << 16 | Half(base, at + 2); }
void PutHalf(uint8_t* base, uint32_t at, uint32_t value) { base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value); }
void PutWord(uint8_t* base, uint32_t at, uint32_t value) { PutHalf(base, at, value >> 16), PutHalf(base, at + 2, value); }
float Real(const uint8_t* base, uint32_t at)
{
    const uint32_t word = Word(base, at);
    float value;
    std::memcpy(&value, &word, 4);
    return value;
}
void PutReal(uint8_t* base, uint32_t at, float value)
{
    uint32_t word;
    std::memcpy(&word, &value, 4);
    PutWord(base, at, word);
}

// The lettering is the English one; the Japanese game has another.
bool InEnglish(const uint8_t* base) { return Word(base, 0x82E2F4A4) != 5; }

std::vector<Plate> PlatesFor(const uint8_t* base, uint32_t player)
{
    if (sf3tsoereborn::demo::Plays(base) || !InEnglish(base) || !base[kPlayed] || !NewMovesAllowed(base)) return {};  // kPlayed: not a demonstration
    return PlatesOf(CustomsOf(base, int(player), base[kFighterOf + player]));
}

bool t_asked_by_plates = false;
LastPicks g_last;  // only the game's own thread uses it, and every PC in an online match goes through the same picking

bool NoArtToPick(PPCContext& ctx, uint8_t* base)
{
    PPCContext call = ctx;
    sub_822D3CF8(call, base);
    const bool all = int16_t(call.r3.u32) != 0;
    call = ctx;
    sub_822D3D40(call, base);
    return all || int16_t(call.r3.u32) != 0;
}

bool PlatesAreStill(const uint8_t* base, uint32_t player)
{
    const uint32_t moving = kMovingOf + 3 * player;
    return !base[kWaitOf + player] && !base[kTurningOf + player] && !base[moving] && !base[moving + 1] && !base[moving + 2];
}

// Before the first button: what it starts with.
Choosing Start(const uint8_t* base, uint32_t player)
{
    const int art = std::min(int(Half(base, kRowOf + 2 * player) & 3), 2);
    return {art, art, 0};
}

}  // namespace

sf3tsoereborn::moves::Custom sf3tsoereborn::moves::ChosenBy(const uint8_t* base, int player)
{
    if (demo::Plays(base)) return demo::CustomOf(player);
    // Nobody chose for the computer's fighter, or in a fight without that screen: the original. But versus, online and in training a fight
    // without picking is a rematch, with what was picked before.
    constexpr uint32_t kMode = 0x83435412;
    constexpr uint8_t kVersus = 1, kTraining = 3;  // online is 2
    const uint8_t kept = base[kLastArtOf + uint32_t(player)], mode = base[kMode];
    const int fighter = base[kFighterOf + uint32_t(player)];
    const bool rematches = base[kPlayed] && mode >= kVersus && mode <= kTraining;
    const int custom = HasChoice(kept) ? ChoiceOf(kept) : rematches ? g_last.Of(player, fighter) : 0;
    if (custom < 1 || custom > kSlots) return {};
    return CustomsOf(base, player, fighter)[size_t(custom - 1)];
}

void sf3tsoereborn::moves::PicksAgain(int player) { g_last.Forget(player); }

bool sf3tsoereborn::moves::PlatesAsk() { return t_asked_by_plates; }

REX_HOOK_RAW(sub_822DC0F0)
{
    const uint32_t player = base[kPlatesPlayer];
    t_asked_by_plates = player < 2 && !PlatesFor(base, player).empty();
    // With no Super Art to pick (all of them, none, or Gill) the game goes by the fighter's pick alone: 40 frames later the player is done
    // (0x822DC2A8), colour menu or not, and in training the controller goes to the other side at once, so that one stick moved the menu and
    // the other side's cursor, and one button took the look and picked the other fighter. Both wait until his look is taken.
    constexpr uint32_t kPlatesStepOf = 0x83436521, kPlatesPartOf = 0x83436523;
    const bool waits = player < 2 && base[kPlatesStepOf + 4 * player] == 1 && base[kPlatesPartOf + 4 * player] == 0 &&
                       sf3tsoereborn::colours::LookIsToCome(base, player) && (base[kFighterOf + player] == 0 || NoArtToPick(ctx, base));
    if (!waits) __imp__sub_822DC0F0(ctx, base);
    t_asked_by_plates = false;
}

// It takes the last Super Art from where our choice is as well.
REX_HOOK_RAW(sub_822DC670)
{
    const uint32_t player = Half(base, kPlayerNow);
    __imp__sub_822DC670(ctx, base);
    if (player > 1 || !HasChoice(base[kLastArtOf + player]) || base[kArtOf + player] != base[kLastArtOf + player]) return;
    const int art = ArtOf(base[kLastArtOf + player]);
    base[kArtOf + player] = uint8_t(art);
    PutHalf(base, kRowOf + 2 * player, uint32_t(art));
}

REX_HOOK_RAW(sub_822DDF18)
{
    const uint32_t player = ctx.r3.u32 & 0xFFFF, kept_at = kRowOf + 2 * player;
    const auto plates = player < 2 ? PlatesFor(base, player) : std::vector<Plate>{};
    if (plates.empty()) return __imp__sub_822DDF18(ctx, base);

    if (!IsOurs(uint16_t(Half(base, kept_at)))) {
        if (!NoArtToPick(ctx, base)) {
            // First the game's own, and once that's picked the same plates again for ours.
            __imp__sub_822DDF18(ctx, base);
            if (!Half(base, kDoneOf + 2 * player)) return;
            PutHalf(base, kDoneOf + 2 * player, 0);
            base[kStillOf + player] = 0;
            PutHalf(base, kept_at, Keep(Start(base, player)));
            return;
        }
        PutHalf(base, kept_at, Keep(Start(base, player)));
    }

    Choosing now = Kept(uint16_t(Half(base, kept_at)));
    const uint32_t buttons = ctx.r4.u32 & 0xFFFF;
    bool ready = base[kTimeIsUp] != 0;
    if (PlatesAreStill(base, player)) {
        ready |= (buttons & (kStart | kAnyAttack)) != 0;
    }
    // Sideways, which does nothing here, keeps it from looking at the stick once more.
    ctx.r4.u64 = ready ? kLightPunch | kSideways : buttons & kUpOrDown;
    PutHalf(base, kept_at, uint32_t(now.row));
    __imp__sub_822DDF18(ctx, base);
    Moved(now, int(Half(base, kept_at) % 3), int(plates.size()));
    PutHalf(base, kept_at, Keep(now));
    if (!Half(base, kDoneOf + 2 * player)) return;
    base[kArtOf + player] = uint8_t(now.art);
    const Plate& chosen = plates[size_t(now.plate) % plates.size()];
    base[kLastArtOf + player] = KeepChoice(now.art, chosen.custom);
    g_last.Picked(int(player), base[kFighterOf + player], chosen.custom);
    REXLOG_INFO("[moves] player {} chose version {} of fighter {}", player + 1, chosen.custom, base[kFighterOf + player]);
}

// The name on a plate. The game puts it where it belongs, and ours take its place, letter by letter from the game's own names.
REX_HOOK_RAW(sub_8236C040)
{
    constexpr uint32_t kPlayer = 0x396, kPlace = 0x398;  // which of the three plates
    const uint32_t object = ctx.r3.u32, player = Half(base, object + kPlayer), place = Half(base, object + kPlace), before = Word(base, kSharp);
    __imp__sub_8236C040(ctx, base);
    const uint32_t after = Word(base, kSharp);
    if (player > 1 || place > 2 || after != before + 1 || Word(base, kSharpOwners + 4 * before) != object) return;
    const auto plates = PlatesFor(base, player);
    if (plates.empty()) return;
    const uint16_t kept = uint16_t(Half(base, kRowOf + 2 * player));
    if (!IsOurs(kept) && !NoArtToPick(ctx, base)) return;
    const Choosing now = IsOurs(kept) ? Kept(kept) : Start(base, player);
    const auto own = sf3tsoereborn::colours::OwnPlayer(base);

    PutWord(base, kSharp, before);
    // Online the other player's choice stays a secret.
    const std::string name_on_it = own && *own != player ? "CHOOSING" : plates[size_t(PlateAt(now, int(place), int(plates.size())))].name;
    for (const Piece& piece : Words(name_on_it)) {
        const uint32_t at = Word(base, kSharp);
        if (at >= kMostSharp) return;
        // A name that's in the same sheet: Akuma's for the first, Ryu's for the second. The second player has his own, turned the other way.
        const uint32_t name = kNames + kNameSize * ((piece.sheet ? 6 : 42) + 60 * player);
        const float x = float(int(Word(base, name + 0x44))), y = float(int(Word(base, name + 0x48))), wide = float(int(Word(base, name + 0x4C))), high = float(int(Word(base, name + 0x50)));
        if (wide <= 0 || high <= 0) return;
        ctx.r3.u64 = object, ctx.r4.u64 = name;
        __imp__sub_821FDC60(ctx, base);
        const uint32_t drawn = kSharpFirst + kSharpSize * at;
        const float left = Real(base, name + 0x54 + kPartLeft), top = Real(base, name + 0x54 + kPartTop);
        const float dot_wide = (Real(base, name + 0x54 + kPartRight) - left) / wide, dot_high = (Real(base, name + 0x54 + kPartBottom) - top) / high;
        PutReal(base, drawn + kPartLeft, left + (float(piece.x) - x) * dot_wide);
        PutReal(base, drawn + kPartRight, left + (float(piece.x + piece.wide) - x) * dot_wide);
        PutReal(base, drawn + kPartTop, top + (float(piece.y) - y) * dot_high);
        PutReal(base, drawn + kPartBottom, top + (float(piece.y + piece.high) - y) * dot_high);
        PutReal(base, drawn + kLeft, kPlateMiddle + piece.left * kUnitWide);
        PutReal(base, drawn + kRight, kPlateMiddle + (piece.left + float(piece.wide) * piece.size_wide) * kUnitWide);
        PutReal(base, drawn + kTop, kPlateHeight - piece.top * kUnitHigh);
        PutReal(base, drawn + kBottom, kPlateHeight - (piece.top + float(piece.high) * piece.size_high) * kUnitHigh);
    }
}

#endif
