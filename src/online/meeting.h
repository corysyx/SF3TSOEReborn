// Finding friends without codes. A small server (server/, docs/online/meeting-place.md) knows who is online and passes our
// join codes between friends, so the link (link.h) is there before the game's own search looks for a match. The game's own
// menus do the rest: Player Match, create or search.
//
// This part decides; meeting_place.cpp talks to the server. Standard library only.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "link.h"

namespace sf3tsoereborn::online {

struct Friend {
  enum class Kind { kFriend, kAsked, kAsks } kind = Kind::kFriend;  // kAsked: by us, kAsks: they asked us
  enum class Now { kAway, kHere, kOpen, kPlaying, kOtherVersion } now = Now::kAway;
  int id = 0;
  std::string label;  // "Dujean#0123"
  std::string code;   // kOpen: how to reach their match
};

struct MeetingView {
  enum class State { kOff, kConnecting, kOnline } state = State::kOff;
  std::string label;    // ours, once online
  std::string problem;  // about the last thing asked for, or why we can't be online; in plain words
  std::vector<Friend> friends;
};

class Meeting {
 public:
  using Clock = std::chrono::steady_clock;

  // From the server's connection.
  void Connecting();
  void Connected(std::string_view key, std::string_view name, uint32_t version);
  void Received(std::string_view text);
  void Lost();
  // What to send, in order.
  std::vector<std::string> TakeOutgoing();

  // From the menu.
  void Add(std::string_view label);
  void Accept(int id);
  void Remove(int id);
  MeetingView View() const { return view_; }

  // Many times a second. `we_offer`: the game has a match open for others; `they_offer`: the one we're linked to has. Says what
  // the link should do now. A link the player started with a code is left alone.
  struct Wish {
    enum class Kind { kNothing, kHost, kJoin, kReply, kStop } kind = Kind::kNothing;
    std::string code;  // kJoin, kReply
  };
  Wish Step(Clock::time_point now, const LinkStatus& link, bool we_offer, bool they_offer);

 private:
  void Say(std::string text) { outgoing_.push_back(std::move(text)); }
  void ShowMatch(const std::string& text);
  const Friend* Open(int id) const;

  MeetingView view_;
  int id_ = 0;
  std::vector<std::string> outgoing_;
  std::string shown_ = "closed";   // what the server was last told of our match
  std::vector<std::string> replies_;

  enum class Ours { kNone, kHost, kJoin } ours_ = Ours::kNone;  // the link we started
  Clock::time_point since_{}, offered_{};
  int joining_ = 0;            // the friend's id
  std::string joined_code_, sent_reply_;
  std::string failed_code_;    // didn't work; not again before retry_
  Clock::time_point retry_{};
};

}  // namespace sf3tsoereborn::online
