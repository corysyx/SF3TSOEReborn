// Stands in for the toolkit's header, so that a hook can be tested without the game. Only what colours/colour_hook.cpp needs.
#pragma once
#include <cstdint>
union Register { uint64_t u64; uint32_t u32; };
struct PPCContext { Register r1, r3, r4, r5, r6, r7; };
#define REX_EXTERN(name) extern "C" void name(PPCContext&, uint8_t*)
#define REX_HOOK_RAW(name) extern "C" void name(PPCContext& ctx, uint8_t* base)
