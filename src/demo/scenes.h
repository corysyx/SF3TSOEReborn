// Staged fights for recording: both fighters play a scene by themselves, by pressing buttons as two players would (Demo.bat). What is
// pressed goes by what the fight's own memory says about distance and animation, so a scene also works when a frame or two is different.
// Nothing here moves a fighter or decides a hit: a parry is the game's own, from a tap forward. Standard library only; tests/host runs it.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::demo {

enum class Scene : uint8_t { kNone, kParry, kFlipRyu, kFlipKen, kFlipSean, kShinKen, kShinSean, kShinAkuma, kSmashSean };
Scene SceneFrom(std::string_view number);  // as Demo.bat gives it: 1 to 8. Anything else is none

// Held buttons, as the game keeps them
enum Button : uint16_t { kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kLP = 0x10, kMP = 0x20, kHP = 0x40, kLK = 0x100, kMK = 0x200, kHK = 0x400, kStart = 0x4000 };
using Pads = std::array<uint16_t, 2>;

// Who plays in a scene
struct Role {
    int fighter;       // by the number that a fight uses
    int art;           // Super Art, counted from 0
    int health;        // at the start of a round. A full bar is 160
    uint32_t added;    // moves::Choice: what he has from somebody else
};
const std::array<Role, 2>& CastOf(Scene scene);
int StageOf(Scene scene);  // whose stage, by the same numbers

// Choosing the fighters, for each frame of the character select. It puts the cursor on the right one and presses the buttons.
class Picker {
public:
    explicit Picker(Scene scene) : scene_(scene) {}
    Pads Step(uint8_t* base);

private:
    Scene scene_;
    uint32_t frame_ = 0;
};

// The fight, for each frame of it.
class Director {
public:
    explicit Director(Scene scene) : scene_(scene) {}
    Pads Step(uint8_t* base);
    int Parried() const { return parried_; }
    enum class Part : uint8_t { kWaiting, kSetting, kGoing, kEnding, kOver };
    Part Where() const { return part_; }

private:
    struct Now;
    void Press(int player, std::vector<uint16_t> buttons, int frames);
    void Parry(const std::array<Now, 2>& now);
    void Flip(const std::array<Now, 2>& now);
    void Lent(const std::array<Now, 2>& now);
    bool Come(const std::array<Now, 2>& now, int nearest, int furthest);

    Scene scene_;
    std::array<std::vector<uint16_t>, 2> queue_;  // what each still presses, the next one last
    Pads held_{};
    Part part_ = Part::kWaiting;
    int still_ = 0, since_ = 0, next_ = 0, ready_ = 0, parried_ = 0;
    bool pressed_ = false, knocked_out_ = false;
};

}  // namespace sf3tsoereborn::demo
