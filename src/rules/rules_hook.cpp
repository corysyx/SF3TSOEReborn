// The game has its own Dip Switches screen (Help & Options, Settings, Dip Switches). It saves with the player's other
// options, and offline Versus uses what was chosen there. This opens its locked pages, gives online fights the rules both
// players have, and writes to the log which rules a fight used.

#include "rules/rules_hook.h"

#include "demo/demo.h"
#include "lobby/lobby_rules.h"
#include "moves/button_release_hook.h"
#include "moves/new_moves_hook.h"
#include "rules/custom_combo.h"
#include "rules/full_gauge.h"
#include "rules/gauge_numbers.h"
#include "rules/resurrection.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>

#include <rex/filesystem.h>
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

std::filesystem::path ExtrasPath() { return rex::filesystem::GetExecutableFolder() / "data" / "dip-switches.txt"; }

// Our extra switches as this player saved them. Read once, then kept.
std::optional<RuleBytes> g_extras;

RuleBytes SavedExtras()
{
    const std::lock_guard lock(g_mutex);
    if (!g_extras) {
        std::ifstream in(ExtrasPath());
        std::string text;
        std::getline(in, text);
        while (!text.empty() && (text.back() == '\r' || text.back() == ' ')) text.pop_back();
        const auto read = FromText(text);
        if (!read) REXLOG_WARN("[rules] data/dip-switches.txt has a mistake; the extra switches are at their defaults");
        g_extras = ExtraPart(read.value_or(DefaultRules()));
    }
    return *g_extras;
}

void SaveExtras(const RuleBytes& rules)
{
    const RuleBytes extras = ExtraPart(rules);
    if (extras == SavedExtras()) return;
    const std::lock_guard lock(g_mutex);
    g_extras = extras;
    std::error_code error;
    std::filesystem::create_directories(ExtrasPath().parent_path(), error);
    std::ofstream out(ExtrasPath(), std::ios::trunc);
    out << ToText(extras) << '\n';
    out.flush();
    if (!out) REXLOG_WARN("[rules] data/dip-switches.txt couldn't be written; the extra switches last until the game closes");
}

}  // namespace

void SetOnlineRules(const std::optional<RuleBytes>& rules)
{
    const std::lock_guard lock(g_mutex);
    g_online = rules;
}

bool ExtrasOnline()
{
    const auto agreed = OnlineRules();
    return agreed && *agreed != ArcadeRules();
}

}  // namespace sf3tsoereborn::rules

#ifdef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

std::optional<sf3tsoereborn::rules::RuleBytes> sf3tsoereborn::rules::SavedRules(const PPCContext&, uint8_t*)
{
    return std::nullopt;
}

void sf3tsoereborn::rules::SaveRules(const PPCContext&, uint8_t*, const RuleBytes&) {}

std::u16string sf3tsoereborn::rules::SwitchText(const uint8_t*, uint32_t)
{
    return {};
}

#else

namespace {

constexpr uint32_t kMode = 0x83435412;  // 0 arcade, 1 versus, 2 online, 3 training, 4 parry training, 5 replay
constexpr uint8_t kArcade = 0, kVersus = 1, kOnline = 2, kTraining = 3;

// What a block adds to the Super Arts Gauge in this fight. Set as the fight starts, so both PCs use the same all through it.
std::atomic<int> g_block_gauge = 0;
std::atomic<int> g_combo_frames = 0;  // the same, of a custom combo

constexpr uint32_t kArcadeRules = 0x8335865B;  // set for trials: the game leaves the player's own switches out too (0x8222BF40)

// The extra switches of the fight that's being made. Online they're agreed on; arcade, Versus and training have this player's. The
// game's own switches need nothing for those three. Nothing: a fight that has none, as trials.
std::optional<sf3tsoereborn::rules::RuleBytes> FightExtras(const uint8_t* base)
{
    if (base[kMode] == kOnline) return sf3tsoereborn::rules::OnlineRules();
    if (sf3tsoereborn::demo::HasRules(base)) return sf3tsoereborn::demo::Rules();
    if (!base[kArcadeRules] && (base[kMode] == kArcade || base[kMode] == kVersus || base[kMode] == kTraining)) return sf3tsoereborn::rules::SavedExtras();
    return std::nullopt;
}

void SetFight(uint8_t* base, const std::optional<sf3tsoereborn::rules::RuleBytes>& extras)
{
    using namespace sf3tsoereborn::rules;
    g_block_gauge = extras ? BlockGauge((*extras)[kBlockGauge]) : 0;
    g_combo_frames = extras ? ComboFrames((*extras)[kCustomCombo]) : 0;
    sf3tsoereborn::moves::KeepReleaseInput(base);
    sf3tsoereborn::moves::UseNewMoves(base, extras && (*extras)[kNewMoves] != 0);
}

}  // namespace

bool sf3tsoereborn::moves::NewMovesAllowed(const uint8_t* base)
{
    using namespace sf3tsoereborn::rules;
    if (sf3tsoereborn::demo::Plays(base)) return true;
    if (base[kArcadeRules]) return false;
    if (base[kMode] == kOnline) {
        const auto agreed = OnlineRules();
        return agreed && (*agreed)[kNewMoves] != 0;
    }
    return SavedExtras()[kNewMoves] != 0;
}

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

namespace {

constexpr uint32_t kSwitches = 0xD0C4;  // in a player's saved data
constexpr size_t kUsed = 70;            // the last two bytes are the game's own sum, which nothing here uses

// The same steps as the screen itself, 0x82291604 to 0x82291614 and 0x82291A38. 0: nobody is signed in.
uint32_t SavedSwitches(const PPCContext& ctx, uint8_t* base)
{
    constexpr uint32_t kGame = 0x82F043DC;
    const auto read = [base](uint32_t at) {
        return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    };
    const uint32_t game = read(kGame);
    if (!game) return 0;
    PPCContext call = ctx;  // a copy, further down the stack, so that the game's own call carries on untouched
    call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
    sub_8222A5F8(call, base);
    if (!call.r3.u32) return 0;
    call.r4.u64 = read(game + 0x44);
    sub_8222B5B0(call, base);
    return call.r3.u32 ? call.r3.u32 + kSwitches : 0;
}

}  // namespace

std::optional<sf3tsoereborn::rules::RuleBytes> sf3tsoereborn::rules::SavedRules(const PPCContext& ctx, uint8_t* base)
{
    const uint32_t at = SavedSwitches(ctx, base);
    if (!at) return std::nullopt;
    RuleBytes saved = SavedExtras();
    std::memcpy(saved.data(), base + at, kUsed);
    if (!IsValid(saved)) {
        REXLOG_WARN("[rules] the saved dip switches aren't valid; using the arcade rules");
        return std::nullopt;
    }
    return saved;
}

void sf3tsoereborn::rules::SaveRules(const PPCContext& ctx, uint8_t* base, const RuleBytes& rules)
{
    if (!IsValid(rules)) return;
    SaveExtras(rules);
    // The game writes them to its save with everything else, as after its own screen.
    if (const uint32_t at = SavedSwitches(ctx, base)) std::memcpy(base + at, rules.data(), kUsed);
    const std::string changed = ToText(rules);
    REXLOG_INFO("[rules] saved this player's switches: {}", changed.empty() ? "none changed" : changed);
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

// For somebody with new moves both say no while it's about the plates: those are chosen there (plates_hook.cpp).
REX_HOOK_RAW(sub_822D3CF8)
{
    if (sf3tsoereborn::moves::PlatesAsk()) { ctx.r3.u64 = 0; return; }
    constexpr size_t kAllSuperArts = 63;
    if (sf3tsoereborn::demo::Plays(base)) { ctx.r3.u64 = 0; return; }
    const auto online = base[kMode] == kOnline ? sf3tsoereborn::rules::OnlineRules() : std::nullopt;
    if (!online) return __imp__sub_822D3CF8(ctx, base);
    ctx.r3.u64 = (*online)[kAllSuperArts];
}

REX_HOOK_RAW(sub_822D3D40)
{
    if (sf3tsoereborn::moves::PlatesAsk()) { ctx.r3.u64 = 0; return; }
    constexpr size_t kSuperArts = 35;
    if (sf3tsoereborn::demo::Plays(base)) { ctx.r3.u64 = 0; return; }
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
    // A scene of Demo.bat has its own too, for as long as the game reads them
    const auto online = sf3tsoereborn::demo::Plays(base)          ? std::optional(sf3tsoereborn::demo::Rules())
                        : set == kOnlineSet && base[kMode] == kOnline ? OnlineRules()
                                                                      : std::nullopt;
    const std::string changed = ToText(online ? *online : own);
    const auto extras = FightExtras(base);
    const std::string ours = extras ? ToText(ExtraPart(*extras)) : "";
    REXLOG_INFO("[rules] fight in mode {}, set {:08X}, changed switches: {}; our extra ones: {}", base[kMode], set,
                changed.empty() ? "none" : changed, ours.empty() ? "none" : ours);
    SetFight(base, extras);
    if (online) std::memcpy(base + set, online->data(), kGameBytes);
    __imp__sub_822D4188(ctx, base);
    if (online) std::memcpy(base + set, own.data(), kGameBytes);
}

// Rounds and the timer: 0x208 bytes of settings at r3. An online match sets mode 2 first (0x821F6180), then makes them from the
// ruleset picked in Create Match, and this copies them to where the fight reads them. Ours go in just before.
REX_EXTERN(__imp__sub_82306690);

REX_HOOK_RAW(sub_82306690)
{
    using namespace sf3tsoereborn::rules;
    const auto extras = FightExtras(base);
    if (extras && base[kMode] != kTraining) ApplyRounds(*extras, {base + ctx.r3.u32, kFightSettings});
    SetFight(base, extras);
    __imp__sub_82306690(ctx, base);
}

// Health, gauges and stun: 0x822D3F30 turns the options at r3 into what the fight uses. For an online fight they're in the third
// of the settings blocks (0x834380A4), which the copy above doesn't write, so ours are put in while it reads them.
REX_EXTERN(__imp__sub_822D3F30);

REX_HOOK_RAW(sub_822D3F30)
{
    constexpr uint32_t kOnlineOptions = 0x834380A4;  // the others are 0x208 before and after, and belong to the other modes

    using namespace sf3tsoereborn::rules;
    const uint32_t options = ctx.r3.u32;
    const auto extras = (options == kOnlineOptions) == (base[kMode] == kOnline) ? FightExtras(base) : std::nullopt;
    if (!extras) return __imp__sub_822D3F30(ctx, base);
    uint8_t own[kFightOptions];
    std::memcpy(own, base + options, sizeof(own));
    ApplyOptions(*extras, {base + options, sizeof(own)});
    __imp__sub_822D3F30(ctx, base);
    std::memcpy(base + options, own, sizeof(own));
}

// "S.A. Gauge on Block". Each hit is parried (0x822C8FA8), blocked (0x822C8EA8) or lands; 0x822C9F00 and 0x822C9BF0 decide.
// For a block r3 is the attacker, or what they threw, and r4 the blocker. The game gives the attacker some gauge there and the
// blocker none, so theirs is added after it with the game's own function, 0x823220A8, which knows about full gauges and Super
// Arts in progress. It all happens inside the fight's own step, on what its rollback saves, so replayed frames agree.
REX_EXTERN(__imp__sub_822C8EA8);
REX_EXTERN(sub_823220A8);  // (gauge, player, amount, 1 while it mustn't grow)

REX_HOOK_RAW(sub_822C8EA8)
{
    constexpr uint32_t kKind = 6, kPlayer = 8, kGauge = 0x3CC, kHeld = 0x44D;  // of a fighter
    constexpr uint32_t kLength = 0x16, kFilled = 0x18, kStocks = 0x22;         // of a gauge
    const uint32_t attack = ctx.r3.u32, blocker = ctx.r4.u32;
    const auto half = [base](uint32_t at) { return uint16_t(base[at] << 8 | base[at + 1]); };
    const auto put = [base](uint32_t at, uint16_t value) {
        base[at] = uint8_t(value >> 8);
        base[at + 1] = uint8_t(value);
    };
    // Without either of these the game counts it as no hit at all, and the attacker gets nothing either.
    const bool counts = base[attack + 0x2CC] || base[attack + 0x2CD];
    __imp__sub_822C8EA8(ctx, base);

    const int amount = g_block_gauge.load();
    if (!amount || !counts || half(blocker + kKind) != 1) return;
    const uint32_t at = blocker + kGauge;
    const uint32_t gauge = uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    if (!gauge) return;

    const bool fill = amount == sf3tsoereborn::rules::kFillGauge;
    const uint16_t filled = half(gauge + kFilled), stocks = half(gauge + kStocks);
    if (fill) put(gauge + kFilled, half(gauge + kLength));  // to the brim, so that the least amount tips it over
    PPCContext call = ctx;  // a copy, further down the stack, so that the game's own call carries on untouched
    call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
    call.r3.u64 = gauge;
    call.r4.u64 = half(blocker + kPlayer);
    call.r5.u64 = uint64_t(fill ? 1 : amount);
    call.r6.u64 = base[blocker + kHeld];
    sub_823220A8(call, base);
    if (fill && half(gauge + kStocks) == stocks) put(gauge + kFilled, filled);  // it wasn't allowed to grow
}

// "Custom Combo", see custom_combo.h. 0x823416F8 is one frame of a fighter in a fight, 0x823410B0 the start of a round, and
// 0x823598B8 decides whether both mediums make an overhead.
REX_EXTERN(__imp__sub_823416F8);
REX_EXTERN(__imp__sub_823410B0);
REX_EXTERN(__imp__sub_823598B8);
REX_EXTERN(__imp__sub_82342010);
REX_EXTERN(__imp__sub_823A4E20);
REX_EXTERN(__imp__sub_8235A000);
REX_EXTERN(__imp__sub_8233ED90);
REX_EXTERN(__imp__sub_822C9250);
REX_EXTERN(__imp__sub_822CC590);
REX_EXTERN(__imp__sub_822F95E0);
REX_EXTERN(__imp__sub_82357B78);
REX_EXTERN(__imp__sub_82358110);
REX_EXTERN(__imp__sub_822C1378);
REX_EXTERN(__imp__sub_822C16C0);
REX_EXTERN(__imp__sub_822C1638);
REX_EXTERN(sub_8233FAE0);  // (1 for the Raging Demon): the burst of light behind a K.O. by a Super Art
REX_EXTERN(__imp__sub_822C0E38);
REX_EXTERN(__imp__sub_822CC430);
REX_EXTERN(__imp__sub_823B3020);  // (who throws it, its record): makes a fireball
REX_EXTERN(sub_8239E3D8);  // (fighter): a frame of one who's free
REX_EXTERN(sub_82391D08);  // (frames): the background goes dark
REX_EXTERN(sub_823A5300);  // (fighter, place in the table at 0x820CFD58): a Super Art's flash
REX_EXTERN(sub_822F91A8);  // (fighter, command): 61 of the commands moves are written in, "stand still"
REX_EXTERN(sub_8230AFC8);  // (number of the colours, place): makes colours ready to draw with

namespace {

// What the moves of all Super Arts start with: the screen goes dark, the flash, and the other fighter can't do a thing.
void StopFight(const PPCContext& ctx, uint8_t* base, uint32_t fighter)
{
    constexpr int16_t kFrames = sf3tsoereborn::rules::kStartStop;
    constexpr uint32_t kPlace = 15;  // in the middle, 72 up
    PPCContext call = ctx;  // a copy, further down the stack, so that the game's own call carries on untouched
    const uint32_t stack = (ctx.r1.u32 - 0x200) & ~0xFu, command = stack + 0x100;
    const auto run = [&](auto* function, uint32_t r3, uint32_t r4) {
        call.r1.u64 = stack;
        call.r3.u64 = r3;
        call.r4.u64 = r4;
        function(call, base);
    };
    run(&sub_82391D08, kFrames, 0);
    run(&sub_823A5300, fighter, kPlace);
    // Its own side counts up from -50, which keeps the fighter's picture moving; the other one stops, and so does what they threw.
    const int16_t values[] = {61, -kFrames, kFrames, 1};
    for (uint32_t i = 0; i < 4; ++i) {
        base[command + 2 * i] = uint8_t(uint16_t(values[i]) >> 8);
        base[command + 2 * i + 1] = uint8_t(values[i]);
    }
    run(&sub_822F91A8, fighter, command);
}

bool IsFighter(uint32_t at)
{
    using namespace sf3tsoereborn::rules;
    return at == kFighters || at == kFighters + kFighterSize;
}

// For the log only. Online, frames are played again, so what was said a moment ago isn't said once more.
void Say(uint32_t fighter, const std::string& text)
{
    constexpr auto kAgain = std::chrono::milliseconds(500);
    constexpr size_t kKept = 4;
    struct Said { std::string text; std::chrono::steady_clock::time_point when; };
    static std::mutex mutex;
    static std::array<Said, kKept> said;
    static size_t next = 0;
    const std::string line = "player " + std::string(fighter == sf3tsoereborn::rules::kFighters ? "1" : "2") + ": " + text;
    const auto now = std::chrono::steady_clock::now();
    const std::lock_guard lock(mutex);
    for (const Said& each : said)
        if (each.text == line && now - each.when < kAgain) return;
    said[next++ % kKept] = {line, now};
    REXLOG_INFO("[combo] {}", line);
}

void SayStart(const uint8_t* base, uint32_t fighter, std::string_view from)
{
    using namespace sf3tsoereborn::rules;
    constexpr uint32_t kNumber = 0x39C, kPlace = 0x64;
    const auto half = [base](uint32_t at) { return int(int16_t(base[at] << 8 | base[at + 1])); };
    const uint32_t other = fighter == kFighters ? kFighters + kFighterSize : kFighters;
    Say(fighter, "a custom combo of fighter " + std::to_string(half(fighter + kNumber)) + " starts " + std::string(from) + ", for " +
                     std::to_string(ComboLeft(base, fighter)) + " frames, " + std::to_string(std::abs(half(fighter + kPlace) - half(other + kPlace))) + " away");
}

void SayEnd(const uint8_t* base, uint32_t fighter, std::string_view how)
{
    const auto shots = sf3tsoereborn::rules::ShotsOf(base, fighter);
    Say(fighter, "it ended: " + std::string(how) + "; fireballs: " + std::to_string(shots.own) + " of his own, " + std::to_string(shots.shadows) +
                     " of his shadows");
}

// True: both mediums were for a combo, and the game looks no further.
bool PressedCombo(PPCContext& ctx, uint8_t* base)
{
    using sf3tsoereborn::rules::Press;
    const int frames = g_combo_frames.load();
    const Press press = frames ? sf3tsoereborn::rules::PressCombo(base, ctx.r3.u32, frames) : Press::kNothing;
    if (press == Press::kNothing) return false;
    if (press == Press::kStarted) {
        SayStart(base, ctx.r3.u32, sf3tsoereborn::rules::InAir(base, ctx.r3.u32) ? "in the air" : "standing free");
        StopFight(ctx, base, ctx.r3.u32);
    }
    ctx.r3.u64 = 1;
    return true;
}

}  // namespace

void sf3tsoereborn::rules::SayEndedBySuper(const uint8_t* base, uint32_t fighter) { SayEnd(base, fighter, "a Super Art"); }

REX_HOOK_RAW(sub_823416F8)
{
    using sf3tsoereborn::rules::End;
    const int frames = g_combo_frames.load();
    const uint32_t fighter = ctx.r3.u32;
    const bool special = base[fighter + 0x28] || base[fighter + 0x29] >= 0x10;  // the move that he's in
    if (frames && sf3tsoereborn::rules::CancelCombo(base, fighter, frames)) {
        SayStart(base, fighter, special ? "out of a special move" : "out of a normal");
        PPCContext call = ctx;  // as in StopFight
        call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
        sub_8239E3D8(call, base);  // he stands before the fight stops, as his picture goes on meanwhile
        // A Super Art can come out of that frame, by the same press, and the combo is over: no stop of ours before the Super Art's own.
        if (sf3tsoereborn::rules::ComboLeft(base, fighter)) StopFight(ctx, base, fighter);
    }
    if (frames)
        if (const End end = sf3tsoereborn::rules::StepCombo(base, fighter, frames); end != End::kNot)
            SayEnd(base, fighter, end == End::kTime    ? "the time was up"
                                  : end == End::kHit   ? "he was hit or thrown"
                                  : end == End::kNever ? "he was hit or thrown in the frame that it began in, so it never did and the stock is back"
                                                       : "the round was over");
    __imp__sub_823416F8(ctx, base);
}

REX_HOOK_RAW(sub_823410B0)
{
    if (g_combo_frames) sf3tsoereborn::rules::ResetCombo(base, ctx.r3.u32);
    __imp__sub_823410B0(ctx, base);
}

// Notes where both fighters are, and what they look like, for all kinds of shadows. It runs after both have done their frame and before anything
// that they threw does its own, so a shadow's fireball that's made here sets off just as the fighter's did.
REX_HOOK_RAW(sub_822C0E38)
{
    using namespace sf3tsoereborn::rules;
    const PPCContext before = ctx;
    __imp__sub_822C0E38(ctx, base);
    if (!g_combo_frames) return;
    for (const uint32_t fighter : {kFighters, kFighters + kFighterSize})
        for (int shadow = 0; shadow < 2; ++shadow) {
            const uint32_t record = ShadowThrows(base, fighter, shadow);
            if (!record) continue;
            ShadowThrow at(base, fighter, shadow);
            PPCContext call = before;  // as in StopFight
            call.r1.u64 = (before.r1.u32 - 0x200) & ~0xFu;
            call.r3.u64 = fighter;
            call.r4.u64 = record - 1;
            __imp__sub_823B3020(call, base);
            if (int32_t(call.r3.u32) >= 0) at.Made();
        }
}

// Looks whether somebody is down, and decides the round. Right after it the game makes the burst if it was by a Super Art; by a custom combo it's made here.
REX_HOOK_RAW(sub_822C1378)
{
    const PPCContext before = ctx;
    __imp__sub_822C1378(ctx, base);
    if (!g_combo_frames || !sf3tsoereborn::rules::FinishedByCombo(base)) return;
    PPCContext call = before;  // as in StopFight
    call.r1.u64 = (before.r1.u32 - 0x200) & ~0xFu;
    call.r3.u64 = 0;
    sub_8233FAE0(call, base);
    if (sf3tsoereborn::rules::MarkBurst(base)) Say(sf3tsoereborn::rules::kFighters + sf3tsoereborn::rules::kFighterSize * base[0x83435DB2], "the K.O. by the custom combo has the purple burst");
}

REX_HOOK_RAW(sub_823598B8)
{
    if (!PressedCombo(ctx, base)) __imp__sub_823598B8(ctx, base);
}

// (attack): it got to somebody, who's hit or guards by now
REX_HOOK_RAW(sub_822C9250)
{
    const uint32_t attack = ctx.r3.u32;
    __imp__sub_822C9250(ctx, base);
    if (g_combo_frames) sf3tsoereborn::rules::Touched(base, attack);
}

// (fighter, command): whether his fireball of this command is still out, so that another one can't be thrown
REX_HOOK_RAW(sub_822CC590)
{
    const uint32_t fighter = ctx.r3.u32, command = ctx.r4.u32 & 0xFFFF;
    __imp__sub_822CC590(ctx, base);
    if (ctx.r3.u32 && g_combo_frames && IsFighter(fighter) && sf3tsoereborn::rules::ComboLeft(base, fighter))
        ctx.r3.u64 = sf3tsoereborn::rules::StillOut(base, fighter, command);
}

// (fighter, frames, whether not all of them): the things that he has out stand still
REX_HOOK_RAW(sub_822CC430)
{
    const uint32_t fighter = ctx.r3.u32, frames = ctx.r4.u32 & 0xFFFF;
    __imp__sub_822CC430(ctx, base);
    if (g_combo_frames && IsFighter(fighter)) sf3tsoereborn::rules::StopShots(base, fighter, frames);
}

// (object, command): one of the commands moves are written in, "with this Super Art running go on in another way". Oro's punches become the
// grabs of Kishin-Riki by it, and Yun's normals those of Genei Jin. A custom combo is neither, though the gauge is in use.
REX_HOOK_RAW(sub_822F95E0)
{
    constexpr uint32_t kKind = 6, kOwner = 0x390;
    const uint32_t object = ctx.r3.u32, at = object + kOwner;
    const bool fighter = base[object + kKind] == 0 && base[object + kKind + 1] == 1;
    const uint32_t owner = fighter ? object : uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    if (!g_combo_frames || !IsFighter(owner) || !sf3tsoereborn::rules::ComboLeft(base, owner)) return __imp__sub_822F95E0(ctx, base);
    ctx.r3.u64 = 1;  // no
}

// Whether a Super Art that needs a full gauge comes out now: Akuma's, and those of Gill. All others are asked for in new_moves_hook.cpp.
REX_HOOK_RAW(sub_82357B78)
{
    const uint32_t fighter = ctx.r3.u32;
    if (!g_combo_frames || !IsFighter(fighter)) return __imp__sub_82357B78(ctx, base);
    sf3tsoereborn::rules::SuperInCombo combo(base, fighter);
    __imp__sub_82357B78(ctx, base);
    if (ctx.r3.u32 && combo.CameOut()) sf3tsoereborn::rules::SayEndedBySuper(base, fighter);
}

REX_HOOK_RAW(sub_82358110)
{
    const uint32_t fighter = ctx.r3.u32;
    if (!g_combo_frames || !IsFighter(fighter)) return __imp__sub_82358110(ctx, base);
    sf3tsoereborn::rules::SuperInCombo combo(base, fighter);
    __imp__sub_82358110(ctx, base);
    if (ctx.r3.u32 && combo.CameOut()) sf3tsoereborn::rules::SayEndedBySuper(base, fighter);
}

// Whether a Gill who is knocked out gets up again (rules/resurrection.h). The game's own answer stands for the computer's; a person's never does.
// A no here is the same no as with a gauge that isn't full: he's knocked out, the gauge stays, and the round ends as any other.
REX_HOOK_RAW(sub_822C16C0)
{
    const uint32_t fighter = ctx.r3.u32;
    __imp__sub_822C16C0(ctx, base);
    if (!ctx.r3.u32 || !IsFighter(fighter) || sf3tsoereborn::rules::MayRevive(base, fighter)) return;
    ctx.r3.u64 = 0;
    // The game asks again for as long as he lies there: one line for each K.O. is enough. For the log only.
    static std::array<std::chrono::steady_clock::time_point, 2> said;
    const auto now = std::chrono::steady_clock::now();
    auto& last = said[fighter == sf3tsoereborn::rules::kFighters ? 0 : 1];
    if (now - last > std::chrono::seconds(2)) Say(fighter, "no Resurrection: that's only for the computer's Gill");
    last = now;
}

// The judge of the round asks a second test of its own, and its yes takes the K.O. back (he counts as standing again). So with a no there, the
// judge's must not run at all: a Gill who lies there while the judge waits for him to get up is a round without an end.
REX_HOOK_RAW(sub_822C1638)
{
    const uint32_t fighter = ctx.r3.u32;
    if (IsFighter(fighter) && !sf3tsoereborn::rules::MayRevive(base, fighter)) {
        ctx.r3.u64 = 0;
        return;
    }
    __imp__sub_822C1638(ctx, base);
}

// Nobody has an overhead in the air, so there it goes where the game asks for a taunt, just before throws and attacks.
REX_HOOK_RAW(sub_8235A000)
{
    if (!sf3tsoereborn::rules::InAir(base, ctx.r3.u32) || !PressedCombo(ctx, base)) __imp__sub_8235A000(ctx, base);
}

// How a fighter's shadows look, as they start (the shadows, the fighter). The ones that hit have the fighter's own colours; a custom
// combo's are the see-through blue of style 1 instead. Yang's own Super Art stays as it is.
REX_HOOK_RAW(sub_8233ED90)
{
    constexpr uint32_t kColour = 0x3C, kClear = 0x246;              // of the shadows
    constexpr uint32_t kColours = 0x820F82F0, kBlue = 11, kSeeThrough = 4;  // two for each number, one for each player
    const uint32_t shadows = ctx.r3.u32, fighter = ctx.r4.u32;
    const PPCContext before = ctx;
    __imp__sub_8233ED90(ctx, base);
    if (!g_combo_frames || !IsFighter(fighter) || !sf3tsoereborn::rules::ComboLeft(base, fighter)) return;
    base[shadows + kColour] = 0;
    base[shadows + kColour + 1] = kBlue;
    base[shadows + kClear] = 0;
    base[shadows + kClear + 1] = kSeeThrough;
    const uint32_t player = fighter == sf3tsoereborn::rules::kFighters ? 0 : 1, at = kColours + 2 * (2 * kBlue + player);
    PPCContext call = before;  // as in StopFight; the game does the same with the number it has
    call.r1.u64 = (before.r1.u32 - 0x200) & ~0xFu;
    call.r3.u64 = uint32_t(base[at]) << 8 | base[at + 1];
    call.r4.u64 = 8 * player + 4;
    sub_8230AFC8(call, base);
}

// The flash is there for as long as its fighter attacks (+0x26 is 4), as every Super Art is an attack. A custom combo starts standing.
REX_HOOK_RAW(sub_823A4E20)
{
    constexpr uint32_t kOwner = 0x390, kState = 0x26, kAttacking = 4;
    const uint32_t at = ctx.r3.u32 + kOwner;
    const uint32_t owner = uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    // One whose start was taken back is over, though a Super Art that came out at once has him attack.
    const bool over = g_combo_frames && IsFighter(owner) && sf3tsoereborn::rules::FlashOver(base, ctx.r3.u32);
    const bool ours = g_combo_frames &&
                      IsFighter(owner) && sf3tsoereborn::rules::ComboLeft(base, owner);
    if (!ours && !over) return __imp__sub_823A4E20(ctx, base);
    const uint8_t state[] = {base[owner + kState], base[owner + kState + 1]};
    base[owner + kState] = 0;
    base[owner + kState + 1] = over ? 0 : kAttacking;
    __imp__sub_823A4E20(ctx, base);
    base[owner + kState] = state[0];
    base[owner + kState + 1] = state[1];
}

// The Super Arts Gauge's own frame, for a fighter. For a Super Art with a timer it empties the gauge and gives some fighters' moves
// something extra; during a custom combo StepCombo does all there is to do.
REX_HOOK_RAW(sub_82342010)
{
    if (g_combo_frames && sf3tsoereborn::rules::ComboLeft(base, ctx.r3.u32)) return;
    const sf3tsoereborn::rules::SuperStep step(base, ctx.r3.u32);
    __imp__sub_82342010(ctx, base);
}

// The same frame's part for Super Arts that need a full gauge. With more stocks than normal they take the normal number (full_gauge.h).
REX_EXTERN(__imp__sub_82341B98);

REX_HOOK_RAW(sub_82341B98)
{
    const sf3tsoereborn::rules::FullSuperStep step(base, ctx.r3.u32);
    __imp__sub_82341B98(ctx, base);
}

// What the gauges on screen show in this frame; the numbers the game has no pictures for are put right (gauge_numbers.h).
REX_EXTERN(__imp__sub_82200F70);

REX_HOOK_RAW(sub_82200F70)
{
    __imp__sub_82200F70(ctx, base);
    static const uint32_t room = REX_KERNEL_MEMORY()->SystemHeapAlloc(sf3tsoereborn::rules::kNumberRoom);
    if (room) sf3tsoereborn::rules::FixGaugeNumbers(base, room);
}

// The game's own Dip Switches screen. It asks for the switches as it opens and hands them back as it closes. Ours is drawn over it
// (lobby_rules.h), with the extra switches too, so what the screen itself hands back is put right straight after.
REX_EXTERN(__imp__sub_82291530);  // (screen, message, what comes with it)

REX_HOOK_RAW(sub_82291530)
{
    const uint32_t message = ctx.r4.u32;
    const std::string_view name(message ? reinterpret_cast<const char*>(base + message) : "",
                                message ? strnlen(reinterpret_cast<const char*>(base + message), 32) : 0);
    const bool opens = name == "GetDIPData", saves = name == "SaveDIPData";
    const PPCContext before = ctx;
    __imp__sub_82291530(ctx, base);
    if (opens) sf3tsoereborn::lobby::OpenSettingsMenu(before, base);
    if (saves) sf3tsoereborn::lobby::SaveSettingsMenu(before, base);
}

#endif
