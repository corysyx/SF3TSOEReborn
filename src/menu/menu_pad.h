// The controller and the Esc menu. Start and Back together open and close it. The game sees an untouched controller while the
// menu is open, and after that until every button has been let go. Standard library only.
#pragma once

#include <atomic>
#include <cstdint>

namespace sf3tsoereborn::menu {

inline constexpr uint16_t kUp = 0x0001, kDown = 0x0002, kLeft = 0x0004, kRight = 0x0008, kStart = 0x0010, kBack = 0x0020;
inline constexpr uint16_t kLb = 0x0100, kRb = 0x0200, kA = 0x1000, kB = 0x2000;

// What the game may see. Safe from any thread.
class PadGate {
public:
    void SetOpen(bool open) { open_ = open; }
    // Every time the game reads the controller of player 0 or 1. True: it must see an untouched one.
    bool Take(uint16_t buttons, uint8_t left_trigger, uint8_t right_trigger, int player = 0)
    {
        constexpr uint8_t kFree = 30;
        std::atomic<bool>& waiting = waiting_[player & 1];
        if (open_ || (buttons & (kStart | kBack)) == (kStart | kBack)) waiting = true;
        if (!waiting) return false;
        if (!open_ && !buttons && left_trigger < kFree && right_trigger < kFree) waiting = false;
        return true;
    }
    bool IsOpen() const { return open_; }
    bool Taken() const { return open_ || waiting_[0] || waiting_[1]; }

private:
    std::atomic<bool> open_ = false, waiting_[2] = {false, false};
};
PadGate& TheGate();

// Moving around the menu with a controller: what's held in one frame of drawing.
struct PadMoves {
    bool up = false, down = false, left = false, right = false, pick = false, back = false;
    int page = 0;        // -1 or 1: one tab to the left or right
    bool close = false;  // B was pressed
};
class PadReader {
public:
    PadMoves Read(uint16_t buttons, int16_t stick_x, int16_t stick_y);

private:
    bool ready_ = false;  // the buttons that opened the menu were let go
    uint16_t held_ = 0;
};

}  // namespace sf3tsoereborn::menu
