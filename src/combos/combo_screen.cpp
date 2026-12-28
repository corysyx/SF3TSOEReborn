#include "combos/combo_screen.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <imgui.h>
#include <rex/filesystem.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "colours/colour_set.h"
#include "colours/fighter_picture.h"
#include "colours/fighters.h"
#include "colours/menu_row.h"
#include "combos/combo_editor.h"
#include "combos/combo_editor_draw.h"
#include "combos/combo_player.h"
#include "lobby/lobby_overlay.h"

namespace sf3tsoereborn::combos {
namespace {

using Clock = std::chrono::steady_clock;
using Bytes = std::vector<uint8_t>;

constexpr uint16_t kLeftClick = 0x40, kRightClick = 0x80;
constexpr auto kFightIsOver = std::chrono::milliseconds(300);

struct State {
    std::mutex mutex;
    std::filesystem::path game_files;
    std::optional<Editor> editor;
    int last_fighter = 2;  // Ryu
    Presses presses;
    bool let_go = false;  // the menu closed; the game waits until the buttons are released

    // The fight
    Clock::time_point fight_frame{};  // the last one
    uint16_t pad_directions = 0, clicks = 0;
    int same[2] = {};  // how well each side follows the controller
    int fighter = -1;
    ComboSet combos;
    size_t picked = 0;
    bool play = false;
    uint16_t before = 0;
    Player player;
    bool InFight() const { return Clock::now() - fight_frame < kFightIsOver; }
};
State& TheState()
{
    static State state;
    return state;
}

Bytes ReadFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::filesystem::path CombosPath(int fighter)
{
    char name[16];
    std::snprintf(name, sizeof(name), "%02d.txt", fighter);
    return rex::filesystem::GetExecutableFolder() / "data" / "combos" / name;
}

ComboSet LoadCombos(int fighter)
{
    const Bytes text = ReadFile(CombosPath(fighter));
    std::string problem;
    const auto combos = FromText({reinterpret_cast<const char*>(text.data()), text.size()}, fighter, &problem);
    if (!combos) REXLOG_WARN("[combos] {} has a mistake at {}; no combos for this fighter", CombosPath(fighter).filename().string(), problem);
    return combos.value_or(ComboSet{});
}

// First to a file next to it, so that a crash or a full disk can't cost the player the combos he had.
bool SaveCombos(int fighter, const ComboSet& combos)
{
    const auto path = CombosPath(fighter);
    const std::string text = ToText(combos);
    std::error_code error;
    if (text.empty()) {
        std::filesystem::remove(path, error);
        return !error;
    }
    std::filesystem::create_directories(path.parent_path(), error);
    auto fresh = path;
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::binary);
        out << "# " << colours::EntryName(fighter) << ", made with Combo Edit on the main menu\n" << text;
        out.close();
        if (!out) return false;
    }
    std::filesystem::rename(fresh, path, error);
    return !error;
}

void Load(const std::filesystem::path& game_files, Editor& editor)
{
    const colours::Fighter& who = colours::kRoster[size_t(editor.Fighter())];
    char name[16];
    std::snprintf(name, sizeof(name), "pl%02d.bin", who.file);
    auto picture = colours::ReadPicture(ReadFile(game_files / "Player" / name), size_t(who.pose));
    std::snprintf(name, sizeof(name), "pl%02dpl.bin", who.file);
    const Bytes colours = ReadFile(game_files / "Colors" / name);
    colours::Palette palette{};
    for (size_t i = 0; i < palette.size() && 2 * i + 2 <= colours.size(); ++i)
        palette[i] = colours::FromGame(uint16_t(colours[2 * i] | colours[2 * i + 1] << 8));
    editor.Loaded(LoadCombos(editor.Fighter()), picture ? std::make_shared<const colours::Picture>(std::move(*picture)) : nullptr, palette);
}

// The next of the fighter's combos that has moves, from `from` on.
size_t WithMoves(const ComboSet& combos, size_t from)
{
    for (size_t i = 0; i < kCombos; ++i)
        if (!combos[(from + i) % kCombos].empty()) return (from + i) % kCombos;
    return 0;
}

class Overlay final : public rex::ui::ImGuiDialog {
public:
    explicit Overlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

private:
    void OnDraw(ImGuiIO& io) override
    {
        State& state = TheState();
        const std::lock_guard lock(state.mutex);
        ImDrawList& list = *ImGui::GetBackgroundDrawList();  // behind all windows, so F4 stays on top
        if (state.editor) return combos::Draw(list, io.DisplaySize, *state.editor, lobby::MenuFonts());
        if (!state.InFight() || state.combos[state.picked].empty()) return;
        Strip strip{.fighter = state.fighter, .number = state.picked, .combo = state.combos[state.picked], .playing = state.player.Playing(),
                    .at = state.player.At(), .wrong = state.player.WrongAt(), .result = state.player.Outcome()};
        for (const Combo& combo : state.combos) strip.of += !combo.empty();
        DrawStrip(list, io.DisplaySize, strip, lobby::MenuFonts());
    }
};

}  // namespace

void SetGameFiles(const std::filesystem::path& game_files)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    state.game_files = game_files;
}

std::unique_ptr<rex::ui::ImGuiDialog> CreateComboOverlay(rex::ui::ImGuiDrawer* drawer) { return std::make_unique<Overlay>(drawer); }

bool TakePad(const lobby::Pad& pad)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    const uint32_t pressed = state.presses.Read(pad, Clock::now());
    state.pad_directions = state.presses.Held() & kDirections;
    const uint16_t clicks = pad.buttons & (kLeftClick | kRightClick), clicked = clicks & ~state.clicks;
    state.clicks = clicks;
    if (!state.editor) {
        if (state.let_go) {
            state.let_go = !lobby::Presses::Free(pad);
            return true;
        }
        if (clicked && state.InFight()) {
            if (clicked & kRightClick) {
                state.play = !state.player.Playing();
                state.player.Stop();
            } else {
                state.player = {};
                state.picked = WithMoves(state.combos, state.picked + 1);
            }
        }
        return false;
    }
    Editor& editor = *state.editor;
    switch (editor.Press(pressed)) {
    case Editor::Wish::kNothing: break;
    case Editor::Wish::kLoad: Load(state.game_files, editor); break;
    case Editor::Wish::kSave: {
        const bool saved = SaveCombos(editor.Fighter(), editor.Combos());
        REXLOG_INFO("[combos] fighter {}: {}", editor.Fighter(), saved ? "saved" : "NOT saved");
        editor.Saved(saved);
        break;
    }
    case Editor::Wish::kClose:
        state.last_fighter = editor.Fighter();
        state.editor.reset();
        state.let_go = true;
        break;
    }
    return true;
}

bool PadTaken()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    return state.editor || state.let_go;
}

uint16_t HiddenButtons()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    return state.InFight() ? kLeftClick | kRightClick : 0;
}

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

bool OnScreenMessage(std::string_view name)
{
    if (name != colours::kComboRowPicked) return false;
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.editor) return true;
    REXLOG_INFO("[combos] Combo Edit was opened");
    state.editor.emplace(state.last_fighter);
    Load(state.game_files, *state.editor);
    state.fighter = -1;  // read them again in the next fight
    return true;
}

namespace {

constexpr uint32_t kFirst = 0x82F073C0, kSize = 0x474;                               // the two fighters
constexpr uint32_t kIsPlayed = 0x03, kInFight = 0x24, kFighter = 0x39C;  // of a fighter

// The buttons that this side should have in this frame of the fight.
uint16_t InFight(const uint8_t* base, uint32_t fighter, uint16_t own)
{
    constexpr int kSure = 60;
    const auto half = [base](uint32_t at) { return uint16_t(base[at] << 8 | base[at + 1]); };
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    const int side = fighter == kFirst ? 0 : 1;
    if (!state.InFight()) state.player = {}, state.play = false;
    state.fight_frame = Clock::now();

    // Which side is the player's: the one that goes where the controller points.
    if (state.pad_directions && !state.player.Playing())
        state.same[side] = std::clamp(state.same[side] + ((own & kDirections) == state.pad_directions ? 1 : -1), 0, kSure);
    if (side != (state.same[1] > state.same[0] ? 1 : 0)) return own;

    if (state.fighter != half(fighter + kFighter)) {
        state.fighter = half(fighter + kFighter);
        state.combos = state.fighter > 0 && state.fighter < kFighters ? LoadCombos(state.fighter) : ComboSet{};
        state.picked = WithMoves(state.combos, 0);
        state.player = {};
    }
    if (half(fighter + kInFight) != 4) return own;
    if (state.play) {
        state.play = false;
        state.player.Start(state.combos[state.picked]);
        state.before = own;
    }
    if (!state.player.Playing()) return own;
    if (own & ~state.before) {  // the player took over
        state.player.Stop();
        return own;
    }
    state.before = own;
    const uint16_t gives = state.player.Frame(base, fighter);
    if (!state.player.Playing()) {
        constexpr const char* kWords[] = {"none", "links", "dropped", "a move didn't come out", "blocked", "stopped"};
        std::string frames;
        for (size_t i = 0; i < state.combos[state.picked].size(); ++i)
            frames += " " + Code(state.combos[state.picked][i].move) + "@" + std::to_string(state.player.FramesOf(i));
        REXLOG_INFO("[combos] fighter {} combo {}: {} (move {}){}", state.fighter, state.picked + 1, kWords[size_t(state.player.Outcome())],
                    state.player.WrongAt() + 1, frames);
    }
    return gives;
}

}  // namespace

#else

bool OnScreenMessage(std::string_view) { return false; }

#endif

}  // namespace sf3tsoereborn::combos

#ifndef SF3TSOEREBORN_TU

// One frame of a fighter starts here: (fighter, the buttons). Only training and Versus on this PC: online, the other
// PC would have to play it too.
REX_EXTERN(__imp__sub_82340E78);

REX_HOOK_RAW(sub_82340E78)
{
    constexpr uint32_t kMode = 0x83435412;
    constexpr uint8_t kVersus = 1, kTraining = 3;
    const uint32_t fighter = ctx.r3.u32;
    using namespace sf3tsoereborn::combos;
    if ((base[kMode] == kTraining || base[kMode] == kVersus) && (fighter == kFirst || fighter == kFirst + kSize) && base[fighter + kIsPlayed])
        ctx.r4.u64 = InFight(base, fighter, uint16_t(ctx.r4.u32));
    __imp__sub_82340E78(ctx, base);
}

#endif
