// Clears the memory of each compressed picture as the game makes it.
//
// The engine knows a picture by a fingerprint of all its memory, and that includes the parts a picture doesn't fill: the graphics
// chip wants whole areas of 128 by 128 dots. The game leaves there what was in memory before, so the fingerprint of many pictures
// was different each time, and the sharper ones from HD-Menus.bat weren't found. scripts/hd_menus.py reckons with zeros.
#include <cstdint>
#include <cstring>

#include <rex/hook.h>
#include <rex/system/xmemory.h>

REX_EXTERN(__imp__sub_82711D40);

// D3DDevice_CreateTexture(width, height, depth, levels, usage, format, pool, type): the texture's header, or 0. All of the
// game's pictures are made here.
REX_HOOK_RAW(sub_82711D40)
{
    const uint32_t width = ctx.r3.u32, height = ctx.r4.u32, depth = ctx.r5.u32, format = ctx.r8.u32 & 0x3F, type = ctx.r10.u32;
    __imp__sub_82711D40(ctx, base);
    const uint32_t square = format == 18 ? 8 : format == 19 || format == 20 ? 16 : 0;  // DXT1; DXT3 and DXT5: bytes for 4 by 4 dots
    if (!ctx.r3.u32 || !square || depth != 1 || type != 3 || !width || !height || width > 4096 || height > 4096) return;
    const uint32_t at = ctx.r3.u32 + 0x20;
    const uint32_t memory = (uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8) & 0xFFFFF000u;
    if (memory < 0xA0000000u) return;
    const auto whole = [](uint32_t dots) { return ((dots + 3) / 4 + 31) & ~31u; };
    std::memset(rex::memory::GuestPtr(base, memory), 0, size_t(whole(width)) * whole(height) * square);
}
