// The game has its own Dip Switches screen (Help & Options, Settings, Dip Switches). It saves with the player's other
// options, and offline Versus uses what was chosen there. All we do here is open its locked pages and write to the log
// which rules a fight used.

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <cstring>

#include <rex/hook.h>
#include <rex/logging.h>

#include "rules/match_rules.h"

// 0x822D7408 gives the highest page of switches the player has open, counting from 0. The game opens pages 7 to 10 as you
// play (or with the add-on). It's asked in three places: the screen (0x822915F8), match setup, which puts the switches on
// locked pages back to normal (0x82306878), and the arcade menu (0x822B0CC0). All three have to agree, so it's answered
// here and not in the screen alone.
REX_HOOK_RAW(sub_822D7408)
{
    constexpr uint64_t kLastPage = 9;
    ctx.r3.u64 = kLastPage;
}

// 0x822D4188 turns a 72-byte rule set (r3) into what a fight uses. Every fight goes through it. Nothing is changed.
REX_EXTERN(__imp__sub_822D4188);

REX_HOOK_RAW(sub_822D4188)
{
    constexpr uint32_t kMode = 0x83435412;  // 0 arcade, 1 versus, 2 online, 3 training, 4 parry training, 5 replay

    using namespace sf3tsoereborn::rules;
    RuleBytes set;
    std::memcpy(set.data(), base + ctx.r3.u32, set.size());
    const std::string changed = ToText(set);
    REXLOG_INFO("[rules] fight in mode {}, set {:08X}, changed switches: {}", base[kMode], ctx.r3.u32,
                changed.empty() ? "none" : changed);
    __imp__sub_822D4188(ctx, base);
}

#endif
