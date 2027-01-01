// Does the character select wait for the colour menu, and does one press count once? The real hooks (pick_look_hook.cpp, plates_hook.cpp) around
// a model of the game's own select screen, as read from it: the steps of picking (0x822DC5C0), the plates' own steps with their 40 frames when
// there is no Super Art to pick (0x822DC0F0, 0x822DC2A8), the controller that training hands to the other side (0x822DA8E8), and the check that
// lets the screen go on (0x822DE2A8). What a player sees is the order: fighter, colours, (version or Super Art), then the other side.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include <rex/hook.h>
#include <rex/system/kernel_state.h>

#include "colours/colour_screen.h"
#include "colours/fighters.h"
#include "colours/pack_looks.h"
#include "colours/pick_look.h"
#include "demo/demo.h"
#include "menu/music_rewind_hook.h"
#include "moves/move_screen.h"
#include "moves/new_moves_hook.h"
#include "online/play_online.h"

using namespace sf3tsoereborn;
using namespace sf3tsoereborn::colours;

REX_EXTERN(sub_822DC5C0);
REX_EXTERN(sub_822DC0F0);
REX_EXTERN(sub_822DDF18);
REX_EXTERN(sub_822D3CF8);
REX_EXTERN(sub_822D3D40);

namespace {

constexpr uint32_t kStart = 0x82000000, kEnd = 0x84400000;
constexpr uint32_t kMode = 0x83435412, kPlayed = 0x8343594E, kHumanOf = 0x82F073C3, kEachFighter = 0x474, kStepOf = 0x83436520, kRowOf = 0x834357FC,
                   kPickedOf = 0x834310A0, kDoneOf = 0x834361C0, kHandsOver = 0x8343647B, kLeaving = 0x83435DA0, kPlayerNow = 0x83430F58,
                   kPlatesPlayer = 0x83435115, kCountOf = 0x83436204, kFighterOf = 0x83430FBC, kOutfitOf = 0x8343630C, kTimeIsUp = 0x83431011,
                   kWhoseTraining = 0x83436342, kList = 0x83358608, kListAt = 0x83900000, kPlayerAt = 0x83901000, kStack = 0x83FE0000, kTable = 0x83D00000;
constexpr std::array<uint32_t, 2> kPads{0x8343FDDC, 0x834404D0}, kPadsBefore{0x83437C32, 0x8343FDC8};
constexpr uint8_t kVersus = 1, kTraining = 3, kParryTraining = 4;
constexpr int kSlide = 24, kNoArtCount = 40;  // frames from the pick until the fighter has slid in; and the game's count at 0x822DC450

uint8_t* g_base = nullptr;
rex::system::KernelState g_kernel;
bool g_all_arts = false, g_arts_off = false;  // the two switches that 0x822D3CF8 and 0x822D3D40 read
std::array<int, 2> g_versions{}, g_cursor{}, g_moved{};  // Move Edit versions of each side's fighter; the fighter under each cursor; how often it was moved
std::array<int, 2> g_sets_made{};                        // full sets asked of the game's table, for a side
std::vector<std::string> g_events;
int g_frame = 0, failed = 0;

uint32_t Half(uint32_t at) { return uint32_t(g_base[at]) << 8 | g_base[at + 1]; }
void PutHalf(uint32_t at, uint32_t v) { g_base[at] = uint8_t(v >> 8), g_base[at + 1] = uint8_t(v); }
void Put(uint32_t at, uint32_t v) { PutHalf(at, v >> 16), PutHalf(at + 2, v); }
void Event(const std::string& what) { g_events.push_back(std::to_string(g_frame) + " " + what); }
bool Training() { return g_base[kMode] == kTraining || g_base[kMode] == kParryTraining; }
PPCContext Call()
{
    PPCContext ctx{};
    ctx.r1.u64 = kStack;
    return ctx;
}

}  // namespace

rex::system::KernelState* rex::system::kernel_state() { return &g_kernel; }
namespace sf3tsoereborn::colours {
std::optional<uint32_t> OwnPlayer(const uint8_t*) { return {}; }
uint32_t PacksHere() { return 6; }
uint32_t TableHere(uint8_t*) { return kTable; }
std::optional<uint32_t> SlotOfPack(uint8_t*, uint32_t, int, int pack) { return uint32_t(pack ? pack + 1 : 0); }
std::optional<int> PackOfSlot(uint8_t*, uint32_t, int, uint32_t slot) { return slot == 0 ? std::optional(0) : slot == 2 || slot == 3 ? std::optional(int(slot) - 1) : std::nullopt; }
}  // namespace sf3tsoereborn::colours
namespace sf3tsoereborn::demo {
bool Plays(const uint8_t*) { return false; }
void Picking() {}
moves::Custom CustomOf(int) { return {}; }
}  // namespace sf3tsoereborn::demo
namespace sf3tsoereborn::menu { bool FramePlayedAgain() { return false; } }
namespace sf3tsoereborn::online { std::optional<TwoPacks> SharedPacks() { return {}; } }
namespace sf3tsoereborn::moves {
bool NewMovesAllowed(const uint8_t*) { return true; }
std::array<Custom, kSlots> CustomsOf(const uint8_t*, int player, int)
{
    std::array<Custom, kSlots> customs{};
    for (int i = 0; i < g_versions[size_t(player & 1)]; ++i) customs[size_t(i)].used = true, customs[size_t(i)].name = "V";
    return customs;
}
std::string NameOf(const Custom& custom, int slot) { return custom.name.empty() ? "CUSTOM " + std::to_string(slot + 1) : custom.name; }
}  // namespace sf3tsoereborn::moves

// ---- the game's own functions ----

// The two switches, and as rules_hook.cpp answers them offline: no to both while the plates ask for somebody with versions
REX_HOOK_RAW(sub_822D3CF8) { ctx.r3.u64 = !moves::PlatesAsk() && g_all_arts; }
REX_HOOK_RAW(sub_822D3D40) { ctx.r3.u64 = !moves::PlatesAsk() && g_arts_off; }
REX_HOOK_RAW(sub_8222A5F8) { ctx.r3.u64 = kListAt; }
REX_HOOK_RAW(sub_8222B5B0) { ctx.r3.u64 = 0; }
REX_HOOK_RAW(sub_82494A18) { ctx.r3.u64 = 0; }
REX_HOOK_RAW(sub_82219EF8) {}
REX_HOOK_RAW(sub_82221AB0) { ++g_sets_made[0]; }  // (player, fighter): only side 0 has a player here
REX_HOOK_RAW(sub_822AAF50) { ctx.r3.u64 = 1; }
REX_HOOK_RAW(sub_822AA2A0) {}
REX_HOOK_RAW(__imp__sub_822DC670) {}
REX_HOOK_RAW(__imp__sub_8236C040) {}
REX_HOOK_RAW(__imp__sub_821FDC60) {}
// (table, fighter, place in it, outfit, 64 colours out): here every colour says which set it is
REX_HOOK_RAW(sub_821E66B0)
{
    ++g_sets_made[1];
    for (uint32_t i = 0; i < 64; ++i) {
        const uint8_t bytes[] = {0xFF, uint8_t(ctx.r4.u32), uint8_t(ctx.r5.u32), uint8_t(ctx.r6.u32)};
        for (uint32_t b = 0; b < 4; ++b) base[ctx.r7.u32 + 4 * i + b] = bytes[b];
    }
}

// 0x822DDF18 (player, buttons just pressed): a Super Art is picked with any attack button, or as the time runs out
REX_HOOK_RAW(__imp__sub_822DDF18)
{
    const uint32_t player = ctx.r3.u32 & 0xFFFF, buttons = base[kTimeIsUp] ? 0x10 : ctx.r4.u32 & 0xFFFF;
    if (!(buttons & 0xFF0)) return;
    PutHalf(kDoneOf + 2 * player, 1);
    Event("P" + std::to_string(player + 1) + " plate picked");
}

// 0x822DC5C0, one frame of picking for the player in 0x83430F58: 0x822DC968 (2), 0x822DCD28 (3), 0x822DCD78 (4)
REX_HOOK_RAW(__imp__sub_822DC5C0)
{
    const uint32_t p = Half(kPlayerNow), pressed = Half(kPads[p]) & ~Half(kPadsBefore[p]);
    if (!base[kHumanOf + kEachFighter * p]) return;
    uint8_t& step = base[kStepOf + 4 * p];
    const uint32_t picked = Half(kPickedOf + 2 * p);
    if (step == 2 && !picked) {
        if (pressed & 0xF) ++g_moved[p];
        const uint32_t picks = base[kTimeIsUp] ? 0x10 : pressed & 0xFF0;
        if (!picks) return;
        base[kFighterOf + p] = uint8_t(g_cursor[p]);
        base[kOutfitOf + p] = picks & 0x10 ? 0 : picks & 0x20 ? 1 : picks & 0x40 ? 2 : picks & 0x100 ? 3 : picks & 0x200 ? 4 : 5;
        PutHalf(kPickedOf + 2 * p, 1);
        Event("P" + std::to_string(p + 1) + " fighter picked");
    } else if (step == 2) {
        if (picked < 0x8000) PutHalf(kPickedOf + 2 * p, picked + 1 >= uint32_t(kSlide) ? 0x8000 : picked + 1);
        if (Half(kPickedOf + 2 * p) >= 0x8000) step = 3;
    } else if (step == 3) {
        step = 4;
    } else if (step == 4) {
        if (!Half(kDoneOf + 2 * p)) {
            PPCContext call = ctx;
            call.r3.u64 = p, call.r4.u64 = pressed;
            sub_822DDF18(call, base);
        }
        if (!Half(kDoneOf + 2 * p)) return;
        step = 5;
        if (Training()) base[kHandsOver] = 1;  // 0x822DCF18
    }
}

// 0x822DC0F0, the plates of the player in 0x83435115: steps at 0x83436521, a part of step 1 at 0x83436523 (0x822DC198, 0x822DC2A8, 0x822DC498)
REX_HOOK_RAW(__imp__sub_822DC0F0)
{
    const uint32_t p = base[kPlatesPlayer];
    if (!base[kHumanOf + kEachFighter * p]) return;
    uint8_t &step = base[kStepOf + 4 * p + 1], &part = base[kStepOf + 4 * p + 3];
    if (step == 0) {
        step = 1;
    } else if (step == 1 && part == 0) {
        if (!Half(kPickedOf + 2 * p)) return;
        PPCContext call = ctx;
        sub_822D3D40(call, base);
        const uint32_t off = call.r3.u32;
        call = ctx;
        sub_822D3CF8(call, base);
        if (!(off | call.r3.u32) && base[kFighterOf + p] != kGill) {
            step = 2;  // the plates come
            return;
        }
        part = 1, base[kCountOf + p] = uint8_t(kNoArtCount);
        if (Training()) base[kHandsOver] = 1;  // 0x822DC488
    } else if (step == 1) {
        if (--base[kCountOf + p]) return;
        PutHalf(kDoneOf + 2 * p, 0xFFFF), step = 2, part = 0;
    } else if (step == 2) {
        if (const uint32_t done = Half(kDoneOf + 2 * p); done && done < 0x8000) PutHalf(kDoneOf + 2 * p, done | 0x8000);  // the plate has turned (0x822D90B0)
        if (Half(kDoneOf + 2 * p) >= 0x8000) step = 3;
    }
}

namespace {

// 0x822DA8E8: in training the side that nobody holds has no controller, and gets the other one's once that one is done
void HandOver()
{
    if (!Training()) return;
    const uint32_t from = g_base[kWhoseTraining] ? 1 : 0, to = from ^ 1;
    if (g_base[kHandsOver] == 0) {
        PutHalf(kPads[to], 0);
    } else if (g_base[kHandsOver] == 1) {
        g_base[kHandsOver] = 2;
        Event("controller handed over");
        PutHalf(kPads[to], Half(kPads[from])), PutHalf(kPadsBefore[to], Half(kPads[from]));
    } else {
        PutHalf(kPads[to], Half(kPads[from]));
    }
}

// 0x822DE2A8: the screen goes on when every person is done
void MayLeave()
{
    if (g_base[kLeaving]) return;
    for (uint32_t p = 0; p < 2; ++p)
        if (g_base[kHumanOf + kEachFighter * p] && int16_t(Half(kDoneOf + 2 * p)) >= 0) return;
    g_base[kLeaving] = 1;
    Event("screen goes on");
}

std::array<bool, 2> g_box{};
bool BoxOpen(uint32_t p) { return g_base[kStepOf + 4 * p] >= 2 && IsPickingLook(uint16_t(Half(kRowOf + 2 * p))); }

// One frame, in the game's order (0x822DA7E8): the plates and the way out, the controllers, then picking
void Frame(uint32_t pad1 = 0, uint32_t pad2 = 0)
{
    ++g_frame;
    PutHalf(kPads[0], pad1), PutHalf(kPads[1], pad2);
    for (uint32_t p = 0; p < 2; ++p) {
        g_base[kPlatesPlayer] = uint8_t(p);
        PPCContext ctx = Call();
        sub_822DC0F0(ctx, g_base);
    }
    MayLeave();
    HandOver();
    for (uint32_t p = 0; p < 2; ++p) {
        PutHalf(kPlayerNow, p);
        PPCContext ctx = Call();
        sub_822DC5C0(ctx, g_base);
        if (const bool open = BoxOpen(p); open != g_box[p]) g_box[p] = open, Event("P" + std::to_string(p + 1) + (open ? " box opens" : " look taken"));
    }
    g_base[kTimeIsUp] = 0;
    for (uint32_t p = 0; p < 2; ++p) PutHalf(kPadsBefore[p], Half(kPads[p]));
}
void Run(int frames, uint32_t pad1 = 0, uint32_t pad2 = 0, bool held = false)
{
    for (int i = 0; i < frames; ++i) Frame(i == 0 || held ? pad1 : 0, i == 0 || held ? pad2 : 0);
}

struct Rules { bool all_arts = false, arts_off = false; };
void Begin(uint8_t mode, Rules rules, std::array<int, 2> fighters, std::array<int, 2> versions = {}, bool second_is_person = true)
{
    std::fill(g_base + kStart, g_base + kEnd, uint8_t(0));
    g_kernel.all = {g_base, kEnd - 0x10000};
    Put(kList, kListAt), Put(kListAt + 0x18, kPlayerAt), Put(kPlayerAt + 4, 0);  // only side 0 is signed in
    g_base[kMode] = mode, g_base[kPlayed] = 1, g_base[kHumanOf] = 1, g_base[kHumanOf + kEachFighter] = second_is_person;
    g_all_arts = rules.all_arts, g_arts_off = rules.arts_off, g_versions = versions, g_cursor = fighters, g_moved = {}, g_sets_made = {}, g_box = {};
    g_events.clear(), g_frame = 0;
    for (uint32_t p = 0; p < 2; ++p) g_base[kStepOf + 4 * p] = 2, PutHalf(kRowOf + 2 * p, 0);
    Run(10);
}
int First(const std::string& what)
{
    for (const std::string& each : g_events)
        if (each.substr(each.find(' ') + 1) == what) return std::atoi(each.c_str());
    return -1;
}
void Check(bool right, const char* what, int line)
{
    if (right) return;
    ++failed;
    std::printf("%s:%d: %s\n   ", __FILE__, line, what);
    for (const std::string& each : g_events) std::printf(" [%s]", each.c_str());
    std::printf("\n");
}
#define CHECK(x) Check((x), #x, __LINE__)

constexpr uint32_t kDown = 2, kRight = 8, kLightPunch = 0x10, kMediumPunch = 0x20, kMediumKick = 0x200;
constexpr int kUrien = 13, kIbuki = 7, kRyu = 2;

// Training with one controller, as the player wants it: his fighter, his colours with the other cursor standing still, then the other side
// with presses of its own, and only then the VS screen. `rules`: what there is to pick after the colours.
void TrainingInOrder(uint8_t mode, Rules rules, std::array<int, 2> fighters, std::array<int, 2> versions)
{
    Begin(mode, rules, fighters, versions);
    // How often the plates are asked after the colours: for a Super Art, and for a version of Move Edit
    const auto plates = [&](size_t side) { return fighters[side] == kGill ? 0 : int(!(rules.all_arts || rules.arts_off)) + int(versions[side] != 0); };
    Run(60, kLightPunch);
    CHECK(First("P1 fighter picked") == 11 && BoxOpen(0));
    Run(8, kDown), Run(8, kRight), Run(8, kDown), Run(90);  // about in his menu for longer than the game's count
    CHECK(BoxOpen(0) && g_moved[1] == 0 && First("controller handed over") < 0 && First("P2 fighter picked") < 0 && !g_base[kLeaving]);
    Run(1, kMediumPunch);
    const int took = g_frame;
    CHECK(First("P1 look taken") == took && First("P2 fighter picked") < 0);
    for (int i = 0; i < plates(0); ++i) {
        Run(30);
        CHECK(First("controller handed over") < 0 && First("P2 fighter picked") < 0);  // not before his Super Art and his version
        if (i + 1 < plates(0)) Run(1, kMediumPunch);
    }
    Run(120, kMediumPunch, 0, true);  // the last button of his, kept down, picks nothing for the other side
    CHECK(plates(0) == 0 || First("P1 plate picked") > took);
    CHECK(First("controller handed over") > took && First("P2 fighter picked") < 0 && !g_base[kLeaving]);
    Run(3);
    Run(1, kMediumKick);
    const int picked = g_frame;
    CHECK(First("P2 fighter picked") == picked && g_base[kFighterOf + 1] == fighters[1]);
    Run(300);  // five seconds: the screen waits for his colours
    CHECK(BoxOpen(1) && !g_base[kLeaving] && First("P2 look taken") < 0);
    Run(8, kDown), Run(8, kRight);
    Run(1, kMediumKick);
    CHECK(First("P2 look taken") == g_frame && !g_base[kLeaving]);
    for (int i = 0; i < plates(1); ++i) {
        Run(60);
        CHECK(!g_base[kLeaving]);
        Run(1, kLightPunch);
    }
    Run(60);
    CHECK(g_base[kLeaving] && First("screen goes on") > First("P2 look taken") && !BoxOpen(0) && !BoxOpen(1));
    CHECK(g_base[kStepOf] == 5 && g_base[kStepOf + 4] == 5);
}

// Two controllers, or one person against the computer: the screen stays for as long as a colour menu is open
void WaitsForEach(uint8_t mode, Rules rules, std::array<int, 2> fighters, bool second_is_person)
{
    Begin(mode, rules, fighters, {}, second_is_person);
    Run(1, kLightPunch, second_is_person ? kLightPunch : 0);
    Run(300);
    CHECK(BoxOpen(0) && BoxOpen(1) == second_is_person && !g_base[kLeaving]);
    Run(1, kLightPunch);
    if (second_is_person) {
        Run(200);
        CHECK(!BoxOpen(0) && BoxOpen(1) && !g_base[kLeaving]);
        Run(1, 0, kLightPunch);
    }
    const bool plates = !(rules.all_arts || rules.arts_off);
    if (plates) Run(10), Run(1, fighters[0] != kGill ? kLightPunch : 0, second_is_person && fighters[1] != kGill ? kLightPunch : 0);
    Run(60);
    CHECK(g_base[kLeaving] && !BoxOpen(0) && !BoxOpen(1));
}

}  // namespace

int main()
{
    g_base = static_cast<uint8_t*>(std::calloc(kEnd - kStart + 64, 1)) - kStart;
    const Rules all{true, false}, off{false, true}, normal{};

    // His report: All Super Arts on, Urien, and Ibuki under the other cursor
    TrainingInOrder(kTraining, all, {kUrien, kIbuki}, {});
    TrainingInOrder(kParryTraining, all, {kUrien, kIbuki}, {});
    TrainingInOrder(kTraining, off, {kUrien, kIbuki}, {});
    TrainingInOrder(kTraining, normal, {kGill, kIbuki}, {});   // Gill has no Super Art either
    TrainingInOrder(kTraining, normal, {kUrien, kGill}, {});
    TrainingInOrder(kTraining, all, {kGill, kGill}, {});
    TrainingInOrder(kTraining, all, {kUrien, kUrien}, {});     // the same fighter for both
    TrainingInOrder(kTraining, normal, {kUrien, kIbuki}, {});  // with a Super Art to pick it was right before, and stays so
    TrainingInOrder(kTraining, all, {kRyu, kIbuki}, {2, 0});   // versions of Move Edit: their plates come, also with All Super Arts
    TrainingInOrder(kTraining, all, {kUrien, kRyu}, {0, 2});
    TrainingInOrder(kTraining, normal, {kRyu, kRyu}, {1, 1});

    for (const Rules rules : {all, off, normal}) {
        WaitsForEach(kVersus, rules, {kUrien, kIbuki}, true);
        WaitsForEach(kVersus, rules, {kGill, kIbuki}, true);
        WaitsForEach(0, rules, {kUrien, kIbuki}, false);  // arcade: the other side is the computer's
    }

    // The timer runs out with a menu open: the look is taken as it stands, and the screen goes on
    Begin(kVersus, all, {kUrien, kIbuki});
    Run(1, kLightPunch, kLightPunch), Run(100);
    CHECK(BoxOpen(0) && BoxOpen(1));
    g_base[kTimeIsUp] = 1;
    Frame();
    CHECK(!BoxOpen(0) && !BoxOpen(1));
    Run(60);
    CHECK(g_base[kLeaving]);

    // Should the screen ever go on with a menu open after all, it closes at once with what it had, before the match is set up
    Begin(kVersus, all, {kUrien, kIbuki});
    Run(1, kLightPunch, kLightPunch), Run(100);
    Run(8, kDown, kDown);
    g_base[kLeaving] = 1;
    Frame();
    CHECK(!BoxOpen(0) && !BoxOpen(1) && First("P1 look taken") == g_frame);

    // Nobody is signed in for player 2 in training. A pack's look: his set comes from the game's table for that pack, his fighter and the
    // button, and is his for as long as he wears it; the one who is signed in is asked nothing for it.
    Begin(kTraining, all, {kUrien, kIbuki});
    Run(60, kLightPunch), Run(1, kLightPunch), Run(60);
    CHECK(g_sets_made[0] == 1 && g_sets_made[1] == 0 && !LookOfSideWithoutPlayer(g_base, 0));
    Run(60, kMediumKick);
    CHECK(BoxOpen(1) && !LookOfSideWithoutPlayer(g_base, 1));
    Run(8, kDown);  // PACK 1
    Run(1, kMediumKick);
    const auto kept = LookOfSideWithoutPlayer(g_base, 1);
    CHECK(kept && kept->fighter == kIbuki && kept->outfit == 4 && kept->look == kLooksEach + 4 && g_base[kOutfitOf + 1] == 4);
    CHECK(kept && kept->set[1] == kIbuki && kept->set[2] == 2 && kept->set[3] == 4 && kept->set[4 * 63 + 2] == 2);  // fighter, the pack's place, outfit
    CHECK(g_sets_made[0] == 1 && g_sets_made[1] == 1);
    g_base[kOutfitOf + 1] = 3;  // another outfit than he took: not his look any more
    CHECK(!LookOfSideWithoutPlayer(g_base, 1));
    g_base[kOutfitOf + 1] = 4, g_base[kHumanOf + kEachFighter] = 0;  // the computer's fighter in the next mode
    CHECK(!LookOfSideWithoutPlayer(g_base, 1));
    g_base[kHumanOf + kEachFighter] = 1, g_base[kMode] = kVersus;  // or whoever stands there in another mode
    CHECK(!LookOfSideWithoutPlayer(g_base, 1));
    g_base[kMode] = kTraining;
    CHECK(LookOfSideWithoutPlayer(g_base, 1).has_value());
    // He picks again: nothing of it stays
    g_base[kStepOf + 4] = 2, PutHalf(kPickedOf + 2, 0), g_base[kHandsOver] = 2;
    Frame();
    CHECK(!LookOfSideWithoutPlayer(g_base, 1));

    if (!failed) std::puts("ok");
    return failed != 0;
}
