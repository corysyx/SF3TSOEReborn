#include "link_wire.h"

#include <algorithm>

namespace sf3tsoereborn::online {

namespace {

constexpr std::array<uint8_t, 4> kMark = {'S', 'F', '3', 0xA1};  // the last byte is this packet format's version
constexpr size_t kHeader = 4 + 1 + 5;                            // mark, type, token

uint64_t Take(std::span<const uint8_t> bytes, size_t at, int size) {
  uint64_t value = 0;
  for (int i = 0; i < size; ++i) value = value << 8 | bytes[at + size_t(i)];
  return value;
}
void Put(std::span<uint8_t> bytes, size_t at, uint64_t value, int size) {
  for (int i = 0; i < size; ++i) bytes[at + size_t(i)] = uint8_t(value >> (8 * (size - 1 - i)));
}

constexpr uint32_t kStunCookie = 0x2112A442;

}  // namespace

std::vector<uint8_t> WritePacket(uint64_t token, Packet::Type type, std::span<const uint8_t> body) {
  std::vector<uint8_t> bytes(kHeader);
  std::copy(kMark.begin(), kMark.end(), bytes.begin());
  bytes[4] = uint8_t(type);
  Put(bytes, 5, token, 5);
  bytes.insert(bytes.end(), body.begin(), body.begin() + ptrdiff_t(std::min(body.size(), kMaxBody)));
  return bytes;
}

std::optional<Packet> ReadPacket(std::span<const uint8_t> bytes, uint64_t token) {
  if (bytes.size() < kHeader || bytes.size() > kHeader + kMaxBody) return std::nullopt;
  if (!std::equal(kMark.begin(), kMark.end(), bytes.begin()) || Take(bytes, 5, 5) != token) return std::nullopt;
  const auto body = bytes.subspan(kHeader);
  const auto type = Packet::Type(bytes[4]);
  bool right = false;
  switch (type) {
    case Packet::Type::kHello:
    case Packet::Type::kWelcome: right = body.size() >= 12; break;
    case Packet::Type::kRefused: right = body.size() == 1; break;
    case Packet::Type::kKnock:
    case Packet::Type::kBye: right = body.empty(); break;
    case Packet::Type::kColours:
    case Packet::Type::kSession: right = true; break;
    case Packet::Type::kGame: right = !body.empty(); break;
    case Packet::Type::kSessionSeen:
    case Packet::Type::kPing:
    case Packet::Type::kPong: right = body.size() == 4; break;
  }
  if (!right) return std::nullopt;
  return Packet{type, body};
}

std::array<uint8_t, 4> SessionSum(std::span<const uint8_t> session) {
  uint32_t sum = 2166136261u;  // FNV-1a
  for (const uint8_t byte : session) sum = (sum ^ byte) * 16777619u;
  std::array<uint8_t, 4> bytes{};
  Put(bytes, 0, sum, 4);
  return bytes;
}

namespace {
constexpr size_t kPartHead = 6, kPartBytes = 1300;  // under kMaxBody
constexpr size_t kMostParts = (kMostColours + kPartBytes - 1) / kPartBytes;
}  // namespace

std::vector<std::vector<uint8_t>> SplitColours(std::string_view whole) {
  std::vector<std::vector<uint8_t>> parts;
  if (whole.empty() || whole.size() > kMostColours) return parts;
  const auto sum = SessionSum({reinterpret_cast<const uint8_t*>(whole.data()), whole.size()});
  const size_t count = (whole.size() + kPartBytes - 1) / kPartBytes;
  for (size_t i = 0; i < count; ++i) {
    std::vector<uint8_t>& part = parts.emplace_back(sum.begin(), sum.end());
    part.push_back(uint8_t(i));
    part.push_back(uint8_t(count));
    const std::string_view bytes = whole.substr(i * kPartBytes, kPartBytes);
    part.insert(part.end(), bytes.begin(), bytes.end());
  }
  return parts;
}

std::optional<std::string> ColourParts::Add(std::span<const uint8_t> part) {
  if (part.size() <= kPartHead || part.size() > kPartHead + kPartBytes) return std::nullopt;
  std::array<uint8_t, 4> sum;
  std::copy_n(part.begin(), sum.size(), sum.begin());
  const size_t number = part[4], count = part[5];
  if (count < 1 || count > kMostParts || number >= count) return std::nullopt;
  if (sum != sum_ || parts_.size() != count) {
    sum_ = sum;
    parts_.assign(count, {});
  }
  parts_[number].assign(part.begin() + kPartHead, part.end());
  std::string whole;
  for (const std::string& each : parts_) {
    if (each.empty()) return std::nullopt;
    whole += each;
  }
  parts_.clear();
  if (SessionSum({reinterpret_cast<const uint8_t*>(whole.data()), whole.size()}) != sum) return std::nullopt;
  return whole;
}

constexpr size_t kGreetingHead = 21;

std::vector<uint8_t> WriteGreeting(const Greeting& greeting) {
  std::vector<uint8_t> body(kGreetingHead);
  Put(body, 0, greeting.version, 4);
  Put(body, 4, greeting.identity, 8);
  body[12] = greeting.packs;
  Put(body, 13, greeting.stages, 8);
  body.insert(body.end(), greeting.moves.begin(), greeting.moves.end());
  return body;
}

std::optional<Greeting> ReadGreeting(std::span<const uint8_t> body) {
  // One of another version may be shorter. Its version is all that counts, for the message that says so.
  if (body.size() < 12 || body.size() > kMaxBody) return std::nullopt;
  Greeting greeting{uint32_t(Take(body, 0, 4)), Take(body, 4, 8), {}};
  if (body.size() < kGreetingHead) {
    if (greeting.version == kOnlineVersion) return std::nullopt;
  } else {
    greeting.packs = body[12];
    greeting.stages = Take(body, 13, 8);
    greeting.moves.assign(body.begin() + kGreetingHead, body.end());
  }
  if (greeting.identity == 0 || greeting.identity >> 40) return std::nullopt;
  return greeting;
}

std::array<uint8_t, 20> StunRequest(const StunId& id) {
  std::array<uint8_t, 20> bytes{};
  Put(bytes, 0, 0x0001, 2);  // binding request, no attributes
  Put(bytes, 4, kStunCookie, 4);
  std::copy(id.begin(), id.end(), bytes.begin() + 8);
  return bytes;
}

std::optional<NetAddress> ReadStunAnswer(std::span<const uint8_t> bytes, const StunId& id) {
  if (bytes.size() < 20 || Take(bytes, 0, 2) != 0x0101 || Take(bytes, 4, 4) != kStunCookie) return std::nullopt;
  if (!std::equal(id.begin(), id.end(), bytes.begin() + 8)) return std::nullopt;
  const size_t end = 20 + size_t(Take(bytes, 2, 2));
  if (end > bytes.size()) return std::nullopt;
  std::optional<NetAddress> plain;
  for (size_t at = 20; at + 4 <= end;) {
    const auto type = uint32_t(Take(bytes, at, 2));
    const auto size = size_t(Take(bytes, at + 2, 2));
    at += 4;
    if (size > end - at) return std::nullopt;
    if ((type == 0x0020 || type == 0x0001) && size == 8 && bytes[at + 1] == 1) {  // (XOR-)MAPPED-ADDRESS, IPv4
      NetAddress address{uint32_t(Take(bytes, at + 4, 4)), uint16_t(Take(bytes, at + 2, 2))};
      if (type == 0x0020) return NetAddress{address.ip ^ kStunCookie, uint16_t(address.port ^ (kStunCookie >> 16))};
      plain = address;
    }
    at += (size + 3) & ~size_t{3};
  }
  return plain;
}

}  // namespace sf3tsoereborn::online
