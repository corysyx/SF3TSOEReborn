#include <algorithm>
#include <array>

#include "check.h"
#include "online/live_session.h"

using namespace sf3tsoereborn::online;

int main() {
  std::array<uint8_t, kSessionInfoSize + 2> memory;
  memory.fill(0x55);
  WriteSessionInfo(std::span(memory).subspan<1, kSessionInfoSize>(), 0x1122334455667788);
  const uint8_t* info = memory.data() + 1;

  // Session id: 0x80 marks an online session between players; the other seven bytes are the random value's.
  const std::array<uint8_t, 8> id = {0x80, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
  CHECK(std::equal(id.begin(), id.end(), info));
  // Address: 127.0.0.1, no online address or port, network card CC x6, no online identity.
  const std::array<uint8_t, 16> address = {127, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC};
  CHECK(std::equal(address.begin(), address.end(), info + 8));
  CHECK(std::all_of(info + 24, info + 44, [](uint8_t b) { return b == 0; }));
  // Key: 00 to 0F.
  for (int i = 0; i < 16; ++i) CHECK(info[44 + i] == i);
  // Nothing outside the 60 bytes is touched.
  CHECK(memory.front() == 0x55 && memory.back() == 0x55);

  // The create request: object, flags, public and private slots, user, info address, nonce address.
  std::array<uint8_t, 28> request{};
  request[7] = 0x2F;
  request[20] = 0x83, request[21] = 0x35, request[22] = 0xE4, request[23] = 0x30;
  request[24] = 0x83, request[25] = 0x35, request[26] = 0xE4, request[27] = 0x70;
  auto hosted = ReadHostRequest(request);
  CHECK(hosted && hosted->info == 0x8335E430 && hosted->nonce == 0x8335E470);
  request[7] = 0x2E;  // joining, not hosting
  CHECK(!ReadHostRequest(request));
  request[7] = 0x2F;
  request[24] = request[25] = request[26] = request[27] = 0;  // nowhere to write
  CHECK(!ReadHostRequest(request));
  CHECK(!ReadHostRequest(std::span(request).first(27)));

  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
