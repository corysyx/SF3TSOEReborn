// Finding matches without codes. A small server (server/, docs/online/meeting-place.md) shows every player the open matches,
// for the game's own search to list. When the player picks one, it passes the join codes between the two PCs, and the link
// (link.h) connects them. It knows who is friends with whom too.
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
  bool invited = false;  // to the match that we have open now
};

// A friend asks us to come to the match they have open.
struct Invite {
  int id = 0;
  std::string label;
  std::string session;  // as in OpenMatch
  uint32_t stamp = 0;   // another one each time they ask
};

struct OpenMatch {
  int id = 0;           // the player who made it
  std::string label;
  std::string session;  // packed, as PackSession gives it
};

// The player at the other end of the link.
struct Opponent {
  enum class Friendship { kNone, kAsked, kAsks, kFriend } friendship = Friendship::kNone;
  int id = 0;
  std::string label;
};

struct MeetingView {
  enum class State { kOff, kConnecting, kOnline } state = State::kOff;
  std::string label;    // ours, once online
  std::string problem;  // about the last thing asked for, or why we can't be online; in plain words
  std::vector<Friend> friends;
  std::vector<OpenMatch> matches;  // to join; not ours
  std::optional<Opponent> opponent;
  std::optional<Invite> invite;
  bool open = false;  // the others see our match, so friends can be invited to it
};

// "Dujean#0123" without the number.
std::string_view NameOnly(std::string_view label);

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

  // From the menu and the lobby.
  void Add(std::string_view name);
  void AddOpponent();
  void Accept(int id);
  void Remove(int id);
  // Asks a friend to come to our open match. The server needs to know nothing of this: it goes with what everybody is shown of the match.
  void InviteFriend(int id, uint32_t stamp);
  void CloseInvite();  // answered, one way or the other
  // The game is joining this match.
  void Pick(int id, Clock::time_point now);
  // On the way to the one last picked: it may still come.
  bool Reaching() const { return picking_ || ours_ == Ours::kJoin; }
  MeetingView View() const;

  // What the game is doing now.
  struct Mine {
    std::string session;  // our open match, packed; empty = none
    bool joined = false;  // in, or going to, another player's match
    bool friends_only = false;
  };
  // Many times a second. Says what the link should do now. A link the player started with a code is left alone, until they
  // pick another match.
  struct Wish {
    enum class Kind { kNothing, kHost, kJoin, kReply, kStop } kind = Kind::kNothing;
    std::string code;  // kJoin, kReply
  };
  Wish Step(Clock::time_point now, const LinkStatus& link, const Mine& mine);

 private:
  void Say(std::string text) { outgoing_.push_back(std::move(text)); }
  void ShowMatch(const std::string& text, Clock::time_point now);

  MeetingView view_;
  std::vector<std::string> outgoing_;
  std::string shown_ = "closed";  // what the server was last told of our match
  Clock::time_point shown_at_{};
  std::vector<std::string> replies_;
  int id_ = 0;  // ours
  struct Invited { int id; uint32_t stamp; };
  std::vector<Invited> invited_;   // to our match
  std::optional<Invited> closed_;  // the invite that was answered last

  enum class Ours { kNone, kHost, kJoin } ours_ = Ours::kNone;  // the link we started
  Clock::time_point since_{}, active_{};
  int picking_ = 0, joining_ = 0;  // the player whose match it is
  std::string go_code_, sent_reply_;
};

// Letters, digits, - and _ for any bytes, and back; nothing when it isn't that.
std::string ToLetters(std::string_view bytes);
std::optional<std::string> FromLetters(std::string_view letters);

}  // namespace sf3tsoereborn::online
