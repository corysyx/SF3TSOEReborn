// One connection to the meeting place: a WebSocket, with what Windows itself brings (WinHTTP), so no library is needed. On
// other systems it never connects, and friends use codes.
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace sf3tsoereborn::online {

struct MeetingAddress {
  std::string host;
  uint16_t port = 443;
  bool secure = true;  // false only for tests on this PC
};
// "name.workers.dev", or "http://127.0.0.1:8787" for tests. Nothing when it can't be used.
std::optional<MeetingAddress> ReadMeetingAddress(std::string_view text);

class MeetingSocket {
 public:
  MeetingSocket() = default;
  ~MeetingSocket();
  MeetingSocket(const MeetingSocket&) = delete;
  MeetingSocket& operator=(const MeetingSocket&) = delete;

  // Takes seconds when there's no internet.
  bool Connect(const MeetingAddress& address);
  // Waits for a whole message. Nothing: the connection has ended.
  std::optional<std::string> Receive();
  // From any thread.
  bool Send(std::string_view text);
  // From any thread. Goodbye tells the server, whose answer ends a waiting Receive. Abort ends it without the server, for when
  // no answer comes; Windows may still take a moment.
  void Goodbye();
  void Abort();

 private:
  std::mutex mutex_;  // guards the handles below
  void* session_ = nullptr;
  void* connection_ = nullptr;
  void* request_ = nullptr;
  void* socket_ = nullptr;
  std::atomic<bool> aborted_ = false;
};

}  // namespace sf3tsoereborn::online
