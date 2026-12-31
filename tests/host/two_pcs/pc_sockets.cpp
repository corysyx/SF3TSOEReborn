// The real socket code, for a test: the game's port is another one (1000 is only for root on many systems), and nothing on the internet
// is asked for this PC's address. An address server of the test's own answers instead, if there is one.
#include <cstdint>

#include "online/live_player.h"

namespace sf3tsoereborn::online {
uint16_t g_game_port = 22000, g_address_server = 0;
}

#define OpenSocket RealOpenSocket
#define SendPacket RealSendPacket
#define ReceiveNow RealReceiveNow
#define FindServer RealFindServer
#define HomeIp RealHomeIp
#include "online/live_socket.cpp"
#undef OpenSocket
#undef SendPacket
#undef ReceiveNow
#undef FindServer
#undef HomeIp

namespace sf3tsoereborn::online {

static NetAddress Out(NetAddress address) {
  if (address.port == kGamePort) address.port = g_game_port;
  return address;
}
std::optional<NativeSocket> OpenSocket(NetAddress local) { return RealOpenSocket(Out(local)); }
bool SendPacket(NativeSocket socket, std::span<const uint8_t> bytes, Sender to) { return RealSendPacket(socket, bytes, Out(to)); }
std::optional<Received> ReceiveNow(NativeSocket socket, std::span<uint8_t> buffer) {
  auto received = RealReceiveNow(socket, buffer);
  if (received && received->from.port == g_game_port) received->from.port = kGamePort;
  return received;
}
uint32_t HomeIp() { return 0x7F000001; }
std::optional<NetAddress> FindServer(const char*, uint16_t) {
  if (!g_address_server) return std::nullopt;
  return NetAddress{0x7F000001, g_address_server};
}

}  // namespace sf3tsoereborn::online
