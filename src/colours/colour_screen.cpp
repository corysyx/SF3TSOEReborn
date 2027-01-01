#include "colours/colour_screen.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <imgui.h>
#include <rex/filesystem.h>
#include <rex/filesystem/devices/host_path_device.h>
#include <rex/filesystem/vfs.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "colours/colour_editor.h"
#include "colours/colour_editor_draw.h"
#include "colours/effects.h"
#include "colours/fighters.h"
#include "colours/keep_file.h"
#include "colours/life_bars.h"
#include "colours/menu_row.h"
#include "colours/pack_looks.h"
#include "colours/pick_look.h"
#include "colours/pick_look_draw.h"
#include "colours/throws.h"
#include "lobby/game_font.h"
#include "lobby/lobby_overlay.h"
#include "menu/button_icons.h"
#include "menu/tidy_screens.h"
#include "menu/title_name.h"
#include "video/crt_filter.h"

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

std::atomic<bool> g_shows_other{true};  // read from the disk as the game starts
std::atomic<Clock::rep> g_hidden_at{0};

Bytes ReadFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string TextOf(const std::filesystem::path& path)
{
    const Bytes bytes = ReadFile(path);
    return {bytes.begin(), bytes.end()};
}

std::filesystem::path ChangesPath(int fighter)
{
    char name[16];
    std::snprintf(name, sizeof(name), "%02d.txt", fighter);
    return rex::filesystem::GetExecutableFolder() / "data" / "colours" /
           (fighter == kHitSparks ? "hit-sparks.txt" : fighter == kLifeBars ? "life-bars.txt" : name);
}

constexpr const char* kBarsZip = "hirez.wad.zip";
constexpr const char* kStartZip = "startscreen.wad.zip";

std::filesystem::path SwapsPath(int fighter)
{
    char name[16];
    std::snprintf(name, sizeof(name), "%02d.txt", fighter);
    return rex::filesystem::GetExecutableFolder() / "data" / "colours" / "projectiles" / name;
}

std::filesystem::path ShowPath() { return rex::filesystem::GetExecutableFolder() / "data" / "colours" / "hide-other-player.txt"; }

// As the hook paints them (InShades in projectile_hook.cpp), so that the menu shows what the fight does.
Palette InBlue(Palette palette, const Palette& hadoken)
{
    std::map<int, Colour> from, to;
    for (int i = 1; i <= 28; ++i) from[i] = palette[size_t(i)], to[i] = hadoken[size_t(i)];
    for (const auto& [number, colour] : InShadesOf(from, to)) palette[size_t(number)] = colour;
    return palette;
}

// The pictures of an effect as one, or nothing when they can't all be read.
std::shared_ptr<const Picture> Together(const std::vector<Shown>& pictures, const std::map<PictureFile, Bytes>& in)
{
    std::vector<Picture> all;
    for (const Shown& shown : pictures) {
        auto read = ReadPicture(in.at(shown.file), size_t(shown.picture));
        if (!read) return nullptr;
        all.push_back(std::move(*read));
    }
    return std::make_shared<const Picture>(Stack(all));
}

Palette Row(const Bytes& colours, int row)
{
    Palette palette{};
    for (size_t i = 0; i < kColours; ++i) {
        const size_t at = 2 * (size_t(row) * kColours + i);
        if (at + 2 <= colours.size()) palette[i] = FromGame(uint16_t(colours[at] | colours[at + 1] << 8));
    }
    return palette;
}

// One of the kLooks before the player changed it. Nothing when he hasn't got it.
std::optional<Palette> OutfitColours(const Bytes& file, int fighter, int look)
{
    if (look % kLooksEach >= LooksOf(fighter, look / kLooksEach)) return std::nullopt;
    auto palette = look < kLooksEach || IsCustom(look) ? Row(file, OutfitOf(fighter, look)) : PackPalette(fighter, look);
    if (palette && fighter == 2) (*palette)[size_t(kBelt)] = (*palette)[size_t(kBlack)];  // the packs don't know that colour either
    return palette;
}

// A fighter's pictures. Ryu's have a colour of its own for his belt; that takes a moment, so it's done once.
const Bytes& Pictures(const std::filesystem::path& game_files, int fighter)
{
    static std::map<int, Bytes> kept;  // Ryu's only
    static Bytes other;
    char name[16];
    std::snprintf(name, sizeof(name), "pl%02d.bin", kRoster[size_t(fighter)].file);
    if (fighter != 2) return other = ReadFile(game_files / "Player" / name);
    auto [file, fresh] = kept.try_emplace(fighter);
    if (fresh) {
        file->second = ReadFile(game_files / "Player" / name);
        if (auto own = WithOwnBelt(file->second)) file->second = std::move(*own);
        else REXLOG_WARN("[colours] {} isn't as expected; Ryu's belt goes with his hair", name);
    }
    return file->second;
}

// Which row a spark is drawn with is in the game's list of them (0x820F2D00, docs/colours.md): the hits and the flash are in the colours of the
// player who hits, the blocks and the rings in the shared ones. The pictures here together have all the colours of what they stand for.
FighterFiles LoadHitSparks(const std::filesystem::path& game_files)
{
    using enum PictureFile;
    FighterFiles files;
    const std::map<PictureFile, Bytes> in{{kSparks, ReadFile(game_files / "Effect" / "ef06.bin")}, {kOwn, ReadFile(game_files / "Player" / "pl07.bin")}};
    const auto add = [&](int row, std::string what, const Palette& colours, const std::vector<Shown>& pictures) {
        auto shown = Together(pictures, in);
        if (shown) files.looks.push_back({row, "", std::move(what), colours, std::move(shown), false, true, {}, -1, true});
        else REXLOG_WARN("[colours] no picture for {}", what);
    };
    const auto built_in = BuiltInSparks();
    for (int player = 0; player < 2; ++player) {
        const std::string whose = player ? "PLAYER 2  " : "PLAYER 1  ";
        const Palette& colours = built_in[size_t(player)];
        add(player, whose + "HITS", colours, {{kSparks, 1245}, {kSparks, 1075}});
        add(player, whose + "FLASH", colours, {{kSparks, 1275}, {kSparks, 1257}});
        add(player, whose + "ROUND FLASH", colours, {{kSparks, 19}, {kSparks, 22}, {kSparks, 24}});
        add(player, whose + "IBUKI'S KUNAI", colours, {{kOwn, 1329}, {kOwn, 1601}, {kOwn, 790}});
    }
    const Palette shared = Row(ReadFile(game_files / "Colors" / "default.bin"), 0);
    add(kFirstShared, "BLOCKS", shared, {{kSparks, 533}, {kSparks, 502}});
    add(kFirstShared, "RINGS", shared, {{kSparks, 1267}, {kSparks, 1265}});
    add(kFirstShared, "BIG BURST", shared, {{kSparks, 304}});
    files.changes = LoadChanges(kHitSparks);
    return files;
}

FighterFiles LoadLifeBars(const std::filesystem::path& game_files)
{
    FighterFiles files;
    const auto file = lobby::FromZip(ReadFile(game_files / "zip" / kBarsZip), kLifeBarFile);
    const auto bars = file ? ReadLifeBars(*file) : std::nullopt;
    if (!bars) REXLOG_WARN("[colours] the life bars' picture isn't as expected");
    Look look{0, "", "ALL", bars ? bars->colours : Palette{}, bars ? std::make_shared<const Picture>(bars->picture) : nullptr, false, false, {}, -1, false};
    for (int part = 0; part < int(kBarParts.size()); ++part) look.parts.push_back({1 + part * kBarShades, (part + 1) * kBarShades, kBarParts[size_t(part)]});
    files.looks.push_back(std::move(look));
    files.changes = LoadChanges(kLifeBars);
    return files;
}

FighterFiles Load(const std::filesystem::path& game_files, int fighter)
{
    if (fighter == kHitSparks) return LoadHitSparks(game_files);
    if (fighter == kLifeBars) return LoadLifeBars(game_files);
    const Fighter& who = kRoster[size_t(fighter)];
    char name[16];
    FighterFiles files;
    std::snprintf(name, sizeof(name), "pl%02d.bin", who.file);
    std::map<PictureFile, Bytes> in{{PictureFile::kOwn, Pictures(game_files, fighter)},
                                    {PictureFile::kProjectiles, ReadFile(game_files / "Effect" / "ef07_A.bin")}};
    const auto pose = Together({{PictureFile::kOwn, who.pose}}, in);
    if (!pose) REXLOG_WARN("[colours] no picture in {}", name);

    std::snprintf(name, sizeof(name), "pl%02dpl.bin", who.file);
    const Bytes colours = ReadFile(game_files / "Colors" / name), shared = ReadFile(game_files / "Colors" / "default.bin");
    if (colours.size() < size_t(kEndEffects) * kColours * 2) REXLOG_WARN("[colours] no colours in {}", name);
    for (int number = 0; number < kLooks; ++number) {
        const auto palette = OutfitColours(colours, fighter, number);
        Look look{RowOfLook(number), kPicked[size_t(number % kLooksEach)].button, LookName(fighter, number), palette.value_or(Palette{}), pose, true, false, {}, -1, false};
        look.there = palette.has_value();
        if (fighter == kGill) look.parts = {{17, 31, "FIRE SIDE"}, {1, 15, "ICE SIDE"}, {33, 41, "HAIR"}, {42, 47, "LOINCLOTH"}, {16, 16, "EYES"}};
        files.looks.push_back(std::move(look));
    }
    files.changes = LoadChanges(fighter);
    if (fighter == kGill) return files;  // his effects are twice in his file as well; not yet
    for (const Effect& effect : EffectsOf(fighter)) {
        const bool flash = effect.pictures.size() == 1 && effect.pictures[0].picture == who.pose;
        auto shown = flash ? pose : Together(effect.pictures, in);
        const Palette original = effect.row >= kFirstShared ? Row(shared, effect.row - kFirstShared) : Row(colours, effect.row);
        if (shown) files.looks.push_back({effect.row, "", effect.name, original, std::move(shown), flash, true, {}, effect.also, !flash});
        else REXLOG_WARN("[colours] no picture for {}", effect.name);
    }

    // Projectiles that can look like another one
    const auto all = AllThrown();
    if (std::ranges::none_of(all, [&](const Thrown& each) { return each.fighter == fighter; })) return files;
    std::map<int, Bytes> pictures;
    for (const ProjectileLook& look : ProjectileLooks()) {
        const auto [file, fresh] = pictures.try_emplace(look.file);
        std::snprintf(name, sizeof(name), "pl%02d.bin", kRoster[size_t(look.fighter)].file);
        if (fresh) file->second = ReadFile(look.file == kSharedPictures ? game_files / "Effect" / "ef07_A.bin" : game_files / "Player" / name);
        std::snprintf(name, sizeof(name), "pl%02dpl.bin", kRoster[size_t(look.fighter)].file);
        Palette palette = look.row >= kFirstShared ? Row(shared, look.row - kFirstShared) : Row(ReadFile(game_files / "Colors" / name), look.row);
        if (look.blue) palette = InBlue(palette, Row(ReadFile(game_files / "Colors" / "pl02pl.bin"), 19));
        files.choices.push_back(ReadLikeChoice(look, file->second, palette));
    }
    files.swaps = LoadSwaps(fighter);
    for (Look& look : files.looks) {
        if (look.IsEffect()) look.thrown = ThrownBy(fighter, look.what);
        if (look.thrown < 0 || !IsNew(look.thrown)) continue;
        // Not in the fighter's own files: as the look that it has.
        const auto& itself = files.choices[size_t(AllThrown()[size_t(look.thrown)].looks)];
        look.original = itself.colours;
        if (itself.picture) look.picture = itself.picture, look.more = itself.more;
    }
    return files;
}

// First to a file next to it, so that a crash or a full disk can't cost the player the colours he had.
// The fighter throwing the projectile that the menu is on.
TryOut LoadTryOut(const std::filesystem::path& game_files, const Editor& editor)
{
    const auto pictures = [&](int fighter) { return Pictures(game_files, fighter); };
    const auto colours = [&](int fighter) {
        char name[16];
        std::snprintf(name, sizeof(name), "pl%02dpl.bin", kRoster[size_t(fighter)].file);
        Palette palette = Row(ReadFile(game_files / "Colors" / name), 0);
        if (fighter == 2) palette[size_t(kBelt)] = palette[size_t(kBlack)];
        return palette;
    };
    const int fighter = editor.Fighter(), target = TargetOf(fighter);
    const Look& look = editor.Current();
    TryOut out;
    bool all = true;
    const auto read = [&](const Bytes& file, int picture) {
        auto one = ReadPicture(file, size_t(picture));
        all &= one.has_value();
        return one.value_or(Picture{});
    };
    const Bytes own = pictures(fighter), other = pictures(target), sparks = ReadFile(game_files / "Effect" / "ef06.bin");
    const Bytes akumas = FliesDown(look.thrown) && fighter != 14 ? pictures(14) : Bytes{};
    for (const Pose& pose : ThrowOf(fighter, FliesDown(look.thrown)).poses) {
        auto open = akumas.empty() ? std::nullopt : WithOpenHand(own, akumas, pose.picture);
        out.poses.push_back(open ? std::move(*open) : read(own, pose.picture));
    }
    out.poses.push_back(read(own, kRoster[size_t(fighter)].pose));
    out.stands = read(other, kRoster[size_t(target)].pose);
    out.hurt = read(other, kHurtPose);
    for (const Pose& pose : kBurst) out.burst.push_back(read(sparks, pose.picture));
    out.fighter = editor.Looks()[size_t(editor.Button())].original;
    if (const auto changed = editor.AllChanges().find(RowOfLook(editor.Button())); changed != editor.AllChanges().end())
        for (const auto& [number, colour] : changed->second) out.fighter[size_t(number)] = colour;
    out.target = colours(target);
    out.sparks = BuiltInSparks()[0];
    const int which = look.like >= 0 ? look.like : AllThrown()[size_t(look.thrown)].looks;
    if (which >= 0) {
        const ProjectileLook& flies = ProjectileLooks()[size_t(which)];
        const Bytes file = flies.file == kSharedPictures ? ReadFile(game_files / "Effect" / "ef07_A.bin") : pictures(flies.file - 1);
        const double degrees = TurnFor(look.thrown, which);
        for (int i = flies.first; i <= flies.last; ++i) out.flies.push_back(degrees == 0 ? read(file, i) : Turned(read(file, i), degrees));
    } else if (look.picture) {
        out.flies.push_back(*look.picture);
        out.flies[0].left = -look.picture->width / 2, out.flies[0].top = -look.picture->height / 2;
    }
    if (!all) {
        REXLOG_WARN("[projectiles] not all pictures for trying {} could be read", look.what);
        return {};
    }
    return out;
}

// `readable`: what's there now could be read. If not, the menu didn't show it and is about to save over it, so a copy of it stays.
bool SaveText(const std::filesystem::path& path, int fighter, const std::string& text, bool readable)
{
    std::error_code error;
    if (!readable && !KeepUnreadable(path)) return false;
    if (text.empty()) {
        std::filesystem::remove(path, error);
        return !error;
    }
    std::filesystem::create_directories(path.parent_path(), error);
    auto fresh = path;
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::binary);
        out << "# " << EntryName(fighter) << ", made with Colour Edit on the main menu\n" << text;
        out.close();
        if (!out) return false;
    }
    std::filesystem::rename(fresh, path, error);
    return !error;
}

bool SaveChanges(int fighter, Changes changes)
{
    changes.erase(kNoRow);  // a file with it couldn't be read again
    return SaveText(ChangesPath(fighter), fighter, ToText(changes), FromText(TextOf(ChangesPath(fighter))).has_value());
}
bool SaveSwaps(int fighter, const ButtonSwaps& swaps)
{
    return SaveText(SwapsPath(fighter), fighter, SwapsToText(swaps), SwapsFromText(TextOf(SwapsPath(fighter)), fighter).has_value());
}

// Everything that the menu after picking a fighter shows, with the player's own changes.
PickLooks LoadPickLooks(const std::filesystem::path& game_files, int fighter)
{
    PickLooks out;
    out.fighter = fighter;
    if (fighter < 0 || fighter >= kFighters) return out;
    char name[16];
    std::snprintf(name, sizeof(name), "pl%02dpl.bin", kRoster[size_t(fighter)].file);
    const Bytes file = ReadFile(game_files / "Colors" / name);
    const Changes changes = LoadChanges(fighter);
    for (int look = 0; look < kLooks; ++look) {
        out.colours[size_t(look)] = OutfitColours(file, fighter, look).value_or(Palette{});
        const auto changed = changes.find(RowOfLook(look));
        if (changed == changes.end()) continue;
        out.own[size_t(look)] = true;
        for (const auto& [number, colour] : changed->second) out.colours[size_t(look)][size_t(number)] = colour;
    }
    out.picture = ReadPicture(Pictures(game_files, fighter), size_t(kRoster[size_t(fighter)].pose));
    if (out.picture) out.shown = ShownColours(*out.picture, out.colours);
    return out;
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
        const auto views = PickViews();
        for (int player = 0; player < 2; ++player) {
            const PickView& view = views[size_t(player)];
            if (!view.on) continue;
            Picking& picking = picking_[size_t(player)];
            if (!view.secret && (picking.start != view.start || picking.looks.fighter != view.fighter)) picking = {view.start, LoadPickLooks(state.game_files, view.fighter)};
            DrawPick(*ImGui::GetBackgroundDrawList(), io.DisplaySize, view, picking.looks, player, lobby::MenuFonts());
        }
    }

    struct Picking { uint32_t start = 0; PickLooks looks; };
    std::array<Picking, 2> picking_;
};

}  // namespace

ButtonSwaps LoadSwaps(int fighter)
{
    const Bytes text = ReadFile(SwapsPath(fighter));
    if (text.empty()) return {};
    std::string problem;
    const auto swaps = SwapsFromText({reinterpret_cast<const char*>(text.data()), text.size()}, fighter, &problem);
    if (!swaps) REXLOG_WARN("[projectiles] {} has a mistake at {}; the projectiles stay as they are", SwapsPath(fighter).filename().string(), problem);
    return swaps.value_or(ButtonSwaps{});
}

std::vector<uint8_t> RyuWithOwnBelt()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    return Pictures(state.game_files, 2);
}

std::filesystem::path GameFiles()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    return state.game_files;
}

Changes LoadChanges(int fighter)
{
    const auto path = ChangesPath(fighter);
    const Bytes text = ReadFile(path);
    if (text.empty()) return {};
    std::string problem;
    auto changes = FromText({reinterpret_cast<const char*>(text.data()), text.size()}, &problem);
    if (changes && fighter == 2) NoSkinOnBelt(*changes);
    if (!changes) REXLOG_WARN("[colours] {} has a mistake at {}; using the game's own colours", path.filename().string(), problem);
    return changes.value_or(Changes{});
}

bool ShowsOther() { return g_shows_other; }

// The menu's own press comes here: it holds the lock, and its editor knows already.
static void KeepShow(bool show)
{
    g_shows_other = show;
    REXLOG_INFO("[colours] the other player's colours and projectiles online: {}", show ? "shown" : "hidden");
    std::error_code error;
    if (show) {
        std::filesystem::remove(ShowPath(), error);
        return;
    }
    std::filesystem::create_directories(ShowPath().parent_path(), error);
    std::ofstream(ShowPath()) << "While this file is here, online matches show the other player in the original colours, with the original projectiles.\n";
}

void ShowOther(bool show)
{
    KeepShow(show);
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.editor) state.editor->SetShowsOther(show);
}

void SaidHidden() { g_hidden_at = Clock::now().time_since_epoch().count(); }
bool SaysHidden()
{
    const auto at = g_hidden_at.load();
    return at && !g_shows_other && Clock::now().time_since_epoch() - Clock::duration(at) < std::chrono::seconds(10);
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
    const Editor::Wish wish = editor.Press(pressed | (state.presses.BackTapped() ? Presses::kBackTap : 0), state.presses.Held());
    switch (wish) {
    case Editor::Wish::kNothing: break;
    case Editor::Wish::kLoad: editor.Loaded(Load(state.game_files, editor.Fighter())); break;
    case Editor::Wish::kSave: {
        // Only this button's or effect's colours. The file may have others that weren't there when it was read.
        Changes all = LoadChanges(editor.Fighter());
        const Changes& own = editor.AllChanges();
        for (const int row : {editor.Row(), editor.Current().also}) {
            if (row < 0) continue;
            if (const auto found = own.find(row); found != own.end()) all[row] = found->second;
            else all.erase(row);
        }
        const bool saved = editor.Row() >= kFirstSwap ? SaveSwaps(editor.Fighter(), editor.AllSwaps()) : SaveChanges(editor.Fighter(), all);
        REXLOG_INFO("[colours] fighter {}, colours {}: {}", editor.Fighter(), editor.Row(), saved ? "saved" : "NOT saved");
        editor.Saved(saved);
        break;
    }
    case Editor::Wish::kSaveLook: {
        Changes all = LoadChanges(editor.Fighter());
        const int row = RowOfLook(editor.Button());
        if (const auto found = editor.AllChanges().find(row); found != editor.AllChanges().end()) all[row] = found->second;
        else all.erase(row);
        const bool saved = SaveChanges(editor.Fighter(), all) && SaveSwaps(editor.Fighter(), editor.AllSwaps());
        REXLOG_INFO("[colours] fighter {}, a whole look on {}: {}", editor.Fighter(), LookName(editor.Fighter(), editor.Button()), saved ? "saved" : "NOT saved");
        editor.Saved(saved);
        break;
    }
    case Editor::Wish::kTry: editor.Try(LoadTryOut(state.game_files, editor)); break;
    case Editor::Wish::kSaveLikeAndTry:
    case Editor::Wish::kSaveLike: {
        const bool saved = SaveSwaps(editor.Fighter(), editor.AllSwaps());
        REXLOG_INFO("[projectiles] fighter {}, {}: {}", editor.Fighter(), editor.Current().what, saved ? "saved" : "NOT saved");
        if (wish == Editor::Wish::kSaveLikeAndTry) editor.Try(LoadTryOut(state.game_files, editor));
        break;
    }
    case Editor::Wish::kSaveShow: KeepShow(editor.ShowsOther()); break;
    case Editor::Wish::kClose:
        state.last_fighter = editor.Fighter();
        state.editor.reset();
        state.let_go = true;
        break;
    }
    return true;
}

void PadIsMenus()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    state.presses.Forget();
}

bool PadTaken()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    return state.editor || state.let_go;
}

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

// The game doesn't know our row's message, so it mustn't see it.
bool OnScreenMessage(std::string_view name)
{
    if (name != kRowPicked) return false;
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.editor) return true;
    REXLOG_INFO("[colours] the colour menu was opened");
    state.editor.emplace(state.last_fighter, ShowsOther());
    state.editor->Loaded(Load(state.game_files, state.last_fighter));
    return true;
}

// The same zip, with the menus in it that show buttons changed
Bytes WithPlayStationIcons(Bytes zip, std::span<const std::string_view> menus)
{
    for (const std::string_view name : menus) {
        auto file = lobby::FromZip(zip, name);
        auto whole = file && menu::PickPlayStationIcons(name, *file) ? ReplaceInZip(zip, name, *file) : std::nullopt;
        if (whole) zip = std::move(*whole);
        else REXLOG_WARN("[icons] {} isn't as expected; it keeps the Xbox buttons", name);
    }
    return zip;
}

void MountMenuRow(rex::Runtime& runtime, const std::filesystem::path& game_files, const std::filesystem::path& copies,
                  std::span<const std::filesystem::path> music)
{
    {
        State& state = TheState();
        const std::lock_guard lock(state.mutex);
        state.game_files = game_files;
    }
    std::error_code none;
    g_shows_other = !std::filesystem::exists(ShowPath(), none);
    auto changed = AddMenuRowToZip(ReadFile(game_files / "zip" / "screens.zip"));
    if (!changed) {
        REXLOG_WARN("[colours] the main menu's file isn't as expected; no Colour Edit row");
        return;
    }
    if (menu::PlayStationButtons()) *changed = WithPlayStationIcons(std::move(*changed), menu::MenusWithIcons());
    if (video::Ready()) {  // after the icons, which know that file by its length
        constexpr std::string_view kOptions = "flash/options.gfx";
        const auto options = lobby::FromZip(*changed, kOptions);
        const auto longer = options ? video::AddFilterRow(*options) : std::nullopt;
        auto whole = longer ? ReplaceInZip(*changed, kOptions, *longer) : std::nullopt;
        if (whole) *changed = std::move(*whole);
        else REXLOG_WARN("[crt] the options screen's file isn't as expected; it keeps ON and OFF, and only the Esc menu has the filters");
    }
    std::vector<std::string_view> left;
    *changed = menu::TidyScreens(std::move(*changed), left);  // last, for the icons know the files by their length
    for (const std::string_view name : left) REXLOG_WARN("[menus] {} isn't as expected; it stays as it was", name);
    std::error_code error;
    std::filesystem::create_directories(copies / "zip", error);
    std::ofstream out(copies / "zip" / "screens.zip", std::ios::binary);
    out.write(reinterpret_cast<const char*>(changed->data()), std::streamsize(changed->size()));
    out.close();
    if (!out) {
        REXLOG_WARN("[colours] the changed main menu couldn't be written; no Colour Edit row");
        return;
    }

    // The life bars, only when the player changed them. An old copy must go: the game takes any file that's there.
    std::filesystem::remove(copies / "zip" / kBarsZip, error);
    if (const Changes bars = LoadChanges(kLifeBars); bars.contains(0)) {
        const Bytes zip = ReadFile(game_files / "zip" / kBarsZip);
        const auto file = lobby::FromZip(zip, kLifeBarFile);
        const auto painted = file ? PaintLifeBars(*file, bars.at(0)) : std::nullopt;
        const auto whole = painted ? ReplaceInZip(zip, kLifeBarFile, *painted) : std::nullopt;
        if (whole) {
            std::ofstream copy(copies / "zip" / kBarsZip, std::ios::binary);
            copy.write(reinterpret_cast<const char*>(whole->data()), std::streamsize(whole->size()));
            copy.close();
            if (!copy) std::filesystem::remove(copies / "zip" / kBarsZip, error);  // half a file would be worse than none
        }
        REXLOG_INFO("[colours] life bars: {}", whole ? "the player's own colours" : "the picture isn't as expected; the normal colours");
    }

    // The start screen: our name on the title, and the PlayStation icons there and in the messages. Those first: they know a file by its
    // length. Without either there is no copy, and the game takes the player's own file.
    std::filesystem::remove(copies / "zip" / kStartZip, error);
    if (menu::PlayStationButtons() || menu::NewNameShown()) {
        Bytes whole = ReadFile(game_files / "zip" / kStartZip);
        if (menu::PlayStationButtons()) whole = WithPlayStationIcons(std::move(whole), menu::StartMenusWithIcons());
        bool named = false;
        if (menu::NewNameShown()) {
            const char* why = "";
            auto with_name = menu::ZipWithNewName(whole, why);
            named = with_name.has_value();
            if (named) whole = std::move(*with_name);
            else REXLOG_WARN("[title] the title screen isn't as expected ({}); it keeps the game's own name", why);
        }
        if (named || menu::PlayStationButtons()) {
            std::ofstream copy(copies / "zip" / kStartZip, std::ios::binary);
            copy.write(reinterpret_cast<const char*>(whole.data()), std::streamsize(whole.size()));
            copy.close();
            if (!copy || whole.empty()) std::filesystem::remove(copies / "zip" / kStartZip, error);  // half a file would be worse than none
            else if (named) REXLOG_INFO("[title] the title screen has the new name");
        }
    }

    // The same folder again under another name, with the copy on top of it. Mods stay above both.
    constexpr const char* kPlace = "\\Device\\ColourEdit";
    auto layers = runtime.ModOverlayRoots("game");
    layers.push_back(copies);
    layers.insert(layers.end(), music.begin(), music.end());
    auto device = std::make_unique<rex::filesystem::HostPathDevice>(kPlace, std::filesystem::absolute(game_files), true);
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

bool OnScreenMessage(std::string_view) { return false; }
std::array<Palette, 2> BuiltInSparks() { return {}; }
void MountMenuRow(rex::Runtime&, const std::filesystem::path&, const std::filesystem::path&, std::span<const std::filesystem::path>) {}

#endif

}  // namespace sf3tsoereborn::colours
