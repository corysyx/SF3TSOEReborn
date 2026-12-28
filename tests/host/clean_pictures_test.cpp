// The sizes come from the game's own D3DDevice_CreateTexture.
#include "check.h"
#include "menu/clean_pictures.h"

using sf3tsoereborn::menu::PictureMemory;

int main()
{
    constexpr uint32_t kPlain = 0x1A200054, kTiled = 0x1A200154;
    CHECK(PictureMemory(744, 80, kPlain) == 61440 && PictureMemory(744, 80, kTiled) == 98304);
    CHECK(PictureMemory(268, 100, kPlain) == 38400 && PictureMemory(268, 100, kTiled) == 49152);
    CHECK(PictureMemory(1652, 100, kPlain) == 166400 && PictureMemory(1652, 100, kTiled) == 212992);
    CHECK(PictureMemory(1040, 692, kPlain) == 797184 && PictureMemory(1040, 692, kTiled) == 884736);
    CHECK(PictureMemory(512, 256, kPlain) == 131072 && PictureMemory(512, 256, kTiled) == 131072);
    CHECK(PictureMemory(512, 256, 0x18280186) == 0);  // not compressed
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
