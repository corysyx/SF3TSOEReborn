#include "video/crt_filter.h"

#include <bit>
#include <fstream>
#include <span>
#include <string>
#include <system_error>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging/macros.h>
#include <rex/platform.h>
#include <rex/runtime.h>
#include <rex/system/interfaces/graphics.h>

#include "menu/controls_page_hook.h"
#include "menu/hd_pictures.h"
#include "online/live_intercept.h"
#include "video/final_picture_shader.h"
#include "video/final_picture_spirv.h"

REXCVAR_DEFINE_STRING(crt_filter, "off", "Video", "Makes fights look like an old screen")
    .allowed({"off", "arcade", "trinitron", "dots", "tv", "cabinet", "lines"});
REXCVAR_DEFINE_INT32(crt_strength, 100, "Video", "How strong the CRT filter is, 0 to 100").range(0, 100);

namespace sf3tsoereborn::video {

struct State {
    bool ready = false, needs_vulkan = false;
    std::filesystem::path settings, folder;
};
State& TheState()
{
    static State state;
    return state;
}

bool Ready() { return TheState().ready; }
bool NeedsVulkan() { return TheState().needs_vulkan; }

void Pick(size_t row)
{
    if (row >= kFilters.size() || rex::cvar::GetFlagByName("crt_filter") == kFilters[row].value) return;
    std::vector<std::string> changed{"crt_filter"};
    rex::cvar::SetFlagByName("crt_filter", kFilters[row].value, /*persist=*/true);
    if (row && rex::cvar::GetFlagByName("swap_post_effect") != "none") {
        rex::cvar::SetFlagByName("swap_post_effect", "none", /*persist=*/true);
        changed.push_back("swap_post_effect");
    }
    if (!TheState().settings.empty()) rex::cvar::SaveConfigSubset(TheState().settings, changed);
}

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

namespace {

// The engine looks for <the original's fingerprint>_<how it's drawn>, .dxbc for Direct3D 12 and .spv for Vulkan.
// "How" is five values from the corners, and the early depth test, which the engine leaves out where the picture's alpha is tested.
constexpr const char* kUsual = "3CA0229867680A80_000040000000001F.dxbc";
constexpr const char* kWithAlphaTest = "3CA0229867680A80_000000000000001F.dxbc";
constexpr const char* kOnVulkan[] = {"3CA0229867680A80_000040000000001F.spv", "3CA0229867680A80_000000000000001F.spv"};

bool Write(const std::filesystem::path& path, std::span<const unsigned char> shader)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(shader.data()), std::streamsize(shader.size()));
    out.close();
    return bool(out);
}

}  // namespace

bool Prepare(const std::filesystem::path& settings)
{
    State& state = TheState();
    state.settings = settings;
    state.folder = settings.parent_path() / "crt-filter";
    std::error_code error;
    std::filesystem::create_directories(state.folder, error);
    std::filesystem::remove(state.folder / kWithAlphaTest, error);
    state.ready = Write(state.folder / kUsual, kFinalPictureShader);
    for (const char* name : kOnVulkan) state.ready = Write(state.folder / name, kFinalPictureSpirv) && state.ready;
    if (!state.ready) REXLOG_WARN("[crt] the filters' file couldn't be written; the game keeps its own scan lines");
    return state.ready;
}

void PutShader(rex::Runtime& runtime, bool with_pictures)
{
    State& state = TheState();
    auto* const graphics = runtime.graphics_system();
    if (!graphics) return;
    rex::system::AssetReplacementConfig config;
    config.shader_mod_roots = runtime.ModOverlayRoots("shaders");
    if (with_pictures) {
        config.texture_mod_roots = runtime.ModOverlayRoots("textures");
        menu::LeaveOutOldPictures(config.texture_mod_roots, !online::SeveralCopies());
    }
    if (!state.ready && !(with_pictures && menu::OldPicturesLeftOut())) return;  // as the engine has it already
    if (state.ready) {
        // With Direct3D 12 on Intel chips the engine draws in another way that this shader isn't for. Its list of shaders is named after the
        // way. On Vulkan it's one way for all.
        std::error_code none;
        const auto lists = runtime.cache_root() / "shaders" / "shareable";
        const bool usual = std::filesystem::exists(lists / "58410B16.rtv.d3d12.xpso", none);
        const bool other = std::filesystem::exists(lists / "58410B16.rov.d3d12.xpso", none);
        if (usual && !other) Write(state.folder / kWithAlphaTest, kFinalPictureShader);
        state.needs_vulkan = other && !usual && rex::cvar::GetFlagByName("gpu_backend") != "vulkan";
        config.shader_mod_roots.push_back(state.folder);
    }
    config.dump_root = runtime.ModDumpRoot();
    graphics->InitializeAssetReplacement(config);
}

#else

bool Prepare(const std::filesystem::path& settings)
{
    TheState().settings = settings;
    return false;
}
void PutShader(rex::Runtime&, bool) {}

#endif

}  // namespace sf3tsoereborn::video

#ifndef SF3TSOEREBORN_TU

namespace {

using namespace sf3tsoereborn::video;

constexpr uint32_t kGame = 0x82F043DC;
constexpr uint32_t kScanLines = 0x2E68F4, kSmoothing = 0x2E68F8;  // in a player's saved data: a word, 1 for on; a byte, 0 to 2
constexpr uint32_t kShaderNumbers = 0x82ED2558;                   // mBlendConsts: four numbers, the last one isn't used
constexpr uint32_t kDrawing = 0x83359148;                          // what the game draws with
constexpr float kBarsBound = 16.0f;                                // added to our number: the bars' pictures are there as well

uint32_t Read(const uint8_t* base, uint32_t at)
{
    return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
}
void Write(uint8_t* base, uint32_t at, uint32_t value)
{
    for (int i = 0; i < 4; ++i) base[at + uint32_t(i)] = uint8_t(value >> (24 - 8 * i));
}

thread_local bool t_filling_options = false;
thread_local float t_number = 0.0f;  // for our shader, while a picture's put together

}  // namespace

REX_EXTERN(sub_8222A5F8);  // the list of signed-in players
REX_EXTERN(sub_8222B5B0);  // (list, player number): that player's saved data, or 0
REX_EXTERN(sub_82231C48);  // whether a fight is on the screen
REX_EXTERN(__imp__sub_82231C98);
REX_EXTERN(__imp__sub_82232148);
REX_EXTERN(__imp__sub_8227BEA0);
REX_EXTERN(__imp__sub_8227B338);
REX_EXTERN(__imp__sub_824D4000);

// Puts the picture together, once a frame. Its last step is the game's scan line shader, now ours, and only runs with scan lines on.
REX_HOOK_RAW(sub_82231C98)
{
    const auto original = [&] { __imp__sub_82231C98(ctx, base); };
    const uint32_t game = Read(base, kGame);
    if (!TheState().ready || !game || Read(base, game + 0x44) == ~0u) return original();
    PPCContext call = ctx;  // a copy, further down the stack, so that the game's own call carries on untouched
    call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
    sub_8222A5F8(call, base);
    if (!call.r3.u32) return original();
    call.r4.u64 = Read(base, game + 0x44);
    sub_8222B5B0(call, base);
    const uint32_t saved = call.r3.u32;
    if (!saved) return original();

    uint8_t& smoothing = base[saved + kSmoothing];
    const uint8_t before = smoothing;
    const int kind = kFilters[RowOf(rex::cvar::GetFlagByName("crt_filter"))].shader;
    const int shown = kind ? kind : before == 1 ? kSmooth : 0;
    Write(base, saved + kScanLines, shown ? 1 : 0);
    if (!shown) return original();
    t_number = ForShader(shown, shown == kSmooth ? 100 : REXCVAR_GET(crt_strength));

    // Our shader wants the arcade's dots as they are, which is what "Crisp" leaves
    sub_82231C48(call, base);
    const bool swap = call.r3.u32 && before;
    if (swap) smoothing = 0;
    original();
    if (swap && !smoothing) smoothing = before;
    t_number = 0.0f;
}

// That last step: (picture, ...) through the scan line shader. It has three more pictures, for the lines, the noise and the shade, which
// ours doesn't need. It gets the life bars' own layer there, and how near that and the fight are, as 0x82233CC8 has them for joining
// the two. So the filter knows where the bars are and leaves them sharp.
REX_HOOK_RAW(sub_82232148)
{
    if (t_number == 0.0f) return __imp__sub_82232148(ctx, base);
    constexpr uint32_t kSlots[] = {0x158, 0x15C, 0x160}, kLayers[] = {0x148, 0x14C, 0x144};
    uint32_t own[3], ours[3];
    bool all = true;
    for (int i = 0; i < 3; ++i) {
        const uint32_t layer = Read(base, kDrawing + kLayers[i]);
        own[i] = Read(base, kDrawing + kSlots[i]);
        ours[i] = layer ? Read(base, layer + 4) : 0;
        all = all && ours[i];
    }
    Write(base, kShaderNumbers + 12, std::bit_cast<uint32_t>(t_number + (all ? kBarsBound : 0.0f)));
    for (int i = 0; all && i < 3; ++i) Write(base, kDrawing + kSlots[i], ours[i]);
    __imp__sub_82232148(ctx, base);
    for (int i = 0; all && i < 3; ++i) Write(base, kDrawing + kSlots[i], own[i]);
}

// The options screen says which value of the scan line row was picked.
REX_HOOK_RAW(sub_8227BEA0)
{
    if (TheState().ready) {
        Pick(ctx.r3.u32 & 0xFF);
        ctx.r3.u64 = (ctx.r3.u32 & 0xFF) ? 0 : 1;  // the game's own row had "on" first
    }
    __imp__sub_8227BEA0(ctx, base);
}

// Tells the options screen what's set, one value after the other. The game would say 0 or 1 for the scan lines.
REX_HOOK_RAW(sub_8227B338)
{
    t_filling_options = TheState().ready;
    __imp__sub_8227B338(ctx, base);
    t_filling_options = false;
}
// (object, ..., name, value): the value is a kind and then a number of eight bytes
REX_HOOK_RAW(sub_824D4000)
{
    if (t_filling_options && std::string_view(reinterpret_cast<const char*>(base + ctx.r5.u32)) == "scanLines") {
        const auto number = std::bit_cast<uint64_t>(double(RowOf(rex::cvar::GetFlagByName("crt_filter"))));
        Write(base, ctx.r6.u32 + 8, uint32_t(number >> 32));
        Write(base, ctx.r6.u32 + 12, uint32_t(number));
    }
    sf3tsoereborn::menu::AddToControlsPage(ctx, base);
    __imp__sub_824D4000(ctx, base);
}

#endif
