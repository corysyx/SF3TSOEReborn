#include "live_session.h"

namespace sf3tsoereborn::online {

namespace {

constexpr std::string_view kMagic = "SF3S0002";
constexpr size_t kMaxSettings = 64;  // contexts, and properties, in one session
constexpr size_t kMaxRules = 400;    // every switch changed takes less

uint32_t Checksum(std::string_view bytes) {  // FNV-1a
  uint32_t sum = 2166136261u;
  for (const char c : bytes) sum = (sum ^ uint8_t(c)) * 16777619u;
  return sum;
}

void Put(std::string& out, uint32_t value) {
  for (int i = 0; i < 4; ++i) out.push_back(char(value >> (24 - 8 * i)));
}

struct Reader {
  std::string_view left;
  bool ok = true;
  uint32_t Next() {
    if (left.size() < 4) {
      ok = false;
      return 0;
    }
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) value = value << 8 | uint8_t(left[i]);
    left.remove_prefix(4);
    return value;
  }
  std::map<uint32_t, uint32_t> Settings() {
    std::map<uint32_t, uint32_t> settings;
    const uint32_t count = Next();
    if (count > kMaxSettings) ok = false;
    for (uint32_t i = 0; ok && i < count; ++i) {
      const uint32_t id = Next();
      settings[id] = Next();
    }
    return settings;
  }
};

constexpr size_t kResultSize = 92;    // XSESSION_SEARCHRESULT
constexpr size_t kPropertySize = 24;  // XUSER_PROPERTY
constexpr size_t kContextSize = 8;    // XUSER_CONTEXT

}  // namespace

std::string PackSession(const HostedSession& session) {
  std::string out(kMagic);
  out.append(session.info.begin(), session.info.end());
  Put(out, session.public_slots);
  Put(out, session.private_slots);
  Put(out, session.filled);
  for (const auto* settings : {&session.contexts, &session.properties}) {
    Put(out, uint32_t(settings->size()));
    for (const auto& [id, value] : *settings) {
      Put(out, id);
      Put(out, value);
    }
  }
  const std::string_view rules = std::string_view(session.rules).substr(0, kMaxRules);
  Put(out, uint32_t(rules.size()));
  out += rules;
  Put(out, Checksum(out));
  return out;
}

std::optional<HostedSession> UnpackSession(std::string_view bytes) {
  if (bytes.size() < kMagic.size() + kSessionInfoSize + 4 || !bytes.starts_with(kMagic)) return std::nullopt;
  Reader end{bytes.substr(bytes.size() - 4)};
  bytes.remove_suffix(4);
  if (end.Next() != Checksum(bytes)) return std::nullopt;
  bytes.remove_prefix(kMagic.size());
  HostedSession session;
  std::copy_n(bytes.begin(), kSessionInfoSize, session.info.begin());
  Reader reader{bytes.substr(kSessionInfoSize)};
  session.public_slots = reader.Next();
  session.private_slots = reader.Next();
  session.filled = reader.Next();
  session.contexts = reader.Settings();
  session.properties = reader.Settings();
  const uint32_t rules = reader.Next();
  if (!reader.ok || rules > kMaxRules || reader.left.size() != rules) return std::nullopt;
  session.rules = reader.left;
  return session;
}

std::map<uint32_t, uint32_t> ReadContexts(std::span<const uint8_t> bytes, size_t count) {
  std::map<uint32_t, uint32_t> contexts;
  for (size_t i = 0; i < count && (i + 1) * kContextSize <= bytes.size(); ++i) {
    contexts[Load32(bytes, i * kContextSize)] = Load32(bytes, i * kContextSize + 4);
  }
  return contexts;
}

bool Matches(const HostedSession& session, const std::map<uint32_t, uint32_t>& wanted) {
  if (session.Full()) return false;
  const auto asked = wanted.find(kGameTypeContext);
  const auto hosted = session.contexts.find(kGameTypeContext);
  return asked == wanted.end() || hosted == session.contexts.end() || asked->second == hosted->second;
}

size_t WriteSearchResults(std::span<uint8_t> buffer, uint32_t address, std::span<const HostedSession> sessions) {
  if (buffer.size() < 8) return 0;
  size_t count = 0, needed = 8;
  for (const HostedSession& session : sessions) {
    needed += kResultSize + session.properties.size() * kPropertySize + session.contexts.size() * kContextSize + 8;
    if (needed > buffer.size()) break;
    ++count;
  }
  // The list of results first, then each one's properties and contexts, starting on a multiple of 8.
  size_t next = (8 + count * kResultSize + 7) & ~size_t{7};
  Store32(buffer, 0, uint32_t(count));
  Store32(buffer, 4, count ? address + 8 : 0);
  for (size_t i = 0; i < count; ++i) {
    const HostedSession& session = sessions[i];
    const auto result = buffer.subspan(8 + i * kResultSize, kResultSize);
    std::copy(session.info.begin(), session.info.end(), result.begin());
    const uint32_t filled = std::min(session.filled, session.public_slots);
    Store32(result, 60, session.public_slots - filled);
    Store32(result, 64, session.private_slots);
    Store32(result, 68, filled);
    Store32(result, 72, 0);
    Store32(result, 76, uint32_t(session.properties.size()));
    Store32(result, 80, uint32_t(session.contexts.size()));
    Store32(result, 84, session.properties.empty() ? 0 : address + uint32_t(next));
    for (const auto& [id, value] : session.properties) {
      const auto entry = buffer.subspan(next, kPropertySize);
      std::fill(entry.begin(), entry.end(), uint8_t{0});
      Store32(entry, 0, id);
      entry[8] = uint8_t(id >> 28);  // the type is part of the id
      Store32(entry, 16, value);
      next += kPropertySize;
    }
    Store32(result, 88, session.contexts.empty() ? 0 : address + uint32_t(next));
    for (const auto& [id, value] : session.contexts) {
      Store32(buffer, next, id);
      Store32(buffer, next + 4, value);
      next += kContextSize;
    }
  }
  return count;
}

}  // namespace sf3tsoereborn::online
