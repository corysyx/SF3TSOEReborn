#include <random>
#include <string>

#include "check.h"
#include "online/join_code.h"
#include "online/link_wire.h"

using namespace sf3tsoereborn::online;

namespace {

std::mt19937 g_random(3);

void Codes() {
  const JoinCode code{JoinCode::Kind::kHost, {0x52A41B07, 27330}, {0xC0A80117, 27330}, 0x0123456789};
  const std::string text = WriteCode(code);
  CHECK(text.size() == 39 && text[4] == '-');
  CHECK(ReadCode(text) == code);
  std::string messy = "  ";
  for (const char c : text) messy += c == '0' ? 'o' : c == '1' ? 'l' : c == '-' ? ' ' : char(std::tolower(c));
  CHECK(ReadCode(messy + "\r\n") == code);
  JoinCode reply = code;
  reply.kind = JoinCode::Kind::kReply;
  reply.home = {};
  CHECK(ReadCode(WriteCode(reply)) == reply);

  // Any one wrong letter is found, and so are two swapped ones.
  CodeProblem problem;
  const std::string letters = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '-') continue;
    for (const char c : letters) {
      std::string wrong = text;
      if (wrong[i] == c) continue;
      wrong[i] = c;
      CHECK(!ReadCode(wrong, &problem) && problem == CodeProblem::kTypo);
    }
    CHECK(!ReadCode(text.substr(0, i)));
    if (i + 1 < text.size() && text[i + 1] != '-' && text[i + 1] != text[i]) {
      std::string swapped = text;
      std::swap(swapped[i], swapped[i + 1]);
      CHECK(!ReadCode(swapped));
    }
  }
  CHECK(!ReadCode("") && !ReadCode("hello, want to play?") && !ReadCode(text + "0") && !ReadCode(text + text));
}

void Packets() {
  const uint64_t token = 0xABCDEF0123;
  const std::vector<uint8_t> body(1264, 7);
  auto bytes = WritePacket(token, Packet::Type::kGame, body);
  const auto packet = ReadPacket(bytes, token);
  CHECK(packet && packet->type == Packet::Type::kGame && std::equal(body.begin(), body.end(), packet->body.begin()));
  CHECK(!ReadPacket(bytes, token + 1));
  CHECK(!ReadPacket(WritePacket(token, Packet::Type::kGame), token));   // empty
  CHECK(!ReadPacket(WritePacket(token, Packet::Type::kPing, std::vector<uint8_t>(3)), token));
  CHECK(!ReadPacket(WritePacket(token, Packet::Type(0)), token) && !ReadPacket(WritePacket(token, Packet::Type(10)), token));
  CHECK(!ReadPacket(std::vector<uint8_t>(3000, 'S'), token));
  const auto hello = WriteGreeting({kOnlineVersion, 77, {}});
  CHECK(ReadPacket(WritePacket(token, Packet::Type::kHello, hello), token));
  CHECK(ReadGreeting(hello) && ReadGreeting(hello)->identity == 77);
  const auto with_moves = WriteGreeting({kOnlineVersion, 77, std::string(860, 'm')});
  const auto arrived = WritePacket(token, Packet::Type::kWelcome, with_moves);
  CHECK(ReadPacket(arrived, token) && ReadGreeting(ReadPacket(arrived, token)->body)->moves == std::string(860, 'm') && ReadGreeting(hello)->moves.empty());
  CHECK(!ReadGreeting(std::span(hello).first(11)) && !ReadGreeting(std::span(hello).first(12)));
  // One from before the colour packs' byte is still read, to say that the versions differ.
  const auto older = WriteGreeting({kOnlineVersion - 1, 77, {}});
  CHECK(ReadGreeting(std::span(older).first(12)) && ReadGreeting(std::span(older).first(12))->version == kOnlineVersion - 1);
  CHECK(ReadGreeting(WriteGreeting({kOnlineVersion, 77, "moves", 6}))->packs == 6 && ReadGreeting(WriteGreeting({kOnlineVersion, 77, "moves", 6}))->moves == "moves");
  // The old stages, all 64 bits of them, between the packs and the moves; one from before them is still read for its version.
  const auto with_stages = ReadGreeting(WriteGreeting({kOnlineVersion, 77, "moves", 6, 0x8000000100000003}));
  CHECK(with_stages && with_stages->stages == 0x8000000100000003 && with_stages->packs == 6 && with_stages->moves == "moves");
  CHECK(ReadGreeting(hello)->stages == 0 && !ReadGreeting(std::span(hello).first(20)) && ReadGreeting(std::span(older).first(20)));
  CHECK(!ReadGreeting(WriteGreeting({kOnlineVersion, 0, {}})) && !ReadGreeting(WriteGreeting({kOnlineVersion, 1ull << 40, {}})));
}

void Stun() {
  const StunId id = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  CHECK(StunRequest(id)[1] == 1 && StunRequest(id)[4] == 0x21);
  // RFC 5769's sample: 192.0.2.1, port 32853, after a SOFTWARE attribute of an odd length.
  std::vector<uint8_t> answer = {1, 1, 0, 28, 0x21, 0x12, 0xA4, 0x42};
  answer.insert(answer.end(), id.begin(), id.end());
  const uint8_t rest[] = {0x80, 0x22, 0, 11, 't', 'e', 's', 't', ' ', 'v', 'e', 'c', 't', 'o', 'r', ' ',
                          0,    0x20, 0, 8,  0,   1,   0xA1, 0x47, 0xE1, 0x12, 0xA6, 0x43};
  answer.insert(answer.end(), std::begin(rest), std::end(rest));
  CHECK(ReadStunAnswer(answer, id) == NetAddress{0xC0000201, 32853});
  StunId other = id;
  other[0] = 9;
  CHECK(!ReadStunAnswer(answer, other));  // somebody else's answer
  for (size_t size = 0; size < answer.size(); ++size) CHECK(!ReadStunAnswer(std::span(answer).first(size), id));
  // Random damage never reads outside (the sanitizer build looks), whatever it gives.
  for (int i = 0; i < 200000; ++i) {
    std::vector<uint8_t> damaged = answer;
    for (int n = 0; n < 3; ++n) damaged[g_random() % damaged.size()] = uint8_t(g_random());
    damaged.resize(g_random() % (damaged.size() + 1));
    damaged.shrink_to_fit();
    ReadStunAnswer(damaged, id);
    if (const auto packet = ReadPacket(damaged, 5)) CHECK(false);
  }
}

void Colours() {
  std::string whole;
  for (int i = 0; i < 3000; ++i) whole += char(g_random());
  auto parts = SplitColours(whole);
  CHECK(parts.size() == 3 && SplitColours("a").size() == 1 && SplitColours("").empty());
  CHECK(SplitColours(std::string(kMostColours, 'x')).size() == 4 && SplitColours(std::string(kMostColours + 1, 'x')).empty());
  for (const auto& part : SplitColours(std::string(kMostColours, 'x'))) CHECK(part.size() <= kMaxBody);
  ColourParts in;
  CHECK(!in.Add(parts[2]) && !in.Add(parts[0]) && !in.Add(parts[0]) && in.Add(parts[1]) == whole);  // any order, one twice
  // One of something newer in between starts over
  CHECK(!in.Add(parts[0]) && in.Add(SplitColours("new")[0]) == "new" && !in.Add(parts[1]) && !in.Add(parts[2]) && in.Add(parts[0]) == whole);
  auto damaged = parts;
  damaged[1].back() ^= 1;
  CHECK(!in.Add(damaged[0]) && !in.Add(damaged[1]) && !in.Add(damaged[2]));
  for (int i = 0; i < 20000; ++i) {
    auto part = parts[g_random() % 3];
    part[g_random() % 8] = uint8_t(g_random());
    part.resize(g_random() % (part.size() + 1));
    if (const auto out = in.Add(part)) CHECK(out == whole);
  }
}

}  // namespace

int main() {
  Colours();
  Codes();
  Packets();
  Stun();
  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
