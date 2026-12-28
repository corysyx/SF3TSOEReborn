#include "meeting.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace sf3tsoereborn::online {

namespace {

using namespace std::chrono_literals;
using LinkState = LinkStatus::State;

constexpr auto kGiveUpJoining = 25s, kTryAgain = 15s;
constexpr auto kKeepHosting = 3s;   // the match closed and nobody was there
constexpr auto kKeepLinked = 180s;  // no match on either side; the game closes and opens it again around each fight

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
  if (what == "nobody") return "Nobody has that name and number. Check both, for example Dujean#0123.";
  if (what == "yourself") return "That's you.";
  if (what == "friends") return "One of you has too many friends already.";
  if (what == "full") return "The server is full.";
  if (what == "old") return "This game is too old for the server. Run Setup.bat.";
  return "The server said no.";
}

}  // namespace

void Meeting::Connecting() { view_.state = MeetingView::State::kConnecting; }

void Meeting::Connected(std::string_view key, std::string_view name, uint32_t version) {
  outgoing_.clear();
  shown_ = "closed";
  std::string clean(name.substr(0, 15));
  std::erase_if(clean, [](char c) { return c < 32 || c > 126; });
  Say("hello\t1\t" + std::string(key) + "\t" + clean + "\t" + std::to_string(version));
}

void Meeting::Lost() {
  view_.state = MeetingView::State::kConnecting;
  view_.friends.clear();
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
    id_ = Number(words[1]);
    view_.label = Printable(words[2]);
  } else if (words[0] == "sorry" && words.size() >= 2) {
    view_.problem = Problem(words[1]);
  } else if (words[0] == "reply" && words.size() >= 2) {
    if (replies_.size() < 8) replies_.emplace_back(words[1]);
  } else if (words[0] == "friends") {
    view_.friends.clear();
    for (size_t i = 1; i < lines.size() && i <= 100; ++i) {
      const auto part = Split(lines[i], '\t');
      if (part.size() < 5) continue;
      Friend one;
      one.id = Number(part[0]);
      one.label = Printable(part[1]);
      one.kind = part[2] == "friend" ? Friend::Kind::kFriend : part[2] == "asks" ? Friend::Kind::kAsks : Friend::Kind::kAsked;
      one.now = part[3] == "here"      ? Friend::Now::kHere
                : part[3] == "open"    ? Friend::Now::kOpen
                : part[3] == "playing" ? Friend::Now::kPlaying
                : part[3] == "other"   ? Friend::Now::kOtherVersion
                                       : Friend::Now::kAway;
      if (one.kind == Friend::Kind::kFriend && one.now == Friend::Now::kOpen) one.code = part[4];
      view_.friends.push_back(std::move(one));
    }
  }
}

void Meeting::Add(std::string_view label) {
  view_.problem.clear();
  std::string clean(label.substr(0, 24));
  std::erase_if(clean, [](char c) { return c < 32 || c > 126; });
  if (clean.find('#') == clean.npos) {
    view_.problem = "Put the number after the name as well, for example Dujean#0123.";
    return;
  }
  Say("add\t" + clean);
}
void Meeting::Accept(int id) { Say("accept\t" + std::to_string(id)); }
void Meeting::Remove(int id) { Say("remove\t" + std::to_string(id)); }

void Meeting::ShowMatch(const std::string& text) {
  if (text == shown_ || view_.state != MeetingView::State::kOnline) return;
  // The server only knows "busy" of a match it was told about.
  if (text == "busy" && shown_ == "closed") return;
  shown_ = text;
  Say(text);
}

const Friend* Meeting::Open(int id) const {
  const auto it = std::ranges::find_if(view_.friends, [&](const Friend& one) { return one.id == id && !one.code.empty(); });
  return it == view_.friends.end() ? nullptr : &*it;
}

Meeting::Wish Meeting::Step(Clock::time_point now, const LinkStatus& link, bool we_offer, bool they_offer) {
  using Kind = Wish::Kind;
  const bool off = link.state == LinkState::kOff || link.state == LinkState::kFailed;
  const bool connected = link.state == LinkState::kConnected;
  if (we_offer || they_offer) offered_ = now;

  // The player pressed Host or Join in our menu, or Stop.
  if (ours_ == Ours::kNone && !off) {
    ShowMatch("closed");
    return {};
  }
  if (off && ours_ != Ours::kNone && now - since_ > 1s) {
    if (ours_ == Ours::kJoin) {
      failed_code_ = joined_code_;
      retry_ = now + kTryAgain;
    }
    ours_ = Ours::kNone;
  }

  if (ours_ == Ours::kHost) {
    if (link.state == LinkState::kHosting && !link.code.empty() && we_offer) {
      ShowMatch("open\t" + link.code);
    } else {
      ShowMatch(connected ? "busy" : "closed");
    }
    if (!replies_.empty()) {
      const std::string code = std::exchange(replies_, {}).back();
      if (!connected) return {Kind::kReply, code};
    }
    if (now - offered_ > (connected ? std::chrono::seconds(kKeepLinked) : std::chrono::seconds(kKeepHosting))) {
      ours_ = Ours::kNone;
      ShowMatch("closed");
      return {Kind::kStop, {}};
    }
    if (connected) return {};
    // Both made a match: nobody would find the other's. The one with the lower number keeps theirs.
  } else {
    replies_.clear();
  }

  if (ours_ == Ours::kJoin) {
    ShowMatch("closed");
    if (connected) return {};
    if (!link.reply_code.empty() && link.reply_code != sent_reply_ && view_.state == MeetingView::State::kOnline) {
      sent_reply_ = link.reply_code;
      Say("reply\t" + std::to_string(joining_) + "\t" + link.reply_code);
    }
    // Their match can look closed for a moment while we're lost to each other, so not at once.
    const Friend* const one = Open(joining_);
    const bool gone = view_.state == MeetingView::State::kOnline && now - since_ > 5s && (!one || one->code != joined_code_);
    if (gone || now - since_ > kGiveUpJoining) {
      failed_code_ = joined_code_;
      retry_ = now + kTryAgain;
      ours_ = Ours::kNone;
      return {Kind::kStop, {}};
    }
    return {};
  }

  if (view_.state == MeetingView::State::kOnline) {
    for (const Friend& one : view_.friends) {
      if (one.code.empty() || (one.code == failed_code_ && now < retry_) || (we_offer && one.id > id_)) continue;
      ours_ = Ours::kJoin;
      since_ = now;
      joining_ = one.id;
      joined_code_ = one.code;
      sent_reply_.clear();
      ShowMatch("closed");
      return {Kind::kJoin, one.code};
    }
  }
  if (we_offer && ours_ == Ours::kNone && view_.state == MeetingView::State::kOnline) {
    ours_ = Ours::kHost;
    since_ = now;
    return {Kind::kHost, {}};
  }
  return {};
}

}  // namespace sf3tsoereborn::online
