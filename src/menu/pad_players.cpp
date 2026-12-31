#include "menu/pad_players.h"

#include <array>
#include <atomic>
#include <mutex>

#include <rex/cvar.h>
#include <rex/input/device_assignment.h>
#include <rex/input/input_system.h>
#include <rex/logging/macros.h>

#include "demo/demo.h"

REXCVAR_DEFINE_STRING(pad_players, "1211", "Input", "The player of each controller, in the order they're connected; 0 for nobody");
REXCVAR_DEFINE_STRING(keyboard_player, "1", "Input", "The player at the keyboard").allowed({"1", "2"});
REXCVAR_DEFINE_STRING(pad_setup_1, "", "Input", "Player 1's buttons and sticks. Esc, Controls, changes them");
REXCVAR_DEFINE_STRING(pad_setup_2, "", "Input", "Player 2's buttons and sticks. Esc, Controls, changes them");
REXCVAR_DEFINE_BOOL(release_input_1, true, "Input", "Player 1: letting go of a button also counts as pressing it for special moves");
REXCVAR_DEFINE_BOOL(release_input_2, true, "Input", "Player 2: letting go of a button also counts as pressing it for special moves");

namespace sf3tsoereborn::menu {
namespace {

constexpr int kPlaces = int(rex::input::kMaxGuestUsers);
constexpr const char* kSetups[kPlayers] = {"pad_setup_1", "pad_setup_2"};
constexpr const char* kReleases[kPlayers] = {"release_input_1", "release_input_2"};

std::array<std::atomic<int>, kPlaces> g_players{0, 1, 0, 0};
std::atomic<int> g_keyboard = 0;
std::array<std::atomic<bool>, kPlayers> g_releases{true, true};
std::atomic<rex::input::InputSystem*> g_input = nullptr;
std::atomic<bool> g_first_done = false;
std::mutex g_mutex, g_first_mutex;
FirstPress g_first;
std::array<PadSetup, kPlayers> g_setups;
thread_local ReadOnly::What t_what = ReadOnly::What::kAll;

class Players final : public rex::input::DeviceAssignment {
public:
    void OnDevicesChanged(const std::vector<rex::input::DeviceInfo>& devices) override { devices_ = devices; }
    // Always asked with the input system's own lock held, as the one above.
    void DevicesForUser(uint32_t user, std::vector<rex::input::DeviceId>& out) const override
    {
        out.clear();
        for (const auto& device : devices_)
            if (int(user) == PlayerOf(device) || (user == 1 && IsDemosPlayer2(device))) out.push_back(device.id);
    }

private:
    // A Local Match needs a controller for each player, and a scene of Demo.bat has nobody at the second one: the stand-in is his too.
    static bool IsDemosPlayer2(const rex::input::DeviceInfo& device)
    {
        return demo::On() && device.synthetic && device.kind != rex::input::DeviceKind::kKeyboardMouse && t_what != ReadOnly::What::kKeyboard;
    }
    static int PlayerOf(const rex::input::DeviceInfo& device)
    {
        using Kind = rex::input::DeviceKind;
        if (device.kind == Kind::kKeyboardMouse) return t_what == ReadOnly::What::kPads ? kNobody : g_keyboard.load();
        if (t_what == ReadOnly::What::kKeyboard) return kNobody;
        if (device.synthetic) return 0;  // the engine's stand-in: without it the game says that Player 1's controller is gone
        return device.ordinal < uint32_t(kPlaces) ? g_players[device.ordinal].load() : 0;
    }
    std::vector<rex::input::DeviceInfo> devices_;
};

void SavePlayers()
{
    std::string text;
    for (const auto& player : g_players) text += char('1' + player.load());
    rex::cvar::SetFlagByName("pad_players", text, /*persist=*/true);
}

}  // namespace

std::vector<std::string> PadCvars() { return {"pad_players", "keyboard_player", kSetups[0], kSetups[1], kReleases[0], kReleases[1]}; }

void ConnectPads(rex::input::InputSystem* input)
{
    const std::string players = rex::cvar::GetFlagByName("pad_players");
    for (size_t i = 0; i < g_players.size() && i < players.size(); ++i)
        if (players[i] >= '0' && players[i] <= '0' + kPlayers) g_players[i] = players[i] - '1';
    g_keyboard = rex::cvar::GetFlagByName("keyboard_player") == "2" ? 1 : 0;
    if (demo::On()) {  // for this time only: whoever records is Player 1, with everything
        for (auto& player : g_players) player = 0;
        g_keyboard = 0;
    } else if (g_players[0] != 0 && g_players[1] != 0 && g_keyboard != 0) {
        // With all of them Player 2's, nobody gets past the title screen, which only listens to Player 1.
        REXLOG_WARN("[pads] Player 1 had no controller and no keyboard; both are as they come again");
        for (size_t i = 0; i < g_players.size(); ++i) g_players[i] = i == 1 ? 1 : 0;
        SavePlayers();
        GiveKeyboard(0);
    }
    for (int i = 0; i < kPlayers; ++i) {
        g_releases[size_t(i)] = rex::cvar::GetFlagByName(kReleases[i]) != "false";
        const auto setup = PadSetupFrom(rex::cvar::GetFlagByName(kSetups[i]));
        if (!setup) REXLOG_WARN("[pads] {} isn't right; that player's controller is as it comes", kSetups[i]);
        const std::lock_guard lock(g_mutex);
        g_setups[size_t(i)] = setup.value_or(PadSetup{});
    }
    g_first_done = demo::On();
    g_input = input;
    if (input) input->SetDeviceAssignment(std::make_unique<Players>());
}

std::vector<Connected> ConnectedPads(rex::input::InputSystem& input)
{
    std::vector<Connected> all;
    for (const auto& view : input.SnapshotDevices()) {
        if (view.device.synthetic || view.device.kind != rex::input::DeviceKind::kController || view.device.ordinal >= uint32_t(kPlaces)) continue;
        const int place = int(view.device.ordinal);
        all.push_back({view.device.name, place, g_players[size_t(place)]});
    }
    return all;
}

void GivePad(int place, int player)
{
    if (place < 0 || place >= kPlaces || player < kNobody || player >= kPlayers) return;
    g_players[size_t(place)] = player;
    SavePlayers();
}

int KeyboardPlayer() { return g_keyboard; }

void GiveKeyboard(int player)
{
    if (player < 0 || player >= kPlayers) return;
    g_keyboard = player;
    rex::cvar::SetFlagByName("keyboard_player", player ? "2" : "1", /*persist=*/true);
}

void SeeFirstPress(uint16_t held)
{
    rex::input::InputSystem* const input = g_input;
    if (g_first_done || !input) return;
    const auto second = [&](ReadOnly::What what) -> uint16_t {
        const ReadOnly only(what);
        rex::input::X_INPUT_STATE state{};
        return input->GetState(1, &state) == 0 ? uint16_t(state.gamepad.buttons) : uint16_t(0);
    };
    const uint16_t pads = second(ReadOnly::What::kPads), keys = g_keyboard == 1 ? second(ReadOnly::What::kKeyboard) : uint16_t(0);
    const std::lock_guard lock(g_first_mutex);
    const bool swap = g_first.Swap(held, uint16_t(pads | keys));
    if (g_first.Done()) g_first_done = true;
    if (!swap) return;
    if (pads)
        for (auto& player : g_players)
            if (player != kNobody) player = 1 - player;
    if (keys) g_keyboard = 0;
    REXLOG_INFO("[pads] Start was pressed on Player 2's {}: that's Player 1's for this time", pads ? "controller" : "keyboard");
}

PadSetup SetupOf(int player)
{
    const std::lock_guard lock(g_mutex);
    return player >= 0 && player < kPlayers ? g_setups[size_t(player)] : PadSetup{};
}

void ChangeSetup(int player, const PadSetup& setup)
{
    if (player < 0 || player >= kPlayers) return;
    {
        const std::lock_guard lock(g_mutex);
        g_setups[size_t(player)] = setup;
    }
    rex::cvar::SetFlagByName(kSetups[player], ToText(setup), /*persist=*/true);
}

bool ReleaseInput(int player) { return player < 0 || player >= kPlayers || g_releases[size_t(player)]; }

void SetReleaseInput(int player, bool on)
{
    if (player < 0 || player >= kPlayers) return;
    g_releases[size_t(player)] = on;
    rex::cvar::SetFlagByName(kReleases[player], on ? "true" : "false", /*persist=*/true);
}

ReadOnly::ReadOnly(What what) : before_(t_what) { t_what = what; }
ReadOnly::~ReadOnly() { t_what = before_; }

PadState ReadRaw(rex::input::InputSystem& input, int player)
{
    const ReadOnly pads(ReadOnly::What::kPads);
    rex::input::X_INPUT_STATE state{};
    if (input.GetState(uint32_t(player), &state) != 0) return {};
    const auto& pad = state.gamepad;
    return {pad.buttons, pad.left_trigger, pad.right_trigger, pad.thumb_lx, pad.thumb_ly, pad.thumb_rx, pad.thumb_ry};
}

}  // namespace sf3tsoereborn::menu
