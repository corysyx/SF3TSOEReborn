#include "menu/menu_pad.h"

namespace sf3tsoereborn::menu {

PadGate& TheGate()
{
    static PadGate gate;
    return gate;
}

PadMoves PadReader::Read(uint16_t buttons, int16_t stick_x, int16_t stick_y)
{
    constexpr int16_t kPushed = 16000;
    if (!ready_) {
        ready_ = !buttons;
        return {};
    }
    const uint16_t pressed = uint16_t(buttons & ~held_);
    held_ = buttons;
    PadMoves moves;
    moves.up = (buttons & kUp) || stick_y > kPushed;
    moves.down = (buttons & kDown) || stick_y < -kPushed;
    moves.left = (buttons & kLeft) || stick_x < -kPushed;
    moves.right = (buttons & kRight) || stick_x > kPushed;
    moves.pick = buttons & kA;
    moves.back = buttons & kB;
    moves.page = (pressed & kRb ? 1 : 0) - (pressed & kLb ? 1 : 0);
    moves.close = pressed & kB;
    return moves;
}

}  // namespace sf3tsoereborn::menu
