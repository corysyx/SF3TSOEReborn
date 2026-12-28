// The game has its own Dip Switches screen (Help & Options, Settings, Dip Switches). It saves with the player's other
// options, and offline Versus uses what was chosen there. This opens its locked pages, gives online fights the rules both
// players have, and writes to the log which rules a fight used.

#include "rules/rules_hook.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <mutex>
#include <string>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>

namespace sf3tsoereborn::rules {
namespace {

std::mutex g_mutex;
std::optional<RuleBytes> g_online;

std::optional<RuleBytes> OnlineRules()
{
    const std::lock_guard lock(g_mutex);
    return g_online;
}

}  // namespace

void SetOnlineRules(const std::optional<RuleBytes>& rules)
{
    const std::lock_guard lock(g_mutex);
    g_online = rules;
}

}  // namespace sf3tsoereborn::rules

#ifdef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

std::optional<sf3tsoereborn::rules::RuleBytes> sf3tsoereborn::rules::SavedRules(const PPCContext&, uint8_t*)
{
    return std::nullopt;
}

std::u16string sf3tsoereborn::rules::SwitchText(const uint8_t*, uint32_t)
{
    return {};
}

#else

namespace {

constexpr uint32_t kMode = 0x83435412;  // 0 arcade, 1 versus, 2 online, 3 training, 4 parry training, 5 replay
constexpr uint8_t kOnline = 2;

}  // namespace

std::u16string sf3tsoereborn::rules::SwitchText(const uint8_t* base, uint32_t number)
{
    constexpr uint32_t kTexts = 0x82E3E870, kLanguage = 0x82E2F4A4;  // one table for each language
    constexpr uint32_t kEntry = 28;  // a wide string: text or its address, then length at 16 and room at 20
    const auto read = [base](uint32_t at) {
        return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    };
    const uint32_t language = read(kLanguage);
    const uint32_t table = language < 6 ? read(kTexts + 4 * language) : 0;
    if (!table || number >= 500) return {};
    const uint32_t entry = table + kEntry * number;
    const uint32_t length = std::min(read(entry + 16), 200u), text = read(entry + 20) < 8 ? entry : read(entry);
    std::u16string out;
    for (uint32_t i = 0; i < length; ++i) out += char16_t(base[text + 2 * i] << 8 | base[text + 2 * i + 1]);
    return out;
}

REX_EXTERN(sub_8222A5F8);  // the list of signed-in players
REX_EXTERN(sub_8222B5B0);  // (list, player number): that player's saved data, or 0

// The same steps as the screen itself, 0x82291604 to 0x82291614 and 0x82291A38.
std::optional<sf3tsoereborn::rules::RuleBytes> sf3tsoereborn::rules::SavedRules(const PPCContext& ctx, uint8_t* base)
{
    constexpr uint32_t kGame = 0x82F043DC, kSwitches = 0xD0C4;
    constexpr size_t kUsed = 70;  // the last two bytes are the game's own sum, which nothing here uses
    const auto read = [base](uint32_t at) {
        return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    };
    const uint32_t game = read(kGame);
    if (!game) return std::nullopt;

    PPCContext call = ctx;  // a copy, further down the stack, so that the game's own call carries on untouched
    call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
    sub_8222A5F8(call, base);
    if (!call.r3.u32) return std::nullopt;
    call.r4.u64 = read(game + 0x44);
    sub_8222B5B0(call, base);
    if (!call.r3.u32) return std::nullopt;

    RuleBytes saved = DefaultRules();
    std::memcpy(saved.data(), base + call.r3.u32 + kSwitches, kUsed);
    if (!IsValid(saved)) {
        REXLOG_WARN("[rules] the saved dip switches aren't valid; using the arcade rules");
        return std::nullopt;
    }
    return saved;
}

// 0x822D7408 gives the highest page of switches the player has open, counting from 0. The game opens pages 7 to 10 as you
// play (or with the add-on). It's asked in three places: the screen (0x822915F8), match setup, which puts the switches on
// locked pages back to normal (0x82306878), and the arcade menu (0x822B0CC0). All three have to agree, so it's answered
// here and not in the screen alone.
REX_HOOK_RAW(sub_822D7408)
{
    constexpr uint64_t kLastPage = 9;
    ctx.r3.u64 = kLastPage;
}

// The character select screen asks about two switches itself, to decide whether to let players pick a Super Art: 0x822D3CF8,
// "All Super Arts available", and 0x822D3D40, "Super Arts" being off. For an online match the game always says no to both.
// The game sets the online mode (0x821F6180) before that screen, so the agreed rules can answer from there on.
REX_EXTERN(__imp__sub_822D3CF8);
REX_EXTERN(__imp__sub_822D3D40);

REX_HOOK_RAW(sub_822D3CF8)
{
    constexpr size_t kAllSuperArts = 63;
    const auto online = base[kMode] == kOnline ? sf3tsoereborn::rules::OnlineRules() : std::nullopt;
    if (!online) return __imp__sub_822D3CF8(ctx, base);
    ctx.r3.u64 = (*online)[kAllSuperArts];
}

REX_HOOK_RAW(sub_822D3D40)
{
    constexpr size_t kSuperArts = 35;
    const auto online = base[kMode] == kOnline ? sf3tsoereborn::rules::OnlineRules() : std::nullopt;
    if (!online) return __imp__sub_822D3D40(ctx, base);
    ctx.r3.u64 = (*online)[kSuperArts] == 0;
}

// The lobby shows both players a "Ruleset" line, which asks for the words of "%standard", "%proTournament" or "%marathon".
// 0x8228C6B0 answers: it looks the key up in the text table of the player's language and gives the movie the text. While a
// match with changed switches is open, those entries say what is changed, in the game's own words for each switch.
REX_EXTERN(__imp__sub_8228C6B0);

REX_HOOK_RAW(sub_8228C6B0)
{
    constexpr uint32_t kMenuTexts = 0x82E3E888;  // one table for each language
    constexpr uint32_t kLanguage = 0x82E2F4A4;
    constexpr uint32_t kNames = 0x82109CA0;  // 48 numbers in the switch table, in menu order
    constexpr uint32_t kKinds = 0x82109B88;  // 0: off, on. 1: 1 to 4. 2: 2 or 3
    constexpr uint32_t kOff = 55, kRulesets[] = {0x135, 0x139, 0x13A};
    constexpr uint32_t kEntry = 28;  // a wide string: text or its address, then length at 16 and room at 20
    constexpr size_t kMost = 90;     // the line makes its letters smaller to fit; more than this gets hard to read

    using namespace sf3tsoereborn::rules;
    const auto read = [base](uint32_t at) {
        return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    };
    const auto write = [base](uint32_t at, uint32_t value) {
        for (int i = 0; i < 4; ++i) base[at + i] = uint8_t(value >> (24 - 8 * i));
    };
    const auto online = OnlineRules();
    const uint32_t language = read(kLanguage);
    const uint32_t menu = language < 6 ? read(kMenuTexts + 4 * language) : 0;
    if (!online || Changed(*online).empty() || !menu) return __imp__sub_8228C6B0(ctx, base);

    const auto words = [base](uint32_t number) { return SwitchText(base, number); };
    const auto wide = [](std::string_view text) { return std::u16string(text.begin(), text.end()); };
    const std::u16string line = ToLobbyLine(
        *online, kMost,
        [&](size_t i) { return i < kGameSwitches ? words(read(kNames + 4 * uint32_t(i))) : wide(Switches()[i].name); },
        [&](size_t i, uint8_t value) {
            if (i >= kGameSwitches) return wide(ValueWords(Switches()[i], value));
            const uint32_t kind = read(kKinds + 4 * uint32_t(i));
            return kind == 0 ? words(kOff + value) : std::u16string(1, char16_t(u'0' + value + kind));
        });

    constexpr uint32_t kRoom = 512;  // letters
    static const uint32_t text = REX_KERNEL_MEMORY()->SystemHeapAlloc(2 * kRoom);
    if (!text) return __imp__sub_8228C6B0(ctx, base);
    const uint32_t length = std::min(uint32_t(line.size()), kRoom - 1);
    for (uint32_t i = 0; i <= length; ++i) {
        const char16_t c = i < length ? line[i] : u'\0';
        base[text + 2 * i] = uint8_t(c >> 8);
        base[text + 2 * i + 1] = uint8_t(c);
    }
    // The table is the game's own, so its entries go back as they were straight after.
    uint8_t own[std::size(kRulesets)][kEntry];
    for (size_t i = 0; i < std::size(kRulesets); ++i) {
        const uint32_t entry = menu + kEntry * kRulesets[i];
        std::memcpy(own[i], base + entry, kEntry);
        write(entry, text);
        write(entry + 16, length);
        write(entry + 20, kRoom - 1);
    }
    __imp__sub_8228C6B0(ctx, base);
    for (size_t i = 0; i < std::size(kRulesets); ++i) std::memcpy(base + menu + kEntry * kRulesets[i], own[i], kEntry);
}

// 0x822D4188 turns a 72-byte rule set (r3) into what a fight uses. Every fight goes through it. The game always fills the
// online set with the arcade rules, so there the agreed ones are put in while it reads them.
REX_EXTERN(__imp__sub_822D4188);

REX_HOOK_RAW(sub_822D4188)
{
    constexpr uint32_t kOnlineSet = 0x834403B0;

    using namespace sf3tsoereborn::rules;
    const uint32_t set = ctx.r3.u32;
    RuleBytes own = DefaultRules();
    std::memcpy(own.data(), base + set, kGameBytes);
    const auto online = set == kOnlineSet && base[kMode] == kOnline ? OnlineRules() : std::nullopt;
    const std::string changed = ToText(online ? *online : own);
    REXLOG_INFO("[rules] fight in mode {}, set {:08X}, changed switches: {}", base[kMode], set,
                changed.empty() ? "none" : changed);
    if (online) std::memcpy(base + set, online->data(), kGameBytes);
    __imp__sub_822D4188(ctx, base);
    if (online) std::memcpy(base + set, own.data(), kGameBytes);
}

// The other settings of a fight: rounds, timer, health and gauges, 0x208 bytes at r3. An online match sets mode 2 first
// (0x821F6180), then makes them from the ruleset picked in Create Match, and this copies them to where the fight reads them.
// The extra switches go in just before.
REX_EXTERN(__imp__sub_82306690);

REX_HOOK_RAW(sub_82306690)
{
    if (base[kMode] == kOnline) {
        if (const auto online = sf3tsoereborn::rules::OnlineRules())
            sf3tsoereborn::rules::ApplyExtras(*online, {base + ctx.r3.u32, 0x208});
    }
    __imp__sub_82306690(ctx, base);
}

#endif
