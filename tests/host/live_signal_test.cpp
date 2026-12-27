#include "check.h"
#include "online/live_signal.h"

using namespace sf3tsoereborn::online;

int main() {
  ConnectionSignal signal;
  signal.OnCreate(1, 0x2F);  // system, Live and other areas
  signal.OnCreate(2, 0x01);  // system only
  int first = 0, times = 0;
  for (int look = 1; look <= 500; ++look) {
    if (signal.OnLook(1)) {
      ++times;
      first = look;
    }
    CHECK(!signal.OnLook(2));
    CHECK(!signal.OnLook(99));  // a listener we never saw made
  }
  CHECK(times == 1);
  CHECK(first == kLooksBeforeSignal);

  // The same handle again, first for a new Live listener, then for one that isn't.
  signal.OnCreate(1, kLiveArea);
  times = 0;
  for (int look = 0; look < 100; ++look) times += signal.OnLook(1);
  CHECK(times == 1);
  signal.OnCreate(3, kLiveArea);
  signal.OnCreate(3, 0x01);
  for (int look = 0; look < 100; ++look) CHECK(!signal.OnLook(3));

  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
