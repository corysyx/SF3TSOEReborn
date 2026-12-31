// The link: plays the part of the other player on this PC, and carries the game's packets to the real one at their home.
//
// On this PC it holds a loopback address (Options::stand_in). What the game sends there goes out over the internet; what
// arrives from the internet is handed to the game as if the stand-in had sent it. The game can't tell the difference from
// two copies on one PC. The open session of either side is passed along too, so a search finds it.
//
// No toolkit code: tests/host runs two links against each other.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "join_code.h"

namespace sf3tsoereborn::online {

// What both see when their games aren't the same version.
inline constexpr const char* kOtherVersion = "You and your friend have different versions. Both run Setup.bat, then try again.";

struct LinkStatus {
  enum class State { kOff, kStarting, kHosting, kJoining, kConnected, kFailed } state = State::kOff;
  std::string message;     // for the player, in plain words
  std::string code;        // hosting: send this to your friend
  std::string reply_code;  // joining, when the host can't be reached: send this back
  int ping_ms = -1;        // connected; -1 = not measured yet
  uint64_t peer = 0;       // connected: the other player's identity
};

// Opening a port on the home router. Given the port and this PC's address at home; may take seconds. Gives the address
// the internet can reach it at, and what closes it again.
struct OpenedPort {
  NetAddress outside;
  std::function<void()> close;
};
using PortOpener = std::function<std::optional<OpenedPort>(uint16_t port, uint32_t home_ip)>;

struct LinkOptions {
  uint64_t identity = 0;
  NetAddress game;      // where the game listens on this PC
  NetAddress stand_in;  // the loopback address the link takes
  uint16_t port = 27330;  // for the internet; any free one if it's taken
  std::vector<std::pair<std::string, uint16_t>> address_servers = {{"stun.l.google.com", 19302},
                                                                    {"stun.cloudflare.com", 3478}};
  PortOpener open_port;  // may be empty
  uint32_t home_ip = 0;  // 0 = find out
  std::string moves;     // our versions of the fighters, packed; the friend gets them as we connect
  uint8_t packs = 0;     // our colour packs, the same way
  uint64_t stages = 0;   // our old stages, too
  uint32_t version = 0;  // 0 = kOnlineVersion; tests pretend to be another
  std::chrono::milliseconds lost_after{10000};
  std::chrono::milliseconds give_up_finding{6000};  // for our internet address
  std::chrono::milliseconds offer_reply_after{5000};
};

class Link {
 public:
  Link();
  ~Link();
  // Each starts over, leaving whatever was going on.
  void Host(LinkOptions options);
  // Says what is wrong with the code, or nothing and starts joining.
  std::optional<std::string> Join(std::string_view code, LinkOptions options);
  // The host enters the code the other player sent back. Says what is wrong with it.
  std::optional<std::string> EnterReply(std::string_view code);
  // Says goodbye and closes the router port in the background; waits for that at most this long.
  void Stop(std::chrono::milliseconds wait = std::chrono::milliseconds(0));

  LinkStatus Status() const;
  // Our own open session, packed; empty = none.
  void SetSession(std::string packed);
  // True while connected to a friend whose PC has said that it holds exactly what SetSession was last given.
  bool PeerHasSession() const;
  // The other side's, while connected; empty = none.
  std::string PeerSession() const;
  // Our own effect colours, packed, and the other side's while connected. Passed on as they are; empty = none.
  void SetColours(std::string packed);
  // Our versions of the fighters and the friend's, as they were when the two connected. Nothing if they never did. They stay when the
  // connection is lost, as the fight that's on may still need them.
  std::optional<std::pair<std::string, std::string>> Moves() const;
  std::optional<std::pair<uint8_t, uint8_t>> Packs() const;
  std::optional<std::pair<uint64_t, uint64_t>> Stages() const;
  std::string PeerColours() const;

 private:
  class Run;
  std::shared_ptr<Run> run_;
  std::string session_, colours_;
};

}  // namespace sf3tsoereborn::online
