// Real sockets on this PC, no toolkit.
#include <array>
#include <atomic>
#include <chrono>
#include <string>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#define close closesocket
using Length = int;
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
using Length = socklen_t;
#endif

#include "check.h"
#include "online/live_player.h"
#include "online/live_socket.h"

using namespace sf3tsoereborn::online;
using Status = Received::Status;

namespace {

constexpr uint16_t kPort = 21000;  // the same port for both, as in the game

NativeSocket Open(int player) {
  const auto s = socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(PlayerIp(player));
  address.sin_port = htons(kPort);
  CHECK(bind(s, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
  return NativeSocket(s);
}

struct Later {
  std::array<uint8_t, 8> buffer{};
  Received received;
  std::atomic<int> calls = 0;
  void Start(NativeSocket s) {
    ReceiveLater(s, buffer, [this](const Received& r) {
      received = r;
      ++calls;
    });
  }
  bool Wait() {
    for (int i = 0; i < 2000 && !calls; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return calls == 1;
  }
};

std::span<const uint8_t> Bytes(const std::string& text) {
  return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

}  // namespace

int main() {
#ifdef _WIN32
  WSADATA data;
  WSAStartup(MAKEWORD(2, 2), &data);
#endif
  const NativeSocket one = Open(1), two = Open(2);
  std::array<uint8_t, 8> buffer{};
  CHECK(!ReceiveNow(two, buffer));  // nothing yet, and no waiting

  // Already here.
  CHECK(SendPacket(one, Bytes("hello"), {PlayerIp(2), kPort}));
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  const auto now = ReceiveNow(two, buffer);
  CHECK(now && now->status == Status::kPacket && now->size == 5 && buffer[0] == 'h');
  CHECK(now && PlayerFromIp(now->from.ip) == 1 && now->from.port == kPort);

  // Arrives later, quickly, and one packet per request.
  Later first;
  first.Start(two);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK(first.calls == 0);
  const auto sent = std::chrono::steady_clock::now();
  SendPacket(one, Bytes("a"), {PlayerIp(2), kPort});
  SendPacket(one, Bytes("bb"), {PlayerIp(2), kPort});
  CHECK(first.Wait());
  CHECK(std::chrono::steady_clock::now() - sent < std::chrono::milliseconds(50));
  CHECK(first.received.size == 1 && first.buffer[0] == 'a');
  Later second;
  second.Start(two);
  CHECK(second.Wait() && second.received.size == 2);

  // Too big: cut to the buffer.
  Later big;
  big.Start(two);
  SendPacket(one, Bytes("0123456789"), {PlayerIp(2), kPort});
  CHECK(big.Wait() && big.received.status == Status::kTooBig && big.received.size == 8 && big.buffer[7] == '7');

  // A packet sent to nobody doesn't end our own receive.
  Later alone;
  alone.Start(two);
  SendPacket(two, Bytes("x"), {PlayerIp(5), kPort});
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK(alone.calls == 0);

  // Closing ends it, and nothing is written afterwards.
  StopReceiving(two);
  CHECK(alone.calls == 1 && alone.received.status == Status::kClosed);
  SendPacket(one, Bytes("late"), {PlayerIp(2), kPort});
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK(alone.calls == 1 && alone.buffer[0] == 0);

  // Delayed packets: late, but in order. Closing drops the ones still held.
  SendPacketLater(one, Bytes("s"), {PlayerIp(1), kPort}, std::chrono::milliseconds(0));
  Later slow, next;
  std::array<uint8_t, 8> late{};
  while (ReceiveNow(two, late)) {
  }
  slow.Start(two);
  const auto start = std::chrono::steady_clock::now();
  SendPacketLater(one, Bytes("1"), {PlayerIp(2), kPort}, std::chrono::milliseconds(50));
  SendPacketLater(one, Bytes("22"), {PlayerIp(2), kPort}, std::chrono::milliseconds(50));
  CHECK(slow.Wait() && slow.received.size == 1);
  const auto took = std::chrono::steady_clock::now() - start;
  CHECK(took >= std::chrono::milliseconds(50) && took < std::chrono::milliseconds(120));
  next.Start(two);
  CHECK(next.Wait() && next.received.size == 2);
  SendPacketLater(one, Bytes("3"), {PlayerIp(2), kPort}, std::chrono::milliseconds(30));
  StopReceiving(one);
  std::this_thread::sleep_for(std::chrono::milliseconds(80));
  CHECK(!ReceiveNow(two, late));
  while (ReceiveNow(one, late)) {
  }

  // Many at once, both ways.
  int counted = 0;
  for (int i = 0; i < 500; ++i) {
    Later ping, pong;
    std::array<uint8_t, 8> drop{};
    while (ReceiveNow(two, drop)) {
    }
    ping.Start(two);
    pong.Start(one);
    SendPacket(one, Bytes("p"), {PlayerIp(2), kPort});
    if (!ping.Wait()) break;
    SendPacket(two, Bytes("q"), ping.received.from);
    if (!pong.Wait()) break;
    ++counted;
  }
  CHECK(counted == 500);
  StopReceiving(one);
  StopReceiving(two);
  close(int(one));
  close(int(two));
  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
