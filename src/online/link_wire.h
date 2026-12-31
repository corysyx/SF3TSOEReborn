// The packets two PCs send each other over the internet, and the question to a STUN server ("what is my address?").
// Standard library only. Everything read here comes from strangers until its token has been checked: nothing is read past
// the end, and whatever isn't exactly right is dropped.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "join_code.h"

namespace sf3tsoereborn::online {

// Two PCs only play together when this is the same on both. Raise it with every change that could make two builds run a
// match differently or not understand each other: these packets, the match rules, anything that changes the fight.
inline constexpr uint32_t kOnlineVersion = 33;
// 2: the host's match rules; 3: in character select too; 4: changed in the lobby; 5: extra switches; 6: gauge on block;
// 7: the extra switches for health, gauges and stun work; 8: custom combo; 9: it stops the fight, its shadows hit; 10: it starts in the air too;
// 19: the colour menu after picking a fighter; 20: custom inputs, EX moves for Akuma; 21: invites
// 22: Super Arts that need a full gauge take the normal number of stocks; 23: moves of the others, two air Hadokens for Akuma; 25: Super Arts of the others
// 27: any move with a punch or a kick, Akuma's two air Hadokens always apart; 28: old stages on the page where the stage is picked
// 29: a custom combo out of a move that hits, fireballs one after another in it, and a Super Art at its end
// 30: the shadows of a custom combo throw fireballs too, and letting go of a button counts as pressing it only for players who want that
// 31: Shin Akuma's red moon on the page where the stage is picked, which every PC has
// 32: no custom combo starts once the round is decided; 33: RANDOM draws from the old stages too

struct Packet {
  enum class Type : uint8_t {
    kHello = 1,  // I want to join: online version, identity
    kWelcome,    // you're in: online version, identity
    kRefused,    // no: a Refusal
    kKnock,      // opens our router for the other side; no answer needed
    kSession,    // the open session, packed (live_session.h); empty = none
    kGame,       // one packet of the game's own
    kPing,       // 4 bytes, to be sent back
    kPong,
    kBye,  // I'm leaving
    kSessionSeen,  // 4 bytes: the checksum of the last kSession that arrived
    kColours,      // a part of how the sender's effects and projectiles look, only for show (SplitColours)
  } type;
  std::span<const uint8_t> body;
};

enum class Refusal : uint8_t { kFull = 1, kVersion = 2 };

inline constexpr size_t kMaxBody = 1400;  // with the headers, still fits one internet packet nearly everywhere

std::vector<uint8_t> WritePacket(uint64_t token, Packet::Type type, std::span<const uint8_t> body = {});
// Nothing unless the packet is ours and carries this session's token. The body points into `bytes`.
std::optional<Packet> ReadPacket(std::span<const uint8_t> bytes, uint64_t token);

// Of a packed session, for kSessionSeen.
std::array<uint8_t, 4> SessionSum(std::span<const uint8_t> session);

// What the colours need can be longer than one packet. Each part has the sum of the whole, its number, how many there are, and its bytes.
inline constexpr size_t kMostColours = 5200;
std::vector<std::vector<uint8_t>> SplitColours(std::string_view whole);  // nothing when it's too long
// Puts the parts together again, in any order. A part of something newer starts over.
class ColourParts {
 public:
  std::optional<std::string> Add(std::span<const uint8_t> part);  // the whole, with the part that completes it
  void Clear() { parts_.clear(); }

 private:
  std::array<uint8_t, 4> sum_{};
  std::vector<std::string> parts_;  // empty: not here yet
};

struct Greeting {  // the body of Hello and Welcome
  uint32_t version = kOnlineVersion;
  uint64_t identity = 0;
  // The sender's versions of the fighters (moves/move_list.h), packed. They come with the greeting so that nobody is ever connected
  // without them: a fight needs the same ones on both PCs.
  std::string moves;
  uint8_t packs = 0;  // the sender's colour packs (colours/pack_looks.h): both PCs go through the same menu for each fighter
  uint64_t stages = 0;  // the sender's old stages, a bit for each (menu/stage_choice.h): only those that both have can be picked
};
std::vector<uint8_t> WriteGreeting(const Greeting& greeting);
std::optional<Greeting> ReadGreeting(std::span<const uint8_t> body);

// STUN (RFC 5389), the binding request only.
using StunId = std::array<uint8_t, 12>;
std::array<uint8_t, 20> StunRequest(const StunId& id);
// Our address as the server saw it, from the answer to the request with this id.
std::optional<NetAddress> ReadStunAnswer(std::span<const uint8_t> bytes, const StunId& id);

}  // namespace sf3tsoereborn::online
