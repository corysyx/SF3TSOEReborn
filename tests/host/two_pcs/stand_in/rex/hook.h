// Stands in for the toolkit's header, so that the hooks run without the game.
#pragma once
#include <cstdint>
union Register { uint64_t u64; int64_t s64; uint32_t u32; int32_t s32; };
struct PPCContext { Register r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, r13; };
#define REX_EXTERN(name) extern "C" void name(PPCContext&, uint8_t*)
#define REX_HOOK_RAW(name) extern "C" void name([[maybe_unused]] PPCContext& ctx, [[maybe_unused]] uint8_t* base)
