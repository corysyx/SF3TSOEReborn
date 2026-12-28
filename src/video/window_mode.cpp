#ifndef NOMINMAX
#define NOMINMAX  // windows.h, which other headers may bring in too
#endif

#include "video/window_mode.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging/macros.h>
#include <rex/platform.h>
#include <rex/ui/ui_event.h>
#include <rex/ui/window.h>
#include <rex/ui/window_listener.h>

#if REX_PLATFORM_WIN32
#include <windows.h>
#endif

REXCVAR_DEFINE_BOOL(fullscreen_in_front, true, "Video", "Fullscreen stays in front of all other windows while it's in use");
// Not the engine's own window_width: it also takes that for the console's screen, which the picture's shape comes from.
REXCVAR_DEFINE_INT32(last_window_width, 0, "Video", "How wide the window opens; 0: by the resolution").range(0, 8192);
REXCVAR_DEFINE_INT32(last_window_height, 0, "Video", "How high the window opens; 0: by the resolution").range(0, 8192);

namespace sf3tsoereborn::video {
namespace {

constexpr const char *kFullscreen = "fullscreen", *kInFront = "fullscreen_in_front", *kWidth = "last_window_width", *kHeight = "last_window_height";
constexpr const char *kEngineWidth = "window_width", *kEngineHeight = "window_height";
constexpr int kSmallestWidth = 320, kSmallestHeight = 180;


#if REX_PLATFORM_WIN32

HWND Handle(const rex::ui::Window& window) { return static_cast<HWND>(window.GetNativeWindowHandle()); }

void KeepInFront(rex::ui::Window& window, bool in_use)
{
    constexpr UINT kOnlyOrder = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
    const HWND handle = Handle(window);
    if (!handle) return;
    const auto in_front = [](HWND which) { return (GetWindowLongPtrW(which, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0; };
    const bool wanted = in_use && CurrentWindowMode() == WindowMode::kFullscreen;
    if (wanted == in_front(handle)) return;
    SetWindowPos(handle, wanted ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, kOnlyOrder);
    // That leaves it over all ordinary windows, also over the one that the player has just switched to.
    if (const HWND used = GetForegroundWindow(); !wanted && used && used != handle && !in_front(used)) SetWindowPos(handle, used, 0, 0, 0, 0, kOnlyOrder);
}

// How much the frame adds to the picture
SIZE FrameOf(HWND handle)
{
    RECT all{};
    AdjustWindowRectExForDpi(&all, DWORD(GetWindowLongPtrW(handle, GWL_STYLE)), FALSE, DWORD(GetWindowLongPtrW(handle, GWL_EXSTYLE)), GetDpiForWindow(handle));
    return {all.right - all.left, all.bottom - all.top};
}

std::optional<RECT> DeskOf(HWND handle)  // its screen without the taskbar
{
    MONITORINFO screen{};
    screen.cbSize = sizeof screen;
    if (!handle || !GetMonitorInfoW(MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST), &screen)) return std::nullopt;
    return screen.rcWork;
}

#endif

// In dots of the screen. Not the engine's logical ones: what it counts as one changes with the size of the window.
void Keep(uint32_t width, uint32_t height)
{
    rex::cvar::SetFlagByName(kWidth, std::to_string(width), /*persist=*/true);
    rex::cvar::SetFlagByName(kHeight, std::to_string(height), /*persist=*/true);
}

std::optional<std::pair<uint32_t, uint32_t>> Kept()
{
    const int width = std::atoi(rex::cvar::GetFlagByName(kWidth).c_str()), height = std::atoi(rex::cvar::GetFlagByName(kHeight).c_str());
    if (width < kSmallestWidth || height < kSmallestHeight) return std::nullopt;
    return std::pair{uint32_t(width), uint32_t(height)};
}

// As big as the player had it, or as big as this screen has room for
void ToKeptSize([[maybe_unused]] rex::ui::Window& window)
{
#if REX_PLATFORM_WIN32
    const auto kept = Kept();
    if (!kept || window.IsFullscreen()) return;
    const auto room = RoomForWindow(window).value_or(*kept);
    ResizeWindow(window, std::min(kept->first, room.first), std::min(kept->second, room.second));
#endif
}

class Watcher final : public rex::ui::WindowListener {
public:
    std::filesystem::path settings;
    bool remember = false, was_fullscreen = false;

    void OnGotFocus([[maybe_unused]] rex::ui::UISetupEvent& e) override
    {
#if REX_PLATFORM_WIN32
        if (e.target()) KeepInFront(*e.target(), true);
#endif
    }
    // Also comes before the window closes. OnClosing doesn't get here: the engine's own listener ends the program in it.
    void OnLostFocus([[maybe_unused]] rex::ui::UISetupEvent& e) override
    {
#if REX_PLATFORM_WIN32
        if (e.target()) KeepInFront(*e.target(), false);
#endif
        if (std::exchange(changed_, false)) SaveWindowSize(settings);
    }
    void OnResize(rex::ui::UISetupEvent& e) override
    {
        rex::ui::Window* const window = e.target();
        if (!window) return;
#if REX_PLATFORM_WIN32
        const HWND handle = Handle(*window);
        KeepInFront(*window, handle && GetForegroundWindow() == handle);  // Alt + Enter comes by here too
        if (!handle || IsIconic(handle)) return;
#endif
        const bool before = std::exchange(was_fullscreen, window->IsFullscreen());
        if (was_fullscreen || !remember || e.is_initial_setup()) return;
        if (before) return ToKeptSize(*window);  // the engine only knows the size that it opened with
#if REX_PLATFORM_WIN32
        if (IsZoomed(handle)) return;
#endif
        const uint32_t width = window->GetActualPhysicalWidth(), height = window->GetActualPhysicalHeight();
        if (int(width) < kSmallestWidth || int(height) < kSmallestHeight || std::pair{width, height} == Kept()) return;
        Keep(width, height);
        changed_ = true;
    }

private:
    bool changed_ = false;
};

}  // namespace

WindowMode CurrentWindowMode()
{
    if (rex::cvar::GetFlagByName(kFullscreen) != "true") return WindowMode::kWindow;
    return rex::cvar::GetFlagByName(kInFront) == "true" ? WindowMode::kFullscreen : WindowMode::kBorderless;
}

void PickWindowMode([[maybe_unused]] rex::ui::Window* window, WindowMode mode)
{
    if (mode != WindowMode::kWindow) rex::cvar::SetFlagByName(kInFront, mode == WindowMode::kFullscreen ? "true" : "false", /*persist=*/true);
    rex::cvar::SetFlagByName(kFullscreen, mode == WindowMode::kWindow ? "false" : "true", /*persist=*/true);  // the engine changes the window
#if REX_PLATFORM_WIN32
    if (window) KeepInFront(*window, true);
#endif
}

std::optional<std::pair<uint32_t, uint32_t>> RoomForWindow([[maybe_unused]] rex::ui::Window& window)
{
#if REX_PLATFORM_WIN32
    const HWND handle = Handle(window);
    if (const auto desk = DeskOf(handle); desk && !window.IsFullscreen()) {
        const SIZE frame = FrameOf(handle);
        return std::pair{uint32_t(std::max(desk->right - desk->left - frame.cx, 0L)), uint32_t(std::max(desk->bottom - desk->top - frame.cy, 0L))};
    }
#endif
    return std::nullopt;
}

bool ResizeWindow([[maybe_unused]] rex::ui::Window& window, uint32_t width, uint32_t height)
{
#if REX_PLATFORM_WIN32
    const HWND handle = Handle(window);
    if (const auto desk = DeskOf(handle); desk && !window.IsFullscreen()) {
        if (IsZoomed(handle)) ShowWindow(handle, SW_RESTORE);
        const SIZE frame = FrameOf(handle);
        const int wide = int(width) + frame.cx, high = int(height) + frame.cy;
        const int left = desk->left + (desk->right - desk->left - wide) / 2, top = desk->top + (desk->bottom - desk->top - high) / 2;
        if (SetWindowPos(handle, nullptr, left, std::max<int>(top, desk->top), wide, high, SWP_NOZORDER | SWP_NOACTIVATE)) return true;
        REXLOG_WARN("[window] {} x {} didn't work: {}", width, height, GetLastError());
    }
#endif
    // As it opens the next time
    REXLOG_INFO("[window] {} x {} from the next start on", width, height);
    Keep(width, height);
    return false;
}

void SaveWindowSize(const std::filesystem::path& settings) { rex::cvar::SaveConfigSubset(settings, std::vector<std::string>{kWidth, kHeight}); }

void OpenAtLastSize()
{
#if !REX_PLATFORM_WIN32  // on Windows WatchWindow does it, which knows the screen
    const auto kept = Kept();
    if (!kept) return;
    rex::cvar::SetFlagByName(kEngineWidth, std::to_string(kept->first));
    rex::cvar::SetFlagByName(kEngineHeight, std::to_string(kept->second));
#endif
}

void WatchWindow(rex::ui::Window& window, const std::filesystem::path& settings, bool remember)
{
    // The window is open, so the engine's own ones have done their work (OpenAtLastSize), and the game mustn't see them.
    for (const char* name : {kEngineWidth, kEngineHeight}) rex::cvar::SetFlagByName(name, "0");
    static Watcher* const watcher = new Watcher;  // as long as the program: the window lets go of it by itself
    watcher->settings = settings;
    watcher->remember = remember;
    watcher->was_fullscreen = window.IsFullscreen();
    window.AddListener(watcher);
    // What the window has told its listeners as it opened came too early for this one.
    if (remember) ToKeptSize(window);
#if REX_PLATFORM_WIN32
    KeepInFront(window, GetForegroundWindow() == Handle(window));
#endif
}

}  // namespace sf3tsoereborn::video
