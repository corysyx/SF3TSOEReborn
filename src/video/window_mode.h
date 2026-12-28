// How the game's window sits on the screen: a window of any size, without a frame over the whole screen, or fullscreen.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <utility>

namespace rex::ui { class Window; }

namespace sf3tsoereborn::video {

// The engine's fullscreen is a window without a frame, which other windows can go in front of. kFullscreen also keeps it in front of
// all of them while it's the one in use. The picture and its delay are the same in both.
enum class WindowMode { kWindow, kBorderless, kFullscreen };
WindowMode CurrentWindowMode();
void PickWindowMode(rex::ui::Window* window, WindowMode mode);  // at once, and the caller saves the settings

// Gives the window this much room for the picture, in dots of the screen, in the middle of its screen. False: only after a restart.
bool ResizeWindow(rex::ui::Window& window, uint32_t width, uint32_t height);
// The biggest picture that a window has room for on its screen, with its frame. Nothing when it isn't known.
std::optional<std::pair<uint32_t, uint32_t>> RoomForWindow(rex::ui::Window& window);

// Before the window is made, with the settings read: it opens as big as it was.
void OpenAtLastSize();
void SaveWindowSize(const std::filesystem::path& settings);
// From when the window is there: remembers the size that the player gives it, in his settings.
void WatchWindow(rex::ui::Window& window, const std::filesystem::path& settings, bool remember);

}  // namespace sf3tsoereborn::video
