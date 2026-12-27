#include "check.h"
#include "online/live_player.h"

using namespace sf3tsoereborn::online;

int main() {
  for (int a = 1; a <= kMaxPlayer; ++a) {
    CHECK(PlayerFromAddress(PlayerAddress(a)) == a);
    CHECK(PlayerFromIp(PlayerIp(a)) == a);
    for (int b = a + 1; b <= kMaxPlayer; ++b) {
      CHECK(PlayerXuid(a) != PlayerXuid(b));
      CHECK(PlayerMachine(a) != PlayerMachine(b));
      CHECK(PlayerAddress(a) != PlayerAddress(b));
    }
  }
  CHECK(PlayerIp(1) == 0x7F00000B);           // 127.0.0.11
  CHECK(!PlayerFromIp(0x7F000001));           // "this console"
  CHECK(!PlayerFromIp(PlayerIp(kMaxPlayer) + 1));
  CHECK(!PlayerFromAddress(LiveAddress{}));
  LiveAddress changed = PlayerAddress(2);
  changed[0] ^= 1;
  CHECK(!PlayerFromAddress(changed));
  CHECK(!PlayerFromAddress(std::span(changed).first(35)));
  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
