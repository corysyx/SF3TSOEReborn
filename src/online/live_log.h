// Turns the game's Xbox Live calls into short log lines. Standard library only, so tests/host can build it alone.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::online {

// "<name> 0x.. 0x.. -> 0x<result>"
std::string FormatCall(std::string_view name, std::span<const uint32_t> args, uint32_t result);

// The name of an Xbox Live session message (application 0xFB), or "" when unknown.
std::string_view XgiMessageName(uint32_t message);

// " <XgiMessageName> [<buffer as 32-bit words>]": what an application message carries. An unknown message gives its
// number. The buffer is shown up to kMaxWords words.
inline constexpr size_t kMaxWords = 16;
std::string DescribeMessage(uint32_t app, uint32_t message, std::span<const uint8_t> buffer);

// Keeps the log short: a line is written only when it differs from the last line with the same key, so a call the game
// makes every frame appears once until its answer changes.
class CallFolder {
 public:
  explicit CallFolder(size_t max_lines) : max_lines_(max_lines) {}
  // The lines to write now, often none.
  std::vector<std::string> Add(std::string_view key, std::string line);
  // Repeat counts not written yet.
  std::vector<std::string> Flush();

 private:
  struct Last {
    std::string line;
    uint64_t repeats = 0;
  };
  void Emit(std::vector<std::string>& out, std::string line);
  size_t max_lines_;
  size_t written_ = 0;
  bool limit_told_ = false;
  std::map<std::string, Last, std::less<>> last_;
};

}  // namespace sf3tsoereborn::online
