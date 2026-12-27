#include "join_code.h"

#include <array>

namespace sf3tsoereborn::online {

namespace {

constexpr std::string_view kLetters = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";  // 32, without I, L, O and U
constexpr uint8_t kVersion = 1;
constexpr size_t kBytes = 20;  // version and kind 1, internet 6, home 6, token 5, checksum 2
using Bytes = std::array<uint8_t, kBytes>;

uint16_t Checksum(const Bytes& bytes) {  // CRC-16/CCITT: finds any one wrong letter
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < kBytes - 2; ++i) {
    crc = uint16_t(crc ^ bytes[i] << 8);
    for (int bit = 0; bit < 8; ++bit) crc = uint16_t(crc & 0x8000 ? crc << 1 ^ 0x1021 : crc << 1);
  }
  return crc;
}

}  // namespace

std::string WriteCode(const JoinCode& code) {
  Bytes bytes{};
  size_t at = 0;
  const auto put = [&](uint64_t value, int size) {
    for (int i = size - 1; i >= 0; --i) bytes[at++] = uint8_t(value >> (8 * i));
  };
  put(uint64_t(kVersion << 4 | int(code.kind)), 1);
  for (const NetAddress& address : {code.internet, code.home}) {
    put(address.ip, 4);
    put(address.port, 2);
  }
  put(code.token, 5);
  put(Checksum(bytes), 2);

  std::string text;
  uint32_t bits = 0;
  int have = 0, letters = 0;
  for (const uint8_t byte : bytes) {
    bits = bits << 8 | byte;
    have += 8;
    while (have >= 5) {
      have -= 5;
      if (letters && letters % 4 == 0) text += '-';
      text += kLetters[bits >> have & 31];
      ++letters;
    }
  }
  return text;
}

std::optional<JoinCode> ReadCode(std::string_view text, CodeProblem* problem) {
  CodeProblem ignored;
  CodeProblem& why = problem ? *problem : ignored;
  why = CodeProblem::kTypo;
  Bytes bytes{};
  uint32_t bits = 0;
  int have = 0;
  size_t at = 0;
  for (char c : text) {
    if (c == '-' || c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
    if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    if (c == 'O') c = '0';
    if (c == 'I' || c == 'L') c = '1';
    const size_t value = kLetters.find(c);
    if (value == std::string_view::npos || at == kBytes) return std::nullopt;
    bits = bits << 5 | uint32_t(value);
    have += 5;
    if (have >= 8) {
      have -= 8;
      bytes[at++] = uint8_t(bits >> have);
    }
  }
  if (at != kBytes || have != 0) return std::nullopt;
  if (Checksum(bytes) != (bytes[kBytes - 2] << 8 | bytes[kBytes - 1])) return std::nullopt;
  if (bytes[0] >> 4 != kVersion || (bytes[0] & 15) > 1) {
    why = CodeProblem::kOtherVersion;
    return std::nullopt;
  }
  at = 1;
  const auto take = [&](int size) {
    uint64_t value = 0;
    for (int i = 0; i < size; ++i) value = value << 8 | bytes[at++];
    return value;
  };
  JoinCode code;
  code.kind = JoinCode::Kind(bytes[0] & 15);
  for (NetAddress* address : {&code.internet, &code.home}) {
    address->ip = uint32_t(take(4));
    address->port = uint16_t(take(2));
  }
  code.token = take(5);
  why = CodeProblem::kNone;
  return code;
}

}  // namespace sf3tsoereborn::online
