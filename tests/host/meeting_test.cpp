// What Meeting decides, with a pretend clock, link and server.
#include <algorithm>
#include <string>
#include <vector>

#include "check.h"
#include "online/meeting.h"
#include "online/meeting_socket.h"

using namespace sf3tsoereborn::online;
using namespace std::chrono_literals;
using Kind = Meeting::Wish::Kind;
using State = LinkStatus::State;

namespace {

struct Player {
  Meeting meeting;
  LinkStatus link;
  Meeting::Clock::time_point now{};
  Meeting::Mine mine;

  Player() {
    now += 1h;
    Online();
    meeting.TakeOutgoing();
  }
  void Online() {
    meeting.Connected(std::string(64, 'a'), "Cory", 8);
    meeting.Received("welcome\t5\tCory#0001");
  }
  Meeting::Wish Step(std::chrono::milliseconds later = 100ms) {
    now += later;
    return meeting.Step(now, link, mine);
  }
  void Link(State state, std::string code = {}, std::string reply = {}) {
    link = {};
    link.state = state;
    link.code = std::move(code);
    link.reply_code = std::move(reply);
  }
  bool Said(const std::string& text) {
    const auto out = meeting.TakeOutgoing();
    return std::ranges::find(out, text) != out.end();
  }
};

void TestInvites() {
  // The host is player 5, the friend player 9. What the host shows goes to the friend as the server passes it on.
  Player host, guest;
  guest.meeting.Received("welcome\t9\tDujean#0002");
  guest.meeting.Received("friends\n5\tCory#0001\tfriend\topen");
  host.meeting.Received("friends\n9\tDujean#0002\tfriend\there");
  host.mine.session = "game";
  host.meeting.InviteFriend(9, 77);
  CHECK(!host.meeting.View().open && !host.meeting.View().friends[0].invited);  // nothing to invite to yet
  host.Step();
  host.Link(State::kHosting, "CODE1");
  host.Step();
  CHECK(host.meeting.View().open);
  host.meeting.TakeOutgoing();
  const auto pass = [&] {
    host.Step(1s);
    for (const std::string& text : host.meeting.TakeOutgoing()) {
      if (text.starts_with("open\t")) guest.meeting.Received("matches\n5\tCory#0001\t" + text.substr(text.rfind('\t') + 1));
      if (text == "closed") guest.meeting.Received("matches");
    }
  };
  host.meeting.InviteFriend(12, 70);
  pass();
  CHECK(!guest.meeting.View().invite && guest.meeting.View().matches[0].session == "game");  // for somebody else
  host.meeting.InviteFriend(9, 77);
  CHECK(host.meeting.View().friends[0].invited);
  pass();
  auto view = guest.meeting.View();
  CHECK(view.invite && view.invite->id == 5 && view.invite->session == "game" && view.matches[0].session == "game");
  guest.meeting.CloseInvite();
  CHECK(!guest.meeting.View().invite);
  host.mine.session = "gam2";
  pass();
  CHECK(!guest.meeting.View().invite && guest.meeting.View().matches[0].session == "gam2");  // answered already
  host.meeting.InviteFriend(9, 99);
  pass();
  CHECK(guest.meeting.View().invite && guest.meeting.View().invite->stamp == 99);
  for (int id = 20; id < 40; ++id) host.meeting.InviteFriend(id, 1);  // only the last ones fit
  pass();
  CHECK(!guest.meeting.View().invite && guest.meeting.View().matches[0].session == "gam2");
  host.meeting.InviteFriend(9, 100);
  pass();
  CHECK(guest.meeting.View().invite);
  // Not from a stranger
  guest.meeting.Received("friends");
  host.meeting.InviteFriend(9, 101);
  pass();
  CHECK(!guest.meeting.View().invite && guest.meeting.View().matches.size() == 1);
  // The next match starts without invites.
  host.mine.session.clear();
  host.Step();
  CHECK(!host.meeting.View().friends[0].invited);
  // Damaged ones
  for (const std::string& bad : {std::string("\1INV"), std::string("\xFF\1INV"), std::string("abc\2\1INV")})
    guest.meeting.Received("matches\n5\tCory#0001\t" + ToLetters(bad));
  CHECK(!guest.meeting.View().invite);
}

void TestHosting() {
  Player p;
  CHECK(p.Step().kind == Kind::kNothing);
  p.mine.session = "one";
  CHECK(p.Step().kind == Kind::kHost);
  p.Link(State::kStarting);
  CHECK(p.Step().kind == Kind::kNothing && p.meeting.TakeOutgoing().empty());
  p.Link(State::kHosting, "CODE1");
  CHECK(p.Step().kind == Kind::kNothing && p.Said("open\tCODE1\tall\t" + ToLetters("one")));
  p.Step();
  CHECK(p.meeting.TakeOutgoing().empty());  // once
  // Quick changes go out together.
  p.mine.session = "two";
  p.Step();
  CHECK(p.meeting.TakeOutgoing().empty());
  p.mine.session = "three";
  p.mine.friends_only = true;
  p.Step(400ms);
  CHECK(p.Said("open\tCODE1\tfriends\t" + ToLetters("three")));
  p.meeting.Received("other\t9\tDujean#0002");
  p.meeting.Received("reply\tREPLY1");
  const auto reply = p.Step();
  CHECK(reply.kind == Kind::kReply && reply.code == "REPLY1");
  p.Link(State::kConnected, "CODE1");
  CHECK(p.Step().kind == Kind::kNothing && p.Said("busy"));
  CHECK(p.meeting.View().opponent && p.meeting.View().opponent->friendship == Opponent::Friendship::kNone);
  p.meeting.AddOpponent();
  CHECK(p.Said("befriend\t9"));
  p.meeting.Received("friends\n9\tDujean#0002\tasked\taway");
  CHECK(p.meeting.View().opponent->friendship == Opponent::Friendship::kAsked);
  CHECK(p.Step(600s).kind == Kind::kNothing);
  // They leave; the match is still open.
  p.Link(State::kHosting, "CODE1");
  p.Step();
  CHECK(p.Said("open\tCODE1\tfriends\t" + ToLetters("three")));
  // The server went away and came back: it's told again.
  p.meeting.Lost();
  CHECK(p.Step().kind == Kind::kNothing);
  p.Online();
  p.Step();
  CHECK(p.Said("open\tCODE1\tfriends\t" + ToLetters("three")));
  // Leaving the lobby.
  p.mine.session.clear();
  CHECK(p.Step(1s).kind == Kind::kNothing && p.Said("closed"));
  CHECK(p.Step(5s).kind == Kind::kStop);
  p.Link(State::kOff);
  CHECK(p.Step().kind == Kind::kNothing && !p.meeting.View().opponent);
  p.mine.session = "four";
  CHECK(p.Step().kind == Kind::kHost);
}

void TestJoining() {
  Player p;
  p.meeting.Received("matches\n9\tDujean#0002\t" + ToLetters("game") + "\n10\tOther#0003\t" + ToLetters("x") + "\nbad\n11\tY#1\t!!");
  CHECK(p.meeting.View().matches.size() == 2 && p.meeting.View().matches[0].session == "game");
  // An open match alone does nothing.
  CHECK(p.Step(60s).kind == Kind::kNothing && !p.meeting.Reaching());
  p.mine.joined = true;
  p.meeting.Pick(9, p.now);
  CHECK(p.meeting.Reaching() && p.Said("pick\t9"));
  p.meeting.Received("go\t10\tWRONG");
  CHECK(p.Step().kind == Kind::kNothing);
  p.meeting.Received("other\t9\tDujean#0002");
  p.meeting.Received("go\t9\tHOST1");
  const auto join = p.Step();
  CHECK(join.kind == Kind::kJoin && join.code == "HOST1" && p.meeting.Reaching());
  p.Link(State::kJoining, {}, "REPLY9");
  CHECK(p.Step().kind == Kind::kNothing && p.Said("reply\t9\tREPLY9"));
  p.Step();
  CHECK(p.meeting.TakeOutgoing().empty());
  p.Link(State::kConnected);
  CHECK(p.Step(600s).kind == Kind::kNothing);
  CHECK(p.meeting.View().opponent->label == "Dujean#0002");
  // Lost for a moment, long after joining: it may come back.
  p.Link(State::kJoining);
  CHECK(p.Step(20s).kind == Kind::kNothing);
  CHECK(p.Step(20s).kind == Kind::kStop && !p.meeting.Reaching());
  p.Link(State::kOff);
  p.Step(2s);
  // Leaving the lobby lets go of the host.
  p.meeting.Pick(9, p.now);
  p.meeting.Received("go\t9\tHOST2");
  CHECK(p.Step().code == "HOST2");
  p.Link(State::kConnected);
  p.Step();
  p.mine.joined = false;
  CHECK(p.Step(1s).kind == Kind::kNothing);
  CHECK(p.Step(5s).kind == Kind::kStop);
  p.Link(State::kOff);
  // Gone, or no answer.
  p.mine.joined = true;
  p.meeting.Pick(9, p.now);
  p.meeting.Received("gone\t9");
  CHECK(!p.meeting.Reaching() && p.Step().kind == Kind::kNothing);
  p.meeting.Pick(9, p.now);
  p.Step(9s);
  CHECK(!p.meeting.Reaching());
  p.meeting.Received("go\t9\tLATE");
  CHECK(p.Step().kind == Kind::kNothing);
  // Somebody was quicker: the link fails.
  p.meeting.Pick(9, p.now);
  p.meeting.Received("go\t9\tHOST3");
  CHECK(p.Step().kind == Kind::kJoin);
  p.Link(State::kFailed);
  p.Step(2s);
  CHECK(!p.meeting.Reaching());
}

// From one's own match to another's, and from another's to one's own.
void TestChangingSides() {
  Player p;
  p.mine.session = "mine";
  p.Step();
  p.Link(State::kHosting, "MINE");
  p.Step();
  p.meeting.TakeOutgoing();
  p.mine = {.session = {}, .joined = true};
  p.meeting.Pick(9, p.now);
  p.Step();
  CHECK(p.Said("closed"));
  p.meeting.Received("go\t9\tTHEIRS");
  CHECK(p.Step().code == "THEIRS");
  p.Link(State::kConnected);
  p.Step();
  p.mine = {.session = "again", .joined = false};
  CHECK(p.Step().kind == Kind::kHost && !p.meeting.View().opponent);
}

// A link the player started with a code is left alone, until they pick a match.
void TestCodesStillWork() {
  Player p;
  p.Link(State::kHosting, "BYHAND");
  p.mine.session = "x";
  for (int i = 0; i < 5; ++i) CHECK(p.Step(60s).kind == Kind::kNothing);
  CHECK(p.meeting.TakeOutgoing().empty());
  p.mine = {.session = {}, .joined = true};
  p.meeting.Pick(9, p.now);
  p.meeting.Received("go\t9\tHOST");
  CHECK(p.Step().kind == Kind::kJoin);
  // Without the server nothing is started at all.
  Player q;
  q.meeting.Lost();
  q.mine.session = "x";
  CHECK(q.Step().kind == Kind::kNothing);
}

void TestText() {
  for (size_t size = 0; size < 300; ++size) {
    std::string bytes;
    for (size_t i = 0; i < size; ++i) bytes += char(i * 37 + size);
    CHECK(FromLetters(ToLetters(bytes)) == bytes);
  }
  CHECK(!FromLetters("A") && !FromLetters("AB=D") && NameOnly("Dujean#0002") == "Dujean" && NameOnly("x") == "x");
  Player p;
  p.meeting.Received("sorry\tnobody");
  CHECK(!p.meeting.View().problem.empty());
  p.meeting.Add("Dujean\tx\ny");
  CHECK(p.meeting.View().problem.empty() && p.Said("add\tDujeanxy"));
  for (const char* bad : {"", "friends", "friends\n", "friends\nx", "friends\n\t\t\t\t", "welcome", "reply", "sorry", "\n\n\t", "go", "gone",
                          "other", "matches\n\t\t", "go\t0\tX"})
    p.meeting.Received(bad);
  CHECK(p.Step().kind == Kind::kNothing);
  p.meeting.Received("friends\n3\tBad\x01\x02Name#1\tfriend\taway");
  CHECK(p.meeting.View().friends.size() == 1 && p.meeting.View().friends[0].label == "Bad??Name#1");

  CHECK(ReadMeetingAddress("sf3.example.workers.dev")->host == "sf3.example.workers.dev");
  CHECK(ReadMeetingAddress("https://a.b/")->secure && ReadMeetingAddress("https://a.b/")->port == 443);
  CHECK(ReadMeetingAddress("http://127.0.0.1:8787")->port == 8787);
  for (const char* bad : {"", "https://", "http://example.com", "a b", "a:0", "a:x", "a:99999"}) CHECK(!ReadMeetingAddress(bad));
}

}  // namespace

int main() {
  TestInvites();
  TestHosting();
  TestJoining();
  TestChangingSides();
  TestCodesStillWork();
  TestText();
  if (!g_failed) std::puts("all checks passed");
  return g_failed != 0;
}
