// Clears the memory of each compressed picture as the game makes it.
//
// The engine knows a picture by a fingerprint of all its memory, and that includes the parts a picture doesn't fill: the graphics
// chip wants whole areas of 128 by 128 dots, or rows filled up to 128 dots. The game leaves there what was in memory before, so the fingerprint of many pictures
// was different each time, and the sharper ones from scripts/hd_menus.py weren't found. scripts/hd_menus.py reckons with zeros.
#include "menu/clean_pictures.h"

#include <cstdint>
#include <cstring>

#include <rex/hook.h>
#include <rex/system/xmemory.h>

using sf3tsoereborn::menu::PictureMemory;

REX_EXTERN(__imp__sub_82711D40);

// D3DDevice_CreateTexture(width, height, depth, levels, usage, format, pool, type): the texture's header, or 0. All of the
// game's pictures are made here.
REX_HOOK_RAW(sub_82711D40)
{
    const uint32_t size = ctx.r5.u32 == 1 && ctx.r10.u32 == 3 ? PictureMemory(ctx.r3.u32, ctx.r4.u32, ctx.r8.u32) : 0;
    __imp__sub_82711D40(ctx, base);
    if (!ctx.r3.u32 || !size) return;
    const uint32_t at = ctx.r3.u32 + 0x20;
    const uint32_t memory = (uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8) & 0xFFFFF000u;
    if (memory < 0xA0000000u) return;
    std::memset(rex::memory::GuestPtr(base, memory), 0, size);
}
