// Keeps us at the meeting place while the game runs: connects, comes back after a lost connection, and tells the link what
// Meeting (meeting.h) decides. No toolkit code: tests/meeting runs two of these against the real server code.
#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

#include "meeting.h"
#include "meeting_socket.h"

namespace sf3tsoereborn::online {

struct MeetingOptions {
  MeetingAddress address;
  std::string key;   // 64 hex digits, this player's own; the server knows them by it
  std::string name;
  uint32_t version = 0;
  struct Now {
    LinkStatus link;
    Meeting::Mine mine;
  };
  std::function<Now()> look;
  std::function<void(const Meeting::Wish&)> act;
  std::function<void(const std::string&)> log;  // may be empty
};

class MeetingPlace {
 public:
  explicit MeetingPlace(MeetingOptions options);
  // Nothing in the options is called any more once this is through. Never waits long.
  ~MeetingPlace();

  MeetingView View() const;
  void Add(std::string_view name);
  void AddOpponent();
  void Pick(int id);
  bool Reaching() const;
  void Accept(int id);
  void Remove(int id);
  void InviteFriend(int id);
  void CloseInvite();

 private:
  // What both threads use. The one that receives may be stuck in a call to Windows when we end, so it isn't waited for
  // forever, and holds on to this itself.
  struct Shared {
    explicit Shared(MeetingOptions given) : options(std::move(given)) {}
    void Talk();  // a thread: connects and receives
    void Work();  // a thread: decides and sends
    bool Sleep(std::chrono::milliseconds time);  // false: we're ending
    void Log(const std::string& text) const;     // with the lock held

    const MeetingOptions options;
    mutable std::mutex mutex;  // guards all below
    std::condition_variable changed;
    Meeting meeting;
    std::shared_ptr<MeetingSocket> socket;
    std::chrono::steady_clock::time_point heard{};
    bool stop = false, talked = false;
  };
  const std::shared_ptr<Shared> shared_;
  std::thread work_;
};

}  // namespace sf3tsoereborn::online
