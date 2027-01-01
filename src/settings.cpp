// sf3tsoereborn - ReXGlue Recompiled Project
// See settings.h for details.

#include "settings.h"

#include "graphics_card.h"

#include "colours/colour_screen.h"

#include "lobby/lobby_overlay.h"
#include "lobby/switch_menu_draw.h"
#include "menu/button_icons.h"
#include "menu/dlc_install.h"
#include "menu/hd_pictures.h"
#include "menu/menu_pad.h"
#include "menu/menu_pages.h"
#include "menu/music_screen.h"
#include "menu/old_stages_here.h"
#include "menu/pad_players.h"
#include "menu/pads.h"
#include "online/live_intercept.h"
#include "online/play_online.h"
#include "online/play_online_menu.h"
#include "video/crt_filter.h"
#include "video/window_mode.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/input/input_system.h>
#include <rex/logging/macros.h>
#include <rex/platform.h>
#include <rex/platform/process.h>
#include <rex/system/achievement_manager.h>
#include <rex/system/auto_updater.h>
#include <rex/system/gpu_plugin.h>
#include <rex/system/mod_registry.h>
#include <rex/system/mod_state.h>
#include <rex/ui/imgui_widgets.h>
#include <rex/ui/keybinds.h>
#include <rex/ui/overlay/settings_overlay.h>
#include <rex/ui/ui_event.h>
#include <rex/ui/virtual_key.h>
#include <rex/ui/window.h>
#include <rex/ui/window_listener.h>
#include <rex/ui/windowed_app_context.h>
#include <imgui.h>

#if REX_HAS_VULKAN
#include <rex/ui/vulkan/provider.h>
#endif

REXCVAR_DEFINE_STRING(button_icons, "xbox", "Game", "The buttons that the menus show")
    .allowed({"xbox", "playstation"})
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_STRING(title_screen, "new", "Game", "The title screen: with the new name on it, or the game's own")
    .allowed({"new", "original"})
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace sf3tsoereborn {

namespace {

// The game's own defaults for the SDK's cvars (what the shipped
// sf3tsoereborn.toml pinned before this file existed), kept here so there is
// one place that owns "what SF3TSOEReborn ships with". Keybind entries have
// no row in the curated dialog below (left to the SDK's own developer panel,
// which exposes the full keybind_* set with gamepad capture) but still need
// their default seeded here. A value seeded via rex::cvar::SetDefaultValue
// always loses to a saved config, CLI, or env override for the same cvar.
struct DefaultValue {
  const char* cvar;
  const char* value;
};

constexpr std::array kGameDefaults = {
    DefaultValue{"user_name", "Player"},
    DefaultValue{"user_language", "1"},
    // Rendering currently routes through the vendored xenos GPU plugin; the
    // native renderer under development will eventually become the default.
    DefaultValue{"gpu_plugin", "xenos"},
    DefaultValue{"gpu_backend", "any"},
    DefaultValue{"fullscreen", "false"},
    DefaultValue{"resolution", "720p"},
    DefaultValue{"vulkan_device", "-1"},
    DefaultValue{"shader_dump_enabled", "false"},
    DefaultValue{"texture_dump_enabled", "false"},
    DefaultValue{"texture_dump_format", "png"},
    DefaultValue{"texture_dump_skip_sizes", "512x256,1024x512,2048x1024,1920x1080,1280x720"},
    // Default keyboard layout mirrors the game's six-button pad:
    // punches on the home row, kicks on the row below.
    DefaultValue{"keybind_a", "J"},              // Low Kick
    DefaultValue{"keybind_b", "K"},              // Mid Kick
    DefaultValue{"keybind_x", "U"},              // Low Punch
    DefaultValue{"keybind_y", "I"},              // Mid Punch
    DefaultValue{"keybind_left_trigger", "Y"},   // L+M+H Kick
    DefaultValue{"keybind_right_trigger", "L"},  // Heavy Kick
    DefaultValue{"keybind_left_shoulder", "H"},  // L+M+H Punch
    DefaultValue{"keybind_right_shoulder", "O"}, // Heavy Punch
    DefaultValue{"keybind_back", "Tab"},         // Select. Escape opens our menu
    DefaultValue{"keybind_start", "Return"},     // Start
    DefaultValue{"keybind_dpad_up", "Up"},
    DefaultValue{"keybind_dpad_left", "Left"},
    DefaultValue{"keybind_dpad_down", "Down"},
    DefaultValue{"keybind_dpad_right", "Right"},
    DefaultValue{"gpu_allow_invalid_fetch_constants", "true"},
    DefaultValue{"shader_load_enabled", "true"},  // for the CRT filters (video/crt_filter.h)
    DefaultValue{"clear_memory_page_state", "false"},
    DefaultValue{"occlusion_query_enable", "false"},
    DefaultValue{"readback_memexport", "false"},
    DefaultValue{"readback_memexport_fast", "false"},
    DefaultValue{"vsync", "true"},
    DefaultValue{"vsync_follows_gpu", "true"},
    DefaultValue{"execute_unclipped_draw_vs_on_cpu", "true"},
    DefaultValue{"execute_unclipped_draw_vs_on_cpu_with_scissor", "true"},
    DefaultValue{"game_data_root", "assets"},
    DefaultValue{"update_data_root", "update"},
    DefaultValue{"license_mask", "1"},
    DefaultValue{"bind_settings", "Escape"},
    // The engine's own green menu came up on the Guide button, which some controllers send for Start + Back too. That's our menu's.
    // It can't be turned off, only moved: nobody holds all of these at once. The keyboard still has it on Insert.
    DefaultValue{"ui_mode_button", "Guide+Start+Back+DPadUp+DPadDown+DPadLeft+DPadRight+LThumb+RThumb"},
    DefaultValue{"mnk_mode", "true"},
    DefaultValue{"mnk_capture_mouse", "false"},
};

// cvars persisted to the friendly settings.toml by the Basic section.
// gpu_backend/vulkan_device get custom rows (dynamic dropdowns) rather than
// the generic DrawCvarWidget path, but are still listed here so the generic
// Reset-All / restart-tracking loops cover them; GetFlagInfo/ResetToDefault
// etc. no-op harmlessly for "vulkan_device" on a build without Vulkan.
constexpr std::array<const char*, 25> kBasicCvarNames = {
    "fullscreen",    "resolution",  "resolution_scale",  "user_name",     "user_language", "gpu_backend",
    "vulkan_device", "gpu_plugin",  "audio_mute",    "audio_volume",
    "swap_post_effect", "present_effect", "vulkan_allow_present_mode_immediate", "mnk_mode",
    "show_game_fps", "button_icons", "show_online_ping", "online_friends",
    "online_friends_only", "draw_filter", "crt_filter", "crt_strength", "screen_curve", "fullscreen_in_front",
    "title_screen"};


// audio_volume is stored (and applied to samples by the SDL audio driver) as
// linear amplitude, but human loudness perception is roughly logarithmic --
// a linear slider (amplitude == percent/100) would spend most of its travel
// on barely-perceptible changes near the top end and cram all the audible
// range into the last few percent at the bottom. Map the displayed 0-100%
// through a dB curve instead: -40dB at 0% (quiet enough to treat as silence
// below) up to 0dB (full amplitude) at 100%, evenly spaced in dB rather than
// in amplitude.
// The conversions themselves are declared in settings.h and defined below,
// outside this anonymous namespace, so a future native options screen can
// share them.
constexpr double kMinVolumeDb = -40.0;

// XLanguage IDs per the Xbox 360 kernel's user_language cvar; note 10 is
// intentionally absent (not a valid XLanguage).
constexpr std::array kLanguageOptions = {
    LanguageOption{"1", "English"},
    LanguageOption{"2", "Japanese"},
    LanguageOption{"3", "German"},
    LanguageOption{"4", "French"},
    LanguageOption{"5", "Spanish"},
    LanguageOption{"6", "Italian"},
};

// Extra entries appended by mods via the "settings.language_option" event
// (see RegisterLanguageOptionsListener). Owns its own strings, since the
// event's payload.bytes is only valid for the duration of Publish().
struct ModLanguageOption {
  std::string id;
  std::string label;
};
std::vector<ModLanguageOption> g_mod_language_options;

// Extra native-options string translations mods register via the
// "settings.native_string" event (see RegisterNativeStringListener in
// settings.h). Keyed by "<XLanguage id>:<key>"; owns its own UTF-16
// storage, since the event's payload.bytes is only valid for the duration
// of Publish().
std::unordered_map<std::string, std::u16string> g_native_string_translations;

// Decodes UTF-8 to UTF-16 (BMP code points as a single unit, astral ones as
// a surrogate pair). Mod-published label text is expected to be valid
// UTF-8; an invalid lead byte is skipped rather than corrupting the rest of
// the string.
std::u16string Utf8ToUtf16(std::string_view s) {
  std::u16string out;
  out.reserve(s.size());
  size_t i = 0;
  while (i < s.size()) {
    const auto byte_at = [&](size_t offset) {
      return static_cast<unsigned char>(s[i + offset]);
    };
    const unsigned char c0 = byte_at(0);
    uint32_t cp;
    size_t len;
    if (c0 < 0x80) {
      cp = c0;
      len = 1;
    } else if ((c0 & 0xE0) == 0xC0 && i + 1 < s.size()) {
      cp = ((c0 & 0x1Fu) << 6) | (byte_at(1) & 0x3Fu);
      len = 2;
    } else if ((c0 & 0xF0) == 0xE0 && i + 2 < s.size()) {
      cp = ((c0 & 0x0Fu) << 12) | ((byte_at(1) & 0x3Fu) << 6) | (byte_at(2) & 0x3Fu);
      len = 3;
    } else if ((c0 & 0xF8) == 0xF0 && i + 3 < s.size()) {
      cp = ((c0 & 0x07u) << 18) | ((byte_at(1) & 0x3Fu) << 12) | ((byte_at(2) & 0x3Fu) << 6) |
           (byte_at(3) & 0x3Fu);
      len = 4;
    } else {
      ++i;
      continue;
    }
    if (cp <= 0xFFFF) {
      out.push_back(static_cast<char16_t>(cp));
    } else if (cp <= 0x10FFFF) {
      cp -= 0x10000;
      out.push_back(static_cast<char16_t>(0xD800 + (cp >> 10)));
      out.push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FFu)));
    }
    i += len;
  }
  return out;
}

bool IsKnownLanguageId(std::string_view id) {
  for (const auto& opt : kLanguageOptions) {
    if (id == opt.id)
      return true;
  }
  for (const auto& opt : g_mod_language_options) {
    if (id == opt.id)
      return true;
  }
  return false;
}

// cvars rendered generically in the collapsed Advanced section, persisted to
// the user-friendly settings.toml (see SaveAdvanced).
constexpr std::array<const char*, 8> kAdvancedCvarNames = {
    "post_process_shader_enabled",
    "post_process_shader_path",
    // Registered by the xenos GPU plugin DLL, i.e. later than this file's
    // SetDefaultValue calls run -- that's fine, defaults for not-yet-
    // registered cvars are queued by the SDK and applied on registration.
    "gpu_allow_invalid_fetch_constants",
    "clear_memory_page_state",
    "shader_dump_enabled",
    "texture_dump_enabled",
    "texture_dump_format",
    "texture_dump_skip_sizes",
};

std::vector<std::string> BasicCvarNames() {
  return std::vector<std::string>(kBasicCvarNames.begin(), kBasicCvarNames.end());
}

// Populated once by PrewarmSettingsDialogCaches(); every CuratedSettingsDialog
// instance reads from these rather than re-running the underlying (expensive)
// enumeration itself.
std::vector<std::string> g_gpu_plugin_names;
#if REX_HAS_VULKAN
std::vector<rex::ui::vulkan::DeviceInfo> g_vulkan_devices;
#endif

// The keyboard's keys, as the game uses the buttons to begin with.
struct KeyRow {
  const char* cvar;
  const char* button;
  const char* move;
};
constexpr KeyRow kKeyRows[] = {
    {"keybind_dpad_up", "Up", "Jump"},
    {"keybind_dpad_down", "Down", "Crouch"},
    {"keybind_dpad_left", "Left", ""},
    {"keybind_dpad_right", "Right", ""},
    {"keybind_x", "X", "Low Punch"},
    {"keybind_y", "Y", "Mid Punch"},
    {"keybind_right_shoulder", "RB", "Heavy Punch"},
    {"keybind_a", "A", "Low Kick"},
    {"keybind_b", "B", "Mid Kick"},
    {"keybind_right_trigger", "RT", "Heavy Kick"},
    {"keybind_left_shoulder", "LB", "All punches"},
    {"keybind_left_trigger", "LT", "All kicks"},
    {"keybind_start", "Start", ""},
    {"keybind_back", "Back", ""},
};

// The controller's buttons, and what the game does with them to begin with.
struct ButtonRow {
  menu::PadButton button;
  const char* name;
  const char* move;
};
constexpr ButtonRow kButtonRows[] = {
    {menu::kButtonX, "X", "Low Punch"},
    {menu::kButtonY, "Y", "Mid Punch"},
    {menu::kButtonRb, "RB", "Heavy Punch"},
    {menu::kButtonA, "A", "Low Kick"},
    {menu::kButtonB, "B", "Mid Kick"},
    {menu::kButtonRt, "RT", "Heavy Kick"},
    {menu::kButtonLb, "LB", "All punches"},
    {menu::kButtonLt, "LT", "All kicks"},
    {menu::kButtonStart, "Start", ""},
    {menu::kButtonBack, "Back", ""},
    {menu::kButtonUp, "Up", "Jump"},
    {menu::kButtonDown, "Down", "Crouch"},
    {menu::kButtonLeft, "Left", ""},
    {menu::kButtonRight, "Right", ""},
    {menu::kButtonLs, "L-stick click", ""},
    {menu::kButtonRs, "R-stick click", ""},
};
static_assert(std::size(kButtonRows) == menu::kPadButtons);

struct HotkeyRow {
  const char* cvar;
  const char* key;  // to begin with
  const char* what;
};
constexpr HotkeyRow kHotkeyRows[] = {
    {"bind_settings", "Escape", "Open or close this menu"},
    {"bind_menu_f4", "F4", "The same, second key"},
    {"bind_debug_overlay", "F3", "Speed and frame times"},
    {"bind_mod_manager", "F1", "Mods"},
    {"bind_console", "Backtick", "Log, for finding faults"},
};

class CuratedSettingsDialog : public rex::ui::ImGuiDialog, public rex::ui::WindowInputListener {
 public:
  CuratedSettingsDialog(rex::ui::ImGuiDrawer* drawer, rex::ui::Window* window,
                        std::filesystem::path user_settings_path,
                        std::filesystem::path app_config_path,
                        rex::input::InputSystem* input_system,
                        const rex::system::AchievementManager* achievements)
      : rex::ui::ImGuiDialog(drawer),
        window_(window),
        user_settings_path_(std::move(user_settings_path)),
        app_config_path_(std::move(app_config_path)),
        input_system_(input_system),
        achievements_(achievements) {
    menu::TheGate().SetOpen(true);
    if (const auto page = menu::TakePage()) open_at_ = static_cast<int>(*page);
    else if (online::Friends().invite) open_at_ = static_cast<int>(menu::MenuPage::kOnline);
    if (window_) window_->AddInputListener(this, kInputOrder);
    // The controller stays readable here with the mouse over the menu, or the window's own input shut off.
    if (input_system_) input_system_->SetForceActive(true);
    ImGuiIO& io = GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    gpu_plugin_names_ = g_gpu_plugin_names;
#if REX_HAS_VULKAN
    vulkan_devices_ = g_vulkan_devices;
#endif
  }
  ~CuratedSettingsDialog() override {
    if (unsaved_) SavePads();
    ImGuiIO& io = GetIO();
    for (const ImGuiKey key : {ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadDpadLeft,
                               ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadFaceDown, ImGuiKey_GamepadFaceRight})
      io.AddKeyEvent(key, false);
    io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
    if (input_system_) input_system_->SetForceActive(false);
    if (window_) window_->RemoveInputListener(this);
    menu::TheGate().SetOpen(false);
  }

 protected:
  void OnDraw(ImGuiIO& io) override {
    // 1 on a 1080-line window. The game's own font, as our other menus have.
    scale_ = std::clamp(io.DisplaySize.y / 1080.0f, 0.6f, 2.5f);
    const lobby::Fonts& fonts = lobby::MenuFonts();
    ImFont* const font = scale_ > 1.3f && fonts.large ? fonts.large : fonts.normal;
    if (font) ImGui::PushFont(font, Px(23.0f));
    const int colours = PushLook();

    const menu::PadMoves moves = ReadPad(io);
    const float width = std::min(Px(860.0f), io.DisplaySize.x), height = std::min(Px(860.0f), io.DisplaySize.y * 0.92f);
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x / 2, io.DisplaySize.y / 2), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::Begin("ULTRA STREET FIGHTER 3 THIRD STRIKE ONLINE (FAN PROJECT)###rex_settings", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize)) {
      DrawTop();
      const float below = ImGui::GetFrameHeightWithSpacing() + Px(14.0f);
      if (ImGui::BeginTabBar("##tabs")) {
        int next = std::exchange(open_at_, -1);
        if (moves.page) next = (tab_ + moves.page + kTabs) % kTabs;
        const auto page = [&](int number, const char* name, auto&& draw) {
          const ImGuiTabItemFlags flags = next == number ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
          if (!ImGui::BeginTabItem(name, nullptr, flags)) return;
          if (next < 0) tab_ = number;
          if (ImGui::BeginChild("##page", ImVec2(0, -below), ImGuiChildFlags_NavFlattened)) {
            // From LB or RB the cursor goes on the page's first thing; it would go on the next tab otherwise.
            if (to_first_ == number && next < 0) {
              ImGui::SetKeyboardFocusHere();
              ImGui::SetNavCursorVisible(true);  // without it A does nothing
              to_first_ = -1;
            }
            draw();
          }
          ImGui::EndChild();
          ImGui::EndTabItem();
        };
        page(0, "Game", [this] { DrawGameTab(); });
        page(1, "Display", [this] { DrawDisplayTab(); });
        page(2, "Controls", [this] { DrawControlsTab(); });
        page(3, "Online", [this] { DrawOnlineTab(); });
        page(4, "Extras", [this] { DrawExtrasTab(); });
        page(5, "Achievements", [this] { DrawAchievementsTab(); });
        if (next >= 0) tab_ = to_first_ = next;
        ImGui::EndTabBar();
      }
      ImGui::Separator();
      const std::string key = rex::cvar::GetFlagByName("bind_settings");
      if (ImGui::Button((key.empty() ? "Close###close" : "Close (" + (key == "Escape" ? "Esc" : key) + ")###close").c_str())) CloseMenu();
      ImGui::SameLine();
      ImGui::TextDisabled("%s picks, %s closes, %s and %s switch pages", menu::PromptName("A").c_str(), menu::PromptName("B").c_str(),
                          menu::PromptName("LB").c_str(), menu::PromptName("RB").c_str());
      ImGui::SameLine();
      DrawQuit();
    }
    ImGui::End();

    ImGui::PopStyleColor(colours);
    ImGui::PopStyleVar(kLookVars);
    if (font) ImGui::PopFont();
    if (moves.close && !busy_) CloseMenu();
  }

  // Above the drawing's own listener (64), so the key that answers "press a key" reaches nothing else.
  void OnKeyDown(rex::ui::KeyEvent& e) override {
    if (!picking_) return;
    e.set_handled(true);
    const std::string key = rex::ui::VirtualKeyToString(e.virtual_key());
    if (e.virtual_key() == rex::ui::VirtualKey::kEscape || key.empty()) {
      if (!key.empty()) picking_ = nullptr;
      return;
    }
    // A key does one thing only: whatever had it gets the one that was here.
    const std::string before = rex::cvar::GetFlagByName(picking_);
    const auto give_up = [&](const char* other) {
      if (other != picking_ && rex::cvar::GetFlagInfo(other) && rex::cvar::GetFlagByName(other) == key)
        rex::cvar::SetFlagByName(other, before, /*persist=*/true);
    };
    for (const KeyRow& row : kKeyRows) give_up(row.cvar);
    for (const HotkeyRow& row : kHotkeyRows) give_up(row.cvar);
    rex::cvar::SetFlagByName(picking_, key, /*persist=*/true);
    picking_ = nullptr;
    SaveKeys();
  }

 private:
  static constexpr int kTabs = 6, kLookVars = 5;
  static constexpr float kLabelWidth = 250.0f, kItemWidth = 330.0f;
  static constexpr size_t kInputOrder = 65;

  float Px(float at_1080) const { return at_1080 * scale_; }

  // The colours of the game's own screens (lobby/canvas.h): black, grey letters, yellow for what's picked.
  int PushLook() const {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Px(18), Px(14)));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(Px(10), Px(5)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Px(10), Px(9)));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, Px(14));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    const std::pair<ImGuiCol, ImU32> look[] = {
        {ImGuiCol_Text, IM_COL32(0xDC, 0xDC, 0xDC, 255)},
        {ImGuiCol_TextDisabled, IM_COL32(0x96, 0x96, 0x96, 255)},
        {ImGuiCol_WindowBg, IM_COL32(0x0A, 0x0A, 0x0A, 242)},
        {ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0)},
        {ImGuiCol_PopupBg, IM_COL32(0x12, 0x12, 0x12, 250)},
        {ImGuiCol_Border, IM_COL32(0x5A, 0x5A, 0x5A, 255)},
        {ImGuiCol_TitleBg, IM_COL32(0x1C, 0x1C, 0x1C, 255)},
        {ImGuiCol_TitleBgActive, IM_COL32(0x6B, 0x60, 0x00, 255)},
        {ImGuiCol_FrameBg, IM_COL32(0x2B, 0x2B, 0x2B, 255)},
        {ImGuiCol_FrameBgHovered, IM_COL32(0x3D, 0x3D, 0x3D, 255)},
        {ImGuiCol_FrameBgActive, IM_COL32(0x4A, 0x4A, 0x4A, 255)},
        {ImGuiCol_Button, IM_COL32(0x4A, 0x42, 0x00, 255)},
        {ImGuiCol_ButtonHovered, IM_COL32(0x6E, 0x63, 0x00, 255)},
        {ImGuiCol_ButtonActive, IM_COL32(0x8E, 0x80, 0x00, 255)},
        {ImGuiCol_Header, IM_COL32(0x32, 0x2D, 0x00, 255)},
        {ImGuiCol_HeaderHovered, IM_COL32(0x6E, 0x63, 0x00, 255)},
        {ImGuiCol_HeaderActive, IM_COL32(0x8E, 0x80, 0x00, 255)},
        {ImGuiCol_Tab, IM_COL32(0x2B, 0x2B, 0x2B, 255)},
        {ImGuiCol_TabHovered, IM_COL32(0x6E, 0x63, 0x00, 255)},
        {ImGuiCol_TabSelected, IM_COL32(0x8E, 0x80, 0x00, 255)},
        {ImGuiCol_TabSelectedOverline, IM_COL32(0xDF, 0xC8, 0x00, 255)},
        {ImGuiCol_TabDimmed, IM_COL32(0x2B, 0x2B, 0x2B, 255)},
        {ImGuiCol_TabDimmedSelected, IM_COL32(0x8E, 0x80, 0x00, 255)},
        {ImGuiCol_CheckMark, IM_COL32(0xDF, 0xC8, 0x00, 255)},
        {ImGuiCol_SliderGrab, IM_COL32(0xBF, 0xAB, 0x00, 255)},
        {ImGuiCol_SliderGrabActive, IM_COL32(0xDF, 0xC8, 0x00, 255)},
        {ImGuiCol_Separator, IM_COL32(0x6B, 0x60, 0x00, 255)},
        {ImGuiCol_PlotHistogram, IM_COL32(0xDF, 0xC8, 0x00, 255)},
        {ImGuiCol_NavCursor, IM_COL32(0x3D, 0xEE, 0xDB, 255)},
    };
    for (const auto& [part, colour] : look) ImGui::PushStyleColor(part, colour);
    return static_cast<int>(std::size(look));
  }

  menu::PadMoves ReadPad(ImGuiIO& io) {
    // Only while something is open on top, B means "back" there and not "close".
    ReadPickedButton();
    busy_ = io.WantTextInput || picking_ || picking_button_ >= 0 || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) || ImGui::IsAnyItemActive();
    menu::PadMoves moves;
    // The keyboard can be a controller too, so nothing is read while somebody types.
    if (input_system_ && !io.WantTextInput && !picking_ && picking_button_ < 0) {
      // Either player's. A stick that's being calibrated doesn't move the cursor.
      uint16_t buttons = 0;
      std::array<int, 2> stick{};
      for (uint32_t player = 0; player < uint32_t(menu::kPlayers); ++player) {
        rex::input::X_INPUT_STATE state{};
        if (input_system_->GetState(player, &state) != 0) continue;
        buttons |= state.gamepad.buttons;
        const int now[] = {state.gamepad.thumb_lx, state.gamepad.thumb_ly};
        for (size_t i = 0; i < 2; ++i)
          if (!calibration_ && std::abs(now[i]) > std::abs(stick[i])) stick[i] = now[i];
      }
      moves = pad_.Read(buttons, static_cast<int16_t>(stick[0]), static_cast<int16_t>(stick[1]));
    }
    io.AddKeyEvent(ImGuiKey_GamepadDpadUp, moves.up);
    io.AddKeyEvent(ImGuiKey_GamepadDpadDown, moves.down);
    io.AddKeyEvent(ImGuiKey_GamepadDpadLeft, moves.left);
    io.AddKeyEvent(ImGuiKey_GamepadDpadRight, moves.right);
    io.AddKeyEvent(ImGuiKey_GamepadFaceDown, moves.pick);
    io.AddKeyEvent(ImGuiKey_GamepadFaceRight, moves.back);
    return moves;
  }

  // This window goes away with the call, so never while it's being drawn.
  void CloseMenu() {
    if (window_) window_->app_context().CallInUIThreadDeferred([] { rex::ui::InvokeBind("bind_settings"); });
  }

  void DrawTop() {
    if (AnyPendingRestart()) {
      ImGui::AlignTextToFramePadding();
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.85f, 0.2f, 1.0f));
      ImGui::TextUnformatted("Some changes need a restart.");
      ImGui::PopStyleColor();
      ImGui::SameLine();
      if (ImGui::Button("Restart now")) {
        if (rex::platform::process::Relaunch() && window_) window_->RequestClose();
      }
    }
    DrawUpdateSection();
  }

  void DrawQuit() {
    const char* const quit = "Quit Game";
    const float size = ImGui::CalcTextSize(quit).x + 2 * ImGui::GetStyle().FramePadding.x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - size));
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(0xA0, 0x14, 0x14, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(0xC8, 0x24, 0x24, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(0x80, 0x0E, 0x0E, 255));
    if (ImGui::Button(quit)) ImGui::OpenPopup("##quit");
    ImGui::PopStyleColor(3);
    if (ImGui::BeginPopup("##quit")) {
      ImGui::TextUnformatted("Quit the game?");
      if (ImGui::Button("Yes, quit") && window_) window_->RequestClose();
      ImGui::SameLine();
      if (ImGui::Button("No")) ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
  }

  void Note(const char* text) const {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
  }

  // A setting that's on or off.
  void DrawTick(const char* name, const char* label) {
    if (!rex::cvar::GetFlagInfo(name)) return;
    bool on = rex::cvar::GetFlagByName(name) == "true";
    if (!ImGui::Checkbox(label, &on)) return;
    rex::cvar::SetFlagByName(name, on ? "true" : "false", /*persist=*/true);
    SaveBasic();
  }

  // One of a few values, side by side.
  void DrawChoice(const char* name, const char* label, std::span<const std::pair<const char*, const char*>> choices) {
    const auto* entry = rex::cvar::GetFlagInfo(name);
    if (!entry) return;
    const auto& allowed = entry->constraints.allowed_values;
    const std::string current = entry->getter();
    ImGui::PushID(name);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(Px(kLabelWidth));
    bool first = true;
    for (const auto& [value, words] : choices) {
      if (!allowed.empty() && std::find(allowed.begin(), allowed.end(), value) == allowed.end()) continue;
      if (!first) ImGui::SameLine();
      first = false;
      if (ImGui::RadioButton(words, current == value)) {
        rex::cvar::SetFlagByName(name, value, /*persist=*/true);
        SaveBasic();
      }
    }
    ImGui::PopID();
  }

  // The pictures are a mod, which the engine loads as the game starts. menu/hd_pictures.h makes them.
  void DrawHdTick() {
    using rex::system::ModState;
    constexpr const char* kId = "hd-menus";
    if (!hd_menus_) {  // looked up once for each time the menu opens, and when they're done
      const menu::HdState state = menu::HdPicturesState();
      hd_menus_ = HdMenus{.found = state.kind, .words = menu::HdStateWords(state)};
      for (const auto& mod : ModState::LoadReconciled(ModState::ResolveModsRoot()))
        if (mod.id == kId) hd_menus_->on = mod.enabled;
    }
    if (hd_menus_->found == menu::HdPictures::kNone) return;
    if (!ImGui::Checkbox("Use them (after a restart)##hd", &hd_menus_->on)) return;
    const auto mods = ModState::ResolveModsRoot();
    auto list = ModState::LoadReconciled(mods);
    for (auto& mod : list)
      if (mod.id == kId) mod.enabled = hd_menus_->on;
    ModState::Save(mods, list);
  }

  void DrawDlc() {
    using menu::DlcResult;
    using menu::DlcWork;
    const DlcWork work = menu::DlcProgress();
    if (dlc_round_ != work.round) {  // looked up once for each time the menu opens, and after installing
      dlc_round_ = work.round;
      dlc_ = menu::InstalledDlc(user_settings_path_.parent_path());
      music_ = menu::MusicReady();
    }
    ImGui::SeparatorText("DLC");
    if (dlc_.empty()) {
      ImGui::TextWrapped("None installed yet. Add the colour, match and music packs that you own from their files on this PC.");
    } else {
      std::string all;
      for (const std::string& title : dlc_) all += (all.empty() ? "Installed: " : ", ") + title;
      ImGui::TextWrapped("%s", all.c_str());
    }
    const bool busy = work.state != DlcWork::kNothing && work.state != DlcWork::kDone;
    ImGui::BeginDisabled(busy);
    if (ImGui::Button("Add from my Downloads folder")) menu::InstallDlcFromDownloads();
    ImGui::SameLine();
    if (ImGui::Button("Pick a folder...")) menu::InstallDlcFromPickedFolder();
    ImGui::EndDisabled();
    if (work.stage) return;  // that's shown further down
    if (work.state == DlcWork::kPicking) ImGui::TextUnformatted("Pick the folder in the window that opened.");
    if (work.state == DlcWork::kLooking) ImGui::TextUnformatted("Looking for DLC...");
    if (work.state == DlcWork::kInstalling && work.total) {
      const std::string words = std::to_string(work.done) + " of " + std::to_string(work.total);
      ImGui::ProgressBar(float(work.done) / float(work.total), ImVec2(-FLT_MIN, 0), words.c_str());
    }
    if (work.state != DlcWork::kDone) return;
    if (!work.problem.empty()) ImGui::TextWrapped("%s", work.problem.c_str());
    int installed = 0, there = 0;
    for (const DlcResult& one : work.results) {
      installed += one.kind == DlcResult::kInstalled;
      there += one.kind == DlcResult::kThere;
      if (one.kind == DlcResult::kFailed) ImGui::TextWrapped("%s couldn't be added: %s.", one.title.c_str(), one.why.c_str());
    }
    if (installed) {
      ImGui::Text("%d added. They work after a restart.", installed);
      if (ImGui::Button("Restart now##dlc") && rex::platform::process::Relaunch() && window_) window_->RequestClose();
    } else if (there) {
      ImGui::TextUnformatted(there == 1 ? "You have that one already." : "You have all of those already.");
    }
  }

  // The stages of the first two games: menu/old_stages.h. They're picked in the game itself, on its STAGE SELECT page; here they're only made.
  void DrawOldStages() {
    using menu::DlcWork;
    const DlcWork work = menu::DlcProgress();
    const bool busy = work.state != DlcWork::kNothing && work.state != DlcWork::kDone;
    const size_t here = menu::OldStagesHere(), all = menu::OldStagesThere();
    ImGui::SeparatorText("Old stages");
    if (here) {
      ImGui::TextWrapped("%zu stages of New Generation and 2nd Impact are ready. Pick one on the STAGE SELECT page of a match, after the game's own.", here);
    } else {
      ImGui::TextWrapped("The stages of New Generation and 2nd Impact, for the STAGE SELECT page of a match.");
    }
    if (here && here < all) ImGui::TextWrapped("%zu are missing. Press Make them again to get them all.", all - here);
    if (here && menu::OldStagesStill()) ImGui::TextWrapped("There's more to the stages now (they move, some change between rounds, and a railing or a post can be in front of the fighters), but yours were made before that. Press Make them again and pick the same folder.");
    ImGui::BeginDisabled(busy);
    if (ImGui::Button(here ? "Make them again..." : "Make them from my disc...")) menu::MakeStagesFromPickedFolder();  // and the old songs, below
    ImGui::EndDisabled();
    const bool stages_now = work.stage && !work.songs;
    if (stages_now && work.state == DlcWork::kPicking) ImGui::TextUnformatted("Pick the folder in the window that opened.");
    if (stages_now && work.state == DlcWork::kLooking) ImGui::TextUnformatted("Looking for the disc...");
    if (stages_now && work.state == DlcWork::kInstalling && work.total) {
      const std::string words = std::to_string(work.done) + " of " + std::to_string(work.total);
      ImGui::ProgressBar(float(work.done) / float(work.total), ImVec2(-FLT_MIN, 0), words.c_str());
    }
    if (stages_now && work.state == DlcWork::kDone) {
      if (work.problem.empty()) ImGui::TextUnformatted("Done. No restart needed.");
      else ImGui::TextWrapped("%s", work.problem.c_str());
    }
    if (here) Note("Online: player matches only, and only the stages that both of you have. If you make them while online, open or join the match again. A match with every switch normal and New Moves off counts as ranked, so it has none.");
    else Note("You need your own Street Fighter III: Double Impact disc for the Dreamcast as files. Unzip it first, then pick its folder.");
  }

  // The songs of the first two games that the music packs don't have: menu/old_music.h. Made with the stages, or by themselves here. They're picked
  // in the game's own Music menu.
  void DrawOldSongs() {
    using menu::DlcWork;
    const DlcWork work = menu::DlcProgress();
    const bool busy = work.state != DlcWork::kNothing && work.state != DlcWork::kDone;
    const bool songs_now = work.stage && work.songs;
    const size_t here = menu::OldSongsHere();
    ImGui::SeparatorText("Old songs");
    if (here) {
      ImGui::TextWrapped("%zu songs of New Generation and 2nd Impact that the music packs don't have are made: endings, staff rolls, jingles. Pick them in Content > Music, like any song.", here);
    } else {
      ImGui::TextWrapped("The songs of New Generation and 2nd Impact that the music packs don't have: endings, staff rolls, jingles. From the same disc as the old stages, and made with them. They take about 210 MB on the disk.");
    }
    ImGui::BeginDisabled(busy);
    if (ImGui::Button(here ? "Make the songs again..." : "Make only the songs...")) menu::MakeSongsFromPickedFolder();
    if (here) {
      ImGui::SameLine();
      if (ImGui::Button("Delete the songs")) ImGui::OpenPopup("Delete the old songs?");
    }
    ImGui::EndDisabled();
    if (ImGui::BeginPopupModal("Delete the old songs?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
      ImGui::TextUnformatted("The songs made from your disc are deleted. You can make them again at any time.");
      if (ImGui::Button("Delete them")) {
        menu::RemoveOldSongs();
        ImGui::CloseCurrentPopup();
      }
      ImGui::SameLine();
      if (ImGui::Button("Keep them")) ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
    if (songs_now && work.state == DlcWork::kPicking) ImGui::TextUnformatted("Pick the folder in the window that opened.");
    if (songs_now && work.state == DlcWork::kLooking) ImGui::TextUnformatted("Looking...");
    if (songs_now && work.state == DlcWork::kInstalling && work.total) {
      const std::string words = std::to_string(work.done) + " of " + std::to_string(work.total) + " songs";
      ImGui::ProgressBar(float(work.done) / float(work.total), ImVec2(Px(300), 0), words.c_str());
      ImGui::SameLine();
      if (ImGui::Button("Stop##songs")) menu::StopMakingSongs();
    }
    if (work.stage && work.state == DlcWork::kDone && !work.songs_problem.empty()) ImGui::TextWrapped("%s", work.songs_problem.c_str());
    if (menu::OldSongsChanged() && !busy) {
      ImGui::TextUnformatted(here ? "Done. The Music menu has them after a restart." : "They are deleted when the game starts again.");
      if (ImGui::Button("Restart now##songs") && rex::platform::process::Relaunch() && window_) window_->RequestClose();
    }
  }

  // All of it at once. One stage at a time is in the game's own menu, under Content.
  void DrawMusic() {
    if (music_.empty()) return;
    ImGui::SeparatorText("Music");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("All songs");
    ImGui::SameLine(Px(kLabelWidth));
    const int used = menu::MusicForAll();
    constexpr const char* kSets[] = {"As in the game's options", "New Generation", "2nd Impact", "3rd Strike arcade", "3rd Strike arranged", "Online Edition"};
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##music", used < 0 ? "Mixed" : kSets[used])) {
      const auto pick = [&](int set) {
        if (used < 0) music_asked_ = set;  // the player has chosen songs for some stages: not all gone by one click
        else menu::UseMusicForAll(set);
      };
      if (ImGui::Selectable(kSets[0], used == 0)) pick(0);
      for (const int set : music_)
        if (ImGui::Selectable(kSets[set], used == set)) pick(set);
      ImGui::EndCombo();
    }
    if (music_asked_ >= 0) {
      ImGui::TextWrapped("%s for all stages? The songs that you chose for single stages go.", kSets[music_asked_]);
      if (ImGui::Button("Yes, for all")) menu::UseMusicForAll(std::exchange(music_asked_, -1));
      ImGui::SameLine();
      if (ImGui::Button("No")) music_asked_ = -1;
    }
    Note("It changes at once. A stage that the set has no song for keeps its own. To listen, or for one stage at a time: Content > Music on the main menu.");
  }

  void DrawExtrasTab() {
    DrawDlc();
    DrawMusic();
    DrawOldStages();
    DrawOldSongs();
    DrawTitle();
    DrawHd();
  }

  // The game's files are changed as it starts (menu/title_name.h), so this counts from the next start.
  void DrawTitle() {
    ImGui::SeparatorText("Title screen");
    static constexpr std::pair<const char*, const char*> kTitles[] = {{"new", "New name"}, {"original", "The original"}};
    DrawChoice("title_screen", "Title screen", kTitles);
    Note("ULTRA over the game's logo and ONLINE under it, or the title screen as the game came. Shown at the next start.");
  }

  void DrawHd() {
    using menu::HdProgress;
    ImGui::SeparatorText("HD pictures");
    ImGui::TextWrapped("Sharp pictures for the menus, character select and the fight screen.");
    ImGui::Spacing();
    const HdProgress progress = menu::HdPicturesProgress();
    if (progress.state != hd_state_) hd_menus_.reset();
    hd_state_ = progress.state;
    DrawHdTick();
    const auto found = hd_menus_->found;
    // What the engine did with them since the game started: the way to see at once why none show (video/large_pictures.h)
    if (const std::string shown = menu::HdShownLine(); !shown.empty()) ImGui::TextDisabled("In this session: %s.", shown.c_str());

    if (progress.state == HdProgress::kBusy) {
      ImGui::TextWrapped("%s", progress.text.c_str());
      const float part = progress.part >= 0 ? progress.part : progress.total > 0 ? float(progress.done) / float(progress.total) : 0.0f;
      const std::string words = progress.total > 0 ? std::to_string(progress.done) + " of " + std::to_string(progress.total) + " finished" : "...";
      ImGui::ProgressBar(part, ImVec2(-FLT_MIN, 0), words.c_str());
      hd_removed_ |= progress.removing;
      if (progress.removing) return;
      if (progress.silent > 120)
        ImGui::TextWrapped("No news from it for %d minutes. If that goes on, press Stop and then Go on: finished pictures are kept.", progress.silent / 60);
      if (ImGui::Button("Stop")) menu::StopHdPictures();
      ImGui::SameLine();
      DrawHdReport();
      Note("You can close this menu and play on; the game may be slower meanwhile. On a laptop, plug it in. Each finished picture is kept: if you stop it "
           "or close the game, it goes on from there next time. The finished ones show after a restart.");
      return;
    }
    if (progress.state == HdProgress::kDone) {
      ImGui::TextUnformatted("Done. They show after a restart.");
      if (ImGui::Button("Restart now##hd") && rex::platform::process::Relaunch() && window_) window_->RequestClose();
      return;
    }
    if (hd_removed_ && found == menu::HdPictures::kNone && progress.state == HdProgress::kNothing) {
      ImGui::TextUnformatted("Deleted. The game's own pictures show after a restart.");
      if (ImGui::Button("Restart now##hd") && rex::platform::process::Relaunch() && window_) window_->RequestClose();
      ImGui::SameLine();
    }
    if (progress.state == HdProgress::kNoPython) {
      ImGui::TextWrapped("This needs Python, which is free. The button installs it for you, with Windows' own installer, and accepts its licence. "
                         "Or get it from python.org, the 64-bit one, and then try again.");
      if (ImGui::Button("Install Python")) menu::InstallPython();
      ImGui::SameLine();
      if (ImGui::Button("Open python.org")) menu::OpenPythonPage();
      ImGui::SameLine();
      DrawHdReport();
    }
    if (progress.state == HdProgress::kFailed) {
      ImGui::TextWrapped("%s", progress.text.c_str());
      if (progress.help == "python") {
        if (ImGui::Button("Open python.org")) menu::OpenPythonPage();
        ImGui::SameLine();
      }
      if (progress.help == "upscaler") {
        if (ImGui::Button("Download with browser")) menu::OpenUpscalerPage();
        ImGui::SameLine();
      }
      DrawHdReport();
    }
    if (found == menu::HdPictures::kReady && progress.state == HdProgress::kNothing) {
      ImGui::TextDisabled("Ready, and up to date.");
      DrawHdReport();
      DrawHdWay();
      Note("This counts for the next time that they're made. To have all of them made again that way, such as in Best, "
           "press Delete HD pictures and start again.");
      DrawHdRemove();
      return;
    }
    // With numbers: "some are finished" was also said of a folder with none in it, and then a restart showed nothing.
    if (found == menu::HdPictures::kOld)
      ImGui::TextWrapped("%s%s", hd_menus_->words.c_str(), menu::OldPicturesLeftOut() ? " Until they're updated the game shows its own ones." : "");
    if (found == menu::HdPictures::kSome) ImGui::TextWrapped("%s Go on makes them.", hd_menus_->words.c_str());
    if (found != menu::HdPictures::kNone && !hd_menus_->on) Note("They're switched off above. Go on switches them on again.");
    if (menu::HdGaveUp() && progress.state == HdProgress::kNothing) {
      ImGui::TextWrapped("It didn't start by itself this time: the last three starts of the game brought no new picture. Go on tries again. "
                         "If it never gets on, press Copy report and send it.");
      DrawHdReport();
    }
    DrawHdWay();
    if (found == menu::HdPictures::kSome) Note("This counts for the pictures that are still to be made.");
    if (ImGui::Button(found == menu::HdPictures::kNone ? "Download and make them" : "Go on")) menu::StartHdPictures();
    if (found == menu::HdPictures::kNone)
      Note("Downloads a free AI tool (45 MB) and makes the pictures from your own game files with your graphics card. It needs about 5 GB. "
           "Automatic tries your card first and takes the quick way if the best one would need over 45 minutes. Best can take hours on a laptop.");
    if (found != menu::HdPictures::kNone || progress.state == HdProgress::kFailed) DrawHdRemove();
  }

  void DrawHdWay() {
    constexpr std::pair<const char*, const char*> kWays[] = {{"auto", "Automatic"}, {"quick", "Quick"}, {"best", "Best"}};
    DrawChoice("hd_pictures_way", "How", kWays);
  }

  // For a friend who can help. Nothing in it says who the player is.
  void DrawHdReport() {
    if (ImGui::Button("Copy report")) {
      ImGui::SetClipboardText(menu::HdReport().c_str());
      hd_copied_ = ImGui::GetTime();
    }
    if (ImGui::GetTime() - hd_copied_ > 6) return;
    ImGui::SameLine();
    ImGui::TextUnformatted("Copied. Paste it in a message.");
  }

  // Both ask first, as making them again takes a while.
  void DrawHdRemove() {
    if (!hd_asks_) {
      if (ImGui::Button("Delete HD pictures and start again...")) hd_asks_ = 1;
      ImGui::SameLine();
      if (ImGui::Button("Delete them...")) hd_asks_ = 2;
      if (hd_asks_) hd_files_ = menu::HdFilesHere();
      return;
    }
    const bool again = hd_asks_ == 1;
    ImGui::TextWrapped("This deletes %zu HD pictures and the AI tool that made them: %zu files, %.1f GB. It can't be undone.%s "
                       "The game, your saves, colours and settings stay as they are, and so does everything that our tool didn't make.",
                       hd_files_.pictures, hd_files_.files.size(), double(hd_files_.bytes) / 1e9,
                       again ? " Then it downloads the tool and makes all of them from the start, which needs the internet and can take an hour." : "");
    if (ImGui::Button(again ? "Yes, delete and start again" : "Yes, delete them")) {
      menu::RemoveHdPictures(again);
      hd_asks_ = 0;
    }
    ImGui::SameLine();
    if (ImGui::Button("No, keep them")) hd_asks_ = 0;
  }

  // The same settings as DRAW FILTER, CRT FILTER and CURVED SCREEN on the game's own options screen
  void DrawFilter() {
    if (!rex::cvar::GetFlagInfo("crt_filter")) return;
    const size_t draw = video::DrawRow();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Draw filter");
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##draw", video::kDrawFilters[draw].words)) {
      for (size_t i = 0; i < video::kDrawFilters.size(); ++i)
        if (ImGui::Selectable(video::kDrawFilters[i].words, i == draw)) video::PickDraw(i);
      ImGui::EndCombo();
    }
    const size_t row = video::RowOf(rex::cvar::GetFlagByName("crt_filter"));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("CRT filter");
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(-FLT_MIN);  // long names
    if (ImGui::BeginCombo("##crt", video::kFilters[row].words)) {
      for (size_t i = 0; i < video::kFilters.size(); ++i)
        if (ImGui::Selectable(video::kFilters[i].words, i == row)) video::Pick(i);
      ImGui::EndCombo();
    }
    const size_t curve = video::CurveRowOf(rex::cvar::GetFlagByName("screen_curve"));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Curved screen");
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##curve", video::kCurves[curve].words)) {
      for (size_t i = 0; i < video::kCurves.size(); ++i)
        if (ImGui::Selectable(video::kCurves[i].words, i == curve)) video::PickCurve(i);
      ImGui::EndCombo();
    }
    if ((row || video::kDrawFilters[draw].shader || curve > 1) && video::NeedsVulkan())
      ImGui::TextWrapped("On this graphics chip the filters need Vulkan. Pick it below, under Graphics card and testing, and restart.");
    if (!row) return Note("They show in fights, at once, and can all be on at the same time.");
    int strength = std::atoi(rex::cvar::GetFlagByName("crt_strength").c_str());
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("CRT strength");
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(Px(kItemWidth));
    if (ImGui::SliderInt("##crt_strength", &strength, 0, 100, "%d%%")) {
      rex::cvar::SetFlagByName("crt_strength", std::to_string(strength), /*persist=*/true);
      SaveBasic();
    }
    Note("They show in fights, at once, and can all be on at the same time. It looks best full screen with the 4K drawing size. Smooth edges goes off with it, after a restart.");
  }

  void DrawFolder(const char* label, const std::filesystem::path& folder) {
    ImGui::PushID(label);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(Px(kLabelWidth));
    if (ImGui::Button("Open folder")) rex::platform::process::OpenFolder(folder);
    ImGui::PopID();
  }

  void DrawGameTab() {
    ImGui::SeparatorText("Language");
    DrawLanguageRow();

    ImGui::SeparatorText("Sound");
    DrawAudioVolumeRow();
    DrawTick("audio_mute", "Mute all sound");

    ImGui::SeparatorText("Folders");
    DrawFolder("Game files", rex::cvar::GetFlagByName("game_data_root"));
    DrawFolder("Saves and settings", user_settings_path_.parent_path());
    DrawFolder("Logs", rex::filesystem::GetExecutableFolder() / "logs");
  }

  void DrawDisplayTab() {
    ImGui::SeparatorText("Window");
    DrawWindowRows();

    ImGui::SeparatorText("Picture");
    // The game draws for 1280x720 whatever the window's size. This makes the graphics card draw it all in more detail.
    static constexpr std::pair<const char*, const char*> kDrawing[] = {{"1", "Normal (720p)"}, {"2", "1440p"}, {"3", "4K"}};
    DrawChoice("resolution_scale", "Drawing size", kDrawing);
    Note("Bigger is sharper and needs a stronger graphics card. If the picture has faults, go back to Normal.");
    static constexpr std::pair<const char*, const char*> kSmoothing[] = {
        {"none", "Off"}, {"fxaa", "FXAA"}, {"fxaa_extreme", "FXAA Extreme"}};
    DrawChoice("swap_post_effect", "Smooth edges", kSmoothing);
    Note("Softens text too. With a bigger drawing size, Off looks best.");
    static constexpr std::pair<const char*, const char*> kEffects[] = {
        {"bilinear", "Normal"}, {"cas", "Sharper"}, {"fsr", "FSR"}};
    if (const auto* effect = rex::cvar::GetFlagInfo("present_effect"); effect && effect->constraints.allowed_values.size() > 1)
      DrawChoice("present_effect", "Fit to the screen", kEffects);
    static constexpr std::pair<const char*, const char*> kTearing[] = {{"false", "On"}, {"true", "Off"}};
    if (rex::cvar::GetFlagByName("gpu_backend") != "d3d12") {
      DrawChoice("vulkan_allow_present_mode_immediate", "VSync", kTearing);
      Note("Stops the picture tearing, and can add a little input lag.");
    }
    DrawTick("show_game_fps", "Show FPS over the game");

    if (rex::cvar::GetFlagInfo("crt_filter")) {
      ImGui::SeparatorText("Old screen look");
      DrawFilter();
    }

    ImGui::Spacing();
    if (ImGui::CollapsingHeader("Graphics card and testing")) DrawAdvanced();
  }

  void DrawKeyRow(const char* name, const char* button, const char* move) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(button);
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", move);
    ImGui::TableNextColumn();
    DrawKeyButton(name);
  }

  void DrawKeyButton(const char* name) {
    ImGui::PushID(name);
    const bool picking = picking_ == name;
    const std::string key = picking ? "Press a key..." : rex::cvar::GetFlagByName(name);
    if (ImGui::Button(((key.empty() ? "(none)" : key) + "###key").c_str(), ImVec2(-FLT_MIN, 0))) picking_ = picking ? nullptr : name;
    ImGui::PopID();
  }

  // --- Controls ---

  static const char* ButtonLabel(int button) {
    for (const ButtonRow& row : kButtonRows)
      if (row.button == button) return menu::ButtonName(row.name);
    return "";
  }

  // Player 1 and Player 2 next to each other. True: another one was picked.
  static bool PickPlayer(const char* id, int& player, bool nobody = false) {
    const int before = player;
    ImGui::PushID(id);
    for (int i = 0; i < menu::kPlayers; ++i) {
      if (i) ImGui::SameLine();
      if (ImGui::RadioButton(i ? "Player 2" : "Player 1", player == i)) player = i;
    }
    if (nobody) {
      ImGui::SameLine();
      if (ImGui::RadioButton("Off", player == menu::kNobody)) player = menu::kNobody;
    }
    ImGui::PopID();
    return player != before;
  }

  void SavePads() { rex::cvar::SaveConfigSubset(user_settings_path_, menu::PadCvars()); }
  void Change(const menu::PadSetup& setup) {
    menu::ChangeSetup(player_, setup);
    SavePads();
  }

  void DrawPads(const std::vector<menu::Connected>& pads) {
    if (pads.empty()) {
      ImGui::TextUnformatted("No controller found. Plug one in or turn it on.");
      return;
    }
    for (const menu::Connected& pad : pads) {
      ImGui::PushID(pad.place);
      ImGui::AlignTextToFramePadding();
      ImGui::Text("%d", pad.place + 1);
      ImGui::SameLine(Px(40));
      // A long name mustn't reach the players next to it.
      const ImVec2 at = ImGui::GetCursorScreenPos();
      ImGui::PushClipRect(at, ImVec2(at.x + Px(340), at.y + ImGui::GetFrameHeight()), true);
      ImGui::TextUnformatted(Plain(pad.name.empty() ? "Controller" : pad.name).c_str());
      ImGui::PopClipRect();
      ImGui::SameLine(Px(395));
      int player = pad.player;
      if (PickPlayer("##of", player, /*nobody=*/true)) {
        menu::GivePad(pad.place, player);
        SavePads();
      }
      ImGui::PopID();
    }
    if (pads.size() == 2 && ImGui::Button("Swap the two")) {
      menu::GivePad(pads[0].place, pads[1].player);
      menu::GivePad(pads[1].place, pads[0].player);
      SavePads();
    }
    Note("To play against somebody on this PC, give each of you a controller here. Player 2 joins a local match with Start.");
  }

  // A stick as it is now: grey the stick itself, yellow what the game gets. The ring is the deadzone.
  void DrawStick(const char* label, int x, int y, int to_x, int to_y, int deadzone) {
    ImGui::BeginGroup();
    ImGui::TextUnformatted(label);
    const float size = Px(150);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImVec2 middle(at.x + size / 2, at.y + size / 2);
    const float all = size * 0.44f;
    ImDrawList* const draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at, ImVec2(at.x + size, at.y + size), IM_COL32(0x1A, 0x1A, 0x1A, 255));
    draw->AddCircle(middle, all, IM_COL32(0x78, 0x78, 0x78, 255), 48, Px(1.5f));
    draw->AddLine(ImVec2(middle.x - all, middle.y), ImVec2(middle.x + all, middle.y), IM_COL32(0x3D, 0x3D, 0x3D, 255));
    draw->AddLine(ImVec2(middle.x, middle.y - all), ImVec2(middle.x, middle.y + all), IM_COL32(0x3D, 0x3D, 0x3D, 255));
    if (deadzone) draw->AddCircleFilled(middle, all * float(deadzone) / 100, IM_COL32(0x4A, 0x42, 0x00, 255), 48);
    const auto dot = [&](int across, int up, float radius, ImU32 colour) {
      draw->AddCircleFilled(ImVec2(middle.x + all * float(across) / 32767, middle.y - all * float(up) / 32767), radius, colour);
    };
    dot(x, y, Px(7), IM_COL32(0x96, 0x96, 0x96, 255));
    dot(to_x, to_y, Px(5), IM_COL32(0xDF, 0xC8, 0x00, 255));
    ImGui::Dummy(ImVec2(size, size));
    ImGui::EndGroup();
  }

  // A setting in percent. The controller moves it a step at a time.
  bool DrawPercent(const char* label, int& value, int most, const char* none) {
    ImGui::PushID(label);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(Px(kItemWidth));
    int now = value;
    const bool moved = ImGui::SliderInt("##value", &now, 0, most, now ? "%d%%" : none, ImGuiSliderFlags_AlwaysClamp);
    if (moved) value = now;
    ImGui::PopID();
    return moved;
  }

  void DrawSticks(const menu::PadState& raw) {
    menu::PadSetup setup = menu::SetupOf(player_);
    const menu::PadState now = menu::Applied(raw, setup);
    ImGui::Spacing();
    DrawStick("Left stick", raw.left_x, raw.left_y, now.left_x, now.left_y, setup.sticks[0].deadzone);
    ImGui::SameLine(0, Px(40));
    DrawStick("Right stick", raw.right_x, raw.right_y, now.right_x, now.right_y, setup.sticks[1].deadzone);

    if (calibration_) {
      calibration_->See(raw);
      const bool left = calibration_->Seen(0), right = calibration_->Seen(1);
      ImGui::Text("Roll both sticks all the way round, two or three times.  Left: %s   Right: %s", left ? "OK" : "...", right ? "OK" : "...");
      if (ImGui::Button("Done") && calibration_->Finish(setup)) Change(setup), calibration_.reset();
      ImGui::SameLine();
      if (ImGui::Button("Cancel")) calibration_.reset();
      return;
    }

    bool changed = DrawPercent("Left deadzone", setup.sticks[0].deadzone, menu::kMostDeadzone, "Off");
    changed |= DrawPercent("Right deadzone", setup.sticks[1].deadzone, menu::kMostDeadzone, "Off");
    changed |= DrawTrigger(menu::ButtonName("LT"), setup.trigger[0], raw.left_trigger);
    changed |= DrawTrigger(menu::ButtonName("RT"), setup.trigger[1], raw.right_trigger);
    if (changed) menu::ChangeSetup(player_, setup), unsaved_ = true;
    if (unsaved_ && !ImGui::IsAnyItemActive()) unsaved_ = false, SavePads();

    if (ImGui::Button("Re-centre")) {
      stick_pushed_ = !menu::Recentre(setup, raw);
      if (!stick_pushed_) Change(setup);
    }
    ImGui::SameLine();
    if (ImGui::Button("Full calibration...")) {
      calibration_.emplace(raw);
      stick_pushed_ = !calibration_->Ready();
      if (stick_pushed_) calibration_.reset();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset sticks and triggers")) {
      setup.sticks = {}, setup.trigger = {};
      stick_pushed_ = false;
      Change(setup);
    }
    Note(stick_pushed_ ? "Let go of both sticks first, then try again."
                       : "Re-centre is for a stick that drifts, full calibration for a worn one that doesn't reach the edge. A deadzone ignores small movements.");
  }

  bool DrawTrigger(const char* name, int& percent, uint8_t now) {
    const bool changed = DrawPercent((std::string(name) + " presses at").c_str(), percent, menu::kMostTrigger, "Normal");
    ImGui::SameLine();
    ImGui::ProgressBar(float(now) / 255, ImVec2(-FLT_MIN, ImGui::GetFrameHeight()), "");
    return changed;
  }

  void DrawButtons(bool there) {
    menu::PadSetup setup = menu::SetupOf(player_);
    if (ImGui::BeginTable("##buttons", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
      ImGui::TableSetupColumn("button", ImGuiTableColumnFlags_WidthFixed, Px(150));
      ImGui::TableSetupColumn("move", ImGuiTableColumnFlags_WidthFixed, Px(200));
      ImGui::TableSetupColumn("yours");
      for (const ButtonRow& row : kButtonRows) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(menu::ButtonName(row.name));
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", row.move);
        ImGui::TableNextColumn();
        ImGui::PushID(row.name);
        ImGui::BeginDisabled(!there);
        const bool picking = picking_button_ == row.button;
        const std::string text = picking ? "Press a button..." : ButtonLabel(setup.from[size_t(row.button)]);
        const bool moved = setup.from[size_t(row.button)] != row.button;
        if (moved) ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(0xDF, 0xC8, 0x00, 255));
        if (ImGui::Button((text + "###yours").c_str(), ImVec2(-FLT_MIN, 0))) {
          picking_button_ = picking ? -1 : row.button;
          just_picked_ = true;
        }
        if (moved) ImGui::PopStyleColor();
        ImGui::EndDisabled();
        ImGui::PopID();
      }
      ImGui::EndTable();
    }
    Note("Pick a row, then press the button that you want there. The two change places. Left as it is for 6 seconds, nothing changes.");
    if (ImGui::Button("Reset buttons")) {
      setup.from = menu::PadSetup{}.from;
      picking_button_ = -1;
      Change(setup);
    }
  }

  // While a button is being asked for. What was held from before, as the one that picked the row or a trigger that hangs, doesn't count
  // until it's been let go.
  void ReadPickedButton() {
    if (picking_button_ < 0 || !input_system_) return;
    const uint32_t held = menu::Held(menu::ReadRaw(*input_system_, player_));
    if (just_picked_) {
      just_picked_ = false;
      old_ = held;
      picking_since_ = ImGui::GetTime();
    }
    old_ &= held;
    const uint32_t pressed = held & ~old_;
    if (!pressed) {
      if (ImGui::GetTime() - picking_since_ > 6) picking_button_ = -1, pad_ = {};
      return;
    }
    menu::PadSetup setup = menu::SetupOf(player_);
    menu::Rebind(setup, picking_button_, std::countr_zero(pressed));
    Change(setup);
    picking_button_ = -1;
    pad_ = {};  // what was pressed does nothing else in here
  }

  void DrawHotkeys() {
    if (ImGui::BeginTable("##hotkeys", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
      ImGui::TableSetupColumn("what", ImGuiTableColumnFlags_WidthFixed, Px(360));
      ImGui::TableSetupColumn("key");
      for (const HotkeyRow& row : kHotkeyRows) {
        if (!rex::cvar::GetFlagInfo(row.cvar)) continue;
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(row.what);
        ImGui::TableNextColumn();
        DrawKeyButton(row.cvar);
      }
      ImGui::EndTable();
    }
    if (ImGui::Button("Reset hotkeys")) {
      picking_ = nullptr;
      for (const HotkeyRow& row : kHotkeyRows)
        if (rex::cvar::GetFlagInfo(row.cvar)) rex::cvar::SetFlagByName(row.cvar, row.key, /*persist=*/true);
      SaveKeys();
    }
    Note("With a controller, Start and Back together open and close this menu.");
  }

  void DrawControlsTab() {
    constexpr ImGuiTreeNodeFlags kOpen = ImGuiTreeNodeFlags_DefaultOpen;
    if (input_system_ && ImGui::CollapsingHeader("Controllers", kOpen)) {
      const auto pads = menu::ConnectedPads(*input_system_);
      DrawPads(pads);
      const bool there = std::ranges::any_of(pads, [&](const menu::Connected& pad) { return pad.player == player_; });
      ImGui::SeparatorText("Set up");
      if (PickPlayer("##set_up", player_)) picking_button_ = -1, calibration_.reset(), stick_pushed_ = false;
      menu::PadSetup setup = menu::SetupOf(player_);
      if (ImGui::Checkbox("Vibration", &setup.vibration)) Change(setup);
      bool releases = menu::ReleaseInput(player_);
      if (ImGui::Checkbox("Button release input", &releases)) menu::SetReleaseInput(player_, releases), SavePads();
      Note("ON: letting go of a button also counts as pressing it for special moves, as in the arcade. OFF: only presses count. Online a change counts from the next match on.");
      if (!there) Note(player_ ? "Player 2 has no controller. Plug a second one in, or give Player 2 one above." : "Player 1 has no controller.");
      if (ImGui::TreeNodeEx("Buttons", kOpen)) {
        DrawButtons(there);
        ImGui::TreePop();
      }
      if (ImGui::TreeNodeEx("Sticks and triggers", kOpen)) {
        DrawSticks(there ? menu::ReadRaw(*input_system_, player_) : menu::PadState{});
        ImGui::TreePop();
      }
    }

    if (ImGui::CollapsingHeader("Button icons", kOpen)) {
      static constexpr std::pair<const char*, const char*> kIcons[] = {{"xbox", "Xbox"}, {"playstation", "PlayStation"}};
      DrawChoice("button_icons", "Button icons", kIcons);
      Note("The buttons that the menus show. Only the pictures change, after a restart.");
    }

    if (ImGui::CollapsingHeader("Keyboard", kOpen)) {
      DrawTick("mnk_mode", "Play with the keyboard");
      int player = menu::KeyboardPlayer();
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted("The keyboard is");
      ImGui::SameLine();
      if (PickPlayer("##keyboard", player)) menu::GiveKeyboard(player), SavePads();
      if (ImGui::BeginTable("##keys", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
        ImGui::TableSetupColumn("button", ImGuiTableColumnFlags_WidthFixed, Px(150));
        ImGui::TableSetupColumn("move", ImGuiTableColumnFlags_WidthFixed, Px(200));
        ImGui::TableSetupColumn("key");
        for (const KeyRow& row : kKeyRows) DrawKeyRow(row.cvar, menu::ButtonName(row.button), row.move);
        ImGui::EndTable();
      }
      if (ImGui::Button("Reset keyboard")) {
        picking_ = nullptr;
        for (const KeyRow& row : kKeyRows)
          for (const auto& d : kGameDefaults)
            if (std::string_view(d.cvar) == row.cvar) rex::cvar::SetFlagByName(row.cvar, d.value, /*persist=*/true);
        SaveKeys();
      }
    }

    if (ImGui::CollapsingHeader("Hotkeys", kOpen)) DrawHotkeys();
    Note("The game has controller settings of its own too, on its main menu, under Help & Options. They come on top of these.");
  }

  void DrawOnlineTab() {
    online::DrawPlayOnline();
    if (online::Enabled() && online::FriendsPossible()) {
      DrawTick("online_friends_only", "Only friends can find my matches");
      DrawTick("online_friends", "Go online by itself");
    }
    ImGui::SeparatorText("You");
    DrawUserNameRow();
    Note("Your friend sees this name. It changes after a restart.");
    ImGui::SeparatorText("During matches");
    DrawTick("show_online_ping", "Show ping over the game");
    bool shows = colours::ShowsOther();
    if (ImGui::Checkbox("Show the other player's colours and projectiles", &shows)) colours::ShowOther(shows);
    Note("Off: they look original on your screen, and only there. It changes with the next match.");
  }

  // The game's font has only the plain marks.
  static std::string Plain(std::string text) {
    static constexpr std::pair<std::string_view, std::string_view> kMarks[] = {
        {"\u201C", "\""}, {"\u201D", "\""}, {"\u2018", "'"}, {"\u2019", "'"}, {"\u2013", "-"}, {"\u2014", "-"}, {"\u2026", "..."}};
    for (const auto& [mark, plain] : kMarks)
      for (size_t at = text.find(mark); at != text.npos; at = text.find(mark, at + plain.size())) text.replace(at, mark.size(), plain);
    return text;
  }

  void DrawAchievementsTab() {
    const auto all = achievements_ ? achievements_->ListAchievements() : std::vector<rex::system::AchievementInfo>{};
    if (all.empty()) {
      ImGui::TextDisabled("The game hasn't loaded its achievements yet.");
      return;
    }
    int unlocked = 0;
    uint32_t score = 0, most = 0;
    for (const auto& one : all) {
      most += one.gamerscore;
      if (!achievements_->IsUnlocked(one.id)) continue;
      ++unlocked;
      score += one.gamerscore;
    }
    ImGui::Text("%d / %d unlocked    %uG / %uG", unlocked, int(all.size()), score, most);
    ImGui::ProgressBar(float(unlocked) / float(all.size()), ImVec2(-FLT_MIN, Px(8)), "");
    for (const auto& one : all) {
      const bool done = achievements_->IsUnlocked(one.id);
      ImGui::PushID(static_cast<int>(one.id));
      ImGui::Separator();
      // Something to stop at, so that a controller can scroll the list.
      const ImVec2 at = ImGui::GetCursorPos();
      ImGui::Selectable("##row", false, ImGuiSelectableFlags_AllowOverlap, ImVec2(0, 2 * ImGui::GetTextLineHeightWithSpacing()));
      ImGui::SetCursorPos(at);
      ImGui::PushStyleColor(ImGuiCol_Text, done ? IM_COL32(0xDF, 0xC8, 0x00, 255) : IM_COL32(0xDC, 0xDC, 0xDC, 255));
      ImGui::Text("%s%uG   %s", done ? "DONE   " : "", one.gamerscore, Plain(one.label).c_str());
      ImGui::PopStyleColor();
      ImGui::TextDisabled("%s", Plain(done || one.unachieved_description.empty() ? one.description : one.unachieved_description).c_str());
      ImGui::PopID();
    }
  }

  void DrawAdvanced() {
    DrawGpuPluginRow();
    // Asking which backends the picked plugin has loads it, which crashes next to one that's running. So not until a
    // changed plugin has been started.
    if (!IsPendingRestart("gpu_plugin") && !rex::cvar::GetFlagByName("gpu_plugin").empty()) {
      DrawGpuBackendRow();
#if REX_HAS_VULKAN
      if (rex::cvar::GetFlagByName("gpu_backend") == "vulkan") DrawVulkanDeviceRow();
#endif
    }
    for (const char* name : kAdvancedCvarNames) DrawAdvancedRow(name);
    if (ImGui::Button("Reset all of this to normal")) {
      for (const char* name : kBasicCvarNames) rex::cvar::ResetToDefault(name);
      for (const char* name : kAdvancedCvarNames) rex::cvar::ResetToDefault(name);
      SaveBasic();
      SaveAdvanced();
    }
    ImGui::SameLine();
    // The toolkit's own list of every setting. It saves to settings.toml as well; the game never writes to <game>.toml.
    if (ImGui::Button(dev_settings_overlay_ ? "Close all settings" : "All settings...")) {
      if (dev_settings_overlay_) {
        dev_settings_overlay_.reset();
      } else {
        dev_settings_overlay_ = std::make_unique<rex::ui::SettingsDialog>(imgui_drawer(), user_settings_path_, input_system_,
                                                                          "All Settings##rexdev");
      }
    }
  }

  void SaveKeys() {
    std::vector<std::string> names;
    for (const KeyRow& row : kKeyRows) names.push_back(row.cvar);
    for (const HotkeyRow& row : kHotkeyRows)
      if (rex::cvar::GetFlagInfo(row.cvar)) names.push_back(row.cvar);
    rex::cvar::SaveConfigSubset(user_settings_path_, names);
    ReadKeyNames();
  }

  void SaveBasic() { rex::cvar::SaveConfigSubset(user_settings_path_, BasicCvarNames()); }
  // Advanced rows used to persist to app_config_path_ (<game>.toml). That
  // file is kept read-only from the game's own UI (the "All Settings..."
  // browser saves to settings.toml too, see above); <game>.toml can still be
  // hand-edited for dev-only setup, but nothing here writes to it.
  void SaveAdvanced() {
    std::vector<std::string> names(kAdvancedCvarNames.begin(), kAdvancedCvarNames.end());
    rex::cvar::SaveConfigSubset(user_settings_path_, names);
  }

  // Game self-update (see rex::system::AutoUpdater), surfaced here rather
  // than the SDK's mod manager overlay (F1) since a player who never touches
  // mods should still be told about an available update. Inactive until
  // RuntimeConfig::update_repo is configured in OnPreSetup: CheckAsync then
  // settles straight to kFailed, which this section treats as "nothing to
  // show".
  void DrawUpdateSection() {
    if (!update_check_requested_) {
      update_check_requested_ = true;
      auto_updater_.CheckAsync();
    }

    // A previous session already downloaded and staged an update (whether or
    // not this one ever calls CheckAsync/InstallAsync again); offer the
    // restart regardless of auto_updater_'s own in-memory state.
    if (rex::system::AutoUpdater::HasPendingSelfUpdate(rex::filesystem::GetExecutableFolder())) {
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.85f, 0.55f, 1.0f));
      ImGui::TextWrapped("An update has been downloaded.");
      ImGui::PopStyleColor();
      ImGui::SameLine();
      if (ImGui::SmallButton("Restart & Apply##autoupdate")) {
        // This install root contains the running executable itself,
        // which stays locked for this process's whole lifetime (see
        // AutoUpdater::ApplyAndRestart's contract). The spawned helper
        // outlives this process, applies the swap, and launches the new exe.
        if (rex::system::AutoUpdater::ApplyAndRestart(rex::filesystem::GetExecutableFolder(),
                                                       rex::filesystem::GetExecutablePath()) &&
            window_) {
          window_->RequestClose();
        }
      }
      ImGui::Separator();
      return;
    }

    auto install = auto_updater_.InstallSnapshot();
    if (install.in_progress) {
      if (install.total_bytes > 0) {
        ImGui::TextDisabled("Downloading update... %.0f%%",
                            100.0 * static_cast<double>(install.downloaded_bytes) /
                                static_cast<double>(install.total_bytes));
      } else {
        ImGui::TextDisabled("Downloading update...");
      }
      ImGui::Separator();
      return;
    }
    if (install.done && !install.ok) {
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.35f, 0.35f, 1.0f));
      ImGui::TextWrapped("%s", install.message.c_str());
      ImGui::PopStyleColor();
      ImGui::Separator();
      return;
    }

    if (auto_updater_.state() != rex::system::UpdateCheckState::kUpdateAvailable) {
      return;  // kIdle/kChecking/kUpToDate/kFailed: nothing worth showing.
    }
    auto info = auto_updater_.Available();
    if (!info) {
      return;
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.85f, 0.55f, 1.0f));
    ImGui::TextWrapped("Update available: v%s", info->version.c_str());
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::SmallButton("Download Update")) {
      auto_updater_.InstallAsync(*info, rex::filesystem::GetExecutableFolder());
    }
    ImGui::Separator();
  }

  // GetPendingRestartFlags() only tracks cvars that were actually changed at
  // runtime (settings UI, console, mods) this session -- values applied
  // while loading a config file at boot don't count, so a saved preference
  // that simply differs from the SDK's factory default (e.g. Resolution set
  // to 1080p) doesn't trip this on a fresh launch. See SetFlagByNameImpl's
  // mark_restart parameter in the SDK's cvar.cpp.
  bool IsPendingRestart(const char* name) {
    auto pending = rex::cvar::GetPendingRestartFlags();
    return std::find(pending.begin(), pending.end(), name) != pending.end();
  }

  bool AnyPendingRestart() {
    auto pending = rex::cvar::GetPendingRestartFlags();
    auto is_tracked = [&pending](const char* name) {
      return std::find(pending.begin(), pending.end(), name) != pending.end();
    };
    for (const char* name : kBasicCvarNames) {
      if (is_tracked(name))
        return true;
    }
    for (const char* name : kAdvancedCvarNames) {
      if (is_tracked(name))
        return true;
    }
    return false;
  }


  // audio_volume is a Double cvar (0.0-1.0 linear amplitude, applied directly
  // to samples by the SDL audio driver); DrawCvarWidget's generic Double path
  // is a plain InputDouble box, not a slider, so this draws its own row
  // instead, displaying and editing a perceptually-spaced percentage (see
  // VolumeAmplitudeFromPercent) rather than the raw amplitude directly.
  void DrawAudioVolumeRow() {
    const auto* entry = rex::cvar::GetFlagInfo("audio_volume");
    if (!entry)
      return;
    const auto* mute_entry = rex::cvar::GetFlagInfo("audio_mute");
    if (mute_entry && mute_entry->getter() == "true")
      return;

    int percent = VolumePercentFromAmplitude(std::atof(entry->getter().c_str()));

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Volume");
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(Px(kItemWidth));
    ImGui::PushID("audio_volume");
    bool changed = ImGui::SliderInt("##v", &percent, 0, 100, "%d%%");
    if (changed) {
      rex::cvar::SetFlagByName("audio_volume", std::to_string(VolumeAmplitudeFromPercent(percent)),
                               /*persist=*/true);
      SaveBasic();
    }
    ImGui::PopID();
  }

  void DrawWindowRows() {
    using video::WindowMode;
    static constexpr std::pair<WindowMode, const char*> kModes[] = {
        {WindowMode::kWindow, "Window"}, {WindowMode::kBorderless, "Borderless"}, {WindowMode::kFullscreen, "Fullscreen"}};
    const WindowMode now = video::CurrentWindowMode();
    ImGui::PushID("window");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Display mode");
    ImGui::SameLine(Px(kLabelWidth));
    for (const auto& [mode, words] : kModes) {
      if (mode != kModes[0].first) ImGui::SameLine();
      if (ImGui::RadioButton(words, now == mode) && now != mode) {
        video::PickWindowMode(window_, mode);
        SaveBasic();
      }
    }
    if (now == WindowMode::kWindow && window_) DrawWindowSizes();
    ImGui::PopID();
    Note(now == WindowMode::kWindow && size_later_ ? "The new size comes after a restart."
         : now == WindowMode::kWindow     ? "Drag the edges for any size in between. The game remembers it."
         : now == WindowMode::kBorderless ? "Fills the screen. Other windows can go in front of it."
                                          : "Fills the screen and stays in front of other windows until you switch to one.");
  }

  void DrawWindowSizes() {
    static constexpr std::pair<uint32_t, uint32_t> kSizes[] = {{960, 540}, {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3200, 1800}};
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Window size");
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(Px(kItemWidth));
    const auto words = [](uint32_t width, uint32_t height) { return std::to_string(width) + " x " + std::to_string(height); };
    const uint32_t width = window_->GetActualPhysicalWidth(), height = window_->GetActualPhysicalHeight();
    if (!ImGui::BeginCombo("##size", words(width, height).c_str())) return;
    const auto room = video::RoomForWindow(*window_);
    for (const auto& [wide, high] : kSizes) {
      if (room && (wide > room->first || high > room->second)) break;
      if (!ImGui::Selectable(words(wide, high).c_str(), wide == width && high == height)) continue;
      size_later_ = !video::ResizeWindow(*window_, wide, high);
      video::SaveWindowSize(user_settings_path_);
    }
    ImGui::EndCombo();
  }

  void DrawUserNameRow() {
    const auto* entry = rex::cvar::GetFlagInfo("user_name");
    if (!entry)
      return;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Player Name");
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::PushID("user_name");
    if (rex::ui::DrawCvarWidget(*entry, Px(kItemWidth), /*persist=*/true)) {
      SaveBasic();
    }
    ImGui::PopID();
  }

  void DrawLanguageRow() {
    const auto* entry = rex::cvar::GetFlagInfo("user_language");
    if (!entry)
      return;

    std::vector<LanguageOption> options = GetLanguageOptions();

    std::string current = entry->getter();
    int cur_idx = 0;
    for (int i = 0; i < static_cast<int>(options.size()); ++i) {
      if (current == options[i].id) {
        cur_idx = i;
        break;
      }
    }

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Language");
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(Px(kItemWidth));
    ImGui::PushID("user_language");
    if (ImGui::BeginCombo("##v", options[cur_idx].label)) {
      for (int i = 0; i < static_cast<int>(options.size()); ++i) {
        bool selected = (i == cur_idx);
        if (ImGui::Selectable(options[i].label, selected)) {
          rex::cvar::SetFlagByName("user_language", options[i].id, /*persist=*/true);
          SaveBasic();
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
      }
      ImGui::EndCombo();
    }
    ImGui::PopID();
  }


  // Backend support is a property of the *selected GPU plugin*, not a fixed
  // set every plugin shares -- gpu_backend's own `.allowed(...)` list
  // includes "any" and every backend rex_gpu_create could theoretically
  // accept, regardless of what the active plugin actually implements. This
  // queries rex::system::QuerySupportedBackends(gpu_plugin) instead, caching
  // per plugin name since it loads/unloads the plugin DLL to ask; the row
  // only renders when that plugin actually offers more than one backend --
  // with zero or one, there's no meaningful choice to present.
  void DrawGpuBackendRow() {
    const auto* entry = rex::cvar::GetFlagInfo("gpu_backend");
    const auto* plugin_entry = rex::cvar::GetFlagInfo("gpu_plugin");
    if (!entry || !plugin_entry)
      return;

    std::string plugin_name = plugin_entry->getter();
    if (plugin_name != gpu_backend_query_plugin_) {
      gpu_backend_query_plugin_ = plugin_name;
      gpu_backend_names_ = rex::system::QuerySupportedBackends(plugin_name);
    }
    if (gpu_backend_names_.size() < 2)
      return;

    auto label_for = [](const std::string& id) -> std::string {
      if (id == "d3d12")
        return "D3D12";
      if (id == "vulkan")
        return "Vulkan";
      return id;
    };

    std::string current = entry->getter();
    int cur_idx = 0;
    for (int i = 0; i < static_cast<int>(gpu_backend_names_.size()); ++i) {
      if (current == gpu_backend_names_[i]) {
        cur_idx = i;
        break;
      }
    }

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("GPU Backend");
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(Px(kItemWidth));
    ImGui::PushID("gpu_backend");
    if (ImGui::BeginCombo("##v", label_for(gpu_backend_names_[cur_idx]).c_str())) {
      for (int i = 0; i < static_cast<int>(gpu_backend_names_.size()); ++i) {
        bool selected = (i == cur_idx);
        if (ImGui::Selectable(label_for(gpu_backend_names_[i]).c_str(), selected)) {
          rex::cvar::SetFlagByName("gpu_backend", gpu_backend_names_[i], /*persist=*/true);
          SaveBasic();
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
      }
      ImGui::EndCombo();
    }
    ImGui::PopID();
  }

  // gpu_plugin names a rexgpu-<name>[postfix].dll staged next to the
  // executable; unlike gpu_backend it has no fixed `.allowed(...)` list
  // since the valid set depends on what's actually staged there, so this
  // combo is populated from rex::system::EnumerateGpuPlugins() instead of
  // going through the generic DrawCvarWidget (which would fall back to a
  // plain text field for an unconstrained string cvar). "" is also a valid
  // value here, distinct from anything EnumerateGpuPlugins() returns: it
  // selects a game's own native renderer (see ReXApp's detached-overlay
  // mode) instead of routing through a gpu_plugin DLL, so it gets its own
  // leading entry -- ready for whenever SF3TSOEReborn's native renderer
  // becomes selectable.
  void DrawGpuPluginRow() {
    const auto* entry = rex::cvar::GetFlagInfo("gpu_plugin");
    if (!entry)
      return;

    static constexpr const char* kNativeLabel = "experimental";
    auto label_for = [&](const std::string& id) -> const char* {
      return id.empty() ? kNativeLabel : id.c_str();
    };

    std::string current = entry->getter();

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("GPU Plugin");
    if (!entry->description.empty() && ImGui::IsItemHovered()) {
      ImGui::SetTooltip("%s", entry->description.c_str());
    }
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(Px(kItemWidth));
    ImGui::PushID("gpu_plugin");
    if (ImGui::BeginCombo("##v", label_for(current))) {
      {
        bool selected = current.empty();
        ImGui::PushID(-1);
        if (ImGui::Selectable(kNativeLabel, selected)) {
          rex::cvar::SetFlagByName("gpu_plugin", "", /*persist=*/true);
          SaveBasic();
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      for (int i = 0; i < static_cast<int>(gpu_plugin_names_.size()); ++i) {
        bool selected = (current == gpu_plugin_names_[i]);
        ImGui::PushID(i);
        if (ImGui::Selectable(gpu_plugin_names_[i].c_str(), selected)) {
          rex::cvar::SetFlagByName("gpu_plugin", gpu_plugin_names_[i], /*persist=*/true);
          SaveBasic();
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
    ImGui::PopID();
  }


#if REX_HAS_VULKAN
  // vulkan_device is a raw index into the physical-device list the Vulkan
  // provider enumerates at graphics setup time (-1 = auto-select). Entries
  // flagged is_duplicate_of_earlier are the same physical device as an
  // earlier entry (a driver/ICD quirk, not a second GPU) -- skipped here
  // since offering them would be a redundant, indistinguishable choice, not
  // just a duplicate label; the earlier entry's index selects the exact same
  // device.
  void DrawVulkanDeviceRow() {
    const auto* entry = rex::cvar::GetFlagInfo("vulkan_device");
    if (!entry || vulkan_devices_.empty())
      return;

    int current = std::atoi(entry->getter().c_str());
    auto label_for = [this](int real_idx) -> const std::string& {
      static const std::string kAuto = "Auto";
      return real_idx < 0 ? kAuto : vulkan_devices_[real_idx].name;
    };

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Vulkan Device");
    if (!entry->description.empty() && ImGui::IsItemHovered()) {
      ImGui::SetTooltip("%s", entry->description.c_str());
    }
    ImGui::SameLine(Px(kLabelWidth));
    ImGui::SetNextItemWidth(Px(kItemWidth));
    ImGui::PushID("vulkan_device");
    if (ImGui::BeginCombo("##v", label_for(current).c_str())) {
      {
        bool selected = (current < 0);
        ImGui::PushID(-1);
        if (ImGui::Selectable("Auto", selected)) {
          rex::cvar::SetFlagByName("vulkan_device", "-1", /*persist=*/true);
          SaveBasic();
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      for (int i = 0; i < static_cast<int>(vulkan_devices_.size()); ++i) {
        if (vulkan_devices_[i].is_duplicate_of_earlier)
          continue;
        bool selected = (current == i);
        ImGui::PushID(i);
        if (ImGui::Selectable(vulkan_devices_[i].name.c_str(), selected)) {
          rex::cvar::SetFlagByName("vulkan_device", std::to_string(i), /*persist=*/true);
          SaveBasic();
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
    ImGui::PopID();
  }
#endif

  void DrawAdvancedRow(const char* name) {
    const auto* entry = rex::cvar::GetFlagInfo(name);
    if (!entry)
      return;

    bool read_only = (entry->lifecycle == rex::cvar::Lifecycle::kInitOnly);
    ImGui::PushID(name);
    if (read_only)
      ImGui::BeginDisabled();

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(name);
    if (!entry->description.empty() && ImGui::IsItemHovered()) {
      ImGui::SetTooltip("%s", entry->description.c_str());
    }
    ImGui::SameLine(Px(kLabelWidth));
    if (rex::ui::DrawCvarWidget(*entry, Px(kItemWidth), /*persist=*/true)) {
      SaveAdvanced();
    }

    if (read_only)
      ImGui::EndDisabled();
    ImGui::PopID();
  }

  rex::ui::Window* window_;
  std::filesystem::path user_settings_path_;
  std::filesystem::path app_config_path_;
  std::vector<std::string> gpu_plugin_names_;
  std::string gpu_backend_query_plugin_;  // Cache key for gpu_backend_names_.
  std::vector<std::string> gpu_backend_names_;
#if REX_HAS_VULKAN
  std::vector<rex::ui::vulkan::DeviceInfo> vulkan_devices_;
#endif
  rex::input::InputSystem* input_system_;
  const rex::system::AchievementManager* achievements_;
  menu::PadReader pad_;
  float scale_ = 1.0f;
  struct HdMenus {
    menu::HdPictures found = menu::HdPictures::kNone;
    std::string words;  // how many there are and how many are missing
    bool on = false;
  };
  std::optional<HdMenus> hd_menus_;
  bool size_later_ = false;  // the window couldn't be resized now
  menu::HdProgress::State hd_state_ = menu::HdProgress::kNothing;
  int tab_ = 0;
  int to_first_ = -1;
  int open_at_ = -1;                // the page to begin with; -1 = the first
  std::vector<std::string> dlc_;    // the installed ones
  int hd_asks_ = 0;           // 1: to make the HD pictures again, 2: to delete them
  menu::HdFiles hd_files_;    // what that would delete
  double hd_copied_ = -100;   // when the report was copied
  bool hd_removed_ = false;   // since the menu opened
  std::vector<int> music_;          // the music packs that were there as the game started
  int music_asked_ = -1;  // the set that was picked for all, while it's asked whether it's meant
  int dlc_round_ = -1;              // of DlcProgress(), when these were looked up
  bool busy_ = false;               // something is open on top, or being typed or dragged
  const char* picking_ = nullptr;  // the keyboard setting that waits for a key
  // Controls: whose controller is being set up, and the button that waits for one of theirs
  int player_ = 0;
  int picking_button_ = -1;
  bool just_picked_ = false;
  uint32_t old_ = 0;
  double picking_since_ = 0;
  std::optional<menu::Calibration> calibration_;
  bool stick_pushed_ = false, unsaved_ = false;
  std::unique_ptr<rex::ui::SettingsDialog> dev_settings_overlay_;

  rex::system::AutoUpdater auto_updater_;
  bool update_check_requested_ = false;
};

}  // namespace


double VolumeAmplitudeFromPercent(int percent) {
  if (percent <= 0)
    return 0.0;
  if (percent >= 100)
    return 1.0;
  double db = kMinVolumeDb * (100 - percent) / 100.0;
  return std::pow(10.0, db / 20.0);
}

int VolumePercentFromAmplitude(double amplitude) {
  if (amplitude <= 0.0)
    return 0;
  double db = 20.0 * std::log10(amplitude);
  if (db <= kMinVolumeDb)
    return 0;
  return std::clamp(static_cast<int>(std::lround(100.0 - db * 100.0 / kMinVolumeDb)), 0, 100);
}

void MoveKeyOffEscape() {
  if (rex::cvar::GetFlagByName("keybind_back") == "Escape") rex::cvar::SetFlagByName("keybind_back", "Tab");
}

void ReadKeyNames() {
  for (const KeyRow& row : kKeyRows) menu::SetKeyName(row.button, rex::cvar::GetFlagByName(row.cvar));
}

void ApplySettingDefaults() {
  for (const auto& d : kGameDefaults) {
    rex::cvar::SetDefaultValue(d.cvar, d.value);
  }
  const int room = PictureRoom(GraphicsMemory());
  rex::cvar::SetDefaultValue("texture_cache_memory_limit_hard", std::to_string(room));
  rex::cvar::SetDefaultValue("texture_cache_memory_limit_soft", std::to_string(std::min(room, 4096)));  // the most that it takes
}

void PrewarmSettingsDialogCaches() {
  g_gpu_plugin_names = rex::system::EnumerateGpuPlugins();
#if REX_HAS_VULKAN
  g_vulkan_devices = rex::ui::vulkan::EnumerateDevices();
#endif
}

void RegisterLanguageOptionsListener(rex::system::ModRegistry* registry) {
  if (!registry)
    return;
  registry->Subscribe("settings.language_option",
                       [](const rex::system::ModRegistry::EventPayload& payload) {
                         std::string id = std::to_string(payload.u64);
                         if (IsKnownLanguageId(id)) {
                           REXLOG_WARN(
                               "[settings] ignoring duplicate settings.language_option id {} "
                               "(already registered)",
                               id);
                           return;
                         }
                         std::string label(reinterpret_cast<const char*>(payload.bytes.data()),
                                           payload.bytes.size());
                         if (label.empty()) {
                           REXLOG_WARN(
                               "[settings] ignoring settings.language_option id {} with empty "
                               "label",
                               id);
                           return;
                         }
                         g_mod_language_options.push_back({std::move(id), std::move(label)});
                       });
}

std::vector<LanguageOption> GetLanguageOptions() {
  // g_mod_language_options's strings outlive this call (only ever appended
  // to, never cleared/reallocated-away during the app's lifetime), so
  // c_str() pointers here stay valid for the caller's use.
  std::vector<LanguageOption> options(kLanguageOptions.begin(), kLanguageOptions.end());
  for (const auto& mod_opt : g_mod_language_options) {
    options.push_back({mod_opt.id.c_str(), mod_opt.label.c_str()});
  }
  return options;
}

void RegisterNativeStringListener(rex::system::ModRegistry* registry) {
  if (!registry)
    return;
  registry->Subscribe(
      "settings.native_string", [](const rex::system::ModRegistry::EventPayload& payload) {
        std::string_view kv(reinterpret_cast<const char*>(payload.bytes.data()),
                            payload.bytes.size());
        const size_t eq = kv.find('=');
        if (eq == std::string_view::npos) {
          REXLOG_WARN("[settings] ignoring malformed settings.native_string payload (no '=')");
          return;
        }
        const std::string_view key = kv.substr(0, eq);
        const std::string_view value = kv.substr(eq + 1);
        if (key.empty() || value.empty()) {
          REXLOG_WARN(
              "[settings] ignoring settings.native_string payload with empty key or value");
          return;
        }
        std::string map_key = std::to_string(payload.u64) + ":" + std::string(key);
        if (g_native_string_translations.contains(map_key)) {
          REXLOG_WARN(
              "[settings] ignoring duplicate settings.native_string {} for language {} (already "
              "registered)",
              key, payload.u64);
          return;
        }
        g_native_string_translations.emplace(std::move(map_key), Utf8ToUtf16(value));
      });
}

const char16_t* FindNativeStringTranslation(uint32_t language_id, std::string_view key) {
  const auto it =
      g_native_string_translations.find(std::to_string(language_id) + ":" + std::string(key));
  return it != g_native_string_translations.end() ? it->second.c_str() : nullptr;
}

std::unique_ptr<rex::ui::ImGuiDialog> CreateSettingsDialog(
    rex::ui::ImGuiDrawer* drawer, rex::ui::Window* window,
    std::filesystem::path user_settings_path, std::filesystem::path app_config_path,
    rex::input::InputSystem* input_system, const rex::system::AchievementManager* achievements) {
  return std::make_unique<CuratedSettingsDialog>(drawer, window, std::move(user_settings_path),
                                                 std::move(app_config_path), input_system, achievements);
}

}  // namespace sf3tsoereborn


