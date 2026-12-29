#include "demo/demo.h"

#include <cstdlib>
#include <string_view>

#include "demo/scenes.h"

namespace sf3tsoereborn::demo {
namespace {

// From the environment and not a setting, so that it can't be saved: the next start without Demo.bat is a normal one.
Scene Chosen()
{
    static const Scene scene = [] {
        const char* const text = std::getenv("SF3_DEMO_SCENE");
        return text ? SceneFrom(text) : Scene::kNone;
    }();
    return scene;
}

}  // namespace

bool On() { return Chosen() != Scene::kNone; }

rules::RuleBytes Rules()
{
    constexpr size_t kFullAtStart = 53;
    rules::RuleBytes rules = rules::DefaultRules();
    rules[kFullAtStart] = 1;
    rules[rules::kRoundTime] = 4, rules[rules::kRounds] = 4, rules[rules::kNewMoves] = 1;
    return rules;
}

moves::Custom CustomOf(int player)
{
    moves::Custom custom;
    const Role& role = CastOf(Chosen())[size_t(player & 1)];
    if (!role.added) return custom;
    custom.used = true;
    for (const auto& move : moves::MovesOf(role.fighter))
        if (move.choice & role.added) moves::Toggle(role.fighter, custom, move);
    return custom;
}

}  // namespace sf3tsoereborn::demo

#ifdef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

bool sf3tsoereborn::demo::Plays(const uint8_t*) { return false; }
bool sf3tsoereborn::demo::HasRules(const uint8_t*) { return false; }
void sf3tsoereborn::demo::Picking() {}

#else

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>

REX_EXTERN(__imp__sub_822ADB10);  // runs a frame of everything, right after the pads were read
REX_EXTERN(__imp__sub_82265EA8);  // (Local Match's screen) a frame of it: starts the match once both players are chosen
REX_EXTERN(__imp__sub_822DEE48);  // handicap and stage, one frame of the player in kStagePlayer
REX_EXTERN(sub_822104A8);         // (player) whether A and B are swapped in his menus
REX_EXTERN(__imp__sub_822D46B8);  // (player) the buttons that he holds, for the fight

namespace {

using namespace sf3tsoereborn::demo;

constexpr uint32_t kHeld[] = {0x8343FDDC, 0x834404D0};  // of each player, in the game's own bits
constexpr uint32_t kMode = 0x83435412, kPlayed = 0x8343594E, kPaused = 0x834363D0;
constexpr uint8_t kVersus = 1, kIsPaused = 0x81;

// All of it runs in the game's own thread
int g_picking = 0, g_fighting = 0;  // frames for which it still counts as that
Pads g_pads{};
uint32_t g_frame = 0;

// For the log: what a scene does, so that a recording can be compared with it
void Tell(const uint8_t* base, const Director& director)
{
    static constexpr const char* kParts[] = {"waits", "takes places", "goes", "ends", "is over"};
    static Director::Part last = Director::Part::kOver;
    static int parried = 0, hurt[2]{};
    const auto half = [&](uint32_t player, uint32_t at) { at += 0x82F073C0 + 0x474 * player; return int(int16_t(base[at] << 8 | base[at + 1])); };
    const auto line = [&](const char* what) {
        REXLOG_INFO("[demo] {} {}: frame {}, parried {}; 1P state {} move {} x {} y {} life {}; 2P state {} move {} step {} x {} life {}", what, kParts[size_t(director.Where())], g_frame, director.Parried(),
                    half(0, 0x26), half(0, 0x28), half(0, 0x64), half(0, 0x68), half(0, 0x9E), half(1, 0x26), half(1, 0x28), half(1, 0x204), half(1, 0x64), half(1, 0x9E));
    };
    if (director.Where() != last) last = director.Where(), line("scene");
    if (director.Parried() != parried) {
        parried = director.Parried();
        if (parried) line("tap;");
    }
    for (uint32_t i = 0; i < 2; ++i) {
        const int now = half(i, 0x26) == 1 || half(i, 0x26) == 3;
        if (now && !hurt[i]) line(i ? "2P is hit;" : "1P is hit;");
        hurt[i] = now;
    }
}

}  // namespace

bool sf3tsoereborn::demo::HasRules(const uint8_t* base) { return On() && base[kMode] == kVersus; }
bool sf3tsoereborn::demo::Plays(const uint8_t* base) { return On() && base[kMode] == kVersus && base[kPlayed]; }
void sf3tsoereborn::demo::Picking() { g_picking = 2; }

REX_HOOK_RAW(sub_822ADB10)
{
    static Picker picker(Chosen());
    static Director director(Chosen());
    static bool told = false;
    if (!told && On()) REXLOG_INFO("[demo] scene {}", int(Chosen()));
    told = true;
    g_pads = {};
    ++g_frame;
    if (Plays(base) && base[kPaused] != kIsPaused) {
        if (g_picking > 0) {
            --g_picking;
            g_pads = picker.Step(base);
            // Nobody else picks meanwhile
            for (size_t i = 0; i < 2; ++i) base[kHeld[i]] = uint8_t(g_pads[i] >> 8), base[kHeld[i] + 1] = uint8_t(g_pads[i]);
        } else if (g_fighting > 0) {
            --g_fighting;
            g_pads = director.Step(base);
            Tell(base, director);
        }
    }
    __imp__sub_822ADB10(ctx, base);
}

// The screen of a Local Match waits until Player 2 presses Start. Its movie then says who they are ("LocalPlayersSelected", 0x82265F58), and
// this starts the match. Here it's said for them, after a moment in which the screen can come up.
REX_HOOK_RAW(sub_82265EA8)
{
    constexpr uint32_t kGame = 0x82F043DC, kOwnUser = 0x44;                             // of the game: who signed in
    constexpr uint32_t kChosen = 0x0C, kPlayer1 = 0x10, kPlayer2 = 0x14, kThere = 0x18;  // of the screen; the last is a list, filled while it's up
    constexpr int kMoment = 40;
    static int frames = 0;
    if (On()) {
        const uint32_t screen = ctx.r3.u32;
        const auto read = [&](uint32_t at) {
            const uint8_t* const b = rex::memory::GuestPtr<uint8_t*>(base, at);
            return uint32_t(b[0]) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3];
        };
        const auto write = [&](uint32_t at, uint32_t value) {
            uint8_t* const b = rex::memory::GuestPtr<uint8_t*>(base, at);
            for (int i = 0; i < 4; ++i) b[i] = uint8_t(value >> (24 - 8 * i));
        };
        const uint32_t game = read(kGame);
        const bool up = game && !read(screen + kChosen) && read(screen + kThere) != read(screen + kThere + 4);
        frames = up ? frames + 1 : 0;
        if (frames == kMoment) {
            const uint32_t own = read(game + kOwnUser);
            write(screen + kPlayer1, own), write(screen + kPlayer2, own == 0 ? 1 : 0), write(screen + kChosen, 1);
            frames = 0;
            REXLOG_INFO("[demo] Player 2 is in: the Local Match starts");
        }
    }
    __imp__sub_82265EA8(ctx, base);
}

// Handicap and stage come after the fighters, and both players have to say yes there: first to the handicap, then to the stage. It reads the pads
// from words of its own, each player's now and before.
REX_HOOK_RAW(sub_822DEE48)
{
    constexpr uint32_t kStagePlayer = 0x83435115, kStepOf = 0x83436522, kStage = 0x8343650A, kNowAndBefore = 0x8343FDD0;  // steps: 0 handicap, 1 waits, 2 stage, 3 done
    constexpr uint32_t kMoment = 30, kEvery = 20;
    static uint32_t began = 0, last = 0;
    const uint32_t player = base[kStagePlayer];
    if (!Plays(base) || player > 1) return __imp__sub_822DEE48(ctx, base);
    if (g_frame - last > 10) {
        began = g_frame;
        REXLOG_INFO("[demo] stage {}", StageOf(Chosen()));
    }
    last = g_frame;
    base[kStage] = uint8_t(StageOf(Chosen()));
    const uint32_t shown = g_frame - began, step = base[kStepOf + 4 * player], at = kNowAndBefore + 4 * player;
    const bool press = shown >= kMoment && shown % kEvery == 10 * player && (step == 0 || step == 2);
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x100;
    call.r3.u64 = player;
    sub_822104A8(call, base);
    const uint32_t yes = !press ? 0 : call.r3.u32 & 0xFF ? kMK : kLK;
    base[at] = uint8_t(yes >> 8), base[at + 1] = uint8_t(yes), base[at + 2] = base[at + 3] = 0;
    __imp__sub_822DEE48(ctx, base);
}

// What a fight gets, past the button setup, so a scene is the same for everybody. The pause menu still has the real pad.
REX_HOOK_RAW(sub_822D46B8)
{
    if (!Plays(base)) return __imp__sub_822D46B8(ctx, base);
    if (g_fighting == 0) REXLOG_INFO("[demo] a fight for scene {}", int(Chosen()));
    g_fighting = 180;  // longer than the flash of a Super Art, which may stop these
    ctx.r3.u64 = g_pads[ctx.r3.u32 & 1];
}

#endif
