// Two players on this PC with the real link, the real connection code and a server at the address given. Started by run.mjs.
#include <atomic>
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
  std::atomic<bool> offering = false;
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
      return MeetingOptions::Now{link.Status(), offering, !link.PeerSession().empty()};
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
    offering = !session.empty();
    link.SetSession(session);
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
  {
    Player cory(1, *address, "Cory"), dujean(2, *address, "Dujean");
    Until("both online", [&] { return cory.Online() && dujean.Online(); });
    dujean.place->Add(cory.place->View().label);
    Until("Cory is asked", [&] { return cory.place->View().friends.size() == 1; });
    cory.place->Accept(cory.place->View().friends[0].id);
    Until("friends", [&] {
      const auto friends = dujean.place->View().friends;
      return friends.size() == 1 && friends[0].kind == Friend::Kind::kFriend && friends[0].now == Friend::Now::kHere;
    });

    cory.Offer("match one");
    Until("Dujean's search finds Cory's match", [&] {
      return dujean.Found() == "match one";
    });
    Until("Dujean sees that Cory plays", [&] { return dujean.place->View().friends[0].now == Friend::Now::kPlaying; });
    // Around a fight the game closes its match and opens another.
    cory.Offer("");
    std::this_thread::sleep_for(4s);
    CHECK(cory.Connected() && dujean.Connected());
    cory.Offer("match two");
    Until("the next match is found too", [&] { return dujean.Found() == "match two"; });
    // The other one makes the match, over the same link.
    cory.Offer("");
    dujean.Offer("match three");
    Until("Cory finds Dujean's match", [&] { return cory.Found() == "match three"; });
  }
  std::printf("          both games closed; started again, and both make a match at once\n");
  {
    Player cory(1, *address, "Cory"), dujean(2, *address, "Dujean");
    cory.Offer("cory's");
    dujean.Offer("dujean's");
    Until("still friends, and connected", [&] { return cory.Connected() && dujean.Connected(); });
    Until("each finds the other's", [&] { return cory.Found() == "dujean's" && dujean.Found() == "cory's"; });
  }
  std::puts(g_failed ? "BAD" : "all checks passed");
  return g_failed != 0;
}
