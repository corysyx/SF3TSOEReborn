// sf3tsoereborn - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once

#include <atomic>
#include <chrono>
#include <memory>
#include <filesystem>

#include <rex/cvar.h>
#include <rex/rex_app.h>
#include <rex/input/input_system.h>
#include <rex/runtime.h>
#include <rex/system/game_data_selector.h>
#include <rex/system/kernel_state.h>
#include <rex/version.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/ui/imgui_theme.h>
#include <rex/ui/keybinds.h>
#include <rex/ui/windowed_app_context.h>
#include <rex/ui/window.h>
#include <imgui.h>
#include <rex/ui/window.h>

#ifdef _WIN32
#include <Windows.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")
#endif

#include "colours/colour_screen.h"
#include "moves/move_screen.h"
#include "graphics_card.h"
#include "icon.generated.h"
#include "lobby/lobby_overlay.h"
#include "menu/stats_overlay.h"
#include "online/live_intercept.h"
#include "online/play_online.h"
#include "menu/button_icons.h"
#include "menu/controls_page_hook.h"
#include "menu/dlc_install.h"
#include "menu/hd_pictures.h"
#include "menu/menu_pages.h"
#include "menu/music_screen.h"
#include "menu/old_stage_moving_here.h"
#include "menu/old_stages_here.h"
#include "menu/title_name.h"
#include "name.h"
#include "menu/pad_players.h"
#include "rules/combo_finish_look.h"
#include "settings.h"
#include "video/crt_filter.h"
#include "video/window_mode.h"
#include "version.generated.h"

// Single on/off vsync toggle for this renderer, layered on top of the SDK's
// vulkan_allow_present_mode_immediate cvar (vulkan_presenter.cpp): disabling
// it drops "immediate" (tearing) out of swapchain present-mode selection,
// leaving mailbox (tear-free, non-blocking -- see OnPreLaunchModule below
// for why mailbox and not FIFO) as the effective vsync-on mode.
REXCVAR_DEFINE_BOOL(vsync, true, "Video", "Enable vsync");

// Defined in rexglue-sdk/src/ui/vulkan/vulkan_presenter.cpp; the vsync cvar
// above drives this rather than duplicating present-mode selection here.
REXCVAR_DECLARE(bool, vulkan_allow_present_mode_immediate);

class Sf3tsoerebornApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<Sf3tsoerebornApp>(new Sf3tsoerebornApp(ctx, "sf3tsoereborn",
        PPCImageConfig));
  }
  
  void OnPreSetup(rex::RuntimeConfig& config) override {
    // Lets a mod.toml pin a minimum build via `game_version = ">= x.y.z"`,
    // validated at Setup() alongside `requires`/`conflicts` -- see
    // docs/making-mods.md. Derived from the nearest git tag at configure
    // time (src/version.generated.h, see CMakeLists.txt).
    config.game_version = sf3tsoereborn::kVersionString;

    // One-shot toast shown top-left as the game starts
    config.startup_hint = "Menu: Esc, or Start + Back on a controller.";

    #ifdef _WIN32
        timeBeginPeriod(1);
    #endif
  }

  bool SetupEnvironment() override {
    // First of all: this may restart the game once, to get the fast graphics card.
    sf3tsoereborn::TakeAwayEarlierProgram();
    sf3tsoereborn::UseFastGraphicsCard();

    // Game defaults for SDK cvars must land before the SDK loads any config
    // file, so a saved/CLI/env override still wins.
    sf3tsoereborn::ApplySettingDefaults();

    if (!rex::ReXApp::SetupEnvironment())
      return false;

    // User-facing settings (Fullscreen, Resolution, ...) live in their own
    // file, separate from the advanced cvars in the app's normal config, and
    // are loaded last so they win over both.
    if (std::filesystem::exists(user_settings_path()))
      rex::cvar::LoadConfig(user_settings_path());
    sf3tsoereborn::MoveKeyOffEscape();
    sf3tsoereborn::video::OpenAtLastSize();

    // Two copies side by side: both need a window, and the controller should only move the one in front.
    if (sf3tsoereborn::online::SeveralCopies()) {
      rex::cvar::SetFlagByName("fullscreen", "false");
      rex::cvar::SetFlagByName("hid_background_input", "false");
    }

    rex::system::GameDataSelectorSettings settings;
    settings.is_xbla = true;
    settings.default_xex_sha256 = "1eb116026b64737a63695977cc25f44104cbfed5d76f11777f34682c26cfab6e";
#ifdef SF3TSOEREBORN_TU
    settings.title_update_sha256 = "063dd5e9bbc4d62e76ff9a46c036293fb983d4799e979737b97bd562b67b898f";
#endif
    settings.config_path = config_path();

    return rex::system::GameDataSelector::EnsureGameData(settings);
  }

  void OnPostSetup() override {
    // Runs the settings overlay's GPU plugin / Vulkan device enumeration
    // now, rather than paying for it on the player's first F4 press (the
    // SDK destroys and recreates the overlay on every close/open, so without
    // this it re-ran on every single open). See PrewarmSettingsDialogCaches.
    sf3tsoereborn::PrewarmSettingsDialogCaches();

    REXLOG_INFO("[pictures] room on the graphics card: {} MB", rex::cvar::GetFlagByName("texture_cache_memory_limit_hard"));

    // A second controller is Player 2's.
    sf3tsoereborn::menu::ConnectPads(static_cast<rex::input::InputSystem*>(runtime()->input_system()));

    sf3tsoereborn::menu::ShowPlayStationButtons(rex::cvar::GetFlagByName("button_icons") == "playstation");
    sf3tsoereborn::menu::ShowNewName(rex::cvar::GetFlagByName("title_screen") != "original");

    // Before the row below, which changes the options screen too when the filters can work
    sf3tsoereborn::video::Prepare(user_settings_path());
    sf3tsoereborn::menu::SaveControlsPageIn(user_settings_path());

    // The Colour Edit row on the main menu. The game hasn't opened any of its files yet.
    // With it the songs of the music packs. Which of them play is for the player to say (music_screen.h).
    sf3tsoereborn::menu::SetDlcFolder(user_data_root());
    sf3tsoereborn::menu::LookForOldStages(user_data_root());
    // Not with two copies at once: both would write the same folders
    if (!sf3tsoereborn::online::SeveralCopies()) sf3tsoereborn::menu::MakeOlderStagesAgain();
    const auto folders = sf3tsoereborn::menu::PrepareMusic(user_data_root(), game_data_root());
    sf3tsoereborn::colours::MountMenuRow(*runtime(), game_data_root(), user_data_root() / "colour_edit",
                                         folders);

    window()->SetTitle((sf3tsoereborn::online::SeveralCopies() ? sf3tsoereborn::online::ThisPlayerName() + " - " : std::string()) + sf3tsoereborn::kProjectName);

    sf3tsoereborn::video::WatchWindow(*window(), user_settings_path(), !sf3tsoereborn::online::SeveralCopies());
    window()->SetIcon(sf3tsoereborn::kIconPNG, sf3tsoereborn::kIconPNGSize);

    // Feed the F3 debug overlay's "Guest FPS" readout. RegisterTick fires once
    // per guest frame on GPU swap (command-processor thread); the counter is
    // polled from the UI thread each time the overlay redraws to derive an
    // instantaneous FPS, smoothed by only recomputing every ~0.2s.
    runtime()->mod_registry()->RegisterTick(
        [this] { guest_frame_count_.fetch_add(1, std::memory_order_relaxed); });
    // What moves on the old stages, between two pictures
    runtime()->mod_registry()->RegisterTick([] { sf3tsoereborn::menu::OnShownPicture(); });
    // The K.O. burst after a custom combo, in its own colours
    runtime()->mod_registry()->RegisterTick([] { sf3tsoereborn::rules::ShowComboFinishLook(); });
    SetGuestFrameStats([this]() -> rex::ui::FrameStats {
      rex::ui::FrameStats stats;
      uint64_t count = guest_frame_count_.load(std::memory_order_relaxed);
      stats.frame_count = count;

      auto now = std::chrono::steady_clock::now();
      double elapsed = std::chrono::duration<double>(now - fps_poll_time_).count();
      if (elapsed >= 0.2) {
        fps_smoothed_ = static_cast<double>(count - fps_poll_frame_count_) / elapsed;
        fps_poll_time_ = now;
        fps_poll_frame_count_ = count;
      }
      stats.fps = fps_smoothed_;
      stats.frame_time_ms = fps_smoothed_ > 0.0 ? 1000.0 / fps_smoothed_ : 0.0;
      return stats;
    });
  }

  // Twice: before the engine makes the shaders it knows from last time, and after it has set up its own list of changed ones.
  void OnPreLaunchModule() override { sf3tsoereborn::video::PutShader(*runtime(), /*with_pictures=*/false); }
  void OnPostLaunchModule(rex::system::XThread*) override { sf3tsoereborn::video::PutShader(*runtime(), /*with_pictures=*/true); }

  // Curated player-facing settings dialog on F4 (see settings.h); returning
  // nullptr here would fall back to the SDK's developer settings panel.
  std::unique_ptr<rex::ui::ImGuiDialog> OnCreateUserSettingsOverlay() override {
    return sf3tsoereborn::CreateSettingsDialog(
        imgui_drawer(), window(), user_settings_path(), config_path(),
        static_cast<rex::input::InputSystem*>(runtime()->input_system()),
        runtime()->kernel_state() ? &runtime()->kernel_state()->achievements() : nullptr);
  }

  // Says goodbye to the friend and closes the router port we opened.
  void OnShutdown() override {
    if (const std::string shown = sf3tsoereborn::menu::HdShownLine(); !shown.empty()) REXLOG_INFO("[hd] pictures at the end: {}", shown);
    sf3tsoereborn::menu::SetMenuOpener({});
    stats_overlay_.reset();
    colour_overlay_.reset();
    move_overlay_.reset();
    music_overlay_.reset();
    lobby_overlay_.reset();
    sf3tsoereborn::online::EndMeeting();
    sf3tsoereborn::online::StopOnline(std::chrono::milliseconds(2000));
  }

  // The host's dip switch menu in the online lobby, and the colour menu, in the game's own font.
  void OnConfigureFonts(ImFontAtlas* atlas) override {
    sf3tsoereborn::lobby::AddMenuFont(atlas, game_data_root());
  }
  void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {
    colour_overlay_ = sf3tsoereborn::colours::CreateColourOverlay(drawer);
    move_overlay_ = sf3tsoereborn::moves::CreateMoveOverlay(drawer);
    music_overlay_ = sf3tsoereborn::menu::CreateMusicOverlay(drawer);
    lobby_overlay_ = sf3tsoereborn::lobby::CreateOverlay(drawer);
    stats_overlay_ = sf3tsoereborn::menu::CreateStatsOverlay(
        drawer, [this] { return guest_frame_count_.load(std::memory_order_relaxed); });

    // Esc opens the menu (bind_settings); these do the same. A bind is called with the list of binds locked, so the menu's own
    // one can only be called after it.
    const auto open_menu = [this] {
      app_context().CallInUIThreadDeferred([] { rex::ui::InvokeBind("bind_settings"); });
    };
    sf3tsoereborn::menu::SetMenuOpener(open_menu);
    rex::ui::RegisterBind("bind_menu_f4", "F4", "Open or close the menu", open_menu);
    rex::ui::RegisterBind("bind_menu_pad", "Back+Start", "Open or close the menu with a controller", open_menu);
  }

  // Override virtual hooks for customization:
  // void OnPostInitLogging() override {}
  // void OnPostLoadXexImage() override {}
  // void OnLoadXexImage(std::string& xex_image) override {}
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override;
  // std::unique_ptr<rex::ui::AchievementNotificationDialog>
  // CreateAchievementNotificationDialog() override;
  // void OnConfigurePaths(rex::PathConfig& paths) override {}

 private:
  std::unique_ptr<rex::ui::ImGuiDialog> lobby_overlay_, colour_overlay_, move_overlay_, music_overlay_, stats_overlay_;
  std::atomic<uint64_t> guest_frame_count_{0};
  std::chrono::steady_clock::time_point fps_poll_time_ = std::chrono::steady_clock::now();
  uint64_t fps_poll_frame_count_ = 0;
  double fps_smoothed_ = 0.0;

  std::filesystem::path user_settings_path() const {
    return user_data_root() / "settings.toml";
  }
};
