#include "check.h"
#include "online/live_player.h"

using namespace sf3tsoereborn::online;

int main() {
  const uint64_t ids[] = {CopyIdentity(1), CopyIdentity(2), 1, 0x0123456789, kIdentityMask};
  for (const uint64_t a : ids) {
    CHECK(IdentityFromAddress(PlayerAddress(a)) == a);
    for (const uint64_t b : ids) {
      if (a == b) continue;
      CHECK(PlayerXuid(a) != PlayerXuid(b) && PlayerMachine(a) != PlayerMachine(b));
      const LiveAddress one = PlayerAddress(a), other = PlayerAddress(b);
      CHECK(!std::equal(one.begin(), one.begin() + 4, other.begin()));  // the IP address alone differs too
    }
  }
  CHECK(!IdentityFromAddress(LiveAddress{}));
  LiveAddress address = PlayerAddress(ids[3]);
  CHECK(!IdentityFromAddress(std::span(address).first(35)));
  for (size_t i = 0; i < kAddressSize; ++i) {
    address[i] ^= 1;
    CHECK(!IdentityFromAddress(address));
    address[i] ^= 1;
  }
  CHECK(PlaceIp(1) == 0x7F00000B);  // 127.0.0.11
  for (int place = 1; place <= kMaxPlace; ++place) CHECK(PlaceFromIp(PlaceIp(place)) == place);
  CHECK(!PlaceFromIp(0x7F000001) && !PlaceFromIp(PlaceIp(0)) && !PlaceFromIp(PlaceIp(kMaxPlace + 1)));
  CHECK(LinkPlace(1) == 5 && LinkPlace(kMaxCopies) == kMaxPlace);
  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
