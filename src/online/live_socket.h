// Receiving packets in the background, which the toolkit doesn't do: the game asks for the next packet, carries on, and
// is told when one arrives. Winsock on Windows, POSIX sockets elsewhere; no toolkit code, so tests/host can build it.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

#include "join_code.h"
namespace sf3tsoereborn::online {

using NativeSocket = uint64_t;

using Sender = NetAddress;

// A UDP socket at this address; port 0 takes any free one. Nothing when the address is taken.
std::optional<NativeSocket> OpenSocket(NetAddress local);
void ShutSocket(NativeSocket socket);
uint16_t SocketPort(NativeSocket socket);
// Waits until one of the sockets has a packet, or the time is up.
void WaitForPacket(std::span<const NativeSocket> sockets, std::chrono::milliseconds longest);
// This PC's address in its home network, 0 when it has none. Sends nothing.
uint32_t HomeIp();
// Asks the system's name service. May take seconds.
std::optional<NetAddress> FindServer(const char* name, uint16_t port);

struct Received {
  enum class Status { kPacket, kTooBig, kClosed, kFailed } status = Status::kFailed;
  size_t size = 0;  // bytes put in the buffer; the rest of a packet that is too big is lost
  Sender from;
};

// The next packet if one is already here, without waiting.
std::optional<Received> ReceiveNow(NativeSocket socket, std::span<uint8_t> buffer);

// Sends one packet. A packet the system can't take right now is dropped, as a network would.
bool SendPacket(NativeSocket socket, std::span<const uint8_t> bytes, Sender to);

// Sends one packet after a delay, in the order given, to act like a slow connection in a test.
void SendPacketLater(NativeSocket socket, std::span<const uint8_t> bytes, Sender to, std::chrono::milliseconds delay);

// Waits for the socket's next packet on a background thread, fills `buffer` and calls `done` once. The buffer must stay
// valid until then. `done` must not call back into these functions.
void ReceiveLater(NativeSocket socket, std::span<uint8_t> buffer, std::function<void(const Received&)> done);

// Ends the socket's waiting receives with kClosed, and drops its delayed packets. Nothing is written to the buffers
// afterwards.
void StopReceiving(NativeSocket socket);

}  // namespace sf3tsoereborn::online
