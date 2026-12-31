// Button release input (button_release.h) in the running game. Each player on this PC has his own; online it goes along with his buttons.

#include "moves/button_release_hook.h"

#include <array>
#include <atomic>

#include <rex/hook.h>
#include <rex/logging.h>

#include "demo/demo.h"
#include "menu/pad_players.h"
#include "moves/button_release.h"

#ifdef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

void sf3tsoereborn::moves::KeepReleaseInput(const unsigned char*) {}

#else

namespace {

using namespace sf3tsoereborn;

constexpr uint32_t kMode = 0x83435412, kFighters = 0x82F073C0, kFighterSize = 0x474;
constexpr uint32_t kPlayed = 0x03, kKind = 0x06, kPlayer = 0x08, kOfPlayer = 0x396;  // of a fighter, the last of anything else in a fight
constexpr uint8_t kOnline = 2;

std::atomic<bool> g_ours = false;                  // releases off, of the player on this PC in an online match
std::array<std::atomic<bool>, 2> g_online{};       // the same of both, as the frame that's being played has it

// Whether the releases of this side don't count. Never for the computer's fighter: it has no buttons to let go.
bool Off(const uint8_t* base, int side)
{
    if (!base[kFighters + kFighterSize * uint32_t(side) + kPlayed]) return false;
    if (base[kMode] == kOnline) return g_online[size_t(side)];  // before anything that only this PC knows
    if (demo::On()) return false;
    if (moves::PlaysRecording(base, side)) return moves::OffInRecording(base, side);
    return !menu::ReleaseInput(moves::UserOf(base, side));
}

uint32_t Half(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 8 | base[at + 1]; }

}  // namespace

void sf3tsoereborn::moves::KeepReleaseInput(const unsigned char* base)
{
    const bool off = !menu::ReleaseInput(OwnUser(base));
    if (g_ours.exchange(off) != off)
        REXLOG_INFO("[moves] online, letting go of a button {} as pressing it from now on", off ? "doesn't count" : "counts");
}

// (two words): what this player holds goes in as the first, and what both held in the frame to be played comes out. Also for each frame that's
// played again. No: there's nothing for this frame yet, and the game goes by the last ones.
REX_EXTERN(__imp__sub_82215DE0);

REX_HOOK_RAW(sub_82215DE0)
{
    const uint32_t words = ctx.r3.u32;
    moves::MarkInput(base, words, g_ours);
    __imp__sub_82215DE0(ctx, base);
    for (uint32_t side = 0; side < 2; ++side) {
        const bool off = moves::TakeMark(base, words + 4 * side);
        if (ctx.r3.u32) g_online[side] = off;
    }
}

// What a player's buttons are to his fighter in this frame. The fighter is the one at kReader.
REX_EXTERN(__imp__sub_8233DF58);

REX_HOOK_RAW(sub_8233DF58)
{
    constexpr uint32_t kReader = 0x834366F8;
    __imp__sub_8233DF58(ctx, base);
    const uint32_t fighter = Half(base, kReader) << 16 | Half(base, kReader + 2);
    const int side = fighter == kFighters ? 0 : 1;
    if ((side == 0 || fighter == kFighters + kFighterSize) && Off(base, side)) moves::OnlyPresses(base, side);
}

// (fighter): whether the next hit of a target combo comes now. In some places a button that's let go is as good.
REX_EXTERN(__imp__sub_8235AC78);

REX_HOOK_RAW(sub_8235AC78)
{
    const int side = int(Half(base, ctx.r3.u32 + kPlayer) & 1);
    if (!Off(base, side)) return __imp__sub_8235AC78(ctx, base);
    const moves::NoReleases none(base, side);
    __imp__sub_8235AC78(ctx, base);
}

// (object): the buttons for "go on this way if one of these was pressed", one of the commands moves are written in. The same there.
REX_EXTERN(__imp__sub_822FB540);

REX_HOOK_RAW(sub_822FB540)
{
    const uint32_t object = ctx.r3.u32;
    const int side = int(Half(base, object + (Half(base, object + kKind) == 1 ? kPlayer : kOfPlayer)) & 1);
    if (!Off(base, side)) return __imp__sub_822FB540(ctx, base);
    const moves::NoReleases none(base, side);
    __imp__sub_822FB540(ctx, base);
}

// Puts down for a recording what the fight was made with.
REX_EXTERN(__imp__sub_822D6688);

REX_HOOK_RAW(sub_822D6688)
{
    const moves::MarkRecording mark(base, Off(base, 0), Off(base, 1));
    __imp__sub_822D6688(ctx, base);
}

#endif
