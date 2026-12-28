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
  bool we_offer = false, they_offer = false;

  explicit Player(int id = 5) {
    now += 1h;
    meeting.Connected(std::string(64, 'a'), "Cory", 8);
    meeting.TakeOutgoing();
    meeting.Received("welcome\t" + std::to_string(id) + "\tCory#0001");
  }
  Meeting::Wish Step(std::chrono::milliseconds later = 100ms) {
    now += later;
    return meeting.Step(now, link, we_offer, they_offer);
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

void TestHosting() {
  Player p;
  CHECK(p.Step().kind == Kind::kNothing);
  p.we_offer = true;
  CHECK(p.Step().kind == Kind::kHost);
  p.Link(State::kStarting);
  CHECK(p.Step().kind == Kind::kNothing && p.meeting.TakeOutgoing().empty());
  p.Link(State::kHosting, "CODE1");
  CHECK(p.Step().kind == Kind::kNothing && p.Said("open\tCODE1"));
  p.Step();
  CHECK(p.meeting.TakeOutgoing().empty());  // once
  p.meeting.Received("reply\tREPLY1");
  const auto reply = p.Step();
  CHECK(reply.kind == Kind::kReply && reply.code == "REPLY1");
  p.Link(State::kConnected, "CODE1");
  CHECK(p.Step().kind == Kind::kNothing && p.Said("busy"));
  // The game closes its match and opens it again around a fight: the link stays.
  p.we_offer = false;
  CHECK(p.Step(60s).kind == Kind::kNothing);
  p.we_offer = true;
  CHECK(p.Step(60s).kind == Kind::kNothing);
  // The friend leaves; the match is still open.
  p.Link(State::kHosting, "CODE1");
  p.Step();
  CHECK(p.Said("open\tCODE1"));
  // The server went away and came back: it's told again.
  p.meeting.Lost();
  CHECK(p.Step().kind == Kind::kNothing);
  p.meeting.Connected(std::string(64, 'a'), "Cory", 8);
  p.meeting.Received("welcome\t5\tCory#0001");
  p.Step();
  CHECK(p.Said("open\tCODE1"));
  // Leaving the lobby with nobody there: over soon.
  p.we_offer = false;
  CHECK(p.Step(1s).kind == Kind::kNothing && p.Said("closed"));
  CHECK(p.Step(3s).kind == Kind::kStop);
  p.Link(State::kOff);
  CHECK(p.Step().kind == Kind::kNothing);
  p.we_offer = true;
  CHECK(p.Step().kind == Kind::kHost);
}

void TestJoining() {
  Player p;
  p.meeting.Received("friends\n9\tDujean#0002\tasks\topen\tHOST0");
  CHECK(p.Step().kind == Kind::kNothing);  // not a friend yet
  CHECK(p.meeting.View().friends.size() == 1 && p.meeting.View().friends[0].code.empty());
  p.meeting.Received("friends\n9\tDujean#0002\tfriend\topen\tHOST1");
  const auto join = p.Step();
  CHECK(join.kind == Kind::kJoin && join.code == "HOST1");
  p.Link(State::kJoining, {}, "REPLY9");
  CHECK(p.Step().kind == Kind::kNothing && p.Said("reply\t9\tREPLY9"));
  p.Step();
  CHECK(p.meeting.TakeOutgoing().empty());
  p.Link(State::kConnected);
  p.meeting.Received("friends\n9\tDujean#0002\tfriend\tplaying\t");
  p.they_offer = true;
  CHECK(p.Step(60s).kind == Kind::kNothing);
  // They leave: not the same code again at once, but a new one straight away.
  p.Link(State::kFailed);
  p.they_offer = false;
  p.meeting.Received("friends\n9\tDujean#0002\tfriend\topen\tHOST1");
  CHECK(p.Step(2s).kind == Kind::kNothing);
  p.meeting.Received("friends\n9\tDujean#0002\tfriend\topen\tHOST2");
  CHECK(p.Step().code == "HOST2");
  // Never reached: given up, and tried again later.
  p.Link(State::kJoining);
  CHECK(p.Step(10s).kind == Kind::kNothing);
  CHECK(p.Step(20s).kind == Kind::kStop);
  p.Link(State::kOff);
  CHECK(p.Step(5s).kind == Kind::kNothing);
  CHECK(p.Step(11s).kind == Kind::kJoin);
  // Their match goes while we're still looking.
  p.Link(State::kJoining);
  p.meeting.Received("friends\n9\tDujean#0002\tfriend\there\t");
  CHECK(p.Step(1s).kind == Kind::kNothing);
  CHECK(p.Step(5s).kind == Kind::kStop);
}

// Both made a match at the same time: exactly one goes to the other.
void TestBothHost() {
  for (const int id : {5, 12}) {
    Player p(id);
    p.we_offer = true;
    CHECK(p.Step().kind == Kind::kHost);
    p.Link(State::kHosting, "MINE");
    p.Step();
    CHECK(p.Said("open\tMINE"));
    p.meeting.Received("friends\n9\tDujean#0002\tfriend\topen\tTHEIRS");
    const auto wish = p.Step();
    CHECK(wish.kind == (id > 9 ? Kind::kJoin : Kind::kNothing));
    CHECK(p.Said("closed") == (id > 9));
  }
}

// A link the player started with a code is never touched.
void TestCodesStillWork() {
  Player p;
  p.Link(State::kHosting, "BYHAND");
  p.we_offer = true;
  p.meeting.Received("friends\n9\tDujean#0002\tfriend\topen\tHOST1");
  for (int i = 0; i < 5; ++i) CHECK(p.Step(60s).kind == Kind::kNothing);
  CHECK(p.meeting.TakeOutgoing().empty());
  // Without the server nothing is started at all.
  Player q;
  q.meeting.Lost();
  q.we_offer = true;
  CHECK(q.Step().kind == Kind::kNothing);
}

void TestText() {
  Player p;
  p.meeting.Received("sorry\tnobody");
  CHECK(!p.meeting.View().problem.empty());
  p.meeting.Add("Dujean");
  CHECK(!p.meeting.View().problem.empty() && p.meeting.TakeOutgoing().empty());
  p.meeting.Add("Dujean#12\tx\ny");
  CHECK(p.meeting.View().problem.empty() && p.Said("add\tDujean#12xy"));
  for (const char* bad : {"", "friends", "friends\n", "friends\nx", "friends\n\t\t\t\t", "welcome", "reply", "sorry", "\n\n\t"})
    p.meeting.Received(bad);
  p.meeting.Received("friends\n3\tBad\x01\x02Name#1\tfriend\taway\t");
  CHECK(p.meeting.View().friends.size() == 1 && p.meeting.View().friends[0].label == "Bad??Name#1");

  CHECK(ReadMeetingAddress("sf3.example.workers.dev")->host == "sf3.example.workers.dev");
  CHECK(ReadMeetingAddress("https://a.b/")->secure && ReadMeetingAddress("https://a.b/")->port == 443);
  CHECK(ReadMeetingAddress("http://127.0.0.1:8787")->port == 8787);
  for (const char* bad : {"", "https://", "http://example.com", "a b", "a:0", "a:x", "a:99999"}) CHECK(!ReadMeetingAddress(bad));
}

}  // namespace

int main() {
  TestHosting();
  TestJoining();
  TestBothHost();
  TestCodesStillWork();
  TestText();
  if (!g_failed) std::puts("all checks passed");
  return g_failed != 0;
}
