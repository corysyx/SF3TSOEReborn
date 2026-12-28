// Our answers to the game's Xbox Live and network calls, used in place of the toolkit's while online_enabled is on.
// Each takes the toolkit's own version (may be null) and the game's registers and memory, like the call itself.
#pragma once

#include <cstdint>
#include <optional>

#include <rex/hook.h>

#include "rules/match_rules.h"

namespace sf3tsoereborn::online {

using Answer = void(PPCFunc* original, PPCContext& ctx, uint8_t* base);

// Players
Answer GetXuid, GetName, GetTitleAddress, AddressToIp, IpToAddress, AddressToMachine;
// Sessions
Answer StartMessage, DirectMessage, QosListen, QosLookup;
// Secure connections: there is nothing to set up between copies, so they are always ready.
Answer Succeed, ConnectStatus;
// Packets
Answer Bind, CloseSocket, ReceiveFrom, OverlappedResult, SendTo;

// Once per frame: keeps an open session listed.
void TickSessions();

// The rules in our lobby. For the lobby's switch menu (lobby/lobby_rules.h).
// Ours while we host a player match; nothing otherwise.
std::optional<rules::RuleBytes> HostedRules();
void ChangeHostedRules(const rules::RuleBytes& changed);
// The friend's PC has our session, rules included, as it is now.
bool FriendHasSession();
// Joined to someone's match: takes on its rules as they are now. True when that changed something.
bool FollowHostRules();

}  // namespace sf3tsoereborn::online
