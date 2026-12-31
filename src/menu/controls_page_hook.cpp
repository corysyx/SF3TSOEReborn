#include "menu/controls_page_hook.h"

#include <string_view>
#include <utility>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "menu/pad_players.h"
#include "menu/tidy_screens.h"

namespace sf3tsoereborn::menu {
namespace {

std::filesystem::path g_settings;

}  // namespace

void SaveControlsPageIn(std::filesystem::path settings) { g_settings = std::move(settings); }

}  // namespace sf3tsoereborn::menu

#ifdef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

void sf3tsoereborn::menu::AddToControlsPage(const PPCContext&, uint8_t*) {}

#else

namespace {

using namespace sf3tsoereborn;

constexpr int kNoPage = -1;
thread_local int t_filling = kNoPage;  // whose page is being filled in

uint32_t Read(const uint8_t* base, uint32_t at)
{
    return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
}
void Write(uint8_t* base, uint32_t at, uint32_t value)
{
    for (int i = 0; i < 4; ++i) base[at + uint32_t(i)] = uint8_t(value >> (24 - 8 * i));
}

}  // namespace

// (values of the screen, their place, name, value, whether it's a clip)
REX_EXTERN(__imp__sub_824D4000);

void sf3tsoereborn::menu::AddToControlsPage(const PPCContext& asked, uint8_t* base)
{
    if (t_filling == kNoPage || std::string_view(reinterpret_cast<const char*>(base + asked.r5.u32)) != "controller") return;
    PPCContext call = asked;  // further down the stack, with room for a name and a value
    call.r1.u64 = (asked.r1.u32 - 0x200) & ~0xFu;
    const uint32_t name = call.r1.u32 + 0x80, value = call.r1.u32 + 0xC0;
    for (uint32_t i = 0; i <= kReleaseShown.size(); ++i) base[name + i] = i < kReleaseShown.size() ? uint8_t(kReleaseShown[i]) : 0;
    constexpr uint32_t kNumber = 3, kOne = 0x3FF00000;  // the kind, and the first half of 1.0 in eight bytes
    Write(base, value, 0);
    Write(base, value + 4, kNumber);
    Write(base, value + 8, ReleaseInput(t_filling) ? kOne : 0);
    Write(base, value + 12, 0);
    call.r5.u64 = name;
    call.r6.u64 = value;
    __imp__sub_824D4000(call, base);
}

// (page, controller): the page asked for that controller's buttons. They go to it one by one, and at last the controller's number.
REX_EXTERN(__imp__sub_82264960);

REX_HOOK_RAW(sub_82264960)
{
    t_filling = int(ctx.r4.u32);
    __imp__sub_82264960(ctx, base);
    t_filling = kNoPage;
}

// (page, message, ...): what the page tells the game, from the main menu, the pause menu and the fighter select alike.
REX_EXTERN(__imp__sub_822646A0);

REX_HOOK_RAW(sub_822646A0)
{
    const std::string_view message(reinterpret_cast<const char*>(base + ctx.r4.u32));
    if (message != menu::kReleaseOn && message != menu::kReleaseOff) return __imp__sub_822646A0(ctx, base);
    const int player = int(Read(base, Read(base, ctx.r3.u32 + 8) + 0x24));  // the game saves the buttons for the same one
    const bool on = message == menu::kReleaseOn;
    if (player < 0 || player >= menu::kPlayers || menu::ReleaseInput(player) == on) return;
    menu::SetReleaseInput(player, on);
    if (!menu::g_settings.empty()) rex::cvar::SaveConfigSubset(menu::g_settings, menu::PadCvars());
    REXLOG_INFO("[pads] Player {}: letting go of a button {} as pressing it, from the game's CONTROLS page", player + 1, on ? "counts" : "doesn't count");
}

#endif
