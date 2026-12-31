#include "menu/music_screen.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <iterator>
#include <mutex>
#include <optional>
#include <random>
#include <string>

#include <imgui.h>
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "colours/colour_editor.h"
#include "colours/menu_row.h"
#include "lobby/lobby_overlay.h"
#include "menu/music_choice.h"
#include "menu/music_draw.h"
#include "menu/music_rewind_hook.h"
#include "menu/old_stages_here.h"
#include "menu/old_stages_list.h"
#include "menu/red_moon.h"
#include "menu/stage_choice.h"

// Up to 2026-12-28 one pack played for everything, by this setting. Only read, once, for who had it.
REXCVAR_DEFINE_STRING(music_pack, "original", "Game", "Not used any more: see Content > Music").allowed({"original", "1", "2"});

namespace sf3tsoereborn::menu {
namespace {

// Whose place in the game's list a stage of ours has: the old stages Mexico's, where Urien is at home, and the red moon Akuma's
constexpr int PlaceOfOld(std::string_view id) { return id == kRedMoon ? 7 : 14; }

struct State {
    std::mutex mutex;
    std::filesystem::path file;
    std::vector<Song> game;
    MusicPacksSongs packs;
    MusicChoice choice;
    std::string old_stage;                  // the id of the old stage that the match is on; empty: it isn't on one
    std::string old_song;                   // and its fighter's song (old_stages_here.h)
    Turns turns;                            // whose turn it is in each playlist
    bool changed = false;                   // the game's list has to be brought up to date
    std::optional<Song> preview;            // to be heard, or with `quiet` the menu's own song again
    bool quiet = false;
    std::optional<MusicMenu> menu;
    bool ask_own = false;                   // the menu was opened: what do the game's options say for each place?
    colours::Presses presses;
    bool let_go = false;  // the menu closed; the game waits until the buttons are released
};
State& TheState()
{
    static State* const state = new State;  // the game may still run a frame as the program closes
    return *state;
}

void Use(State& state, const MusicChoice& choice)
{
    if (choice == state.choice) return;
    state.choice = choice;
    state.changed = true;
    const bool saved = SaveMusicChoice(state.file, choice);
    const std::string text = ToText(choice);
    REXLOG_INFO("[music] {}{}", text.empty() ? "the game's own songs" : "stage=pack: " + text, saved ? "" : " (couldn't be saved)");
}

MusicChoice ForAll(const State& state, int pack)
{
    MusicChoice choice;
    if (pack) choice = state.choice;  // a place that it has nothing for keeps its own
    choice.old = state.choice.old;    // not of the game's own, so nothing here is about them
    for (int place = 0; pack && place < kMusicPlaces; ++place)
        if (HasMusic(state.packs, pack, place)) choice.places[size_t(place)] = {{uint8_t(pack), uint8_t(OwnSongs(place)), 0}};
    return choice;
}

uint32_t Random()
{
    static std::minstd_rand numbers{std::random_device{}()};
    return uint32_t(numbers());
}

// The next song of a playlist. `place` is a place's number or an old stage's id.
void NextSong(State& state, const std::string& place, const SongList& list)
{
    if (const SongList there = Playable(state.packs, list); there.size() > 1) state.turns.Next(place, there.size(), Random()), state.changed = true;
}

// What the player chose. An old stage has its own choice, and without one its own fighter's song, from the music pack of that game. Without that
// pack it has Urien's. The red moon has what Akuma's stage has, unless something is chosen for it.
std::vector<Song> Songs(const State& state)
{
    auto songs = ChosenSongs(state.game, state.packs, state.choice, state.turns);
    if (state.old_stage.empty()) return songs;
    const int place = PlaceOfOld(state.old_stage);
    if (const auto chosen = state.choice.old.find(state.old_stage); chosen != state.choice.old.end()) {
        const SongList there = Playable(state.packs, chosen->second);
        if (!there.empty()) return WithSongs(std::move(songs), place, SongsOf(state.packs, there[state.turns.Now(state.old_stage, there.size())]));
    }
    if (const auto own = FindSong(state.packs, state.old_song)) return WithSongs(std::move(songs), place, SongsOf(state.packs, *own));
    return songs;
}

// Those that can be picked on this PC, for the menu
std::vector<OldPlace> OldPlaces(const State& state)
{
    std::vector<OldPlace> places;
    const uint64_t here = StagesHere();
    places.push_back({std::string(kRedMoon), 0, "RED MOON", "Shin Akuma", {}, PlaceOfOld(kRedMoon), {}});
    for (const OldStage& stage : OldStages())
        if (here >> stage.number & 1)
            places.push_back({std::string(stage.id), stage.game, std::string(stage.lines[1]), stage.fighter == "No fighter" ? "" : std::string(stage.fighter),
                              FindSong(state.packs, SongOfStage(stage.game, stage.fighter)), -1, std::string(stage.lines[0])});
    return places;
}

class Overlay final : public rex::ui::ImGuiDialog {
public:
    explicit Overlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

private:
    void OnDraw(ImGuiIO& io) override
    {
        State& state = TheState();
        const std::lock_guard lock(state.mutex);
        // Behind all windows, so the Esc menu stays on top.
        if (state.menu) DrawMusicMenu(*ImGui::GetBackgroundDrawList(), io.DisplaySize, *state.menu, lobby::MenuFonts(), ImGui::GetTime());
    }
};

}  // namespace

std::vector<std::filesystem::path> PrepareMusic(const std::filesystem::path& data, const std::filesystem::path& game_files)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    state.file = std::filesystem::absolute(data) / "music-choice.txt";
    std::vector<std::filesystem::path> folders;
    try {
        state.game = GameSongs(game_files);
        for (const int pack : MusicPacks(data)) {
            auto songs = MusicPack(data, pack);
            if (!songs) {
                REXLOG_WARN("[music] music pack {} isn't complete; it can't play", pack);
                continue;
            }
            state.packs.emplace(pack, std::move(*songs));
            folders.push_back(std::filesystem::absolute(MusicFolder(data, pack)));
        }
        if (!state.game.empty()) {
            state.packs.emplace(kArranged, ArrangedSongs(state.game));
            state.packs.emplace(kOnlineEdition, OnlineEditionSongs(state.game));
            state.packs.emplace(kOtherSongs, OtherSongs(state.game));
            if (auto songs = ArcadeSongs(game_files, data)) {
                state.packs.emplace(kArcade, std::move(*songs));
                if (std::error_code error; std::filesystem::is_directory(ArcadeFolder(data), error)) folders.push_back(std::filesystem::absolute(ArcadeFolder(data)));
            } else {
                REXLOG_WARN("[music] not all songs of the arcade are there; they can't play");
            }
        }
    } catch (const std::exception& problem) {
        REXLOG_WARN("[music] {}", problem.what());
    }
    if (state.game.empty()) {
        REXLOG_WARN("[music] the game's list of songs isn't as expected; the music packs can't play");
        state.packs.clear();
        return {};
    }
    auto read = ReadMusicChoice(state.file);
    if (read.from != SavedMusic::kNone) {
        state.choice = std::move(read.choice);
        if (read.from == SavedMusic::kBackup) REXLOG_WARN("[music] the player's choice couldn't be read; the one from before counts");
        if (read.from == SavedMusic::kBroken) REXLOG_WARN("[music] the player's choice couldn't be read, and there's none from before");
    } else if (const std::string before = REXCVAR_GET(music_pack); before == "1" || before == "2") {
        Use(state, ForAll(state, before == "1" ? 1 : 2));
    }
    state.changed = true;
    for (size_t place = 0; place < state.choice.places.size(); ++place) NextSong(state, std::to_string(place), state.choice.places[place]);
    for (const auto& [id, list] : state.choice.old) NextSong(state, id, list);
    const std::string text = ToText(state.choice);
    REXLOG_INFO("[music] {} sets of songs can play; stage=pack: {}", state.packs.size(), text.empty() ? "the game's own songs" : text);
    return folders;
}

std::vector<int> MusicReady()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    std::vector<int> packs;
    for (const auto& [pack, songs] : state.packs)
        if (pack <= kSongSets) packs.push_back(pack);
    return packs;
}

int MusicForAll()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.choice == ForAll(state, 0)) return 0;
    for (const auto& [pack, songs] : state.packs)
        if (pack <= kSongSets && state.choice == ForAll(state, pack)) return pack;
    return -1;
}

void UseMusicForAll(int pack)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    Use(state, ForAll(state, pack));
}

std::unique_ptr<rex::ui::ImGuiDialog> CreateMusicOverlay(rex::ui::ImGuiDrawer* drawer) { return std::make_unique<Overlay>(drawer); }

bool OnMusicMessage(std::string_view name)
{
    if (name != colours::kMusicPicked) return false;
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (!state.menu) state.menu.emplace(state.packs, state.choice, std::array<uint8_t, kMusicPlaces>{}, OldPlaces(state)), state.ask_own = true;
    return true;
}

bool TakeMusicPad(const lobby::Pad& pad)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    const uint32_t held = state.presses.Held(), pressed = state.presses.Read(pad, std::chrono::steady_clock::now());
    if (!state.menu) {
        if (!state.let_go) return false;
        state.let_go = !lobby::Presses::Free(pad);
        return true;
    }
    MusicMenu& menu = *state.menu;
    const auto play = [&] {
        if (!menu.Playing()) return;
        if (const auto songs = SongsOf(state.packs, *menu.Playing()); !songs.empty()) state.preview = songs[0];
    };
    switch (menu.Press(pressed, held)) {
    case MusicMenu::Wish::kNothing: break;
    case MusicMenu::Wish::kSave:
        Use(state, menu.Choice());
        if (!menu.Playing()) state.quiet = true;
        break;
    case MusicMenu::Wish::kUse:
        Use(state, menu.Choice());
        play();
        break;
    case MusicMenu::Wish::kPlay: play(); break;
    case MusicMenu::Wish::kStop: state.quiet = true; break;
    case MusicMenu::Wish::kClose:
        state.quiet = true;
        state.menu.reset();
        state.let_go = true;
        break;
    }
    return true;
}

bool MusicPadTaken()
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    return state.menu || state.let_go;
}

}  // namespace sf3tsoereborn::menu

#ifdef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

void sf3tsoereborn::menu::OnMusicFrame(const PPCContext&, uint8_t*) {}

#else

REX_EXTERN(__imp__sub_821E2EC0);  // reads the list of songs, once
REX_EXTERN(__imp__sub_8231E928);  // (stage, round) asks for the song of a round
REX_EXTERN(sub_821E3B20);         // (list, number*) where the list has the address of the song with that number
REX_EXTERN(sub_821E3510);         // (number) the same song of the set that the player picked in the game's options
REX_EXTERN(sub_821E0258);         // (sound*, number, 1 to go by the player's set) plays a song in place of what that sound was
REX_EXTERN(sub_821E0AE8);         // (sound, the song's volume, the player's) how loud

namespace {

using sf3tsoereborn::menu::Song;

constexpr uint32_t kList = 0x8334AF30;    // where the list is
constexpr uint32_t kPlaying = 0x82EF8AC0;  // what plays: sound*, piece, number, by the player's set (sub_821E0258 writes it)
constexpr uint32_t kLoudness = 0x8350EBD8;
constexpr uint32_t kAsked = 0x8350EBD0;   // what was asked for and hasn't begun: 1, what to do, how, the song's number + 1 (four half words)
constexpr uint32_t kNameSize = 0x34, kKind = 0x34, kVolume = 0x3C, kFirst = 0x40, kLast = 0x44, kNumber = 0x48;  // of a song
constexpr uint32_t kSpare = 63;  // a song that no stage and no menu has: "64_Remix". It lends its place to one that's tried

bool g_read = false;           // the game has its list
std::vector<Song> g_now;       // what it says; only the game's own thread uses these
std::optional<std::pair<uint32_t, uint32_t>> g_before;  // the menu's own song while another is tried: number, by the player's set

uint32_t Word(const uint8_t* base, uint32_t at)
{
    const uint8_t* const b = rex::memory::GuestPtr<uint8_t*>(const_cast<uint8_t*>(base), at);
    return uint32_t(b[0]) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3];
}
void PutWord(uint8_t* base, uint32_t at, uint32_t value)
{
    uint8_t* const b = rex::memory::GuestPtr<uint8_t*>(base, at);
    for (int i = 0; i < 4; ++i) b[i] = uint8_t(value >> (24 - 8 * i));
}

// The game's functions, on a copy of the registers and further down the stack, so that its own call carries on untouched
template <typename... Values>
uint32_t Run(const PPCContext& ctx, uint8_t* base, PPCFunc* function, Values... values)
{
    PPCContext call = ctx;
    call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
    PPCRegister* const registers[] = {&call.r3, &call.r4, &call.r5};
    size_t i = 0;
    ((registers[i++]->u64 = values), ...);
    function(call, base);
    return call.r3.u32;
}

uint32_t SongAt(const PPCContext& ctx, uint8_t* base, uint32_t number)
{
    const uint32_t list = Word(base, kList), asked = (ctx.r1.u32 - 0x100) & ~0xFu;
    if (!list) return 0;
    PutWord(base, asked, number);
    const uint32_t slot = Run(ctx, base, &sub_821E3B20, list, asked);
    return slot ? Word(base, slot) : 0;
}

// Its place and its number stay: the game goes by those.
void PutSong(uint8_t* base, uint32_t at, const Song& song)
{
    uint8_t* const name = rex::memory::GuestPtr<uint8_t*>(base, at);
    std::fill_n(name, kNameSize, uint8_t{0});
    std::copy_n(song.name.begin(), std::min(song.name.size(), size_t(kNameSize - 1)), name);
    PutWord(base, at + kKind, song.kind);
    PutWord(base, at + kVolume, song.volume);
    PutWord(base, at + kFirst, song.first);
    PutWord(base, at + kLast, song.last);
}

// Only what the menus play. In a fight the game itself goes on to the new song with the next piece.
bool InMenus(const uint8_t* base)
{
    const uint32_t sound = Word(base, kPlaying);
    return sound && (sound < 0x82000000 || sound >= 0x83540000);  // a menu's own, and not one that's part of the game's file, as the fight's are
}

void Play(const PPCContext& ctx, uint8_t* base, uint32_t number, uint32_t by_set)
{
    const uint32_t sound = Word(base, kPlaying);
    Run(ctx, base, &sub_821E0258, sound, number, by_set);
    const uint32_t song = SongAt(ctx, base, by_set ? Run(ctx, base, &sub_821E3510, number) : number);
    const uint8_t* const loud = rex::memory::GuestPtr<uint8_t*>(const_cast<uint8_t*>(base), kLoudness);
    if (song) Run(ctx, base, &sub_821E0AE8, Word(base, sound), Word(base, song + kVolume), uint64_t(int64_t(int16_t(loud[0] << 8 | loud[1]))));
}

// Brings the game's list up to date. True when the menu's song is another one now.
bool Update(const PPCContext& ctx, uint8_t* base, std::vector<Song> songs)
{
    const uint32_t playing = InMenus(base) && !g_before ? Word(base, kPlaying + 8) : ~0u;
    const uint32_t heard = playing == ~0u ? playing : Word(base, kPlaying + 12) ? Run(ctx, base, &sub_821E3510, playing) : playing;
    bool other = false;
    for (size_t i = 0; i < songs.size() && i < g_now.size(); ++i) {
        if (songs[i] == g_now[i]) continue;
        const uint32_t at = SongAt(ctx, base, songs[i].id);
        if (!at) continue;
        PutSong(base, at, songs[i]);
        other |= songs[i].id == heard;
    }
    g_now = std::move(songs);
    return other;
}

}  // namespace

REX_HOOK_RAW(sub_821E2EC0)
{
    using namespace sf3tsoereborn::menu;
    const PPCContext before = ctx;
    __imp__sub_821E2EC0(ctx, base);
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.game.empty() || state.packs.empty()) return;
    // The very list that we read from the file: nothing is ever written to a song that isn't as expected.
    for (const Song& song : state.game) {
        const uint32_t at = SongAt(before, base, song.id);
        const char* const name = at ? reinterpret_cast<const char*>(rex::memory::GuestPtr<uint8_t*>(const_cast<uint8_t*>(base), at)) : "";
        if (!at || Word(base, at + kNumber) != song.id || std::string_view(name, strnlen(name, kNameSize)) != song.name) {
            REXLOG_WARN("[music] the game's songs in memory aren't as expected (number {}); they stay as they are", song.id);
            return;
        }
    }
    g_now = state.game;
    g_read = true;
    Update(before, base, Songs(state));
    state.changed = false;
}

// A match begins, and its song hasn't: the moment to move on to the next one of a playlist. The rounds after the first keep what was picked. Which
// place it is the game itself says with the number that it asks for: arcade mode has Q's song against Q, wherever that is.
REX_HOOK_RAW(sub_8231E928)
{
    using namespace sf3tsoereborn::menu;
    const PPCContext before = ctx;
    const uint32_t round = ctx.r4.u32 & 7;
    __imp__sub_8231E928(ctx, base);
    if (!g_read || round) return;
    const uint32_t kind = Word(base, kAsked), number = Word(base, kAsked + 4) & 0xFFFF;
    if (kind >> 16 != 1 || !number || number > 48) return;
    if (!FirstSongOfMatch()) return;  // the game may ask twice, and online play may go back a little and do this again
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    // It goes on without a break: another song would come in at its middle.
    if (Word(base, kPlaying) && Word(base, kPlaying + 8) == number - 1) return;
    const int place = PlaceOfSong(state.game, number - 1);
    if (place < 0) return;
    const auto old = state.choice.old.find(state.old_stage);
    const bool on_old = !state.old_stage.empty() && place == PlaceOfOld(state.old_stage);
    // When none of its songs is there now, Songs() plays the place's own, so those have to move on.
    const bool its_own = on_old && old != state.choice.old.end() && !Playable(state.packs, old->second).empty();
    if (its_own) NextSong(state, old->first, old->second);
    else NextSong(state, std::to_string(place), state.choice.places[size_t(place)]);
    for (const int menus : {16, 18}) NextSong(state, std::to_string(menus), state.choice.places[size_t(menus)]);  // heard after the match
    if (!std::exchange(state.changed, false)) return;
    auto songs = Songs(state);
    const auto first = std::ranges::find(songs, number - 1, &Song::id);
    if (first != songs.end()) REXLOG_INFO("[music] a playlist moves on: {}", first->name);
    Update(before, base, std::move(songs));
}

void sf3tsoereborn::menu::OnMusicFrame(const PPCContext& ctx, uint8_t* base)
{
    if (!g_read) return;
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (std::string id = PickedOldStage().value_or(""); id != state.old_stage) {
        const auto stage = std::ranges::find(OldStages(), std::string_view(id), &OldStage::id);
        state.old_song = stage == OldStages().end() ? std::string() : SongOfStage(stage->game, stage->fighter);
        state.old_stage = std::move(id);
        state.changed = true;
    }
    if (state.changed) {
        state.changed = false;
        if (Update(ctx, base, Songs(state))) Play(ctx, base, Word(base, kPlaying + 8), Word(base, kPlaying + 12));
    }
    if (state.menu && std::exchange(state.ask_own, false)) {
        std::array<uint8_t, kMusicPlaces> own{};
        for (int place = 0; place < kMusicPlaces; ++place) {
            const auto first = std::ranges::find(state.game, place, &Song::place);
            if (first == state.game.end()) continue;
            const uint32_t number = Run(ctx, base, &sub_821E3510, first->id);
            const auto song = std::ranges::find(state.game, number, &Song::id);
            if (song != state.game.end()) own[size_t(place)] = uint8_t(IsOnlineEditions(*song) ? kOnlineEdition : kArranged);
        }
        state.menu->SetOwn(own);
    }
    const auto preview = std::exchange(state.preview, std::nullopt);
    const bool quiet = std::exchange(state.quiet, false);
    if (!preview && !quiet) return;
    if (!InMenus(base)) {
        if (preview) REXLOG_INFO("[music] nothing of a menu's own plays (sound {:08X}); can't let a song be heard", Word(base, kPlaying));
        g_before.reset();
        return;
    }
    const uint32_t spare = SongAt(ctx, base, kSpare);
    const auto own = std::ranges::find(state.game, kSpare, &Song::id);
    if (preview && spare && own != state.game.end()) {
        if (!g_before) g_before = {Word(base, kPlaying + 8), Word(base, kPlaying + 12)};
        PutSong(base, spare, *preview);
        Play(ctx, base, kSpare, 0);
        REXLOG_INFO("[music] to be heard: {}", preview->name);
    }
    if (quiet && g_before) {
        Play(ctx, base, g_before->first, g_before->second);
        g_before.reset();
        if (spare && own != state.game.end()) PutSong(base, spare, *own);
    }
}

#endif
