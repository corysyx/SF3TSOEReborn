#include "rules/rules_hook.h"

#include <cstring>
#include <mutex>
#include <string>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

REXCVAR_DEFINE_BOOL(match_rules_enabled, false, "Match Rules", "Use the match rules chosen in the F4 menu in offline fights");

REXCVAR_DEFINE_STRING(match_rules, "", "Match Rules",
                      "Match rules that differ from the arcade ones, as byte=value (docs/online/dip-switches.md)");

namespace sf3tsoereborn::rules {
namespace {

std::mutex g_mutex;
std::optional<RuleBytes> g_override;

std::optional<RuleBytes> CurrentOverride()
{
    const std::lock_guard lock(g_mutex);
    return g_override;
}

}  // namespace

void SetRulesOverride(std::optional<RuleBytes> r)
{
    if (r && !IsValid(*r)) {
        REXLOG_WARN("[rules] ignoring match rules that aren't valid");
        r.reset();
    }
    const std::lock_guard lock(g_mutex);
    g_override = r;
}

void LoadRulesFromSettings()
{
    if (!REXCVAR_GET(match_rules_enabled)) {
        SetRulesOverride(std::nullopt);
        return;
    }
    const std::string text = REXCVAR_GET(match_rules);
    const auto chosen = FromText(text);
    if (!chosen)
        REXLOG_WARN("[rules] can't read match_rules \"{}\"; using the game's own rules", text);
    SetRulesOverride(chosen);
}

}  // namespace sf3tsoereborn::rules

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

// 0x822D4188 turns a 72-byte rule set (r3) into what a fight uses. Every fight goes through it, whichever set the game
// picked. The chosen rules are swapped in only while it reads them, so the game's own copy, which it saves and shows in
// its menus, never changes.
REX_EXTERN(__imp__sub_822D4188);

REX_HOOK_RAW(sub_822D4188)
{
    constexpr uint32_t kOnlineSet = 0x834403B0;
    constexpr uint32_t kReplaySet = 0x834403F8;
    constexpr uint32_t kMode = 0x83435412;  // 0 arcade, 1 versus, 2 online, 3 training, 4 parry training, 5 replay
    constexpr uint8_t kOnline = 2, kReplay = 5;

    using namespace sf3tsoereborn::rules;
    const uint32_t set = ctx.r3.u32;
    const uint8_t mode = base[kMode];
    const auto chosen = CurrentOverride();
    const bool own_rules_only = set == kOnlineSet || set == kReplaySet || mode == kOnline || mode == kReplay;
    if (!chosen || own_rules_only) {
        REXLOG_INFO("[rules] fight in mode {}: the game's own rules (set {:08X})", mode, set);
        __imp__sub_822D4188(ctx, base);
        return;
    }

    REXLOG_INFO("[rules] fight in mode {}: chosen rules \"{}\" (set {:08X})", mode, ToText(*chosen), set);
    RuleBytes own;
    std::memcpy(own.data(), base + set, own.size());
    std::memcpy(base + set, chosen->data(), chosen->size());
    __imp__sub_822D4188(ctx, base);
    std::memcpy(base + set, own.data(), own.size());
}

#endif
