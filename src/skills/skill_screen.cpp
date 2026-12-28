#include "skills/skill_screen.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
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
#include "lobby/lobby_overlay.h"
#include "skills/skill_editor.h"
#include "skills/skill_editor_draw.h"
#include "skills/skill_fight.h"

namespace sf3tsoereborn::skills {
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

    // The fight
    std::array<int, 2> fighters{-1, -1};
    std::array<SkillSet, 2> skills;
    Fight fight;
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

std::filesystem::path SkillsPath(int fighter)
{
    char name[16];
    std::snprintf(name, sizeof(name), "%02d.txt", fighter);
    return rex::filesystem::GetExecutableFolder() / "data" / "skills" / name;
}

SkillSet LoadSkills(int fighter)
{
    const Bytes text = ReadFile(SkillsPath(fighter));
    std::string problem;
    const auto skills = FromText({reinterpret_cast<const char*>(text.data()), text.size()}, fighter, &problem);
    if (!skills) REXLOG_WARN("[skills] {} has a mistake at {}; all moves are normal for this fighter", SkillsPath(fighter).filename().string(), problem);
    return skills.value_or(SkillSet{});
}

// First to a file next to it, so that a crash or a full disk can't cost the player what he had.
bool SaveSkills(int fighter, const SkillSet& skills)
{
    const auto path = SkillsPath(fighter);
    const std::string text = ToText(skills);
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
        out << "# " << colours::EntryName(fighter) << ", made with Skill Edit on the main menu\n" << text;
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
    editor.Loaded(LoadSkills(editor.Fighter()), picture ? std::make_shared<const colours::Picture>(std::move(*picture)) : nullptr, palette);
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
        const double seconds = std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
        // Behind all windows, so F4 stays on top.
        skills::Draw(*ImGui::GetBackgroundDrawList(), io.DisplaySize, *state.editor, lobby::MenuFonts(), std::fmod(seconds, 3600.0));
    }
};

}  // namespace

void SetGameFiles(const std::filesystem::path& game_files)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    state.game_files = game_files;
}

std::unique_ptr<rex::ui::ImGuiDialog> CreateSkillOverlay(rex::ui::ImGuiDrawer* drawer) { return std::make_unique<Overlay>(drawer); }

bool TakePad(const lobby::Pad& pad)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    const uint32_t pressed = state.presses.Read(pad, Clock::now());
    if (!state.editor) {
        if (!state.let_go) return false;
        state.let_go = !lobby::Presses::Free(pad);
        return true;
    }
    Editor& editor = *state.editor;
    switch (editor.Press(pressed)) {
    case Editor::Wish::kNothing: break;
    case Editor::Wish::kLoad: Load(state.game_files, editor); break;
    case Editor::Wish::kSave: {
        const bool saved = SaveSkills(editor.Fighter(), editor.Set());
        REXLOG_INFO("[skills] fighter {}: {}", editor.Fighter(), saved ? "saved" : "NOT saved");
        editor.Saved(saved);
        break;
    }
    case Editor::Wish::kClose:
        state.last_fighter = editor.Fighter();
        state.editor.reset();
        state.let_go = true;
        state.fighters = {-1, -1};  // read them again in the next fight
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

bool OnScreenMessage(std::string_view name)
{
    if (name != colours::kSkillRowPicked) return false;
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.editor) return true;
    REXLOG_INFO("[skills] Skill Edit was opened");
    state.editor.emplace(state.last_fighter);
    Load(state.game_files, *state.editor);
    return true;
}

namespace {

Paint AfterFrame(uint8_t* base, uint32_t fighter)
{
    constexpr uint32_t kFighter = 0x39C;
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    for (size_t side = 0; side < 2; ++side) {
        const uint32_t at = kFirst + kSize * uint32_t(side) + kFighter;
        const int now = base[at] << 8 | base[at + 1];
        if (state.fighters[side] == now) continue;
        state.fighters[side] = now;
        state.skills[side] = now > 0 && now < kFighters ? LoadSkills(now) : SkillSet{};
        if (!state.skills[side].empty()) REXLOG_INFO("[skills] player {}: fighter {} has {} changed moves", side + 1, now, state.skills[side].size());
    }
    return state.fight.After(base, fighter, state.skills);
}

}  // namespace

#else

bool OnScreenMessage(std::string_view) { return false; }

#endif

}  // namespace sf3tsoereborn::skills

#ifndef SF3TSOEREBORN_TU

REX_EXTERN(sub_8230B4E0);  // sends the strips of colours that have changed to the graphics card
REX_EXTERN(__imp__sub_82340E78);  // one frame of a fighter: (fighter, the buttons)

namespace {

using sf3tsoereborn::skills::Row;

// A strip: 64 colours that something is drawn with. Fighters have 0 and 8, their shadows 4 and 12.
void PutStrip(uint8_t* base, uint32_t strip, const Row* row, int side)
{
    constexpr uint32_t kStrips = 0x833478C0, kChanged = 0x83376F2C, kTable = 0x833771A0;
    uint8_t* const to = base + kStrips + 0x80 * strip;
    std::copy_n(base + kTable + 0x800 * uint32_t(side), 0x80, to);
    if (row) {
        for (size_t i = 1; i < row->size(); ++i) {  // the first is see-through
            const uint16_t value = sf3tsoereborn::colours::ToGame((*row)[i]);
            to[2 * i] = uint8_t(value >> 8);
            to[2 * i + 1] = uint8_t(value);
        }
    }
    base[kChanged + 3 - strip / 8] |= uint8_t(1u << strip % 8);
}

}  // namespace

// Not online and not in replays yet: a shadow is an object of the fight, so the other PC would need the same ones.
REX_HOOK_RAW(sub_82340E78)
{
    constexpr uint32_t kMode = 0x83435412, kFullColours = 0x83376E68;  // 1: fighters are drawn with 24-bit colours, not their strip
    constexpr uint8_t kOnline = 2, kReplay = 5;
    const uint32_t fighter = ctx.r3.u32;
    PPCContext call = ctx;
    __imp__sub_82340E78(ctx, base);
    using namespace sf3tsoereborn::skills;
    if (base[kMode] == kOnline || base[kMode] == kReplay || (fighter != kFirst && fighter != kFirst + kSize)) return;
    const Paint paint = AfterFrame(base, fighter);
    if (!paint.fighter && !paint.trail && !paint.own) return;
    const int side = fighter == kFirst ? 0 : 1;
    const uint32_t strip = 8 * uint32_t(side);
    sub_8230B4E0(call, base);  // what the game itself has changed goes first, as it is
    if (paint.trail) PutStrip(base, strip + 4, &*paint.trail, side);
    if (paint.own) PutStrip(base, strip, nullptr, side);
    if (paint.fighter) PutStrip(base, strip, &*paint.fighter, side);
    const uint8_t full = base[kFullColours];
    if (paint.fighter) base[kFullColours] = 0;
    call.r1 = ctx.r1;
    sub_8230B4E0(call, base);
    base[kFullColours] = full;
}

#endif
