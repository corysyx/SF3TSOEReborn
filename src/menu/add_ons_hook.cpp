// Add-ons (DLC). The game itself knows the colour packs, the match packs, Gill and the dip switches; what's here keeps it from stopping
// while it opens them. On the console opening one took a while. Here it takes no time, and two mistakes of the game show:
//   It looks for add-ons again when somebody signs in, by pressing Start, and first throws away the ones that it has, while other threads
//   are still reading from them.
//   Each add-on is opened by a thread of its own, which goes through the list of all of them while that is still growing.

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <chrono>
#include <cstdint>
#include <string>
#include <thread>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>

namespace {

// Of the manager
constexpr uint32_t kManager = 0x83358A04;  // where its address is
constexpr uint32_t kListed = 0x04;         // 1 when the list is complete
constexpr uint32_t kFirst = 0x10, kEnd = 0x14;
// Of an add-on
constexpr uint32_t kName = 0x18, kOpen = 0x28;

uint32_t Word(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3]; }
// Not base + at: on Windows the last part of the game's memory lies a little further on.
uint32_t Read(uint8_t* base, uint32_t at) { return Word(rex::memory::GuestPtr<uint8_t*>(base, at), 0); }

}  // namespace

// (manager): starts to look for add-ons, after closing those that there are
REX_EXTERN(__imp__sub_824B8058);

REX_HOOK_RAW(sub_824B8058)
{
    const uint32_t manager = ctx.r3.u32, first = Read(base, manager + kFirst), end = Read(base, manager + kEnd);
    if (first != end) {  // nobody installs one while the game runs
        REXLOG_INFO("[add-ons] asked to look again; the {} that are open stay", (end - first) / 4);
        ctx.r3.u64 = 0;
        return;
    }
    __imp__sub_824B8058(ctx, base);
}

// (add-on): the thread that opens one
REX_EXTERN(__imp__sub_824B8638);

REX_HOOK_RAW(sub_824B8638)
{
    using namespace std::chrono_literals;
    const uint32_t add_on = ctx.r3.u32;
    const auto started = std::chrono::steady_clock::now();
    bool listed = false;
    while (!listed && std::chrono::steady_clock::now() - started < 10s) {
        const uint32_t manager = Read(base, kManager);
        listed = manager && Read(base, manager + kListed) == 1;
        if (!listed) std::this_thread::sleep_for(2ms);
    }
    std::string name;
    if (const uint32_t at = Read(base, add_on + kName))
        for (uint32_t i = 0; i < 128; ++i) {
            const char c = char(*rex::memory::GuestPtr<uint8_t*>(base, at + i));
            if (!c) break;
            name += c >= ' ' && c <= '~' ? c : '?';
        }
    if (!listed) REXLOG_WARN("[add-ons] the list isn't complete after 10 seconds; opening {} anyway", name);
    __imp__sub_824B8638(ctx, base);
    REXLOG_INFO("[add-ons] {}: {}", name, Read(base, add_on + kOpen) ? "open" : "couldn't be opened");
}

#endif
