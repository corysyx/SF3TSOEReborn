// Who a player is, and where the game finds them. Standard library only.
//
// Identity: a 40-bit number, different on every PC. The player's Xbox Live id (XUID) and address record (XNADDR) are made
// from it, so they mean the same on both PCs of a match.
//
// Where: the game only ever talks to loopback addresses, always on its own port. 127.0.0.(10 + n) is place n on this PC:
// this copy, another copy, or the link that stands in for a player at another home (link.h). 127.0.0.1 is not used,
// because the game treats it as "this console" (0x826A9E4C).
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace sf3tsoereborn::online {

inline constexpr int kMaxCopies = 4;  // copies on one PC: places 1 to 4
inline constexpr int kMaxPlace = 2 * kMaxCopies;
inline constexpr uint16_t kGamePort = 1000;
inline constexpr uint64_t kIdentityMask = 0xFFFFFFFFFFull;

inline constexpr size_t kAddressSize = 36;  // XNADDR
using LiveAddress = std::array<uint8_t, kAddressSize>;

// The identity of copy n in a test with several copies on one PC.
constexpr uint64_t CopyIdentity(int copy) { return 0x5F30000000ull + uint64_t(copy); }

constexpr uint64_t PlayerXuid(uint64_t identity) { return 0x0009000000000000ull | identity; }
constexpr uint64_t PlayerMachine(uint64_t identity) { return 0xFA00000000000000ull | identity; }

// XNADDR: local address (4), online address (4), online port (2), network card address (6), online identity (20). The two
// IP addresses only have to differ between players: nothing is ever sent to them.
constexpr LiveAddress PlayerAddress(uint64_t identity) {
  LiveAddress address{};
  std::array<uint8_t, 5> id{};
  for (int i = 0; i < 5; ++i) id[i] = uint8_t(identity >> (32 - 8 * i));
  for (int at : {0, 4}) {
    address[at] = 10;
    address[at + 1] = uint8_t(id[2] ^ id[0]), address[at + 2] = uint8_t(id[3] ^ id[1]), address[at + 3] = id[4];
  }
  address[8] = kGamePort >> 8, address[9] = kGamePort & 255;
  address[10] = 0x02;
  std::copy(id.begin(), id.end(), address.begin() + 11);
  address[16] = 'S', address[17] = 'F', address[18] = '3';
  std::copy(id.begin(), id.end(), address.begin() + 31);
  return address;
}

// The identity in an address record; nothing for a record that isn't exactly one of ours.
constexpr std::optional<uint64_t> IdentityFromAddress(std::span<const uint8_t> address) {
  if (address.size() < kAddressSize) return std::nullopt;
  uint64_t identity = 0;
  for (int i = 0; i < 5; ++i) identity = identity << 8 | address[31 + i];
  const LiveAddress ours = PlayerAddress(identity);
  if (!identity || !std::equal(ours.begin(), ours.end(), address.begin())) return std::nullopt;
  return identity;
}

// A place's IP address, first number in the highest byte.
constexpr uint32_t PlaceIp(int place) { return 0x7F00000Au + uint32_t(place); }
// Where copy n's link puts the player at the other home.
constexpr int LinkPlace(int copy) { return copy + kMaxCopies; }
constexpr std::optional<int> PlaceFromIp(uint32_t ip) {
  const uint32_t place = ip - 0x7F00000Au;
  if (place < 1 || place > uint32_t(kMaxPlace)) return std::nullopt;
  return int(place);
}

}  // namespace sf3tsoereborn::online
