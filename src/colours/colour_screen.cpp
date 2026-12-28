#include "colours/colour_screen.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string_view>
#include <system_error>
#include <vector>

#include <imgui.h>
#include <rex/filesystem.h>
#include <rex/filesystem/devices/host_path_device.h>
#include <rex/filesystem/vfs.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "colours/colour_editor.h"
#include "colours/colour_editor_draw.h"
#include "colours/fighters.h"
#include "colours/menu_row.h"
#include "lobby/lobby_overlay.h"

namespace sf3tsoereborn::colours {
namespace {

using Clock = std::chrono::steady_clock;
using Bytes = std::vector<uint8_t>;

struct State {
    std::mutex mutex;
    std::filesystem::path game_files;
    std::optional<Editor> editor;
    int last_fighter = 2;  // Ryu
    Presses presses;
    bool let_go = false;  // the menu closed; the game waits until the buttons are released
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

std::filesystem::path ChangesPath(int fighter)
{
    char name[16];
    std::snprintf(name, sizeof(name), "%02d.txt", fighter);
    return rex::filesystem::GetExecutableFolder() / "data" / "colours" / name;
}

FighterFiles Load(const std::filesystem::path& game_files, int fighter)
{
    const Fighter& who = kRoster[size_t(fighter)];
    char name[16];
    FighterFiles files;
    std::snprintf(name, sizeof(name), "pl%02d.bin", who.file);
    if (auto picture = ReadPicture(ReadFile(game_files / "Player" / name), size_t(who.pose)))
        files.picture = std::make_shared<const Picture>(std::move(*picture));
    else
        REXLOG_WARN("[colours] no picture in {}", name);
    std::snprintf(name, sizeof(name), "pl%02dpl.bin", who.file);
    const Bytes colours = ReadFile(game_files / "Colors" / name);
    if (colours.size() < files.original.size() * kColours * 2) REXLOG_WARN("[colours] no colours in {}", name);
    else
        for (size_t outfit = 0; outfit < files.original.size(); ++outfit)
            for (size_t i = 0; i < kColours; ++i) {
                const size_t at = 2 * (outfit * kColours + i);
                files.original[outfit][i] = FromGame(uint16_t(colours[at] | colours[at + 1] << 8));
            }
    files.changes = LoadChanges(fighter);
    return files;
}

// First to a file next to it, so that a crash or a full disk can't cost the player the colours he had.
bool SaveChanges(int fighter, const Changes& changes)
{
    const auto path = ChangesPath(fighter);
    std::error_code error;
    if (changes.empty()) {
        std::filesystem::remove(path, error);
        return !error;
    }
    std::filesystem::create_directories(path.parent_path(), error);
    auto fresh = path;
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::binary);
        out << "# " << kRoster[size_t(fighter)].name << ", made with Colour Edit on the main menu\n" << ToText(changes);
        out.close();
        if (!out) return false;
    }
    std::filesystem::rename(fresh, path, error);
    return !error;
}

class Overlay final : public rex::ui::ImGuiDialog {
public:
    explicit Overlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

private:
    void OnDraw(ImGuiIO& io) override
    {
        State& state = TheState();
        const std::lock_guard lock(state.mutex);
        // The list behind all windows, so F4 stays on top.
        if (state.editor)
            colours::Draw(*ImGui::GetBackgroundDrawList(), io.DisplaySize, *state.editor, lobby::MenuFonts(), ImGui::GetTime());
    }
};

}  // namespace

Changes LoadChanges(int fighter)
{
    const auto path = ChangesPath(fighter);
    const Bytes text = ReadFile(path);
    if (text.empty()) return {};
    std::string problem;
    const auto changes = FromText({reinterpret_cast<const char*>(text.data()), text.size()}, &problem);
    if (!changes) REXLOG_WARN("[colours] {} has a mistake at {}; using the game's own colours", path.filename().string(), problem);
    return changes.value_or(Changes{});
}

std::unique_ptr<rex::ui::ImGuiDialog> CreateColourOverlay(rex::ui::ImGuiDrawer* drawer)
{
    return std::make_unique<Overlay>(drawer);
}

bool TakePad(const lobby::Pad& pad)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    const uint32_t pressed = state.presses.Read(pad, Clock::now());
    if (!state.editor) {
        if (state.let_go) {
            state.let_go = !lobby::Presses::Free(pad);
            return true;
        }
        return false;
    }
    Editor& editor = *state.editor;
    switch (editor.Press(pressed, state.presses.Held())) {
    case Editor::Wish::kNothing: break;
    case Editor::Wish::kLoad: editor.Loaded(Load(state.game_files, editor.Fighter())); break;
    case Editor::Wish::kSave: {
        const bool saved = SaveChanges(editor.Fighter(), editor.AllChanges());
        REXLOG_INFO("[colours] fighter {}, outfit {}: {}", editor.Fighter(), editor.OutfitNumber(), saved ? "saved" : "NOT saved");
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

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

void Open()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.editor) return;
    REXLOG_INFO("[colours] the colour menu was opened");
    state.editor.emplace(state.last_fighter);
    state.editor->Loaded(Load(state.game_files, state.last_fighter));
}

void MountMenuRow(rex::Runtime& runtime, const std::filesystem::path& game_files, const std::filesystem::path& copies)
{
    {
        State& state = TheState();
        const std::lock_guard lock(state.mutex);
        state.game_files = game_files;
    }
    const auto changed = AddMenuRowToZip(ReadFile(game_files / "zip" / "screens.zip"));
    if (!changed) {
        REXLOG_WARN("[colours] the main menu's file isn't as expected; no Colour Edit row");
        return;
    }
    std::error_code error;
    std::filesystem::create_directories(copies / "zip", error);
    std::ofstream out(copies / "zip" / "screens.zip", std::ios::binary);
    out.write(reinterpret_cast<const char*>(changed->data()), std::streamsize(changed->size()));
    out.close();
    if (!out) {
        REXLOG_WARN("[colours] the changed main menu couldn't be written; no Colour Edit row");
        return;
    }

    // The same folder again under another name, with the copy on top of it. Mods stay above both.
    constexpr const char* kPlace = "\\Device\\ColourEdit";
    auto layers = runtime.ModOverlayRoots("game");
    layers.push_back(copies);
    auto device = std::make_unique<rex::filesystem::HostPathDevice>(kPlace, std::filesystem::absolute(game_files),
                                                                    !REXCVAR_GET(allow_game_relative_writes));
    device->set_overlay_roots(std::move(layers));
    auto* const files = runtime.file_system();
    if (!files || !device->Initialize() || !files->RegisterDevice(std::move(device))) {
        REXLOG_WARN("[colours] the changed main menu couldn't be added; no Colour Edit row");
        return;
    }
    for (const char* drive : {"game:", "d:"}) {
        files->UnregisterSymbolicLink(drive);
        files->RegisterSymbolicLink(drive, kPlace);
    }
    REXLOG_INFO("[colours] Colour Edit is on the main menu");
}

#else

void MountMenuRow(rex::Runtime&, const std::filesystem::path&, const std::filesystem::path&) {}

#endif

}  // namespace sf3tsoereborn::colours

#ifndef SF3TSOEREBORN_TU

// What the main menu tells the game: (the menu, the message's name, ...). Ours is a message that the game doesn't know.
REX_EXTERN(__imp__sub_822734A8);

REX_HOOK_RAW(sub_822734A8)
{
    using namespace sf3tsoereborn::colours;
    const char* const name = ctx.r4.u32 ? rex::memory::GuestPtr<const char*>(base, ctx.r4.u32) : nullptr;
    if (name && std::string_view(name, strnlen(name, kRowPicked.size() + 1)) == kRowPicked) return Open();
    __imp__sub_822734A8(ctx, base);
}

#endif
