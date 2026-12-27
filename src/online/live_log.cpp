// See live_log.h.

#include "live_log.h"

#include <cstdio>

namespace sf3tsoereborn::online {

namespace {

std::string Hex(uint32_t value) {
  char text[16];
  std::snprintf(text, sizeof(text), "0x%x", static_cast<unsigned>(value));
  return text;
}

}  // namespace

std::string FormatCall(std::string_view name, std::span<const uint32_t> args, uint32_t result) {
  std::string line(name);
  for (uint32_t arg : args) {
    line += ' ';
    line += Hex(arg);
  }
  return line + " -> " + Hex(result);
}

// Names as the toolkit's xgi_app.cpp logs them.
std::string_view XgiMessageName(uint32_t message) {
  switch (message) {
    case 0x000B0006: return "XUserSetContext";
    case 0x000B0007: return "XUserSetProperty";
    case 0x000B0008: return "XUserWriteAchievements";
    case 0x000B0010: return "XSessionCreate";
    case 0x000B0011: return "XSessionDelete";
    case 0x000B0012: return "XSessionJoin";
    case 0x000B0013: return "XSessionLeave";
    case 0x000B0014: return "XSessionStart";
    case 0x000B0015: return "XSessionEnd";
    case 0x000B0016: return "XSessionSearch";
    case 0x000B0018: return "XSessionModify";
    case 0x000B0019: return "XSessionGetInvitationData";
    case 0x000B001A: return "XSessionArbitrationRegister";
    case 0x000B001B: return "XSessionSearchByID";
    case 0x000B001C: return "XSessionSearchEx";
    case 0x000B001D: return "XSessionGetDetails";
    case 0x000B001E: return "XSessionMigrateHost";
    case 0x000B001F: return "XSessionModifySkill";
    case 0x000B0020: return "XUserResetStatsView";
    case 0x000B0021: return "XUserReadStats";
    case 0x000B0025: return "XSessionWriteStats";
    case 0x000B0026: return "XSessionFlushStats";
    case 0x000B0036: return "XInvalidateGamerTileCache";
    case 0x000B003D: return "XUserGetANID";
    case 0x000B0041: return "XGIUserGetContext";
    case 0x000B0060: return "XSessionSearchByIds";
    case 0x000B0065: return "XSessionSearchWeighted";
    default: return "";
  }
}

std::string DescribeMessage(uint32_t app, uint32_t message, std::span<const uint8_t> buffer) {
  std::string text = " ";
  const std::string_view name = app == 0xFB ? XgiMessageName(message) : std::string_view();
  text += name.empty() ? "message " + Hex(message) : std::string(name);
  text += " [";
  const size_t words = buffer.size() / 4;
  for (size_t i = 0; i < words && i < kMaxWords; ++i) {
    const uint8_t* p = buffer.data() + i * 4;
    if (i) text += ' ';
    char word[16];
    std::snprintf(word, sizeof(word), "%02x%02x%02x%02x", p[0], p[1], p[2], p[3]);
    text += word;
  }
  if (words > kMaxWords) text += " ...";
  return text + "]";
}

void CallFolder::Emit(std::vector<std::string>& out, std::string line) {
  if (written_ < max_lines_) {
    ++written_;
    out.push_back(std::move(line));
  } else if (!limit_told_) {
    limit_told_ = true;
    out.push_back("log limit reached");
  }
}

std::vector<std::string> CallFolder::Add(std::string_view key, std::string line) {
  std::vector<std::string> out;
  if (limit_told_) return out;
  auto it = last_.find(key);
  if (it == last_.end()) {
    it = last_.emplace(std::string(key), Last{}).first;
  } else if (it->second.line == line) {
    ++it->second.repeats;
    return out;
  }
  if (it->second.repeats) {
    Emit(out, "  (" + std::string(key) + ": last answer given " + std::to_string(it->second.repeats + 1) + " times)");
  }
  it->second.line = line;
  it->second.repeats = 0;
  Emit(out, std::move(line));
  return out;
}

std::vector<std::string> CallFolder::Flush() {
  std::vector<std::string> out;
  for (auto& [key, last] : last_) {
    if (last.repeats) {
      Emit(out, "  (" + key + ": last answer given " + std::to_string(last.repeats + 1) + " times)");
      last.repeats = 0;
    }
  }
  return out;
}

}  // namespace sf3tsoereborn::online
