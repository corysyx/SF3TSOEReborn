# Online part 2: two copies on one PC finish a match

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** two copies of the game on one Windows PC find each other through the game's own Player Match menu and finish a fight.

**Architecture:** the game keeps its own lobby, packets and rollback. We answer the Xbox Live and XNet calls around them. Each copy has its own loopback address (127.0.0.1, 127.0.0.2), so both can keep the game's port 1000. Hosted sessions are small files in a shared folder, which Part 3 replaces with join codes.

**Tech Stack:** C++23, ReXGlue hooks (`REX_HOOK_RAW`), Winsock, host tests in `tests/host`.

**Spec:** `docs/superpowers/specs/2026-12-27-online-match-rules-design.md`. Input: `docs/online/live-calls.md`.

## Global Constraints

- Everything here works only with `online_enabled` on; normal play doesn't change.
- Addresses are for the vanilla `default.xex`. No title update, no DLC.
- No game files in the repo. No 3SX code (AGPL). Keep notices for anything taken from MIT or BSD projects.
- Loopback only: nothing listens on, or sends to, the network in this part.
- Every C++ change passes the host tests and the Windows compile check before a push.

## Review Focus

- A copy that crashed leaves its session file behind: it must stop showing up within 10 seconds.
- A session file that is half written or damaged: ignored, no crash.
- The other copy closes mid-match: the game shows its own "connection lost" message, no hang.
- A packet larger than the game's receive buffer: cut to the buffer, never written past it.
- The game closes a socket while a receive is waiting: the receive ends, and nothing is written afterwards.

## Task 1: Player identity

**Files:** Create `src/online/live_player.h`, `tests/host/live_player_test.cpp`. Modify `src/xbox_live.cpp`, `src/online/live_intercept.cpp`, `src/online/live_session.h`.

**Produces:** setting `online_player` (1 to 8, default 1); `uint64_t PlayerXuid(int n)`; `std::array<uint8_t,36> PlayerAddress(int n)` (IP `127.0.0.n`, last byte of the network card address = n); `std::optional<int> PlayerFromAddress(std::span<const uint8_t,36>)`.

- [ ] Test: players 1 and 2 have different XUIDs and addresses; the address goes back to the number; an unknown address gives nothing.
- [ ] Use them in `XamUserGetXUID`, `XamUserGetSigninInfo`, `XNetGetTitleXnAddr` and `WriteSessionInfo`. All four must agree.
- [ ] `NetDll_bind` to `0.0.0.0` becomes a bind to the player's own `127.0.0.n`.
- [ ] Answer `XNetXnAddrToInAddr` (`0x82697CF8`, used by the join at `0x82476130`) and `XNetInAddrToXnAddr`.

## Task 2: Receiving packets

The toolkit's `NetDll_WSARecvFrom` always fails, and `WSAGetOverlappedResult`, `WSAEventSelect` and `WSACancelOverlappedIO` are empty. Without this no copy hears another.

**Files:** Create `src/online/live_socket.{h,cpp}`, `tests/host/live_socket_test.cpp`.

- [ ] Read how the game waits for a receive (callers of `0x82697FD0`, `0x82697FD8`, `0x82697FF0`; library around `0x8269A698` to `0x8269EA50`) and write it in `live-calls.md`: event, polling or completion routine; which error it expects while waiting.
- [ ] Test with two real loopback sockets: a waiting receive completes when a packet arrives, with its size and sender; an oversized packet is cut; closing ends a waiting receive.
- [ ] Implement, then hook the four functions.

## Task 3: Finding a session

**Files:** Create `src/online/session_folder.{h,cpp}`, `tests/host/session_folder_test.cpp`.

**Produces:** `Publish(const HostedSession&)`, `Remove(id)`, `List()`; a session is refreshed every 2 seconds and ignored when older than 10.

- [ ] Test: publish, list, remove, expiry, damaged file, a copy doesn't list its own session.
- [ ] `XSessionCreate` publishes; `XSessionDelete` removes; `XSessionSearchEx` writes results (92 bytes each, layout checked against `0x8247BBA0`, stride `0x5C`) with the properties and contexts the host set.
- [ ] `XNetQosLookup` (`0x82697E08`, called at `0x8247AC08`): one finished entry per session. The game waits until the pending count at `+4` is 0 and sorts by the 16-bit value at entry `+0xE` (`0x8247ACF4`).

## Task 4: Joining

- [ ] Answer `XSessionLeave` (`0x000B0013`), which the toolkit fails with `0x80004005`.
- [ ] `Two-Players.bat`: starts players 1 and 2 in windows, with separate `data` folders and logs.
- [ ] User test: player 1 creates a Player Match, player 2 finds and joins it. Fix from the two logs until both are in the lobby.

## Task 5: The match

- [ ] User test: start a fight, finish it, return to the lobby. Fix from the logs.
- [ ] Repeat with a delay added to received packets (setting `online_test_delay_ms`), at 50 and 100 ms, to see rollback work.
- [ ] Record in `STATUS.md` exactly what was tested. Then write the plan for Part 3 (join codes, internet).
