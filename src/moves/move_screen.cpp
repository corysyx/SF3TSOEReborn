#include "moves/move_screen.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include <imgui.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "colours/colour_editor.h"
#include "colours/colour_screen.h"
#include "colours/fighter_picture.h"
#include "colours/fighters.h"
#include "colours/menu_row.h"
#include "colours/redrawn.h"
#include "lobby/lobby_overlay.h"
#include "moves/move_editor.h"
#include "moves/move_editor_draw.h"
#include "online/play_online.h"

namespace sf3tsoereborn::moves {
namespace {

using Bytes = std::vector<uint8_t>;

std::filesystem::path File() { return rex::filesystem::GetExecutableFolder() / "data" / "custom-moves.txt"; }

Bytes ReadFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The player's own, read once
struct Store {
    std::mutex mutex;
    std::optional<Customs> customs;
};
Store& TheStore()
{
    static Store store;
    return store;
}
Customs Mine()
{
    Store& store = TheStore();
    const std::lock_guard lock(store.mutex);
    if (!store.customs) store.customs = LoadCustoms(File());
    return *store.customs;
}

struct State {
    std::mutex mutex;
    std::optional<MoveEditor> editor;
    int last_fighter = 2;  // Ryu
    colours::Presses presses;
    bool let_go = false;  // the menu closed; the game waits until the buttons are released
    // Of the fighter that's shown
    int fighter = -1, row = -1;
    double row_since = 0;
    Bytes file;
    Drawn drawn;
    std::map<int, std::optional<colours::Picture>> pictures;
};
State& TheState()
{
    static State state;
    return state;
}

void Show(State& state, int fighter)
{
    if (state.fighter == fighter) return;
    const colours::Fighter& who = colours::kRoster[size_t(fighter)];
    char name[16];
    std::snprintf(name, sizeof(name), "pl%02d.bin", who.file);
    state.fighter = fighter;
    state.file = ReadFile(colours::GameFiles() / "Player" / name);
    state.pictures.clear();
    std::snprintf(name, sizeof(name), "pl%02dpl.bin", who.file);
    const Bytes colours = ReadFile(colours::GameFiles() / "Colors" / name);
    state.drawn.colours = {};
    for (size_t i = 0; i < state.drawn.colours.size() && 2 * i + 2 <= colours.size(); ++i)
        state.drawn.colours[i] = colours::FromGame(uint16_t(colours[2 * i] | colours[2 * i + 1] << 8));
    state.drawn.stands = who.pose;
    state.drawn.picture = [&state](int number) -> const colours::Picture* {
        const auto [found, fresh] = state.pictures.try_emplace(number);
        if (fresh && number >= int(kRedrawnShot)) {
            std::map<int, std::vector<uint8_t>> files;
            found->second = colours::Redraw(colours::AllRedrawn()[size_t(number - int(kRedrawnShot))], [&](int fighter) -> std::span<const uint8_t> {
                auto& file = files[fighter];
                char name[16];
                std::snprintf(name, sizeof(name), "pl%02d.bin", colours::kRoster[size_t(fighter)].file);
                if (file.empty()) file = ReadFile(colours::GameFiles() / "Player" / name);
                return file;
            });
        } else if (fresh) {
            found->second = colours::ReadPicture(state.file, size_t(number));
        }
        return found->second ? &*found->second : nullptr;
    };
}

class Overlay final : public rex::ui::ImGuiDialog {
public:
    explicit Overlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

private:
    void OnDraw(ImGuiIO& io) override
    {
        State& state = TheState();
        const std::lock_guard lock(state.mutex);
        if (!state.editor) return;
        Show(state, state.editor->Fighter());
        const double now = ImGui::GetTime();
        const int row = state.editor->Row() + 100 * int(state.editor->On());
        if (row != state.row) state.row = row, state.row_since = now;  // each move from its start
        // The list behind all windows, so F4 stays on top.
        moves::Draw(*ImGui::GetBackgroundDrawList(), io.DisplaySize, *state.editor, state.drawn, lobby::MenuFonts(), now - state.row_since);
    }
};

}  // namespace

std::unique_ptr<rex::ui::ImGuiDialog> CreateMoveOverlay(rex::ui::ImGuiDrawer* drawer) { return std::make_unique<Overlay>(drawer); }

bool OnScreenMessage(std::string_view name)
{
    if (name != colours::kMovesPicked) return false;
    Customs mine = Mine();
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.editor) return true;
    REXLOG_INFO("[moves] Move Edit was opened");
    state.editor.emplace(std::move(mine), state.last_fighter);
    return true;
}

bool TakePad(const lobby::Pad& pad)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    const uint32_t pressed = state.presses.Read(pad, std::chrono::steady_clock::now());
    if (!state.editor) {
        if (!state.let_go) return false;
        state.let_go = !lobby::Presses::Free(pad);
        return true;
    }
    MoveEditor& editor = *state.editor;
    switch (editor.Press(pressed)) {
    case MoveEditor::Wish::kNothing: break;
    case MoveEditor::Wish::kSave: {
        const bool saved = SaveCustoms(File(), editor.All());
        REXLOG_INFO("[moves] the versions of fighter {}: {}", editor.Fighter(), saved ? "saved" : "NOT saved");
        editor.Saved(saved);
        Store& store = TheStore();
        const std::lock_guard keep(store.mutex);
        store.customs = editor.All();
        break;
    }
    case MoveEditor::Wish::kClose:
        state.last_fighter = editor.Fighter();
        state.editor.reset();
        state.let_go = true;
        state.fighter = -1, state.file = {}, state.pictures.clear();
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

std::string PackedCustoms() { return Pack(Mine()); }

#ifndef SF3TSOEREBORN_TU  // as everything that asks for them

std::array<Custom, kSlots> CustomsOf(const uint8_t* base, int player, int fighter)
{
    if (fighter < 0 || fighter >= kFighterCount) return {};
    const auto own = colours::OwnPlayer(base);
    if (!own) return Mine()[size_t(fighter)];
    const auto shared = online::SharedMoves();
    if (!shared) return {};
    auto customs = Unpack(int(*own) == player ? shared->ours : shared->theirs)[size_t(fighter)];
    if (int(*own) != player) return customs;
    // The names are only on this PC. One that was changed since keeps the name that it had there; the moves are as they were.
    const auto mine = Mine()[size_t(fighter)];
    for (size_t i = 0; i < customs.size(); ++i) customs[i].name = mine[i].name;
    return customs;
}

#endif

}  // namespace sf3tsoereborn::moves
