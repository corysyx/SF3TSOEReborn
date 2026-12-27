// Our answers to the game's Xbox Live and network calls, used in place of the toolkit's while online_enabled is on.
// Each takes the toolkit's own version (may be null) and the game's registers and memory, like the call itself.
#pragma once

#include <cstdint>

#include <rex/hook.h>

namespace sf3tsoereborn::online {

using Answer = void(PPCFunc* original, PPCContext& ctx, uint8_t* base);

// Players
Answer GetXuid, GetName, GetTitleAddress, AddressToIp, IpToAddress, AddressToMachine;
// Sessions
Answer StartMessage, QosListen, QosLookup;
// Secure connections: there is nothing to set up between copies, so they are always ready.
Answer Succeed, ConnectStatus;
// Packets
Answer Bind, CloseSocket, ReceiveFrom, OverlappedResult, SendTo;

// Once per frame: keeps an open session listed.
void TickSessions();

}  // namespace sf3tsoereborn::online
