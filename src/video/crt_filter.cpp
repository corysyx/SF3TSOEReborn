#include "video/crt_filter.h"

#include <atomic>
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
#include "video/large_pictures_pool.h"

REXCVAR_DEFINE_STRING(crt_filter, "off", "Video", "Makes fights look like an old screen")
    .allowed({"off", "arcade", "trinitron", "dots", "tv", "cabinet", "lines", "light", "cga", "vga", "glowdots", "trinitron-tv", "old-tv", "handheld", "mono"});
REXCVAR_DEFINE_INT32(crt_strength, 100, "Video", "How strong the CRT filter is, 0 to 100").range(0, 100);
REXCVAR_DEFINE_STRING(draw_filter, "game", "Video", "How the arcade's dots are drawn in fights. game: as the game's own setting says")
    .allowed({"game", "crisp", "smooth", "hd-smooth", "scale2x", "scale3x", "eagle", "hq", "xbr-square", "xbr-round", "bold", "blend", "soft", "none"});
REXCVAR_DEFINE_STRING(screen_curve, "auto", "Video", "How round the screen's front is in fights. auto: as the CRT filter has it")
    .allowed({"auto", "off", "slight", "medium", "strong"});

namespace sf3tsoereborn::video {

struct State {
    bool ready = false, needs_vulkan = false;
    std::atomic<uint8_t> games{0};  // the game's own FILTER setting, as it was last seen
    std::filesystem::path settings, folder;
};
State& TheState()
{
    static State state;
    return state;
}

bool Ready() { return TheState().ready; }
bool NeedsVulkan() { return TheState().needs_vulkan; }

size_t DrawRow() { return DrawRowOf(rex::cvar::GetFlagByName("draw_filter"), TheState().games); }

void PickDraw(size_t row)
{
    if (row >= kDrawFilters.size() || rex::cvar::GetFlagByName("draw_filter") == kDrawFilters[row].value) return;
    rex::cvar::SetFlagByName("draw_filter", kDrawFilters[row].value, /*persist=*/true);
    if (!TheState().settings.empty()) rex::cvar::SaveConfigSubset(TheState().settings, std::vector<std::string>{"draw_filter"});
}

void PickCurve(size_t row)
{
    if (row >= kCurves.size() || rex::cvar::GetFlagByName("screen_curve") == kCurves[row].value) return;
    rex::cvar::SetFlagByName("screen_curve", kCurves[row].value, /*persist=*/true);
    if (!TheState().settings.empty()) rex::cvar::SaveConfigSubset(TheState().settings, std::vector<std::string>{"screen_curve"});
}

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
    // Both times, so that it's there before the engine brings its first picture to the graphics card: large_pictures.h
    static const uint64_t largest = LookAtPictures(runtime.ModOverlayRoots("textures")).largest;
    WatchPictureUploads(largest);
    if (with_pictures) {
        config.texture_mod_roots = runtime.ModOverlayRoots("textures");
        menu::LeaveOutOldPictures(config.texture_mod_roots, !online::SeveralCopies());
        menu::PicturesGiven(config.texture_mod_roots);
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

thread_local bool t_filling_options = false, t_reading_options = false;
thread_local float t_number = 0.0f;  // for our shader, while a picture's put together

}  // namespace

REX_EXTERN(sub_8222A5F8);  // the list of signed-in players
REX_EXTERN(sub_8222B5B0);  // (list, player number): that player's saved data, or 0
REX_EXTERN(sub_82231C48);  // whether a fight is on the screen

namespace {

// The saved data of the player whose settings count, or 0. The game's functions run on a copy of the registers, further down the stack, so that its
// own call carries on untouched.
uint32_t SavedData(const PPCContext& ctx, uint8_t* base)
{
    const uint32_t game = Read(base, kGame);
    if (!game || Read(base, game + 0x44) == ~0u) return 0;
    PPCContext call = ctx;
    call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
    sub_8222A5F8(call, base);
    if (!call.r3.u32) return 0;
    call.r4.u64 = Read(base, game + 0x44);
    sub_8222B5B0(call, base);
    return call.r3.u32;
}

}  // namespace

REX_EXTERN(__imp__sub_82231C98);
REX_EXTERN(__imp__sub_82232148);
REX_EXTERN(__imp__sub_8227BE48);
REX_EXTERN(__imp__sub_8227BEA0);
REX_EXTERN(__imp__sub_8227B8F8);
REX_EXTERN(__imp__sub_824D7F30);
REX_EXTERN(__imp__sub_8227B338);
REX_EXTERN(__imp__sub_824D4000);
REX_EXTERN(__imp__sub_8227ACA0);

// Puts the picture together, once a frame. Its last step is the game's scan line shader, now ours, and only runs with scan lines on.
REX_HOOK_RAW(sub_82231C98)
{
    const uint32_t saved = TheState().ready ? SavedData(ctx, base) : 0;
    if (!saved) return __imp__sub_82231C98(ctx, base);

    uint8_t& own = base[saved + kSmoothing];
    if (own > 2) own = 0;  // the game looks it up in a table of three
    const uint8_t before = own;
    TheState().games = before;
    const DrawFilter& draw = kDrawFilters[DrawRow()];
    const int kind = kFilters[RowOf(rex::cvar::GetFlagByName("crt_filter"))].shader;
    const int curve = int(CurveRowOf(rex::cvar::GetFlagByName("screen_curve")));
    const bool ours = kind || draw.shader || curve > 1;  // 0 leaves it to the CRT filter, and 1 is flat
    Write(base, saved + kScanLines, ours ? 1 : 0);

    PPCContext call = ctx;
    call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
    sub_82231C48(call, base);
    // Our shader wants the arcade's dots as they are, which is what "Crisp" leaves. Outside of fights the game's own setting stays.
    const uint8_t now = !call.r3.u32 ? before : ours ? 0 : draw.games;
    own = now;
    if (ours) t_number = ForShader(kind, REXCVAR_GET(crt_strength), draw.shader, curve);
    __imp__sub_82231C98(ctx, base);
    if (own == now) own = before;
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

// The options screen says which value of the filter row was picked. The game keeps the nearest of its own three.
REX_HOOK_RAW(sub_8227BE48)
{
    if (const size_t row = ctx.r3.u32 & 0xFF; TheState().ready && row < kDrawFilters.size()) {
        PickDraw(row);
        ctx.r3.u64 = kDrawFilters[row].games;
    }
    __imp__sub_8227BE48(ctx, base);
}

// All values of the options screen at once, as it's left. The game writes the filter row's itself and saves the player's data right after, so it's put
// right as the game asks the screen for it: a number that isn't one of its three must never get into the file.
REX_HOOK_RAW(sub_8227B8F8)
{
    t_reading_options = TheState().ready;
    __imp__sub_8227B8F8(ctx, base);
    t_reading_options = false;
}
// (object, ..., name, value): fills in the value, a kind and then a number of eight bytes
REX_HOOK_RAW(sub_824D7F30)
{
    const uint32_t name = ctx.r5.u32, value = ctx.r6.u32;
    __imp__sub_824D7F30(ctx, base);
    if (!t_reading_options || std::string_view(reinterpret_cast<const char*>(base + name)) != "filterMode") return;
    const double number = std::bit_cast<double>(uint64_t(Read(base, value + 8)) << 32 | Read(base, value + 12));
    const size_t row = number >= 0 && number < double(kDrawFilters.size()) ? size_t(number) : 0;
    PickDraw(row);
    const auto games = std::bit_cast<uint64_t>(double(kDrawFilters[row].games));
    Write(base, value + 8, uint32_t(games >> 32));
    Write(base, value + 12, uint32_t(games));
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
    const std::string_view name = t_filling_options ? reinterpret_cast<const char*>(base + ctx.r5.u32) : "";
    if (name == "scanLines") {  // once a filling: our own row's value as well, under a name that only our steps on the screen ask for
        PPCContext call = ctx;  // further down the stack, with room for a name and a value
        call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
        const uint32_t shown = call.r1.u32 + 0x80, value = call.r1.u32 + 0xC0;
        for (uint32_t i = 0; i <= kCurveShown.size(); ++i) base[shown + i] = i < kCurveShown.size() ? uint8_t(kCurveShown[i]) : 0;
        constexpr uint32_t kNumber = 3;
        const auto number = std::bit_cast<uint64_t>(double(CurveRowOf(rex::cvar::GetFlagByName("screen_curve"))));
        Write(base, value, 0);
        Write(base, value + 4, kNumber);
        Write(base, value + 8, uint32_t(number >> 32));
        Write(base, value + 12, uint32_t(number));
        call.r5.u64 = shown;
        call.r6.u64 = value;
        __imp__sub_824D4000(call, base);
    }
    if (name == "scanLines" || name == "filterMode") {
        const size_t row = name == "scanLines" ? RowOf(rex::cvar::GetFlagByName("crt_filter")) : DrawRow();
        const auto number = std::bit_cast<uint64_t>(double(row));
        Write(base, ctx.r6.u32 + 8, uint32_t(number >> 32));
        Write(base, ctx.r6.u32 + 12, uint32_t(number));
    }
    sf3tsoereborn::menu::AddToControlsPage(ctx, base);
    __imp__sub_824D4000(ctx, base);
}

// (options screen, message, values): what the screen tells the game. Ours is the CURVED SCREEN row's value, the number at the end of the word.
// The game's own steps compare the word with the ones they know and leave any other alone.
REX_HOOK_RAW(sub_8227ACA0)
{
    const std::string_view message(reinterpret_cast<const char*>(base + ctx.r4.u32));
    if (!message.starts_with(kCurvePicked)) return __imp__sub_8227ACA0(ctx, base);
    const std::string_view row = message.substr(kCurvePicked.size());
    if (TheState().ready && row.size() == 1 && row[0] >= '0' && row[0] < char('0' + kCurves.size())) PickCurve(size_t(row[0] - '0'));
}

#endif
