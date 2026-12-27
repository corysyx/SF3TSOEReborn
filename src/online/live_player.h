// Who each copy is: a number, and from it an Xbox Live id (XUID) and a network address. Standard library only.
//
// Copies on one PC tell each other apart by loopback address: player n is 127.0.0.(10 + n), so every copy can use the
// game's own port. 127.0.0.1 itself is not used, because the game treats it as "this console" (0x826A9E4C).
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace sf3tsoereborn::online {

inline constexpr int kMaxPlayer = 8;
inline constexpr size_t kAddressSize = 36;  // XNADDR
using LiveAddress = std::array<uint8_t, kAddressSize>;

constexpr uint64_t PlayerXuid(int player) { return 0x00090000005F3000ull + uint64_t(player); }
constexpr uint64_t PlayerMachine(int player) { return 0xFA00000000533300ull + uint64_t(player); }

// The player's IP address, first number in the highest byte.
constexpr uint32_t PlayerIp(int player) { return 0x7F00000Au + uint32_t(player); }

constexpr std::optional<int> PlayerFromIp(uint32_t ip) {
  const uint32_t player = ip - 0x7F00000Au;
  if (player < 1 || player > uint32_t(kMaxPlayer)) return std::nullopt;
  return int(player);
}

// XNADDR: local address (4), online address (4), online port (2), network card address (6), online identity (20).
constexpr LiveAddress PlayerAddress(int player) {
  LiveAddress address{};
  const uint32_t ip = PlayerIp(player);
  for (int i = 0; i < 4; ++i) address[i] = address[4 + i] = uint8_t(ip >> (24 - 8 * i));
  address[8] = 0x03, address[9] = 0xE8;  // port 1000
  const std::array<uint8_t, 6> card = {0x02, 'S', 'F', '3', 0, uint8_t(player)};
  std::copy(card.begin(), card.end(), address.begin() + 10);
  address[kAddressSize - 1] = uint8_t(player);
  return address;
}

// The player an address belongs to; nothing for an address that isn't exactly one of ours.
constexpr std::optional<int> PlayerFromAddress(std::span<const uint8_t> address) {
  if (address.size() < kAddressSize) return std::nullopt;
  const int player = address[15];
  if (player < 1 || player > kMaxPlayer) return std::nullopt;
  const LiveAddress ours = PlayerAddress(player);
  if (!std::equal(ours.begin(), ours.end(), address.begin())) return std::nullopt;
  return player;
}

}  // namespace sf3tsoereborn::online
