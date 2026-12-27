// What Xbox Live gives a game that creates a session: an id, the host's address and a key. Standard library only, so
// tests/host can build it alone. The layouts and the id rule were checked against Dwreckgg's doa4-online (MIT) and Xenia
// (BSD); no code was copied.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace sf3tsoereborn::online {

inline constexpr uint32_t kXgiApp = 0xFB;
inline constexpr uint32_t kSessionCreate = 0x000B0010;
inline constexpr uint32_t kSessionSearchEx = 0x000B001C;

// XSESSION_INFO: id (8 bytes), host address (XNADDR, 36), key (16).
inline constexpr size_t kSessionInfoSize = 60;

// Writes a session hosted by this copy. The address is the one the toolkit gives as this console's own.
inline void WriteSessionInfo(std::span<uint8_t, kSessionInfoSize> info, uint64_t random) {
  std::fill(info.begin(), info.end(), uint8_t{0});
  for (int i = 0; i < 8; ++i) info[i] = uint8_t(random >> (56 - 8 * i));
  info[0] = 0x80;  // an online session between players
  info[8] = 127;
  info[11] = 1;
  std::fill_n(info.begin() + 18, 6, uint8_t{0xCC});
  for (int i = 0; i < 16; ++i) info[44 + i] = uint8_t(i);
}

struct HostRequest {
  uint32_t info;   // where the game wants the 60 bytes
  uint32_t nonce;  // where it wants an 8-byte random number
};

// Where to write, from an XSessionCreate message; nothing when the game is joining or gives no address.
inline std::optional<HostRequest> ReadHostRequest(std::span<const uint8_t> message) {
  if (message.size() < 28) return std::nullopt;
  const auto word = [&](size_t at) {
    return uint32_t(message[at]) << 24 | uint32_t(message[at + 1]) << 16 | uint32_t(message[at + 2]) << 8 |
           message[at + 3];
  };
  const HostRequest request{word(20), word(24)};
  if (!(word(4) & 1) || !request.info || !request.nonce) return std::nullopt;
  return request;
}

}  // namespace sf3tsoereborn::online
