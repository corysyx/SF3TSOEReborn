#include "live_socket.h"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <cerrno>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace sf3tsoereborn::online {

namespace {

#ifdef _WIN32
using Socket = SOCKET;
using Length = int;
int Poll(pollfd* sockets, size_t count, int milliseconds) { return WSAPoll(sockets, ULONG(count), milliseconds); }
#else
using Socket = int;
using Length = socklen_t;
int Poll(pollfd* sockets, size_t count, int milliseconds) { return poll(sockets, nfds_t(count), milliseconds); }
#endif

// Winsock must be started before use; starting it again does no harm.
void StartSockets() {
#ifdef _WIN32
  static const int started = [] {
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data);
  }();
  (void)started;
#endif
}

sockaddr_in Native(Sender address) {
  sockaddr_in native{};
  native.sin_family = AF_INET;
  native.sin_addr.s_addr = htonl(address.ip);
  native.sin_port = htons(address.port);
  return native;
}

class Waiter {
 public:
  Waiter() {
    // A socket that sends to itself, to wake the thread when the list of sockets changes.
    StartSockets();
    wake_ = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in address = Native({0x7F000001, 0});
    bind(wake_, reinterpret_cast<sockaddr*>(&address), sizeof(address));
    Length length = sizeof(address);
    getsockname(wake_, reinterpret_cast<sockaddr*>(&address), &length);
    wake_address_ = address;
    std::thread([this] { Run(); }).detach();
  }

  void Add(NativeSocket socket, std::span<uint8_t> buffer, std::function<void(const Received&)> done) {
    {
      const std::lock_guard lock(mutex_);
      waiting_.push_back({socket, buffer, std::move(done)});
    }
    Wake();
  }

  void Stop(NativeSocket socket) {
    const std::lock_guard lock(mutex_);
    for (size_t i = 0; i < waiting_.size();) {
      if (waiting_[i].socket == socket) {
        Finish(i, {Received::Status::kClosed, 0, {}});
      } else {
        ++i;
      }
    }
  }

 private:
  struct Waiting {
    NativeSocket socket;
    std::span<uint8_t> buffer;
    std::function<void(const Received&)> done;
  };

  void Wake() {
    const char byte = 0;
    sendto(wake_, &byte, 1, 0, reinterpret_cast<const sockaddr*>(&wake_address_), sizeof(wake_address_));
  }

  // With the lock held, so Stop() returning means nothing more is written.
  void Finish(size_t index, const Received& received) {
    const auto done = std::move(waiting_[index].done);
    waiting_.erase(waiting_.begin() + ptrdiff_t(index));
    done(received);
  }

  void Run() {
    std::vector<pollfd> sockets;
    for (;;) {
      sockets.assign(1, pollfd{wake_, POLLIN, 0});
      {
        const std::lock_guard lock(mutex_);
        for (const Waiting& waiting : waiting_) sockets.push_back({Socket(waiting.socket), POLLIN, 0});
      }
      // The time limit only matters if a wake-up is lost.
      if (Poll(sockets.data(), sockets.size(), 100) < 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
      if (sockets[0].revents) {
        char bytes[64];
        recv(wake_, bytes, sizeof(bytes), 0);
      }
      const std::lock_guard lock(mutex_);
      for (size_t i = 0; i < waiting_.size();) {
        if (const auto received = ReceiveNow(waiting_[i].socket, waiting_[i].buffer)) {
          Finish(i, *received);
        } else {
          ++i;
        }
      }
    }
  }

  std::mutex mutex_;
  std::vector<Waiting> waiting_;
  Socket wake_;
  sockaddr_in wake_address_{};
};

Waiter& TheWaiter() {
  static Waiter* const waiter = new Waiter;  // never destroyed: its thread runs until the program ends
  return *waiter;
}

// Holds packets back until their time.
class SlowSender {
 public:
  SlowSender() {
    std::thread([this] { Run(); }).detach();
  }
  void Add(NativeSocket socket, std::span<const uint8_t> bytes, Sender to, std::chrono::milliseconds delay) {
    {
      const std::lock_guard lock(mutex_);
      packets_.push_back({Clock::now() + delay, socket, {bytes.begin(), bytes.end()}, to});
    }
    added_.notify_one();
  }
  void Drop(NativeSocket socket) {
    const std::lock_guard lock(mutex_);
    std::erase_if(packets_, [&](const Packet& packet) { return packet.socket == socket; });
  }

 private:
  using Clock = std::chrono::steady_clock;
  struct Packet {
    Clock::time_point when;
    NativeSocket socket;
    std::vector<uint8_t> bytes;
    Sender to;
  };
  void Run() {
    std::unique_lock lock(mutex_);
    for (;;) {
      if (packets_.empty()) {
        added_.wait(lock);
      } else if (const auto when = packets_.front().when; when > Clock::now()) {
        added_.wait_until(lock, when);
      } else {
        SendPacket(packets_.front().socket, packets_.front().bytes, packets_.front().to);
        packets_.pop_front();
      }
    }
  }
  std::mutex mutex_;
  std::condition_variable added_;
  std::deque<Packet> packets_;
};

SlowSender& TheSlowSender() {
  static SlowSender* const sender = new SlowSender;  // like the waiter, never destroyed
  return *sender;
}

}  // namespace

std::optional<Received> ReceiveNow(NativeSocket socket, std::span<uint8_t> buffer) {
  for (;;) {
    pollfd ready{Socket(socket), POLLIN, 0};
    const int count = Poll(&ready, 1, 0);
    if (count == 0) return std::nullopt;
    if (count < 0 || (ready.revents & POLLNVAL)) return Received{Received::Status::kFailed, 0, {}};
    sockaddr_in from{};
    Length length = sizeof(from);
#ifdef _WIN32
    int size = recvfrom(ready.fd, reinterpret_cast<char*>(buffer.data()), int(buffer.size()), 0,
                        reinterpret_cast<sockaddr*>(&from), &length);
    bool too_big = false;
    if (size < 0) {
      const int error = WSAGetLastError();
      if (error == WSAEWOULDBLOCK) return std::nullopt;
      // An earlier packet of ours reached nobody. That says nothing about this receive.
      if (error == WSAECONNRESET || error == WSAENETRESET) continue;
      if (error != WSAEMSGSIZE) return Received{Received::Status::kFailed, 0, {}};
      too_big = true;
    }
#else
    const ssize_t size = recvfrom(ready.fd, buffer.data(), buffer.size(), MSG_DONTWAIT | MSG_TRUNC,
                                  reinterpret_cast<sockaddr*>(&from), &length);
    if (size < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) return std::nullopt;
      if (errno == ECONNREFUSED || errno == EINTR) continue;
      return Received{Received::Status::kFailed, 0, {}};
    }
    const bool too_big = size_t(size) > buffer.size();
#endif
    return Received{too_big ? Received::Status::kTooBig : Received::Status::kPacket,
                    too_big ? buffer.size() : size_t(size),
                    {ntohl(from.sin_addr.s_addr), ntohs(from.sin_port)}};
  }
}

std::optional<NativeSocket> OpenSocket(NetAddress local) {
  StartSockets();
  const Socket opened = socket(AF_INET, SOCK_DGRAM, 0);
  if (opened == Socket(-1)) return std::nullopt;
  const sockaddr_in address = Native(local);
  if (bind(opened, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
    ShutSocket(NativeSocket(opened));
    return std::nullopt;
  }
  return NativeSocket(opened);
}

void ShutSocket(NativeSocket socket) {
#ifdef _WIN32
  closesocket(Socket(socket));
#else
  close(Socket(socket));
#endif
}

uint16_t SocketPort(NativeSocket socket) {
  sockaddr_in address{};
  Length length = sizeof(address);
  getsockname(Socket(socket), reinterpret_cast<sockaddr*>(&address), &length);
  return ntohs(address.sin_port);
}

void WaitForPacket(std::span<const NativeSocket> sockets, std::chrono::milliseconds longest) {
  std::vector<pollfd> list;
  for (const NativeSocket socket : sockets) list.push_back({Socket(socket), POLLIN, 0});
  if (Poll(list.data(), list.size(), int(longest.count())) < 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

uint32_t HomeIp() {
  // "Connecting" a UDP socket only picks the way out; no packet is sent.
  const auto opened = OpenSocket({});
  if (!opened) return 0;
  const sockaddr_in outside = Native({0x08080808, 53});
  sockaddr_in mine{};
  Length length = sizeof(mine);
  uint32_t ip = 0;
  if (connect(Socket(*opened), reinterpret_cast<const sockaddr*>(&outside), sizeof(outside)) == 0 &&
      getsockname(Socket(*opened), reinterpret_cast<sockaddr*>(&mine), &length) == 0) {
    ip = ntohl(mine.sin_addr.s_addr);
  }
  ShutSocket(*opened);
  return ip;
}

std::optional<NetAddress> FindServer(const char* name, uint16_t port) {
  StartSockets();
  addrinfo wanted{};
  wanted.ai_family = AF_INET;
  wanted.ai_socktype = SOCK_DGRAM;
  addrinfo* found = nullptr;
  if (getaddrinfo(name, nullptr, &wanted, &found) != 0 || !found) return std::nullopt;
  const uint32_t ip = ntohl(reinterpret_cast<const sockaddr_in*>(found->ai_addr)->sin_addr.s_addr);
  freeaddrinfo(found);
  return NetAddress{ip, port};
}

bool SendPacket(NativeSocket socket, std::span<const uint8_t> bytes, Sender to) {
  const sockaddr_in address = Native(to);
  return sendto(Socket(socket), reinterpret_cast<const char*>(bytes.data()), Length(bytes.size()), 0,
                reinterpret_cast<const sockaddr*>(&address), sizeof(address)) >= 0;
}

void ReceiveLater(NativeSocket socket, std::span<uint8_t> buffer, std::function<void(const Received&)> done) {
  TheWaiter().Add(socket, buffer, std::move(done));
}

void SendPacketLater(NativeSocket socket, std::span<const uint8_t> bytes, Sender to, std::chrono::milliseconds delay) {
  TheSlowSender().Add(socket, bytes, to, delay);
}

void StopReceiving(NativeSocket socket) {
  TheSlowSender().Drop(socket);
  TheWaiter().Stop(socket);
}

}  // namespace sf3tsoereborn::online
