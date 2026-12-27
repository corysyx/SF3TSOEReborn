// What Xbox Live keeps about a game session: its id, host address, key, places, and the settings players search by.
// Standard library only. Layouts and the id rule were checked against Dwreckgg's doa4-online (MIT) and Xenia (BSD); no
// code was copied.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "live_player.h"

namespace sf3tsoereborn::online {

inline constexpr uint32_t kXgiApp = 0xFB;
inline constexpr uint32_t kSetContext = 0x000B0006;
inline constexpr uint32_t kSetProperty = 0x000B0007;
inline constexpr uint32_t kSessionCreate = 0x000B0010;
inline constexpr uint32_t kSessionDelete = 0x000B0011;
inline constexpr uint32_t kSessionJoin = 0x000B0012;
inline constexpr uint32_t kSessionLeave = 0x000B0013;
inline constexpr uint32_t kSessionSearchEx = 0x000B001C;

inline constexpr uint32_t kGameTypeContext = 0x800A;  // 0 ranked match, 1 player match

// XSESSION_INFO: id (8 bytes), host address (XNADDR, 36), key (16).
inline constexpr size_t kSessionInfoSize = 60;
using SessionInfo = std::array<uint8_t, kSessionInfoSize>;

inline uint32_t Load32(std::span<const uint8_t> bytes, size_t at) {
  return uint32_t(bytes[at]) << 24 | uint32_t(bytes[at + 1]) << 16 | uint32_t(bytes[at + 2]) << 8 | bytes[at + 3];
}
inline void Store32(std::span<uint8_t> bytes, size_t at, uint32_t value) {
  for (int i = 0; i < 4; ++i) bytes[at + i] = uint8_t(value >> (24 - 8 * i));
}

// A new session hosted at `host`.
inline SessionInfo MakeSessionInfo(const LiveAddress& host, uint64_t random) {
  SessionInfo info{};
  for (int i = 0; i < 8; ++i) info[i] = uint8_t(random >> (56 - 8 * i));
  info[0] = 0x80;  // an online session between players
  std::copy(host.begin(), host.end(), info.begin() + 8);
  for (int i = 0; i < 16; ++i) info[44 + i] = uint8_t(i);
  return info;
}

struct HostRequest {
  uint32_t public_slots, private_slots;
  uint32_t info;   // where the game wants the 60 bytes
  uint32_t nonce;  // where it wants an 8-byte random number
};

// An XSessionCreate message; nothing when the game is joining or gives no address.
inline std::optional<HostRequest> ReadHostRequest(std::span<const uint8_t> message) {
  if (message.size() < 28) return std::nullopt;
  const HostRequest request{Load32(message, 8), Load32(message, 12), Load32(message, 20), Load32(message, 24)};
  if (!(Load32(message, 4) & 1) || !request.info || !request.nonce) return std::nullopt;
  return request;
}

// An XSessionCreate message: where the game keeps the 60 bytes of the session it's joining; nothing when it's hosting.
inline std::optional<uint32_t> ReadJoinRequest(std::span<const uint8_t> message) {
  if (message.size() < 28 || Load32(message, 4) & 1 || !Load32(message, 20)) return std::nullopt;
  return Load32(message, 20);
}

struct HostedSession {
  SessionInfo info{};
  uint32_t public_slots = 0, private_slots = 0, filled = 0;
  std::map<uint32_t, uint32_t> contexts;
  std::map<uint32_t, uint32_t> properties;  // 32-bit values only, the one kind this game uses
  std::string rules;  // the host's match rules, as rules::ToText gives them; empty = arcade. Not shown to the game

  bool Full() const { return filled >= public_slots + private_slots; }
  bool operator==(const HostedSession&) const = default;
};

// A session as file contents, and back. Damaged contents give nothing.
std::string PackSession(const HostedSession& session);
std::optional<HostedSession> UnpackSession(std::string_view bytes);

// The contexts a search asks for: `count` pairs of id and value.
std::map<uint32_t, uint32_t> ReadContexts(std::span<const uint8_t> bytes, size_t count);

// Whether a search for `wanted` should show this session: the same game type, and a free place.
bool Matches(const HostedSession& session, const std::map<uint32_t, uint32_t>& wanted);

// Writes search results the way XSessionSearch does, into a game buffer that starts at `address`. Results that don't
// fit are left out. Returns how many were written.
size_t WriteSearchResults(std::span<uint8_t> buffer, uint32_t address, std::span<const HostedSession> sessions);

}  // namespace sf3tsoereborn::online
