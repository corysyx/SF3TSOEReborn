#include "check.h"
#include "online/live_session.h"

using namespace sf3tsoereborn::online;

namespace {

HostedSession Example(int player, uint32_t type) {
  HostedSession session;
  session.info = MakeSessionInfo(PlayerAddress(player), 0x1122334455667788);
  session.public_slots = 8;
  session.filled = 1;
  session.contexts = {{0x800A, type}, {0x800B, 0}};
  session.properties = {{0x1000002C, 7}, {0x10000029, 0xFFFFFFFF}};
  session.rules = "0=0,38=3";
  return session;
}

void Info() {
  const SessionInfo info = MakeSessionInfo(PlayerAddress(2), 0x1122334455667788);
  const std::array<uint8_t, 8> id = {0x80, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};  // 0x80: online, between players
  CHECK(std::equal(id.begin(), id.end(), info.begin()));
  CHECK(IdentityFromAddress(std::span(info).subspan(8)) == 2);
  for (int i = 0; i < 16; ++i) CHECK(info[44 + i] == i);
}

void Create() {
  std::array<uint8_t, 28> request{};
  Store32(request, 4, 0x2F);
  Store32(request, 8, 8);
  Store32(request, 20, 0x8335E430);
  Store32(request, 24, 0x8335E470);
  const auto hosted = ReadHostRequest(request);
  CHECK(hosted && hosted->info == 0x8335E430 && hosted->nonce == 0x8335E470);
  CHECK(hosted && hosted->public_slots == 8 && hosted->private_slots == 0);
  CHECK(!ReadHostRequest(std::span(request).first(27)));
  Store32(request, 4, 0x2E);  // joining, not hosting
  CHECK(!ReadHostRequest(request));
  CHECK(ReadJoinRequest(request) == 0x8335E430);
  Store32(request, 4, 0x2F);
  CHECK(!ReadJoinRequest(request));
  Store32(request, 24, 0);  // nowhere to write
  CHECK(!ReadHostRequest(request));
}

void Pack() {
  const HostedSession session = Example(1, 1);
  const std::string bytes = PackSession(session);
  CHECK(UnpackSession(bytes) == session);
  for (size_t i = 0; i < bytes.size(); ++i) {
    CHECK(!UnpackSession(bytes.substr(0, i)));  // cut short
    std::string damaged = bytes;
    damaged[i] = char(damaged[i] ^ 0x40);
    CHECK(!UnpackSession(damaged));
  }
  CHECK(!UnpackSession(bytes + '\0'));
  HostedSession arcade = session;
  arcade.rules.clear();
  CHECK(UnpackSession(PackSession(arcade)) == arcade);
}

void Search() {
  HostedSession session = Example(1, 1);
  CHECK(Matches(session, {{0x800A, 1}}));
  CHECK(Matches(session, {}));
  CHECK(!Matches(session, {{0x800A, 0}}));  // a ranked search doesn't show a player match
  session.filled = 8;
  CHECK(!Matches(session, {{0x800A, 1}}));  // full
  std::array<uint8_t, 16> asked{};
  Store32(asked, 0, 0x800A);
  Store32(asked, 4, 1);
  Store32(asked, 8, 0x800B);
  CHECK(ReadContexts(asked, 2) == (std::map<uint32_t, uint32_t>{{0x800A, 1}, {0x800B, 0}}));
  CHECK(ReadContexts(asked, 50).size() == 2);  // never past the end
}

void Results() {
  const std::array sessions = {Example(1, 1), Example(3, 1)};
  std::vector<uint8_t> buffer(0x400, 0xAA);
  CHECK(WriteSearchResults(buffer, 0x40001000, sessions) == 2);
  CHECK(Load32(buffer, 0) == 2 && Load32(buffer, 4) == 0x40001008);
  for (size_t i = 0; i < 2; ++i) {
    const auto result = std::span<const uint8_t>(buffer).subspan(8 + 92 * i);
    CHECK(IdentityFromAddress(result.subspan(8)) == uint64_t(i ? 3 : 1));
    CHECK(Load32(result, 60) == 7 && Load32(result, 64) == 0 && Load32(result, 68) == 1 && Load32(result, 72) == 0);
    CHECK(Load32(result, 76) == 2 && Load32(result, 80) == 2);
    const uint32_t properties = Load32(result, 84) - 0x40001000, contexts = Load32(result, 88) - 0x40001000;
    CHECK(properties % 8 == 0 && contexts == properties + 48);
    CHECK(Load32(buffer, properties) == 0x10000029 && buffer[properties + 8] == 1);
    CHECK(Load32(buffer, properties + 16) == 0xFFFFFFFF);
    CHECK(Load32(buffer, properties + 24) == 0x1000002C && Load32(buffer, properties + 40) == 7);
    CHECK(Load32(buffer, contexts) == 0x800A && Load32(buffer, contexts + 4) == 1);
  }
  // Too small for both, then for any: nothing is written outside, and what was found is still said.
  for (size_t size : {size_t{250}, size_t{100}, size_t{8}, size_t{7}}) {
    std::vector<uint8_t> small(size + 16, 0xAA);
    CHECK(WriteSearchResults(std::span(small).first(size), 0x1000, sessions) == (size == 250 ? 1u : 0u));
    for (size_t i = size; i < small.size(); ++i) CHECK(small[i] == 0xAA);
  }
  CHECK(WriteSearchResults(buffer, 0x40001000, {}) == 0);
  CHECK(Load32(buffer, 0) == 0 && Load32(buffer, 4) == 0);
}

}  // namespace

int main() {
  Info();
  Create();
  Pack();
  Search();
  Results();
  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
