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
void sf3tsoereborn::demo::Picking() {}

#else

#include <rex/hook.h>
#include <rex/logging.h>

REX_EXTERN(__imp__sub_822ADB10);  // runs a frame of everything, right after the pads were read
REX_EXTERN(__imp__sub_822D46B8);  // (player) the buttons that he holds, for the fight

namespace {

using namespace sf3tsoereborn::demo;

constexpr uint32_t kHeld[] = {0x8343FDDC, 0x834404D0};  // of each player, in the game's own bits
constexpr uint32_t kMode = 0x83435412, kPlayed = 0x8343594E, kPaused = 0x834363D0;
constexpr uint8_t kVersus = 1, kIsPaused = 0x81;

// All of it runs in the game's own thread
int g_picking = 0, g_fighting = 0;  // frames for which it still counts as that
Pads g_pads{};

}  // namespace

bool sf3tsoereborn::demo::Plays(const uint8_t* base) { return On() && base[kMode] == kVersus && base[kPlayed]; }
void sf3tsoereborn::demo::Picking() { g_picking = 2; }

REX_HOOK_RAW(sub_822ADB10)
{
    static Picker picker(Chosen());
    static Director director(Chosen());
    g_pads = {};
    if (Plays(base) && base[kPaused] != kIsPaused) {
        if (g_picking > 0) {
            --g_picking;
            g_pads = picker.Step(base);
            // Nobody else picks meanwhile
            for (size_t i = 0; i < 2; ++i) base[kHeld[i]] = uint8_t(g_pads[i] >> 8), base[kHeld[i] + 1] = uint8_t(g_pads[i]);
        } else if (g_fighting > 0) {
            --g_fighting;
            g_pads = director.Step(base);
        }
    }
    __imp__sub_822ADB10(ctx, base);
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
