// Three players on this PC with the real link, the real connection code and a server at the address given. Started by run.mjs.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include "../host/check.h"
#include "online/link.h"
#include "online/link_wire.h"
#include "online/live_socket.h"
#include "online/meeting_place.h"

using namespace sf3tsoereborn::online;
using namespace std::chrono_literals;

namespace {

bool Until(const char* what, const std::function<bool()>& right, std::chrono::milliseconds longest = 15000ms) {
  const auto start = std::chrono::steady_clock::now();
  while (!right()) {
    if (std::chrono::steady_clock::now() - start > longest) {
      std::printf("never: %s\n", what);
      std::fflush(stdout);
      std::_Exit(1);  // the rest needs it
      ++g_failed;
      return false;
    }
    std::this_thread::sleep_for(5ms);
  }
  std::printf("%5d ms  %s\n", int((std::chrono::steady_clock::now() - start) / 1ms), what);
  std::fflush(stdout);
  return true;
}

struct Player {
  std::mutex mutex;
  Link link;
  Meeting::Mine mine;
  int number;
  std::unique_ptr<MeetingPlace> place;

  LinkOptions Options() const {
    LinkOptions options;
    options.identity = uint64_t(100 + number);
    // Ports of their own as well: to Wine all of 127.x.x.x is one address.
    options.game = {0x7F000001, uint16_t(21500 + 10 * number)};
    options.stand_in = {0x7F000001, uint16_t(21501 + 10 * number)};
    options.port = uint16_t(27400 + number);
    options.address_servers.clear();
    options.home_ip = 0x7F000001;
    options.offer_reply_after = 300ms;
    return options;
  }
  Player(int number, const MeetingAddress& address, const char* name) : number(number) {
    MeetingOptions options;
    options.address = address;
    options.key = std::string(63, 'a') + char('0' + number);
    options.name = name;
    options.version = 8;
    options.look = [this] {
      const std::lock_guard lock(mutex);
      return MeetingOptions::Now{link.Status(), mine};
    };
    options.act = [this](const Meeting::Wish& wish) {
      using Kind = Meeting::Wish::Kind;
      const std::lock_guard lock(mutex);
      if (wish.kind == Kind::kHost) link.Host(Options());
      if (wish.kind == Kind::kJoin) CHECK(!link.Join(wish.code, Options()));
      if (wish.kind == Kind::kReply) link.EnterReply(wish.code);
      if (wish.kind == Kind::kStop) link.Stop();
    };
    options.log = [name](const std::string& text) { std::printf("          %s: %s\n", name, text.c_str()), std::fflush(stdout); };
    place = std::make_unique<MeetingPlace>(std::move(options));
  }
  ~Player() {
    place.reset();
    const std::lock_guard lock(mutex);
    link.Stop(1000ms);
  }
  void Offer(const std::string& session) {
    const std::lock_guard lock(mutex);
    mine = {.session = session, .joined = false};
    link.SetSession(session);
  }
  // What a search shows, and joining it the way the game does.
  bool Sees(const std::string& session) const {
    const auto matches = place->View().matches;
    return std::ranges::any_of(matches, [&](const OpenMatch& one) { return one.session == session; });
  }
  void Join(const std::string& session) {
    {
      const std::lock_guard lock(mutex);
      mine = {.session = {}, .joined = true};
      link.SetSession({});
    }
    for (const OpenMatch& one : place->View().matches) {
      if (one.session == session) place->Pick(one.id);
    }
    CHECK(place->Reaching());
  }
  void Leave() {
    const std::lock_guard lock(mutex);
    mine = {};
    link.SetSession({});
  }
  std::string Found() {
    const std::lock_guard lock(mutex);
    return link.PeerSession();
  }
  bool Connected() {
    const std::lock_guard lock(mutex);
    return link.Status().state == LinkStatus::State::kConnected;
  }
  std::string Says() {
    const std::lock_guard lock(mutex);
    const auto status = link.Status();
    return std::to_string(int(status.state)) + " " + status.message + " code " + status.code + " reply " + status.reply_code;
  }
  bool Online() const { return place->View().state == MeetingView::State::kOnline; }
};

}  // namespace

int main(int count, char** values) {
  const auto address = count > 1 ? ReadMeetingAddress(values[1]) : std::nullopt;
  if (!address) return 2;
  using Friendship = Opponent::Friendship;
  {
    Player cory(1, *address, "Cory"), dujean(2, *address, "Dujean"), third(3, *address, "Third");
    Until("all online", [&] { return cory.Online() && dujean.Online() && third.Online(); });
    cory.Offer("match one");
    Until("everybody sees Cory's match", [&] { return dujean.Sees("match one") && third.Sees("match one"); });
    CHECK(!dujean.Connected() && !third.Connected());
    dujean.Join("match one");
    Until("Dujean picks it and is connected", [&] { return dujean.Connected() && dujean.Found() == "match one"; });
    Until("it's full for the third", [&] { return !third.Sees("match one"); });
    dujean.place->AddOpponent();
    Until("Cory is asked, in the lobby", [&] {
      const auto other = cory.place->View().opponent;
      return other && NameOnly(other->label) == "Dujean" && other->friendship == Friendship::kAsks;
    });
    cory.place->AddOpponent();
    Until("friends", [&] { return dujean.place->View().opponent->friendship == Friendship::kFriend; });
    std::this_thread::sleep_for(6s);
    CHECK(cory.Connected() && dujean.Connected());

    dujean.Leave();
    Until("Dujean leaves; the third sees the match again", [&] { return third.Sees("match one"); });
    dujean.Offer("match two");
    Until("Cory sees Dujean's own match", [&] { return cory.Sees("match two"); });
    cory.Join("match two");
    Until("Cory goes to it", [&] { return cory.Connected() && cory.Found() == "match two"; });

    third.Offer("match three");
    Until("the third makes one", [&] { return dujean.Sees("match three"); });
    cory.Join("match three");
    dujean.Join("match three");
    Until("two pick it at once: one gets in", [&] { return third.Connected() && (cory.Connected() || dujean.Connected()); });
    Until("the other hears that it can't", [&] { return !cory.place->Reaching() || !dujean.place->Reaching(); });
  }
  std::printf("          all closed; started again\n");
  {
    Player cory(1, *address, "Cory"), dujean(2, *address, "Dujean");
    Until("still friends", [&] {
      const auto friends = cory.place->View().friends;
      return friends.size() == 1 && friends[0].kind == Friend::Kind::kFriend && friends[0].now == Friend::Now::kHere;
    });
  }
  std::puts(g_failed ? "BAD" : "all checks passed");
  return g_failed != 0;
}
