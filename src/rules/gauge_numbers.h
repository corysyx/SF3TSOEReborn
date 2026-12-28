// The two numbers at the Super Arts Gauge: the stocks stored and the most there can be. The game has pictures for 0 to 4 and 1 to 3
// and beyond those shows whatever comes next in its list, such as a small 1 for five stocks or a II for a most of five. This makes the
// missing ones from other digits in the same picture file, sized and coloured to match. Works on the game's memory alone.
#pragma once

#include <cstdint>

namespace sf3tsoereborn::rules {

// `room` is this many bytes of the game's memory, for the pictures made here; they're made again each time.
inline constexpr uint32_t kNumberRoom = 5 * 140;
// After 0x82200F70 has decided what the gauges show in this frame.
void FixGaugeNumbers(uint8_t* base, uint32_t room);

}  // namespace sf3tsoereborn::rules
