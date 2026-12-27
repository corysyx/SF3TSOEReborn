// The code one player sends another. It holds where to find them: their internet address, their address at home, and the
// secret of this session. Standard library only.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace sf3tsoereborn::online {

struct NetAddress {
  uint32_t ip = 0;  // first number in the highest byte; 0 = not known
  uint16_t port = 0;
  bool Known() const { return ip != 0 && port != 0; }
  auto operator<=>(const NetAddress&) const = default;
};

struct JoinCode {
  enum class Kind : uint8_t { kHost = 0, kReply = 1 } kind = Kind::kHost;
  NetAddress internet, home;
  uint64_t token = 0;  // 40 bits
  bool operator==(const JoinCode&) const = default;
};

enum class CodeProblem { kNone, kTypo, kOtherVersion };

// 32 letters and digits in groups of four.
std::string WriteCode(const JoinCode& code);
// Takes small letters, spaces, dashes and line ends, and O, I, L for 0, 1, 1.
std::optional<JoinCode> ReadCode(std::string_view text, CodeProblem* problem = nullptr);

}  // namespace sf3tsoereborn::online
