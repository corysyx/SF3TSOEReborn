#include "demo/scenes.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "check.h"
#include "moves/plates.h"

using namespace sf3tsoereborn::demo;

namespace {

constexpr uint32_t kFirst = 0x82F073C0, kSize = 0x474, kGauges = 0x82F10000;

struct Memory {
    std::vector<uint8_t> bytes = std::vector<uint8_t>(0x800000);
    uint8_t* base = bytes.data() - 0x82E00000;
    void Half(uint32_t at, int value) { base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value); }
    int Half(uint32_t at) const { return int16_t(base[at] << 8 | base[at + 1]); }
    void Set(int player, uint32_t place, int value) { Half(kFirst + kSize * uint32_t(player) + place, value); }
    int Get(int player, uint32_t place) const { return Half(kFirst + kSize * uint32_t(player) + place); }
    void Fight(Scene scene)
    {
        for (int player = 0; player < 2; ++player) {
            Set(player, 0x39C, CastOf(scene)[size_t(player)].fighter), Set(player, 0x24, 4), Set(player, 0x26, 0), Set(player, 0x44, 0), Set(player, 0x68, 0), Set(player, 0x9E, 160);
            Set(player, 0x64, player ? 600 : 424), base[kFirst + kSize * uint32_t(player) + 0x0A] = !player;
            const uint32_t gauge = kGauges + 0x100 * uint32_t(player);
            Set(player, 0x3CC, int(gauge >> 16)), Set(player, 0x3CE, int(gauge & 0xFFFF)), Half(gauge + 0x20, 2), Half(gauge + 0x22, 0);
        }
    }
};

}  // namespace

int main()
{
    CHECK(SceneFrom("1") == Scene::kParry && SceneFrom("4") == Scene::kFlipSean);
    CHECK(SceneFrom("") == Scene::kNone && SceneFrom("8") == Scene::kSmashSean && SceneFrom("9") == Scene::kNone && SceneFrom("0") == Scene::kNone && SceneFrom("11") == Scene::kNone);
    CHECK(StageOf(Scene::kParry) == 15 && StageOf(Scene::kFlipSean) == 12);
    CHECK(CastOf(Scene::kFlipKen)[0].added == sf3tsoereborn::moves::kDiveFlip && !CastOf(Scene::kParry)[0].added);

    {  // Character select: the cursor goes on the right two, and both press, never in the same frame
        Memory memory;
        for (int i = 0; i < 20; ++i) memory.base[0x834353C0 + i] = uint8_t(i);
        memory.base[kFirst + 3] = memory.base[kFirst + kSize + 3] = 1;
        for (uint32_t player = 0; player < 2; ++player) memory.base[0x83436520 + 4 * player] = 2;
        Picker picker(Scene::kParry);
        int presses[2]{};
        for (int frame = 0; frame < 100; ++frame) {
            const Pads pads = picker.Step(memory.base);
            CHECK(!pads[0] || !pads[1]);
            for (size_t i = 0; i < 2; ++i) presses[i] += pads[i] == kLP;
        }
        CHECK(presses[0] >= 3 && presses[1] >= 3);
        CHECK(memory.base[0x83436202] == 1 && memory.base[0x834350D6] == 3);   // 11: Ken
        CHECK(memory.base[0x83436203] == 1 && memory.base[0x834350D7] == 7);   // 15: Chun-Li
        // The Super Art, but not while the colour menu uses the same two bytes
        memory.base[0x83436520] = memory.base[0x83436524] = 4;
        memory.Half(0x834357FC, 0x4000), memory.Half(0x834357FE, 0);
        picker.Step(memory.base);
        CHECK(memory.Half(0x834357FC) == 0x4000 && memory.Half(0x834357FE) == 1);
        // A computer's fighter isn't there yet: only Start, from him
        memory.base[kFirst + kSize + 3] = 0;
        for (int frame = 0; frame < 60; ++frame) {
            const Pads pads = picker.Step(memory.base);
            CHECK(!pads[0] && (!pads[1] || pads[1] == kStart));
        }
        CHECK(Picker(Scene::kNone).Step(memory.base) == Pads{});
    }

    {  // The fight starts with the bars of the scene and full gauges, and she begins her Super Art
        Memory memory;
        memory.Fight(Scene::kParry);
        Director director(Scene::kParry);
        bool asked = false;
        for (int frame = 0; frame < 200 && !asked; ++frame) asked = director.Step(memory.base)[1] & kHK;
        CHECK(asked && memory.Get(0, 0x9E) == 6 && memory.Get(1, 0x9E) == 24);
        CHECK(memory.Half(kGauges + 0x22) == 2 && memory.Half(kGauges + 0x122) == 2);
        // One tap forward for a kick, and no more until the next
        memory.Set(1, 0x26, 4), memory.Set(1, 0x28, 20), memory.Set(1, 0x208, 50), memory.Set(1, 0x204, 66);
        int taps = 0;
        for (int frame = 0; frame < 10; ++frame) taps += director.Step(memory.base)[0] == kRight;
        CHECK(taps == 1 && director.Parried() == 1);
        memory.Set(1, 0x204, 72);
        for (int stop = -15; stop < 0; ++stop) {
            memory.Set(0, 0x44, stop);
            const bool tap = director.Step(memory.base)[0] == kRight;
            CHECK(tap == (stop == -3));
        }
        // K.O.: nobody does anything, and the next round starts over with the same bars
        memory.Set(1, 0x9E, 0);
        for (int frame = 0; frame < 300; ++frame) CHECK(director.Step(memory.base) == Pads{});
        memory.Fight(Scene::kParry);
        asked = false;
        for (int frame = 0; frame < 200 && !asked; ++frame) asked = director.Step(memory.base)[1] & kHK;
        CHECK(asked && memory.Get(0, 0x9E) == 6 && memory.Get(1, 0x9E) == 24);
    }

    // A borrowed Super Art: the other one kicks, one tap in time, and once it was parried the motion that Move Edit gives it
    for (const Scene scene : {Scene::kShinKen, Scene::kShinSean, Scene::kShinAkuma, Scene::kSmashSean}) {
        Memory memory;
        memory.Fight(scene), memory.Set(0, 0x64, 506);
        Director director(scene);
        bool kicks = false;
        for (int frame = 0; frame < 200 && !kicks; ++frame) kicks = director.Step(memory.base)[1] == kHK;
        CHECK(kicks && memory.Get(1, 0x9E) == CastOf(scene)[1].health);
        int taps = 0;
        for (int frame = 0; frame < 9; ++frame) taps += director.Step(memory.base)[0] == kRight;
        CHECK(taps == 1);
        memory.Set(0, 0x28, 31), memory.Set(0, 0x44, 16);
        uint16_t last = 0;
        int frames = 0;
        for (int frame = 0; frame < 30; ++frame)
            if (const uint16_t now = director.Step(memory.base)[0]) last = now, ++frames;
        CHECK(frames == 12 && (last & (kHP | kHK)) && (last & (kLeft | kRight)));
    }

    {  // Other fighters: it keeps out of it, also of their health
        Memory memory;
        memory.Fight(Scene::kFlipRyu);
        Director director(Scene::kParry);
        for (int frame = 0; frame < 200; ++frame) CHECK(director.Step(memory.base) == Pads{});
        CHECK(memory.Get(0, 0x9E) == 160);
    }
    std::puts("demo: ok");
}
