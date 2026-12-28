// The choice of new moves, for each fighter that has any: offered on the character select screen, kept for next time, and fixed for the
// fight as the fighter is picked. Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace sf3tsoereborn::moves {

// What a fighter's new moves are called on that screen; nothing for one who has none.
const char* NewMovesOf(int fighter);

class PickMoves {
public:
    explicit PickMoves(std::filesystem::path file = {}) : file_(std::move(file)) {}
    void SetFile(std::filesystem::path file);

    // On the select screen, each frame for each player who hasn't picked: who the cursor is on. `now` in seconds.
    void Sees(int player, int fighter, double now);
    // The player's controller, each time that the game reads it. True: the button is ours, and the game mustn't see it.
    bool Press(int user, uint16_t buttons, double now);
    void Picked(int player, int fighter);  // which one it is from now on, until he picks again

    bool Wants(int fighter);                      // what's saved: yes, unless it was turned off
    bool For(int player, int fighter);            // for a fight; `fighter` is who that player really has
    struct Shown { int fighter; bool on; };
    std::optional<Shown> Offer(int player, double now);  // for drawing

    static constexpr uint16_t kButton = 0x0020;  // Back, or Select

private:
    void Read();
    void Save();
    struct Cursor { int fighter = -1; double seen = -10; };
    struct Latched { int fighter = -1; bool on = true; };
    std::mutex mutex_;
    std::filesystem::path file_;
    bool read_ = false;
    std::map<int, bool> off_;  // fighters whose moves were turned off
    std::array<Cursor, 2> cursors_;
    std::array<Latched, 2> latched_;
    std::array<uint16_t, 4> held_{};
};
PickMoves& ThePick();

}  // namespace sf3tsoereborn::moves
