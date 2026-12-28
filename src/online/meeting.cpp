#include "meeting.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace sf3tsoereborn::online {

namespace {

using namespace std::chrono_literals;
using LinkState = LinkStatus::State;

constexpr auto kGiveUpAsking = 8s;   // the server hasn't said how to reach a match
constexpr auto kGiveUpJoining = 25s;
constexpr auto kKeepIdle = 5s;       // the link, once the game is in no match any more
constexpr auto kKeepJoined = 1500ms;  // the same for one we joined: the host's place is free again
constexpr auto kShowEvery = 500ms;   // changes of our open match
constexpr size_t kLongestSession = 1000;  // in letters; the server takes no more

constexpr size_t kMostInvited = 8;
constexpr std::string_view kInviteMark = "\1INV";

// Who is invited, at the end of what's shown of a match: player and stamp, 4 bytes each, how many, and the mark.
void PutNumber(std::string& bytes, uint32_t number) {
  for (int shift = 24; shift >= 0; shift -= 8) bytes += char(number >> shift);
}
uint32_t GetNumber(std::string_view bytes) {
  uint32_t number = 0;
  for (const char c : bytes.substr(0, 4)) number = number << 8 | uint8_t(c);
  return number;
}
// Takes them off again. Gives the stamp of the invite for `id`, or nothing.
std::optional<uint32_t> TakeInvites(std::string& session, int id) {
  if (!session.ends_with(kInviteMark) || session.size() < kInviteMark.size() + 1) return std::nullopt;
  const size_t end = session.size() - kInviteMark.size() - 1, size = size_t(uint8_t(session[end])) * 8;
  if (size > end) return std::nullopt;
  std::optional<uint32_t> stamp;
  for (size_t at = end - size; at < end; at += 8) {
    if (id && GetNumber(std::string_view(session).substr(at)) == uint32_t(id)) stamp = GetNumber(std::string_view(session).substr(at + 4));
  }
  session.resize(end - size);
  return stamp;
}

std::vector<std::string_view> Split(std::string_view text, char by) {
  std::vector<std::string_view> parts;
  for (;;) {
    const size_t end = text.find(by);
    parts.push_back(text.substr(0, end));
    if (end == text.npos) return parts;
    text.remove_prefix(end + 1);
  }
}

int Number(std::string_view text) {
  int number = 0;
  std::from_chars(text.data(), text.data() + text.size(), number);
  return number;
}

// Names come from other people and get shown.
std::string Printable(std::string_view text) {
  std::string out(text.substr(0, 24));
  for (char& c : out) {
    if (c < 32 || c > 126) c = '?';
  }
  return out;
}

const char* Problem(std::string_view what) {
  if (what == "nobody") return "Nobody has that name. They have to have been online once.";
  if (what == "many") return "More than one player has that name. Add their number too, for example Dujean#0123.";
  if (what == "yourself") return "That's you.";
  if (what == "friends") return "One of you has too many friends already.";
  if (what == "full") return "The server is full.";
  if (what == "old") return "This game is too old for the server. Run Setup.bat.";
  return "The server said no.";
}

}  // namespace

std::string_view NameOnly(std::string_view label) { return label.substr(0, label.find('#')); }

constexpr std::string_view kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

std::string ToLetters(std::string_view bytes) {
  std::string out;
  uint32_t bits = 0;
  int count = 0;
  for (const char c : bytes) {
    bits = bits << 8 | uint8_t(c);
    for (count += 8; count >= 6; count -= 6) out += kLetters[bits >> (count - 6) & 63];
  }
  if (count) out += kLetters[bits << (6 - count) & 63];
  return out;
}

std::optional<std::string> FromLetters(std::string_view letters) {
  if (letters.size() % 4 == 1) return std::nullopt;
  std::string out;
  uint32_t bits = 0;
  int count = 0;
  for (const char c : letters) {
    const size_t value = kLetters.find(c);
    if (value == kLetters.npos) return std::nullopt;
    bits = bits << 6 | uint32_t(value);
    count += 6;
    if (count >= 8) {
      count -= 8;
      out += char(bits >> count & 255);
    }
  }
  return out;
}

void Meeting::Connecting() { view_.state = MeetingView::State::kConnecting; }

void Meeting::Connected(std::string_view key, std::string_view name, uint32_t version) {
  outgoing_.clear();
  shown_ = "closed";
  std::string clean(name.substr(0, 15));
  std::erase_if(clean, [](char c) { return c < 32 || c > 126; });
  Say("hello\t2\t" + std::string(key) + "\t" + clean + "\t" + std::to_string(version));
}

void Meeting::Lost() {
  view_.state = MeetingView::State::kConnecting;
  view_.friends.clear();
  view_.matches.clear();
  view_.invite.reset();
  outgoing_.clear();
  replies_.clear();
}

std::vector<std::string> Meeting::TakeOutgoing() { return std::exchange(outgoing_, {}); }

void Meeting::Received(std::string_view text) {
  const auto lines = Split(text, '\n');
  const auto words = Split(lines[0], '\t');
  if (words[0] == "welcome" && words.size() >= 3) {
    view_.state = MeetingView::State::kOnline;
    view_.problem.clear();
    view_.label = Printable(words[2]);
    id_ = Number(words[1]);
  } else if (words[0] == "sorry" && words.size() >= 2) {
    view_.problem = Problem(words[1]);
  } else if (words[0] == "reply" && words.size() >= 2) {
    if (replies_.size() < 8) replies_.emplace_back(words[1]);
  } else if (words[0] == "other" && words.size() >= 3) {
    view_.opponent = Opponent{.id = Number(words[1]), .label = Printable(words[2])};
  } else if (words[0] == "go" && words.size() >= 3) {
    if (picking_ && Number(words[1]) == picking_) go_code_ = words[2];
  } else if (words[0] == "gone" && words.size() >= 2) {
    if (Number(words[1]) == picking_) picking_ = 0;
  } else if (words[0] == "matches") {
    view_.matches.clear();
    view_.invite.reset();
    for (size_t i = 1; i < lines.size() && i <= 50; ++i) {
      const auto part = Split(lines[i], '\t');
      if (part.size() < 3) continue;
      auto session = FromLetters(part[2]);
      if (!Number(part[0]) || !session) continue;
      OpenMatch match{Number(part[0]), Printable(part[1]), {}};
      const auto stamp = TakeInvites(*session, id_);
      match.session = std::move(*session);
      const bool is_friend = std::ranges::any_of(view_.friends, [&](const Friend& one) { return one.id == match.id && one.kind == Friend::Kind::kFriend; });
      const bool answered = closed_ && closed_->id == match.id && stamp && closed_->stamp == *stamp;
      if (stamp && is_friend && !answered) view_.invite = Invite{match.id, match.label, match.session, *stamp};
      view_.matches.push_back(std::move(match));
    }
  } else if (words[0] == "friends") {
    view_.friends.clear();
    for (size_t i = 1; i < lines.size() && i <= 100; ++i) {
      const auto part = Split(lines[i], '\t');
      if (part.size() < 4) continue;
      Friend one;
      one.id = Number(part[0]);
      one.label = Printable(part[1]);
      one.kind = part[2] == "friend" ? Friend::Kind::kFriend : part[2] == "asks" ? Friend::Kind::kAsks : Friend::Kind::kAsked;
      one.now = part[3] == "here"      ? Friend::Now::kHere
                : part[3] == "open"    ? Friend::Now::kOpen
                : part[3] == "playing" ? Friend::Now::kPlaying
                : part[3] == "other"   ? Friend::Now::kOtherVersion
                                       : Friend::Now::kAway;
      view_.friends.push_back(std::move(one));
    }
  }
}

MeetingView Meeting::View() const {
  MeetingView view = view_;
  view.open = shown_.starts_with("open");
  for (Friend& one : view.friends) one.invited = std::ranges::any_of(invited_, [&](const Invited& who) { return who.id == one.id; });
  if (view.opponent) {
    for (const Friend& one : view.friends) {
      if (one.id != view.opponent->id) continue;
      using F = Opponent::Friendship;
      view.opponent->friendship = one.kind == Friend::Kind::kFriend  ? F::kFriend
                                  : one.kind == Friend::Kind::kAsked ? F::kAsked
                                                                     : F::kAsks;
    }
  }
  return view;
}

void Meeting::Add(std::string_view name) {
  view_.problem.clear();
  std::string clean(name.substr(0, 24));
  std::erase_if(clean, [](char c) { return c < 32 || c > 126; });
  Say("add\t" + clean);
}
void Meeting::AddOpponent() {
  view_.problem.clear();
  if (view_.opponent) Say("befriend\t" + std::to_string(view_.opponent->id));
}
void Meeting::Accept(int id) { Say("accept\t" + std::to_string(id)); }
void Meeting::Remove(int id) { Say("remove\t" + std::to_string(id)); }

void Meeting::InviteFriend(int id, uint32_t stamp) {
  if (!shown_.starts_with("open")) return;
  std::erase_if(invited_, [&](const Invited& one) { return one.id == id; });
  if (invited_.size() >= kMostInvited) invited_.erase(invited_.begin());
  invited_.push_back({id, stamp});
}
void Meeting::CloseInvite() {
  if (view_.invite) closed_ = Invited{view_.invite->id, view_.invite->stamp};
  view_.invite.reset();
}

void Meeting::Pick(int id, Clock::time_point now) {
  view_.problem.clear();
  view_.opponent.reset();
  go_code_.clear();
  picking_ = id;
  since_ = now;
  Say("pick\t" + std::to_string(id));
}

void Meeting::ShowMatch(const std::string& text, Clock::time_point now) {
  if (text == shown_ || view_.state != MeetingView::State::kOnline) return;
  // The server only knows "busy" of a match it was told about.
  if (text == "busy" && shown_ == "closed") return;
  if (text.starts_with("open") && shown_.starts_with("open") && now - shown_at_ < kShowEvery) return;
  shown_ = text;
  shown_at_ = now;
  Say(text);
}

Meeting::Wish Meeting::Step(Clock::time_point now, const LinkStatus& link, const Mine& mine) {
  using Kind = Wish::Kind;
  const bool off = link.state == LinkState::kOff || link.state == LinkState::kFailed;
  const bool connected = link.state == LinkState::kConnected;
  const bool we_offer = !mine.session.empty();
  if (we_offer || mine.joined) active_ = now;
  if (!we_offer) invited_.clear();

  if (picking_ && !go_code_.empty()) {
    ours_ = Ours::kJoin;
    since_ = active_ = now;
    joining_ = std::exchange(picking_, 0);
    sent_reply_.clear();
    replies_.clear();
    ShowMatch("closed", now);
    return {Kind::kJoin, std::exchange(go_code_, {})};
  }
  if (picking_ && now - since_ > kGiveUpAsking) picking_ = 0;

  // The player pressed Host or Join in our menu, or Stop.
  if (ours_ == Ours::kNone && !off) {
    ShowMatch("closed", now);
    return {};
  }
  if (off && ours_ != Ours::kNone && !picking_ && now - since_ > 1s) ours_ = Ours::kNone;
  if (ours_ == Ours::kNone && !picking_) view_.opponent.reset();

  // Ours goes first: whoever makes a match has left the one they had joined.
  if (we_offer && ours_ != Ours::kHost && !picking_ && view_.state == MeetingView::State::kOnline) {
    ours_ = Ours::kHost;
    since_ = now;
    replies_.clear();
    view_.opponent.reset();
    return {Kind::kHost, {}};
  }

  if (ours_ == Ours::kHost) {
    std::string shown = mine.session;
    if (!invited_.empty()) {
      for (const Invited& one : invited_) {
        PutNumber(shown, uint32_t(one.id));
        PutNumber(shown, one.stamp);
      }
      shown += char(invited_.size());
      shown += kInviteMark;
    }
    std::string session = ToLetters(shown);
    if (session.size() > kLongestSession) session = ToLetters(mine.session);  // rather no invite than no match
    if (link.state == LinkState::kHosting && !link.code.empty() && we_offer && session.size() <= kLongestSession) {
      ShowMatch("open\t" + link.code + (mine.friends_only ? "\tfriends\t" : "\tall\t") + session, now);
    } else {
      ShowMatch(connected ? "busy" : "closed", now);
    }
    if (!replies_.empty()) {
      const std::string code = std::exchange(replies_, {}).back();
      if (!connected) return {Kind::kReply, code};
    }
  } else if (ours_ == Ours::kJoin) {
    if (connected) since_ = now;  // from here on, how long we've been trying to get it back
    if (!connected && !link.reply_code.empty() && link.reply_code != sent_reply_ && view_.state == MeetingView::State::kOnline) {
      sent_reply_ = link.reply_code;
      Say("reply\t" + std::to_string(joining_) + "\t" + link.reply_code);
    }
  }
  if (ours_ != Ours::kNone && !picking_ &&
      (now - active_ > (ours_ == Ours::kJoin ? std::chrono::milliseconds(kKeepJoined) : std::chrono::milliseconds(kKeepIdle)) || (ours_ == Ours::kJoin && now - since_ > kGiveUpJoining))) {
    ours_ = Ours::kNone;
    ShowMatch("closed", now);
    return {Kind::kStop, {}};
  }
  return {};
}

}  // namespace sf3tsoereborn::online
