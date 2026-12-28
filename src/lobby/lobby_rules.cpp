#include "lobby/lobby_rules.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <mutex>

#include <rex/hook.h>
#include <rex/logging.h>

#include "colours/colour_screen.h"
#include "menu/menu_pages.h"
#include "menu/music_screen.h"
#include "moves/move_screen.h"
#include "online/live_answers.h"
#include "online/live_intercept.h"
#include "online/play_online.h"
#include "rules/rules_hook.h"

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

namespace sf3tsoereborn::lobby {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr uint32_t kMatch = 0x83358554;        // the online match; its +8 asks for the lobby screen to be brought up to date
constexpr uint32_t kConnections = 0x8335E62C;  // a list; its first entry is this PC, with its place at +0x38
constexpr uint32_t kPlayers = 8;

uint32_t Read(const uint8_t* base, uint32_t at)
{
    return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
}

struct State {
    std::mutex mutex;
    bool in_lobby = false, hosting = false, can_open = false;
    std::array<bool, kPlayers> ready{};
    std::optional<SwitchMenu> menu;
    bool send = false, sending = false;  // the change is to go out; it's on its way
    bool in_settings = false;            // the menu is the one in Settings
    std::optional<rules::RuleBytes> chosen;  // there; kept until the game's screen has saved its own
    bool chosen_saved = false;
    bool let_go = false;                 // the menu closed; the game waits until the buttons are released
    Clock::time_point opened{}, sent{}, notice_until{}, looked{};
    std::string notice;
    Words words;
    Presses presses;

    void Say(std::string text)
    {
        notice = std::move(text);
        notice_until = Clock::now() + 5s;
    }
    void CloseMenu()
    {
        menu.reset();
        send = sending = in_settings = false;
        let_go = true;
    }
};

State& TheState()
{
    static State state;
    return state;
}

std::string Utf8(const std::u16string& text)
{
    std::string out;
    for (const char16_t c : text) {
        if (c < 0x80) {
            out += char(c);
        } else {
            out += char(0xC0 | c >> 6);  // up to U+00FF: see ReadWords
            out += char(0x80 | (c & 0x3F));
        }
    }
    return out;
}

// The menu font has the western letters only. In Japanese, the names are shown in English.
Words ReadWords(const uint8_t* base)
{
    constexpr uint32_t kNames = 0x82109CA0, kKinds = 0x82109B88, kDescriptions = 0x82109DB8;  // 48 numbers each
    constexpr uint32_t kOff = 55, kOn = 56;
    Words words;
    const auto plain = [](const std::u16string& text) { return std::ranges::all_of(text, [](char16_t c) { return c < 0x100; }); };
    const std::u16string on = rules::SwitchText(base, kOn), off = rules::SwitchText(base, kOff);
    const bool readable = plain(on) && plain(off) && !on.empty() && !off.empty();
    const std::string on_word = readable ? Utf8(on) : "ON", off_word = readable ? Utf8(off) : "OFF";
    for (uint32_t i = 0; i < rules::kGameSwitches; ++i) {
        const rules::Switch& s = rules::Switches()[i];
        const std::u16string name = rules::SwitchText(base, Read(base, kNames + 4 * i));
        const std::u16string description = rules::SwitchText(base, Read(base, kDescriptions + 4 * i));
        words.names.push_back(readable && plain(name) && !name.empty() ? Utf8(name) : s.name);
        words.descriptions.push_back(readable && plain(description) ? Utf8(description) : std::string());
        const uint32_t kind = Read(base, kKinds + 4 * i);  // 0: off, on. 1: 1 to 4. 2: 2 or 3
        auto& values = words.values.emplace_back();
        for (uint32_t value = 0; value <= s.max; ++value)
            values.push_back(kind ? std::to_string(kind + value) : value ? on_word : off_word);
    }
    for (const rules::Switch& s : rules::Switches().subspan(rules::kGameSwitches)) {
        words.names.push_back(s.name);
        words.descriptions.push_back(s.description);
        auto& values = words.values.emplace_back();
        for (int value = 0; value <= s.max; ++value) values.push_back(rules::ValueWords(s, uint8_t(value)));
    }
    return words;
}

// In capitals, like the rest of the lobby.
std::string Loud(std::string_view text)
{
    std::string out(text);
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    }
    return out;
}

std::string AddFriendWords(const std::optional<online::Opponent>& other)
{
    using Friendship = online::Opponent::Friendship;
    if (!other) return {};
    const std::string name = Loud(online::NameOnly(other->label));
    if (other->friendship == Friendship::kNone) return "ADD " + name + " AS A FRIEND";
    if (other->friendship == Friendship::kAsks) return "BE FRIENDS WITH " + name + " (THEY ASKED)";
    return {};
}

}  // namespace

View CurrentView()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    View view;
    view.in_lobby = state.in_lobby;
    view.hint = state.in_lobby && state.hosting;
    view.can_open = state.can_open;
    view.menu = state.menu;
    view.in_settings = state.in_settings;
    view.sending = state.send || state.sending;
    if (state.in_lobby && !state.menu) view.add_friend = AddFriendWords(online::CurrentOpponent());
    if (state.menu) view.words = state.words;
    if (Clock::now() < state.notice_until) view.notice = state.notice;
    return view;
}

void OnReady(uint32_t place, bool ready)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (place < kPlayers) state.ready[place] = ready;
}

void OnScreenMessage(std::string_view message)
{
    // The lobby asks for its contents as it opens. Every screen says so before it loads, and the lobby itself when a fight
    // starts. After a fight that is the match summary first, and then the lobby again.
    const bool opens = message == "GetLobby";
    if (!opens && message != "EnterScreen" && message != "LobbyStartGame") return;
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.in_lobby != opens) REXLOG_INFO("[online] the lobby screen is {}", opens ? "open" : "closed");
    state.in_lobby = opens;
    if (state.in_settings && Clock::now() - state.opened > 1s) state.CloseMenu();  // its screen is gone
}

void OpenSettingsMenu(const PPCContext& ctx, uint8_t* base)
{
    const auto saved = rules::SavedRules(ctx, base);
    if (!saved) return;  // nowhere to keep a change: the game's own screen stays
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.in_lobby || state.menu) return;
    if (state.words.names.empty()) state.words = ReadWords(base);
    state.chosen.reset();
    state.menu.emplace(*saved);
    state.in_settings = true;
    state.opened = Clock::now();
    REXLOG_INFO("[rules] the dip switch menu is open in Settings");
}

void SaveSettingsMenu(const PPCContext& ctx, uint8_t* base)
{
    State& state = TheState();
    std::optional<rules::RuleBytes> chosen;
    {
        const std::lock_guard lock(state.mutex);
        if (state.in_settings && state.menu) {
            chosen = state.menu->Rules();
            state.CloseMenu();
        } else {
            chosen = state.chosen;
        }
        state.chosen.reset();
    }
    if (chosen) rules::SaveRules(ctx, base, *chosen);
}

void OnFrame(const PPCContext& ctx, uint8_t* base)
{
    {
        // In case the screen closed without handing its switches back. If it still does, that comes after, so they stay ready for it.
        State& state = TheState();
        std::optional<rules::RuleBytes> chosen;
        {
            const std::lock_guard lock(state.mutex);
            if (state.chosen && !state.chosen_saved) chosen = state.chosen, state.chosen_saved = true;
        }
        if (chosen) rules::SaveRules(ctx, base, *chosen);
    }
    if (!online::Enabled()) return;
    const auto refresh = [base] {
        if (const uint32_t match = Read(base, kMatch)) base[match + 8 + 3] = 1;
    };
    State& state = TheState();
    const auto now = Clock::now();

    // The friend's side: take over what the host changed.
    bool look = false;
    std::optional<rules::RuleBytes> change;
    {
        const std::lock_guard lock(state.mutex);
        // Every frame, so that the change is in place long before a fight can start. Copies on one PC have to read files for it.
        if (!online::SeveralCopies() || now - state.looked > 50ms) state.looked = now, look = true;
        if (state.menu && state.send) {
            state.send = false;
            state.sending = true;
            state.sent = now;
            change = state.menu->Rules();
        }
    }
    if (look && online::FollowHostRules()) {
        refresh();
        const std::lock_guard lock(state.mutex);
        state.Say("The host changed the dip switches.");
    }
    if (change) {
        online::ChangeHostedRules(*change);
        rules::SaveRules(ctx, base, *change);  // for the next lobby, and for Settings
        refresh();
    }

    const auto hosted = online::HostedRules();
    const bool arrived = online::FriendHasSession();
    const bool linked = online::OnlineStatus().state == online::LinkStatus::State::kConnected;
    const uint32_t list = Read(base, kConnections), first = list ? Read(base, list) : 0;
    const uint32_t own = first && first != list ? Read(base, first + 0x38) : kPlayers;

    const std::lock_guard lock(state.mutex);
    state.hosting = hosted.has_value();
    state.can_open = state.in_lobby && state.hosting && own < kPlayers && !state.ready[own];
    if (state.in_settings) return;
    if (!state.menu) {
        if (state.can_open && state.words.names.empty()) state.words = ReadWords(base);
        return;
    }
    if (state.sending) {
        // With several copies on one PC there's no link; the other copy looks many times a second.
        if (linked ? arrived : now - state.sent > (online::SeveralCopies() ? 1000ms : 0ms)) {
            state.CloseMenu();
            state.Say(linked ? "Your friend has the new dip switches." : "Dip switches changed.");
            REXLOG_INFO("[rules] the change is done after {} ms",
                        std::chrono::duration_cast<std::chrono::milliseconds>(now - state.sent).count());
        }
    } else if (!state.can_open && !state.send) {
        // The lobby closed, or a press of "ready" from just before still came through. Nothing was sent, so nothing changes.
        state.CloseMenu();
        REXLOG_INFO("[rules] the lobby menu was closed without a change");
    }
}

bool TakePad(const Pad& pad)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    const uint32_t pressed = state.presses.Read(pad, Clock::now());
    if (state.in_settings && state.menu) {
        if (state.menu->Press(pressed) != SwitchMenu::Result::kDone) return true;
        state.chosen = state.menu->Rules();
        state.chosen_saved = false;
        state.menu.reset();
        state.in_settings = false;
        return false;  // the game's screen gets this press too, and closes
    }
    if (state.menu) {
        if (!state.send && !state.sending && state.menu->Press(pressed) == SwitchMenu::Result::kDone) {
            if (state.menu->Changed()) {
                state.send = true;
            } else {
                state.CloseMenu();
            }
        }
        return true;
    }
    if (state.let_go) {
        state.let_go = !Presses::Free(pad);
        return true;
    }
    if (state.in_lobby && pressed & Presses::kPageLeft) {
        const auto other = online::CurrentOpponent();
        if (!AddFriendWords(other).empty()) {
            const std::string name(online::NameOnly(other->label));
            const bool asked = other->friendship == online::Opponent::Friendship::kAsks;
            online::AddOpponent();
            state.Say(asked ? "You and " + name + " are friends now." : "Asked " + name + " to be your friend.");
            state.let_go = true;
            return true;
        }
    }
    if (!state.can_open || !(pressed & Presses::kPageRight)) return false;
    state.menu.emplace(online::HostedRules().value_or(rules::DefaultRules()));
    REXLOG_INFO("[rules] the host opened the lobby menu");
    return true;
}

bool PadTaken()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    return state.menu || state.let_go;
}

}  // namespace sf3tsoereborn::lobby

// Everything the menus tell the game comes through here: (menus, name, ...).
REX_EXTERN(__imp__sub_822734A8);

REX_HOOK_RAW(sub_822734A8)
{
    if (ctx.r4.u32) {
        const auto* name = reinterpret_cast<const char*>(base + ctx.r4.u32);
        const std::string_view message(name, strnlen(name, 64));
        if (sf3tsoereborn::menu::OnScreenMessage(message) || sf3tsoereborn::menu::OnMusicMessage(message)) return;
        if (sf3tsoereborn::colours::OnScreenMessage(message) || sf3tsoereborn::moves::OnScreenMessage(message)) return;
        sf3tsoereborn::lobby::OnScreenMessage(message);
    }
    __imp__sub_822734A8(ctx, base);
}

// What the lobby screen is told about each player: (place, ready), and (place, number in the queue or 0).
REX_EXTERN(__imp__sub_82264070);
REX_EXTERN(__imp__sub_82264210);

REX_HOOK_RAW(sub_82264070)
{
    sf3tsoereborn::lobby::OnReady(ctx.r3.u32, ctx.r4.u32 != 0);
    __imp__sub_82264070(ctx, base);
}

REX_HOOK_RAW(sub_82264210)
{
    sf3tsoereborn::lobby::OnReady(ctx.r3.u32, ctx.r4.u32 != 0);
    __imp__sub_82264210(ctx, base);
}

#else

namespace sf3tsoereborn::lobby {
View CurrentView() { return {}; }
void OnFrame(const PPCContext&, uint8_t*) {}
void OpenSettingsMenu(const PPCContext&, uint8_t*) {}
void SaveSettingsMenu(const PPCContext&, uint8_t*) {}
void OnReady(uint32_t, bool) {}
void OnScreenMessage(std::string_view) {}
bool TakePad(const Pad&) { return false; }
bool PadTaken() { return false; }
}  // namespace sf3tsoereborn::lobby

#endif
