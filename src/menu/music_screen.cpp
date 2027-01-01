#include "menu/music_screen.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <iterator>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <thread>

#include <imgui.h>
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "colours/colour_editor.h"
#include "colours/colour_screen.h"
#include "colours/menu_row.h"
#include "lobby/lobby_overlay.h"
#include "menu/music_choice.h"
#include "menu/music_draw.h"
#include "menu/music_match.h"
#include "menu/music_rewind_hook.h"
#include "menu/music_setups.h"
#include "menu/old_music.h"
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
    MusicFiles files;                       // what plays now in two of them, and the setups
    std::vector<Song> game;
    MusicPacksSongs packs;
    SongList library;                       // what RANDOM picks from
    std::vector<std::filesystem::path> folders;  // that the songs' files are in
    SongLengths lengths;
    bool measuring = false;
    MusicChoice choice;
    MusicOptions options;
    MusicSetups setups;                     // the one in use has what `choice` and `options` say
    bool setups_fixed = false;              // a newer version's: never written
    bool setups_stale = false;              // their file couldn't be written, and is due
    std::string old_stage;                  // the id of the old stage that the match is on; empty: it isn't on one
    std::string old_song;                   // and its fighter's song (old_stages_here.h)
    std::optional<MatchMusic> match;        // the match that's on, or was last: its place has the fighters' themes, or training's songs
    Turns turns{std::random_device{}()};    // whose turn it is in each place, with random numbers of its own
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

// The stage that an old one of ours shares its song with as long as nothing is chosen for it, or -1
int LikeOf(std::string_view id) { return id == kRedMoon ? PlaceOfOld(id) : -1; }

Plan PlanHere(const State& state, const std::string& place) { return PlanOf(state.packs, state.library, state.choice, state.options, place, LikeOf(place)); }
Plan PlanHere(const State& state, const MatchMusic& match) { return MatchPlan(state.packs, state.library, state.choice, state.options, match); }
Plan WinPlanHere(const State& state) { return WinPlan(state.packs, state.library, state.choice, state.options); }

// After any change. The menus' songs are heard already, those of the stages come with the next match.
void SyncTurns(State& state)
{
    std::set<std::string> places;
    for (int place = 0; place < kMusicPlaces; ++place)
        if (place != 17) places.insert(std::to_string(place));
    for (const auto& [id, songs] : state.choice.old) places.insert(id);
    for (const auto& [id, order] : state.options.orders) places.insert(id);
    for (const auto& [id, list] : state.options.plays) places.insert(id);
    for (const std::string& place : places) state.changed |= state.turns.Sync(PlanHere(state, place), place == "16" || place == "18");
    // Each theme by itself, in a place that no choice can be for: its turns are its own, or its playlist's. No theme there: the plan is that place's.
    for (const auto& [fighter, theme] : state.options.themes)
        if (const Plan plan = PlanOf(state.packs, state.library, state.choice, state.options, "", -1, {fighter}); !plan.turns.empty())
            state.changed |= state.turns.Sync(plan);
    state.changed |= state.turns.Sync(WinPlanHere(state));
}

// False: the setups couldn't be written, and nothing was changed: not in the files, and not here.
bool Use(State& state, const MusicChoice& choice, const MusicOptions& options, MusicSetups setups)
{
    KeepNow(setups, choice, options);
    const MusicNow before{state.choice, state.options, state.setups}, after{choice, options, std::move(setups)};
    const StoredMusic stored = StoreMusic(state.files, before, after, state.setups_fixed, state.setups_stale);
    if (stored.refused) {
        REXLOG_WARN("[music] the setups couldn't be saved: nothing was changed");
        return false;
    }
    if (after.setups.current != state.setups.current) REXLOG_INFO("[music] the setup in use: {}", after.setups.current);
    if (!stored.setups) REXLOG_WARN("[music] the setups couldn't be saved; what plays now is");
    state.setups_stale = !stored.setups;
    state.setups = after.setups;
    if (choice != state.choice) {
        state.choice = choice;
        state.changed = true;
        const std::string text = ToText(choice);
        REXLOG_INFO("[music] {}{}", text.empty() ? "the game's own songs" : "stage=pack: " + text, stored.choice ? "" : " (couldn't be saved)");
    }
    if (options != state.options) {
        // All of them but how the menu looks and the favourites (those count through their playlist, which SyncTurns sees): themes too, and
        // whatever comes later.
        MusicOptions heard = options;
        heard.advanced = state.options.advanced, heard.sort = state.options.sort, heard.favourites = state.options.favourites;
        state.changed |= heard != state.options;
        state.options = options;
        if (!stored.options) REXLOG_WARN("[music] favourites, orders and playlists couldn't be saved");
    }
    SyncTurns(state);
    return true;
}

void UseForAll(State& state, int pack)
{
    MusicChoice choice = state.choice;
    MusicOptions options = state.options;
    UseSet(state.packs, pack, choice, options);
    Use(state, choice, options, state.setups);
}

bool AllHave(const State& state, int pack)
{
    MusicChoice choice = state.choice;
    MusicOptions options = state.options;
    UseSet(state.packs, pack, choice, options);
    return choice == state.choice && options.orders == state.options.orders && options.plays == state.options.plays;
}

// Some hundreds of files are opened for it, so not on the game's own thread, and only once somebody looks.
void Measure(State& state)
{
    if (std::exchange(state.measuring, true)) return;
    try {
        std::thread([packs = state.packs, folders = state.folders] {
            SongLengths lengths;
            try {
                lengths = LengthsOf(packs, folders);
            } catch (const std::exception&) {
                return;  // the menu goes without
            }
            State& state = TheState();
            const std::lock_guard lock(state.mutex);
            state.lengths = std::move(lengths);
            if (state.menu) state.menu->SetLengths(state.lengths);
        }).detach();
    } catch (const std::system_error&) {
    }
}

// What the player chose. An old stage has its own choice, and without one its own fighter's song, from the music pack of that game. Without that
// pack it has Urien's. The red moon has what Akuma's stage has, unless something is chosen for it. The place of the match has what the match plays
// by: training's songs, or a fighter's theme. And the page after a match has its song where the game's own is.
std::vector<Song> Songs(const State& state)
{
    auto songs = ChosenSongs(state.game, state.packs, state.choice, state.options, state.library, state.turns);
    const auto now = [&](const Plan& plan) { return SongsOf(state.packs, state.turns.Now(plan.turns).value_or(plan.songs[0])); };
    if (!state.old_stage.empty()) {
        const int place = PlaceOfOld(state.old_stage);
        if (const Plan plan = PlanHere(state, state.old_stage); !plan.songs.empty())
            songs = WithSongs(std::move(songs), place, now(plan));
        else if (const auto own = FindSong(state.packs, state.old_song))
            songs = WithSongs(std::move(songs), place, SongsOf(state.packs, *own));
    }
    // Not on an old stage that has been left since: the next match says where it is.
    if (state.match && (state.match->key == std::to_string(state.match->place) || state.match->key == state.old_stage))
        if (const Plan plan = PlanHere(state, *state.match); !plan.songs.empty()) songs = WithSongs(std::move(songs), state.match->place, now(plan));
    if (const Plan plan = WinPlanHere(state); !plan.songs.empty()) songs = WithWinSong(std::move(songs), state.packs, now(plan));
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
    state.files = MusicFilesIn(std::filesystem::absolute(data));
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
            if (OldMusicDropped(data)) RemoveOldMusic(data);
            // With what the player made from a Double Impact disc (old_music.h). Without it this is as it was.
            if (const auto made = OldMusicHere(data); !made.empty()) {
                auto& others = state.packs[kOtherSongs];
                others.insert(others.end(), made.begin(), made.end());
                folders.push_back(std::filesystem::absolute(OldMusicFolder(data)));
                REXLOG_INFO("[music] {} songs made from the Double Impact disc", made.size());
            }
            if (auto songs = ArcadeSongs(game_files, data)) {
                // Its song for the character select is one file with a loop inside, played as two pieces of our own (game_sets.h).
                if (const auto select = std::ranges::find(*songs, 16, &Song::place); select != songs->end() && select->kind != 1)
                    REXLOG_WARN("[music] the arcade's character select song couldn't be cut at its loop; it begins again at its very start");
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
    state.library = Library(state.packs);
    state.folders = folders;
    state.folders.push_back(std::filesystem::absolute(game_files));
    // What plays is what the two files of before say; the setups are around that, and never in its way.
    ReadMusicNow read = ReadMusic(state.files);
    state.choice = std::move(read.now.choice);
    state.options = std::move(read.now.options);
    state.setups = std::move(read.now.setups);
    state.setups_fixed = read.fixed;
    state.setups_stale = read.stale;
    if (!read.said.empty()) REXLOG_WARN("[music] {}", read.said);
    if (read.choice_from == SavedMusic::kBackup) REXLOG_WARN("[music] the player's choice couldn't be read; the one from before counts");
    if (read.choice_from == SavedMusic::kBroken) REXLOG_WARN("[music] the player's choice couldn't be read, and there's none from before");
    if (read.choice_from == SavedMusic::kNone)
        if (const std::string before = REXCVAR_GET(music_pack); before == "1" || before == "2") UseForAll(state, before == "1" ? 1 : 2);
    state.changed = true;
    SyncTurns(state);
    const std::string text = ToText(state.choice);
    REXLOG_INFO("[music] {} sets of songs can play; setup {} of {}; stage=pack: {}", state.packs.size(), state.setups.current,
                state.setups.setups.size(), text.empty() ? "the game's own songs" : text);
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
    if (AllHave(state, 0)) return 0;
    for (const auto& [pack, songs] : state.packs)
        if (pack <= kSongSets && AllHave(state, pack)) return pack;
    return -1;
}

void UseMusicForAll(int pack)
{
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    UseForAll(state, pack);
}

std::unique_ptr<rex::ui::ImGuiDialog> CreateMusicOverlay(rex::ui::ImGuiDrawer* drawer) { return std::make_unique<Overlay>(drawer); }

bool OnMusicMessage(std::string_view name)
{
    if (name != colours::kMusicPicked) return false;
    State& state = TheState();
    const std::lock_guard lock(state.mutex);
    if (state.menu) return true;
    state.menu.emplace(state.packs, state.choice, std::array<uint8_t, kMusicPlaces>{}, OldPlaces(state), state.options, &state.turns);
    state.menu->SetLengths(state.lengths);
    state.menu->SetSetups(state.setups, state.setups_fixed);
    state.ask_own = true;
    Measure(state);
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
    // What the files can't take didn't happen: the menu shows what was, and says so.
    const auto use = [&] {
        const bool saved = Use(state, menu.Choice(), menu.Options(), menu.Setups());
        if (!saved) menu.TakeBack(state.choice, state.options, state.setups);
        return saved;
    };
    switch (menu.Press(pressed, held)) {
    case MusicMenu::Wish::kNothing: break;
    case MusicMenu::Wish::kSave:
        use();
        if (!menu.Playing()) state.quiet = true;
        break;
    case MusicMenu::Wish::kUse:
        if (use()) play();
        else state.quiet = true;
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
REX_EXTERN(__imp__sub_82387E60);  // the page after a match, a step each frame; not 0: it's over. Arcade has two of them
REX_EXTERN(__imp__sub_823885C8);
REX_EXTERN(__imp__sub_82487678);  // (player, sound*) stops a sound

namespace {

using sf3tsoereborn::menu::Song;

constexpr uint32_t kList = 0x8334AF30;    // where the list is
constexpr uint32_t kPlaying = 0x82EF8AC0;  // what plays: sound*, piece, number, by the player's set (sub_821E0258 writes it)
constexpr uint32_t kLoudness = 0x8350EBD8;
constexpr uint32_t kAsked = 0x8350EBD0;   // what was asked for and hasn't begun: 1, what to do, how, the song's number + 1 (four half words)
constexpr uint32_t kNameSize = 0x34, kKind = 0x34, kVolume = 0x3C, kFirst = 0x40, kLast = 0x44, kNumber = 0x48;  // of a song
constexpr uint32_t kSpare = 63;  // a song that no stage and no menu has: "64_Remix". It lends its place to one that's tried
constexpr uint32_t kFight = 0x82E3C1A4;   // the fight's song, for the sound player; -1: none
// The music's step keeps these half words, and online play saves them with the fight: only read here. What it was asked for last (a number + 1), the
// song that it began last, and 1 when that was begun as one that goes round. It lets such a song go on when the same number is asked for again.
constexpr uint32_t kWanted = 0x83440864, kHeard = 0x83441080, kRound = 0x83440870;
constexpr uint32_t kPlayer = 0x83358A00;
constexpr uint32_t kMode = 0x83435412;    // 0 arcade, 1 versus, 2 online, 3 training, 4 parry training, 5 replay
constexpr uint32_t kFighters = 0x83430FBC;  // one byte for each player, there since the mode was set up
constexpr uint32_t kHuman = 0x83430FAF, kComputer = 0x834350C0;  // arcade: which side each is (0x822D5600 sets both)
constexpr uint32_t kTwoPeople = 0x83430FD5;

bool g_read = false;           // the game has its list
std::vector<Song> g_now;       // what it says; only the game's own thread uses these
std::optional<std::pair<uint32_t, uint32_t>> g_before;  // the menu's own song while another is tried: number, by the player's set
bool g_win_over = false;       // the page after a match has just ended where nothing fades its song out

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

uint8_t Byte(const uint8_t* base, uint32_t at) { return *rex::memory::GuestPtr<uint8_t*>(const_cast<uint8_t*>(base), at); }
uint32_t Half(const uint8_t* base, uint32_t at) { return Word(base, at) >> 16; }

// Only read: the fighters are part of what online play saves, and the same on both PCs; who's mine and the mode aren't part of the fight.
sf3tsoereborn::menu::MatchFacts Facts(const uint8_t* base)
{
    sf3tsoereborn::menu::MatchFacts facts;
    facts.mode = Byte(base, kMode);
    facts.first = Byte(base, kFighters), facts.second = Byte(base, kFighters + 1);
    if (const auto own = sf3tsoereborn::colours::OwnPlayer(base)) facts.own = int(*own);
    facts.human = Byte(base, kHuman), facts.computer = Byte(base, kComputer);
    facts.two = Byte(base, kTwoPeople) != 0;
    return facts;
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

// A match begins, and its song hasn't: the moment to say what this match plays by, and to move on to the next song of it. The rounds after the first
// keep what was picked. Which place it is the game itself says with the number that it asks for: arcade mode has Q's song against Q, wherever that
// is. Gill's entrance asks for nothing here, and the stage's song comes through here after it; the bonus games have numbers of their own and stay
// as they are.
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
    // It goes on without a break, as when training starts over: another song would come in at its middle. The game itself only lets it go on then.
    if (Word(base, kPlaying) && Word(base, kPlaying + 8) == number - 1) return;
    if (GoesOn(number, Half(base, kHeard), Half(base, kRound) != 0)) return;
    const int place = PlaceOfSong(state.game, number - 1);
    if (place < 0) return;
    const bool old = !state.old_stage.empty() && place == PlaceOfOld(state.old_stage);
    const MatchFacts facts = Facts(base);
    MatchMusic match = MusicOf(facts, place, old ? state.old_stage : std::to_string(place), old ? LikeOf(state.old_stage) : -1);
    Plan plan = PlanHere(state, match);
    // An old stage with nothing to play by has its fighter's own song from a pack, which has no turns, or without that pack the place's, and then
    // it's those that move on (as in Songs()).
    if (plan.songs.empty() && old && !FindSong(state.packs, state.old_song)) plan = PlanHere(state, std::to_string(place));
    state.changed |= NextMatch(state.turns, plan);
    if (!state.match || *state.match != match) {
        REXLOG_INFO("[music] a match: mode {}, fighters {} and {}, mine {}, place {}: {}", facts.mode, facts.first, facts.second,
                    MineOf(facts).value_or(-1), match.key, plan.songs.empty() ? "its normal song" : plan.turns);
        state.match = std::move(match);
        state.changed = true;
    }
    if (!std::exchange(state.changed, false)) return;
    auto songs = Songs(state);
    const auto first = std::ranges::find(songs, number - 1, &Song::id);
    if (first != songs.end()) REXLOG_INFO("[music] the next song: {}", first->name);
    Update(before, base, std::move(songs));
}

// The page after a match. Arcade fades its song out nine frames before the page ends (0x8238856C), and after a match of two on one PC the next page
// does (0x82319018). After a match online and after a replay nothing asks for anything, which is right for the game's own song: it's short, and heard
// once. A chosen one may be long or go round, so it's stopped once the page is over: by OnMusicFrame, outside the frames that online play may take
// back.
void AfterWinPage(const PPCContext& ctx, const uint8_t* base)
{
    using namespace sf3tsoereborn::menu;
    static bool was_over = false;  // once for each page, should the game ask again after its end
    const bool over = ctx.r3.u32 & 0xFFFF;
    if (std::exchange(was_over, over) || !over || !g_read) return;
    g_win_over = Byte(base, kMode) != kArcadeMode && Byte(base, kMode) != kVersusMode;
}
REX_HOOK_RAW(sub_82387E60)
{
    __imp__sub_82387E60(ctx, base);
    AfterWinPage(ctx, base);
}
REX_HOOK_RAW(sub_823885C8)
{
    __imp__sub_823885C8(ctx, base);
    AfterWinPage(ctx, base);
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
    if (std::exchange(g_win_over, false)) {
        const auto now = std::ranges::find(g_now, kWinSong, &Song::id), own = std::ranges::find(state.game, kWinSong, &Song::id);
        const bool chosen = now != g_now.end() && own != state.game.end() && *now != *own;
        // Still the page's song, and the game has asked for nothing since. Straight at the sound player, as the music's step stops one: nothing that
        // online play saves is written, so the fight and the other PC never know.
        const bool page = Half(base, kWanted) == kWinSong + 1 && Half(base, kHeard) == kWinSong + 1;
        const bool still = !Half(base, kAsked) && page && Word(base, kFight) != 0xFFFFFFFF;
        if (StopsAfterWin(Byte(base, kMode), chosen) && still) {
            if (Word(base, kPlaying) == kFight) PutWord(base, kPlaying, 0), PutWord(base, kPlaying + 4, 0), PutWord(base, kPlaying + 8, 0xFFFFFFFF);
            Run(ctx, base, &__imp__sub_82487678, Word(base, kPlayer), kFight);
            REXLOG_INFO("[music] the page after the match is over: its song stops");
        }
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
