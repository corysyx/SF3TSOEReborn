# Online part 3: play a friend over the internet with a join code

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** two PCs in different homes play ten matches in a row, connected with a join code. No Xbox Live, account or server of ours.

**Architecture:** the game side stays exactly as tested in part 2. A new part, the *link*, runs beside it and pretends to be the other player on this PC: it holds the other player's loopback address (127.0.0.12, port 1000), passes what the game sends there over the internet, and hands back what arrives. The host's open session is sent over the link too, so the joiner's normal Player Match search finds it.

**Tech Stack:** C++23, one UDP socket, miniupnpc (BSD-3) for the router, public STUN servers for the public address.

**Spec:** `docs/superpowers/specs/2026-12-27-online-match-rules-design.md`, sections "Connecting" and 2.

## Global Constraints

- The project never connects to Dwreckgg's live server. We run no server of our own in this part.
- Nothing is sent to the internet, and no router port is opened, until the player presses Host or Join.
- The router port is closed again when the player stops hosting or the game closes, and carries a time limit in case of a crash.
- A join code holds the host's internet address. The screen says so, and tells the player to send it only to friends.
- Everything that arrives from the internet is untrusted: every length is checked, and packets without the session's token are dropped before anything reads them.
- Code taken from doa4-online keeps its MIT notice; miniupnpc keeps its BSD notice. No 3SX code.
- Play.bat, with online off, doesn't change.

## Review Focus

- A strict home network where the host's port can't be opened: the player gets a clear next step (the reply code), not endless waiting.
- A mistyped, old or wrong-version code: a message that says which, at once.
- The two PCs have different builds: refused, saying who must update, because they would drift apart in a match.
- A stranger sends packets to the open port: ignored, no reply, no crash, no log flood.
- The connection drops mid-match: the game's own "connection lost" message within about 10 seconds, and hosting works again after it.

## Task 1: Codes and packets

**Files:** Create `src/online/join_code.h`, `src/online/link_wire.h`, tests for both.

- [ ] `MakeCode(Code{ip, port, token})` and `ReadCode(text)`: letters and digits only, without look-alikes (0/O, 1/I/L), in groups of four, any case, spaces and dashes ignored; carries a version and a checksum. Errors: `kTypo`, `kOtherVersion`.
- [ ] Packets: Hello, Welcome, Refused(reason), Session, Game, Ping, Bye; each has the version and token. Reader rejects anything short, long or unknown.
- [ ] Tests: round trip; every single-character mistake caught; random bytes never accepted or read past the end.

## Task 2: The link

**Files:** Create `src/online/link.{h,cpp}`, `tests/host/link_test.cpp`.

- [ ] States: off, starting, hosting(code), joining, connected(ping), failed(message). One background thread, one internet socket, one stand-in socket.
- [ ] Hello carries the build number and rule data version; a difference is refused.
- [ ] Test on loopback with two links and pretend games: join, packets both ways, wrong token ignored, build mismatch refused, one side vanishing noticed within 10 seconds, host again afterwards.

## Task 3: Getting through home routers

- [ ] Public address by STUN, from the same socket the link uses. Two servers, tried in turn.
- [ ] Port opening by UPnP (miniupnpc) and NAT-PMP, closed on Stop.
- [ ] If the router refuses: the joiner's screen shows a **reply code** to send back. The host enters it, and both PCs then send to each other at the same time, which opens most home routers without any setting.
- [ ] Same home: try the host's local address as well.
- [ ] Tests for the STUN reader and the reply code path, with pretend servers.

## Task 4: The screen

- [ ] F4 menu, new page **Play Online**: Host (shows the code, Copy), Join (Paste, Join), the state in plain words, ping, Stop.
- [ ] While connected, the host's session reaches the joiner's search. `Online.bat` starts one copy with online on; players use their own names and saves.
- [ ] Answer the lobby's ping, now shown as "?".

## Task 5: Real test

- [ ] Both PCs run Setup on the same commit. First over the internet, one hosting, then swapped.
- [ ] Ten matches in a row without a desync, both to the end, with the result the same on both screens.
- [ ] Record networks, ping and results in `STATUS.md`. Then Part 4: match rules (dip switches).

## Known limits

If both homes have the strictest kind of router (common on mobile internet), they can't connect directly. That needs a relay server, which is a later option in the spec.
