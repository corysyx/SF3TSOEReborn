// A K.O. while the winner's custom combo runs plays the game's Super Art K.O. burst in purple. This is the look alone: the fight marks the burst's
// object (kBurstOfCombo), and here its three rows of colours on the graphics card are purple while a marked burst is drawn, and the game's own orange
// otherwise.
//
// Pictures only. The mark is in the object, which the online rollback saves whole, and it's read anew each time the burst is drawn. Nothing that the
// rollback saves is written here, and nothing here is asked by the fight: the rows are textures, and the file that they're made from isn't touched.
#pragma once

#include <array>
#include <cstdint>

namespace sf3tsoereborn::rules {

// Of the burst's object (type 0x85): 1 when it's a custom combo's. The last 0x20 bytes of an object are never used by the game, and cleared when it's
// let go of.
inline constexpr uint32_t kBurstOfCombo = 0x6F1;

inline constexpr int kBurstRows = 3, kBurstColours = 64;
// A colour is as the graphics card has it: 8 bits each of see-through, red, green and blue, from the top
using BurstRows = std::array<std::array<uint32_t, kBurstColours>, kBurstRows>;

// What the game makes of a colour in Stage/Ake3rd.ppg (0x82382C18): 1 bit for see-through and 5 for each of the others
constexpr uint32_t OnCard(uint16_t in_file)
{
    const auto part = [&](int from) { return uint32_t(in_file >> from & 31) * 255 / 31; };
    return (in_file & 0x8000 ? 0xFF000000 : 0) | part(10) << 16 | part(5) << 8 | part(0);
}

// The purple that the player chose: red goes to blue, blue and a little of the yellow go into the red, and most of the green is lost. So the white
// and grey parts stay as they are, the orange becomes violet and the yellow a pink. What's see-through stays so.
constexpr uint32_t PurpleOf(uint32_t colour)
{
    const int red = int(colour >> 16 & 255), green = int(colour >> 8 & 255), blue = int(colour & 255);
    const int to_red = (66 * red + 34 * blue + 12 * (green > blue ? green - blue : 0)) / 100, to_green = (38 * green + 62 * blue) / 100;
    return (colour & 0xFF000000) | uint32_t(to_red > 255 ? 255 : to_red) << 16 | uint32_t(to_green) << 8 | uint32_t(red);
}
constexpr BurstRows PurpleOf(const BurstRows& rows)
{
    BurstRows purple{};
    for (int row = 0; row < kBurstRows; ++row)
        for (int i = 0; i < kBurstColours; ++i) purple[row][i] = PurpleOf(rows[row][i]);
    return purple;
}

// Decides what to write, from what the textures have now. Nothing is known about them beforehand: whatever is there that isn't the purple that was
// written last is the game's own. So it's right as well after the game has made the textures anew for another match, and nothing has to be put back
// then.
class BurstLook {
public:
    // The burst was drawn, and `there` is what its rows have. Returns what they should have instead, or nothing when they're right.
    const BurstRows* Drawn(const BurstRows& there, bool of_combo)
    {
        if (!known_ || there != purple_) {
            known_ = true;
            own_ = there;
            purple_ = PurpleOf(there);
        }
        const BurstRows& wanted = of_combo ? purple_ : own_;
        return wanted == there ? nullptr : &wanted;
    }

private:
    bool known_ = false;
    BurstRows own_{}, purple_{};  // the game's colours, and ours made from them
};

// Once for each picture that's shown, between two of them, from the thread that draws: ModRegistry::RegisterTick
void ShowComboFinishLook();

}  // namespace sf3tsoereborn::rules
