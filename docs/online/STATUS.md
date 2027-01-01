# Status

Read this first. It is how the two of us, and our Claudes, stay in step.

- **What we're making:** `docs/superpowers/specs/2026-12-27-online-match-rules-design.md`
- **What we know about the dip switches:** `docs/online/dip-switches.md`
- **What to do now:** `docs/superpowers/plans/2026-12-27-online-1-build-and-find.md`

## Rules

1. Work on your own branch from `online`: `online-calls` (Track A) or `dip-switches` (Track B).
2. Update the table below in the same commit as the work.
3. Merge into `online` only when that task's checks pass.
4. Never commit game files, `assets/`, `generated/`, `default.xex`, `default.xexp` or a built game. This repository is public.

## Tasks

| Task | Track | Who | State |
|------|-------|-----|-------|
| 1. Baseline build | Both | corysyx done, friend to do | Builds and runs on corysyx's PC, without a title update |
| 2. Log lines | A | Track A | Done, tests pass |
| 3. Intercept Live calls | A | Track A | Done. Works in the real game |
| 4. Record the calls | A | Track A | First recording: the game turned away at the online menu. Fix added, second recording next |
| 5. Rules data | B | Track B | Done, merged into `online` |
| 6. Title update addresses | B | | Dropped, not needed |
| 7. Change a rule in a real match | B | Track B | Done offline, from the game's own Dip Switches screen with every page open. Next: an online player match |

## Build results

| PC | Windows | GPU | Offline match | Date |
|----|---------|-----|---------------|------|
| Second PC (laptop) | 11 or 10, not noted | Intel UHD + NVIDIA Quadro T1000 | Runs smoothly on the NVIDIA card. Full match not confirmed yet | 2026-12-27 |

## Notes and decisions

- 2026-12-27: Going with the original online and its rollback, using Dwreckgg's doa4-online as the main reference.
- 2026-12-27: `default.xex` checked, and it is the version the project expects. GGPO is in the game (`SF3NetMessage_GGPOMsg`).
- 2026-12-27: Found the dip switches and why they're ignored online: match setup uses the defaults unless offline.
- 2026-12-27: The game uses `XMsgStartIORequest`, not the `Ex` version. It also uses `WSAEventSelect`, `XNetRegisterKey`,
  `XNetConnect`, `XNetQosLookup`, `getsockname` and others that the toolkit leaves as empty placeholders.
- 2026-12-27 (Track B): `tests/host/CMakeLists.txt` now exists on `dip-switches`. Track A: add your test with one
  `add_host_test(...)` line instead of making a second file.
- 2026-12-27 (Track B): **check before pushing any branch.** `.github/workflows/ci.yml` runs on every push. If this
  repository has the game file secret set, it builds the game and uploads it as a workflow artifact, which breaks rule 4.
  Until that's settled, Track B puts `[skip ci]` in its commit messages.
- 2026-12-27: Building without a title update. The one we have fits the game, but isn't the one this project was made for.
- 2026-12-27: Fixed `scripts/extract_tu.py`, which picked the wrong file when an update holds a data file bigger than the patch.
- 2026-12-27 (Track A): answers for Track B. All 72 default bytes are now in `match_rules.cpp`, read from the game. The
  sum stays 0; a fight never reads it. "Air combo skill" (byte 65) goes up to 3, not 1: the plan was wrong.
- 2026-12-27 (Track A): merged `dip-switches` into `online`. Pull `online` before you carry on.
- 2026-12-27 (Track A): the automatic build needs the original author's private game files, which forks don't get, so it
  can't build or upload anything here. Never add `ASSETS_REPO` or `ASSETS_TOKEN` to this repository. Keep using `[skip ci]`.
- 2026-12-27 (Track A): the first call recorder build failed on Windows, because `FormatMessage` is also a Windows macro.
  Fixed. Before pushing C++ that has Windows-only parts, compile-check it with real Windows headers:
  `clang++ --target=x86_64-w64-mingw32 -fsyntax-only` (needs `g++-mingw-w64-x86-64-posix`).
- 2026-12-27 (Track A): a failed build no longer deletes the last working game.
- 2026-12-27 (Track A): why the online menu turned us away. The game waits for the system notification `0x02000001` with
  value `0x001510F0` ("connected to Xbox Live"; checked every frame at `0x82474C40`), and the toolkit never sends it. We now
  send it when the setting `online_enabled` is on. It's off unless you start the game with `Record-Online.bat`.
- 2026-12-27 (Track A): `Install-DLC.bat` installs DLC you own. It isn't needed for online play or for the match rules. **Don't use it yet, see below.**
- 2026-12-27 (Track A): second recording. The "connected" notification reached the game in both runs. Both runs then
  crashed just after pressing Start, before the online menu: once with two loading threads reading bad addresses, once
  calling a bad address from `0x824B02E8` (the game's file-opening code). An earlier run without DLC and without the
  notification got past that point. Main suspect: the eight add-ons, possibly because some expect the title update.
  Not proven. Next test: the same run with the DLC moved out of `data`.
- 2026-12-27 (Track A): same build with the DLC moved out of `data`: no crash, and Ranked Match opened. So the add-ons
  cause the crash. The title update's program contains the music pack code (`DLC_MP_%u.txt`, `PlayDLCSound`,
  "corrupt DLC" messages) and the original's doesn't, so the packs very likely need the update. Which pack crashes the
  game hasn't been tested. Leave DLC out until the project has an update build.
- 2026-12-27 (Track A): Ranked Match then said "Xbox LIVE Sign In Required". Cause: `0x8247E4C0` wants bit 0 of
  `dwInfoFlags` (account can use LIVE) as well as sign-in state 2, and `XamUserGetSigninInfo` always gave 0. It now
  gives 1 when `online_enabled` is on. Not yet run in the game.
- 2026-12-27 (Track A): the sign-in fix works in the game. Ranked and player matches search, find nobody, create a session
  and then said "Failed to host game", because the toolkit always fails `XNetQosListen`. Full list of calls:
  [live-calls.md](live-calls.md). Hosting is now answered (`src/online/live_session.h`). Host tests pass; not yet run in
  the game.
- 2026-12-27 (Track A): **hosting works in the game**. The user opened a Player Match lobby, and Ranked Match created
  its session without an error. Next is
  [part 2](../superpowers/plans/2026-12-27-online-2-two-copies-one-pc.md): two copies on one PC. The largest piece is
  receiving packets, which the toolkit doesn't do at all.
- 2026-12-27 (Track B): **slow, choppy game on PCs with two graphics cards.** On the second PC the log said
  `Vulkan device 'Intel(R) UHD Graphics'`: Windows had put the game on the weak built-in chip and, on that run, didn't
  even list the NVIDIA one. Saving `GpuPreference=2;` for `sf3tsoereborn.exe` (today `USF3-Online.exe`) under
  `HKCU\Software\Microsoft\DirectX\UserGpuPreferences` fixed it: the next start listed and used the Quadro T1000.
  - Cause: the toolkit does export `NvOptimusEnablement` and `AmdPowerXpressRequestHighPerformance`, but from a `.dll`.
    The drivers only look in the `.exe`.
  - Fix, for everyone: `src/graphics_card.cpp` exports both from the `.exe`, and the first start from a folder saves the
    Windows choice and restarts the game once. A choice the player already made in Windows is never changed.
  - Tested: host tests, and the Windows part on its own under Wine. **Not yet built into the game or run on a real PC.**
  - To check a PC: look for the `Vulkan device '...'` line in the newest file in `logs`.
- 2026-12-27 (Track B): **Match Rules menu**, in F4 under "Match Rules", with all 48 switches. It replaces the planned
  `rules_test_ground_parry_off` setting. The choice is kept in `data/settings.toml` (`match_rules_enabled`, `match_rules`).
- 2026-12-27 (Track B): the hook is on `0x822D4188`, not `0x82306558` as planned. Every fight goes through it, while the
  game can skip the sets that `0x82306558` fills and use the local set. The chosen rules are swapped in only while that
  function reads them. It does nothing for the online set, the replay set, mode 2 or mode 5. For online rules, the same
  hook can apply what both players agreed on, on set 2.
- 2026-12-27 (Track B): checked by running the recompiled `0x822D4188` with the hook: ground parry off changes exactly the
  two ground parry bits (`0x300`) and nothing else. Each fight writes a `[rules] fight in mode ...` line to the log.
- 2026-12-27 (Track A): **part 2, tasks 1 to 4 built; not yet run in the game.** `src/online/`:
  - `live_player.h`: each copy has a number, XUID and address. Copies on one PC use 127.0.0.11, .12 and so on, so each
    can have port 1000. Setting `online_player`.
  - `live_socket`: receiving in the background. The game polls the overlapped status word: `0x103` is waiting, anything
    else is done (`0x826B5C98`). The toolkit's `WSASendTo` also gets the port's byte order wrong, so ours replaces it.
  - `session_folder` and `live_session`: open sessions as files in `sessions`, and the search results made from them.
  - `live_answers`: all answers to the game. They count only with `online_enabled` on.
  - Tested: 7 host tests, and a pretend two-player run of the answers (host, search, addresses, packets both ways,
    close). Windows compile check passes. `Two-Players.bat` starts both copies.
- 2026-12-27 (Track A): read the `fast-graphics-card` branch. The code looks right. It hasn't been merged, because it
  hasn't been built into the game or run on a real PC yet. Could Track B build that branch on the laptop and check the
  `Vulkan device` line? Then merge it.
- 2026-12-27 (Track A): **two copies on one PC joined a lobby and started a fight, first try** (Windows, RTX 5070, no
  DLC). Player 2's search found player 1's Player Match; both screens showed the same clock and positions. Closed about
  20 seconds into the fight, so finishing a match isn't tested yet. Known gaps: the lobby shows "PING: ?", and message
  `0x0005800E` (the other player's profile, app 0xFC) fails with `0x80004005`; neither stopped the match.
- 2026-12-27 (Track A): `Two-Players-Lag.bat` adds 50 ms each way (`online_test_delay_ms`), to test rollback. Not yet run
  in the game.
- 2026-12-27 (Track A): **the lag test works in the game.** With 50 ms each way (measured in the log: 106 ms for the first
  reply), two copies fought for 68 seconds without a disconnect or error, and the user said it played well. Not seen in
  any log yet: a match ending and the return to the lobby.
- 2026-12-27 (Track A): plan for [part 3](../superpowers/plans/2026-12-27-online-3-internet.md), playing over the internet
  with a join code. The game side stays as it is; a separate link stands in for the other player.
- 2026-12-27 (Track A): **part 3, playing over the internet, is built; not yet run in the game or between two homes.**
  - F4 menu, Play Online: Host gives a code, Join takes it. `Online.bat` starts the game with online on.
  - `link` stands in for the friend at a loopback address, so the game sees the same thing as with two copies on one PC.
    `join_code`, `link_wire`: codes and packets. `router`: UPnP through `third_party/miniupnpc`. NAT-PMP isn't built; a
    router without UPnP is handled by the reply code.
  - Players are now known by a 40-bit identity (`live_player.h`), different on every PC, instead of a player number.
  - **Raise `kOnlineVersion` in `link_wire.h`** with any change that could make two builds run a match differently, such as
    the match rules. Two PCs only connect when it's the same.
  - Tested: 9 host tests, with address and thread checkers; two separate programs joining by code with a pretend game;
    Windows compile check. Not tested: a real router, real address servers, the menu page itself.
  - The lobby still shows "PING: ?". The menu page shows the real ping.
- 2026-12-27 (Track A): **two PCs finished an online match with a join code** (user's log, 21:39 to 21:43). Connected,
  Player Match lobby, a fight of 2 min 15 s, `XSessionEnd`, and both back in the lobby. That is also the first match seen
  to end. The friend's first join left again after 2 seconds; the second one stayed. Not in the log: the ping, and whether
  the router port or the reply code made the connection.
- 2026-12-27 (Track A): read the `match-rules-menu` branch. The hook on `0x822D4188` is the right place for the online
  rules too. It merges with `online` except for one spot in `src/settings.cpp` (both add a section to the F4 menu). Next,
  once agreed: merge it, then part 4, sending the host's rules over the link with an Accept step. That change must raise
  `kOnlineVersion`.
- 2026-12-27 (Track B): **the same match from the joining PC's log** (Quadro T1000 laptop, 21:39 to 21:43, `online` at 3de0290,
  DLC moved out). Both logs agree that the match ran to the end with no disconnect.
  - Join code to "Connected" took under 0.1 s. The first lobby was left after 2 s, the next two searches led to no lobby,
    and the fourth search joined and stayed.
  - `XSessionStart` to `XSessionEnd` was 143 s (the fight itself about 2 min 10 s). This PC then left and deleted the session
    3 s later and went to the main menu.
  - `XLIVEBASE` messages `0x5800E` and `0x58017` aren't implemented. They failed on joining and at the end, with no visible harm
    in the log.
  - From the user: the two PCs were on **different internet connections**, and both screens showed the **same winner**. He said it "ran alright".
  - Still open: the ping.
- 2026-12-27 (Track B): **the dip switches are now in the game's own menu, not in F4** (the user's choice). Branch
  `match-rules-menu`, with `online` merged in. This replaces the F4 "Match Rules" section and its two settings, which are gone.
  - The game already has the screen: Help & Options, Settings, Dip Switches (`dip.gfx`; `GetDIPData` and `SaveDIPData` in
    `0x82291530`). It saves all 48 switches with the player's options, at `+0xD0C4` in the profile from `0x8222B5B0`.
    Offline match setup (`0x8222BF40`) already uses them.
  - Pages 7 to 10 are locked until you've played enough or have the add-on. `0x822D7408` decides that, so it's hooked to
    give the last page.
  - The hook on `0x822D4188` now only logs the rules each fight used, changed switches by byte number.
  - Checked: the lock test read from the game code, 636 rule and mode cases on the recompiled function, 10 host tests.
- 2026-12-27 (Track B): **part 4 is built on `match-rules-menu`: player matches use the host's dip switches. Not yet run in a
  game.** The user asked for it. It changes `src/online`, so **Track A: please read it before it's merged into `online`.**
  - When the game creates a player match (context `0x800A` = 1), the host's saved switches are read from the profile and go into
    `HostedSession::rules` as text. They stay as they were at that moment. Ranked matches keep the arcade rules.
  - The friend's PC takes the rules of the exact session it joins (matched on the 60 bytes), as its search found it. The hook
    on `0x822D4188` puts them in for the online set, on both PCs.
  - `kOnlineVersion` is now 2: **this branch and `online` can't connect to each other until it's merged.**
  - To check after a match: the `[rules] fight in mode 2 ... changed switches:` lines must be the same in both logs.
  - Checked: all 106 switch values through the recompiled function, online and offline; a session with every switch changed is
    334 bytes; 10 host tests.
  - Not done: showing the friend the rules before the fight (the Accept step), and replays of matches with changed rules.
- 2026-12-27 (Track B): **the dip switches work in the game, offline** (laptop, log at 22:01). The user turned Ground Parrying
  off: ground parries stopped working and air parries still did. The log shows it and the eight switches turned on from the last
  pages: `0=0,56=1,57=1,58=1,59=1,60=1,61=1,63=1,64=1`.
- 2026-12-27 (Track B): **`match-rules-menu` is merged into `online`**, at the user's request. It brings the dip switches, the
  host's rules in player matches and the fast graphics card fix. **Both players must run setup again**: `kOnlineVersion` is 2, so
  older builds are refused. Track A: please read the changes in `src/online`. Not yet run: a player match with changed rules.
- 2026-12-27 (Track B): **player matches with changed rules work between the two homes** (user; the host's log, 22:11 to 22:20, four
  fights with `56=1,57=1,58=1,59=1,60=1,61=1,63=1,64=1`). The other PC's `[rules]` lines haven't been compared yet.
- 2026-12-27 (Track B): **the Super Art pick now follows the host's rules too**, on `match-rules-menu`. The user found that the
  switches only took hold after the pick. Character select asks `0x822D3CF8` ("All Super Arts available") and `0x822D3D40` ("Super
  Arts" off) itself, and the game answers no to both online, because the online set has no "changed" flag at `0x83435538`. Both
  are hooked to answer from the agreed rules in mode 2. `kOnlineVersion` is 3: both players need this build. Host tests and the
  compile check pass; **not yet run in a game.**
- 2026-12-27 (Track B): the Super Art fix is in `online`, at the user's request. **Both players need setup again** (version 3).
- 2026-12-27 (Track B): **the lobby shows both players the changed switches**, on `match-rules-menu` only, until the user has seen it.
  - It uses the lobby's own "Ruleset" line (`txtRuleset` in `matchLobby.gfx`, 672 wide, letters shrink to fit), in place of
    "Standard": `Ground Parrying: OFF, Super Arts: OFF +3 more`. With nothing changed it says "Standard" as before.
  - `0x8228C6B0` gives the menus their words. While a match with changed switches is open, the hook swaps the three ruleset
    entries of the text table (`0x82E3E888`, by language) for the length of that call. Switch names and ON/OFF come from the
    game's other table (`0x82E3E870`).
  - The online rules are now cleared when the session is deleted, so the Create Match screen says "Standard" again.
  - It only shows text, so `kOnlineVersion` stays 3 and this branch plays with `online`.
  - Checked with the game's own tables and texts, all 106 switch values and 10 host tests. **Not yet seen in a running game.**
- 2026-12-27 (Track A): **read Track B's online changes (up to ab5b7ab) and compared both logs.**
  - No bugs found by reading: the rules are fixed when hosting, checked on arrival, and taken from the exact session joined.
  - The other PC's `[rules]` lines for the player matches of 22:11 to 22:20 show the same eight switches in all four fights. That
    was the open check. Two later fights (22:23, 22:25) had them too, and one at 22:30 also had `0=0` (ground parries off).
  - `match-rules-menu` (8319775, the lobby's Ruleset line) also looks right and only changes what's shown. It can be merged
    once someone has seen it in the game.
- 2026-12-27 (Track A): **a lost connection comes back by itself; not yet run in the game.** At 22:13:32 the link heard nothing
  for 10 seconds and gave up, and the friend had to join again. Now the joining side keeps trying the addresses that worked, and
  the host keeps knocking at the friend's last one. A goodbye still ends it. This brings the link back, not a fight that the game
  has already ended. New test in `link_test`: a wire between the two sides that is cut and mended.
- 2026-12-27 (Track A): **the lobby's "PING: ?"; not yet run in the game.** The other player's times are at `+0x178` in the lobby
  object (eight floats in seconds, -1 = "?"). The game sends five pings of its own (`0x824A1E58`), the first after 5 seconds, and
  updates the row only when all five are answered (`0x82219E18`, `0x82206B90`). So "?" is normal at first; whether the game's own
  ping ever arrives isn't known. `lobby_ping.cpp` fills in the link's ping until then.
  - To check: stay in the lobby for 10 seconds, then look for `lobby ping of player` in the log. "from the link" is ours,
    "measured by the game" is the game's. With two copies on one PC there is no link, so only the second can appear.
  - `kOnlineVersion` stays 3: packets and fights are unchanged.
  - Checked: 10 host tests; Windows and Linux compile check (not a full build).
- 2026-12-27 (Track A): **merged `match-rules-menu` (the lobby's Ruleset line) into `online`**, at the user's request, so it can be
  tested together with the lost connection fix and the ping. `kOnlineVersion` stays 3. Not yet seen in a running game.
- 2026-12-27 (Track B): the user has moved to a **colour editor**, and Track A takes the dip switches from here. First part, on
  branch `colour-edit`: the game puts the player's own colours from `data/colours/` on a fighter as a fight loads. See
  [colours.md](../colours.md). It only changes what's shown, so `kOnlineVersion` stays 3. Tested on the real colour file, 11 host
  tests; **not yet seen in a running game.**
- 2026-12-27 (Track B): **`colour-edit` is merged into `online`**, at the user's request: from now on there's one version for both
  players. Without files in `data/colours/` the colours part does nothing. `kOnlineVersion` stays 3.
- 2026-12-27 (Track B): first run of the colours in the game (log at 23:10): the file was read for Ryu, outfit 0 (Square / X is
  outfit 0, as the icon list says), but he stayed white. Two possible causes, both handled now: `base + address` is 0x1000 off for
  game memory from `0xE0000000` up on Windows (use `rex::memory::GuestPtr`; **worth checking in other hooks**), and `0x82210600` can
  replace the outfit after it's loaded. The result is also checked after loading, with a line in the log. Not yet seen working.
- 2026-12-27 (Track B): second run of the colours: all 38 were in place after loading, and Ryu was still white. The fighter isn't
  painted from those: `0x8230B690` copies a full-colour set from `0x8222D8E8` straight onto the strip. That one is hooked now. The
  same set is what `SF3NetMessage_PlayerColors` seems to send, which may be the way to show a player's own colours to the friend.
  Checked by running the game's own `0x8230A300`, `0x8222D8E8` and `0x8230B690` with Ryu's files: the last version comes out white
  like in the game, this one green, for both players, with and without a full set. Not yet seen in a running game.
- 2026-12-27 (Track A): **the host can change the dip switches in the online lobby: RT opens a menu.** The user asked for it. **Not
  yet built into or run in the game.** `kOnlineVersion` is 4: both players need setup again.
  - It's our own menu, drawn over the lobby (`src/lobby`), because the game's own screen (`dip.gfx`) replaces the lobby one. Same
    layout, buttons, names and descriptions, and the game's font, read at start from `assets/zip/font.wad.zip`. In Japanese the
    names are in English, as that font has no Japanese letters.
  - Player matches only, host only. It changes this lobby's rules and not the saved switches. RT and LT do nothing in this lobby
    otherwise (`matchLobby.gfx` uses them for replays only).
  - No fight can start with different rules: `getReadyStatus` in `matchLobby.gfx` needs every player ready, and the menu opens only
    while the host isn't, keeps the controller, and closes once the friend's PC has confirmed the change (new packet
    `kSessionSeen`). The friend's game follows the session it joined every frame (`FollowHostRules`) and says so on screen.
  - Hooks: `XamInputGetState` and `XamInputGetKeystrokeEx` (the controller), `0x82264070` and `0x82264210` (who is ready). The
    lobby screen is at `0x82F0F4C8`; the descriptions are texts 302 to 349, listed at `0x82109DB8`.
  - Checked: 13 host tests; a rehearsal of two programs with a join code and a pretend lobby, 30 changes in a row, also as two
    copies on one PC, with address and thread checkers; the drawing on a picture of the real lobby; Windows compile check.
  - Look for in the log: `[rules] the host opened the lobby menu`, `the change is done after ... ms`, and on the other PC
    `[rules] the host changed the switches`. The `fight in mode 2` lines must still be the same on both.
- 2026-12-27 (Track B): **`online` didn't build on Windows after 6f7c28f**, so setup stopped and the old game kept running (laptop,
  23:32). `small` is a Windows macro (`rpcndr.h`: `#define small char`), and `lobby::Fonts` had a member with that name. Renamed to
  `normal`. `near`, `far`, `interface`, `min` and `max` are the same kind of trap. **To catch it before pushing:** compile with
  `-Dsmall=char`, which now passes for all of `src/lobby`.
- 2026-12-27 (Track B): the plan for the colour editor is in [colours.md](../colours.md).
- 2026-12-27 (Track B): **c645141 builds and runs on the laptop, and changed colours show in a fight** (Ryu, Square: green gi, gold
  headband and gloves; log: 38 colours changed in the full set). `online` holds everything from both tracks: colours, the dip
  switches in the menu and in the lobby (RT). The lobby menu itself hasn't been tried there yet.
  - Corey's PC needs setup again to get the colours, and both need the same build to play (`kOnlineVersion` 4).
  - Colours are read from `data/colours/NN.txt` on each PC and aren't sent to the friend, so without that file he sees the original.
- 2026-12-28 (Track A): **the lobby's RT menu works between the two homes** (user; the host's log, 23:44 to 23:53, c645141 or later).
  Three changes reached the friend's PC in 42 to 62 ms, and the three fights used them. The lobby ping works too: 28 ms from the
  link at once, then 56 ms measured by the game 5 seconds later, so the game's own ping does arrive.
- 2026-12-28 (Track A): **fixed: the RT button showed on the match summary** (the user saw it). `0x82F0F4C8` is there as long as the
  menus are, not only in the lobby. Now the messages from the menus are watched (`0x822734A8`): `GetLobby` as the lobby opens,
  `EnterScreen` before any screen loads, `LobbyStartGame` when a fight starts. The log says when the lobby opens and closes.
- 2026-12-28 (Track A): **nine extra switches, on page 6 of the lobby menu**, asked for by the user: round timer, rounds to win, health,
  S.A. gauge speed and length, S.A. stocks, stun damage, stun gauge length and recovery. See [dip-switches.md](dip-switches.md).
  **Not yet built into or run in the game.** `kOnlineVersion` is 5: both players need setup again.
  - `RuleBytes` is now 81 bytes: the game's 72 (`kGameBytes`), then ours. Only the first 72 may go into the game's rule sets.
  - They're in the lobby menu only, not in the game's own Dip Switches screen, and aren't saved.
  - Checked: 13 host tests; the two-program rehearsal, extra switches included; compile check with the Windows words `small`,
    `near`, `far` and `interface` defined.
  - To check in the game, one at a time: each does what it says, and both screens agree at the end of the fight.
- 2026-12-28 (Track A): **new switch, S.A. Gauge on Block** (page 6 of the lobby menu), asked for by the user: OFF, LOW, MEDIUM,
  HIGH, FULL. In `rules_hook.cpp`, on `0x822C8EA8`; how blocks work is in [dip-switches.md](dip-switches.md). **Not yet built into
  or run in the game.** `kOnlineVersion` is 6: both players need setup again.
  - The amount is fixed as the fight starts, so a later change to the switches can't make the two PCs differ.
  - Checked: 13 host tests; the hook with stand-ins for the game's functions; the game's own `0x823220A8` run in an emulator with
    each value and gauge speed, with a full gauge, and with a Super Art in progress.
  - To check in the game: the blocker's gauge grows, both screens agree, and blocking fireballs and multi-hit Super Arts.
- 2026-12-28 (Track B): **Colour Edit, a row on the main menu, is in `online`, at both players' request.** It hasn't been
  built on Windows or seen in the running game yet. If setup stops on it, send Dee's
  Claude the setup log. Details in [colours.md](../colours.md). It touches Track A's files a little: the lobby menu's canvas moved
  to `src/lobby/canvas.h` as it was; the menu font and overlay are there offline too; `XamInputGetState` asks the colour menu first.
  The one hook on `0x822734A8` is in `lobby_rules.cpp` and asks
  `colours::OnScreenMessage` first. `kOnlineVersion` stays as it is. Next: sending a player's colours to the friend, so that both see the same. That will need a new version.
- 2026-12-28 (Track A): **fixed: the extra switches for health, gauges and stun did nothing** (the user set S.A. Stocks to +3 and had
  2; log at 00:19). They were put in a copy of the settings an online fight doesn't read them from. See
  [dip-switches.md](dip-switches.md). Round Timer, Rounds to Win and S.A. Gauge on Block were in the right place.
  `kOnlineVersion` is 7: both players need setup again. Checked with the game's own code in an emulator, **not yet in the game.**
- 2026-12-28 (Track A): **new menu, asked for by the user, after the one of DOA4 Online: Esc, or Start and Back together** (F4 still
  works). Tabs: Game, Controls, Online, Achievements. The game's own font and colours. **Not yet built into or run in the game.**
  - Code: `src/settings.cpp` (the menu), `src/menu/menu_pad.*` (the controller), `src/menu/stats_overlay.*` (FPS and ping in the
    corner). Written new; nothing is copied from DOA4 Online (MIT).
  - The game sees an untouched controller while the menu is open and until all buttons are let go. The order of who gets the
    controller in `live_intercept.cpp`: the Esc menu, Colour Edit, the lobby menu.
  - The keyboard's Back button was Esc. It's Tab now, also when an older config says Esc (`MoveKeyOffEscape`).
  - The toolkit calls a bind with its list locked, so a bind can't call another one: use `CallInUIThreadDeferred`.
  - The toolkit's `vsync` setting is the speed of the game's own clock, so it isn't in the menu. VSync there is
    `vulkan_allow_present_mode_immediate`.
  - Checked: the real menu code drawn at 1080 and 720 lines and used with a pretend controller; 15 host tests; compile check.
  - To check in the game: opening and closing both ways, no button leaking into the game, a match online with the menu opened in it.
- 2026-12-28 (Track A): **plan, not started:** a build with the title update and DLC. The update we have (0.0.3.3) isn't the one in
  `sf3tsoereborn_tu_config.toml`: none of its addresses fit, and all of ours would have to be found again.
- 2026-12-28 (Track A): **friends without codes**, see `docs/online/meeting-place.md`. A small Cloudflare server passes the join
  codes between accepted friends, and the game's own Player Match menus do the rest. Built and tested with two pretend
  players and the real server code, **not yet in the real game**. The server is live since
  2026-12-28 and its address is in `online_server`, so `Online.bat` goes online by itself. The fight isn't changed, so `kOnlineVersion` stays 7. The file `online-key` is secret: never send or commit it.
- 2026-12-28 (Track B): **both players see each other's colours**, by the game's own `PlayerColors` message, and Colour Edit has 60
  ready-made tints. The user asked for both. See [colours.md](../colours.md). `kOnlineVersion` stays as it is. Tested as two PCs with the
  game's real functions; **to check between the two homes**: the log says `for the other player too` when picking, and
  `N colours changed by the other player` as the fight loads, on both PCs.
- 2026-12-28 (Track A): **the life and S.A. bar colours are Track B's**, at the user's wish: Track B found the picture they're in
  (see [colours.md](../colours.md)). Track A leaves them alone. Note here when you start and when it's in `online`.
- 2026-12-28 (Track A): **matches are open to everybody now**, no friends or codes needed; the user asked for it. The first version
  (friends only) worked between the two homes at 01:50, colours of both players too. Now the game's search lists all open matches and
  connects on joining. Friends by name alone, or LT in the lobby. See [meeting-place.md](meeting-place.md). Old builds can't use the
  server any more: both run Setup.bat. `kOnlineVersion` stays 7. **To check in the real game:** joining from the search, and LT.
- 2026-12-28 (Track A): the open matches work in the real game (user). New switch **Custom Combo**, page 7 of the lobby's RT menu; see
  [dip-switches.md](dip-switches.md). **`kOnlineVersion` is 10: both run Setup.bat.** To check in the real game: MP + MK, the
  blue of the shadows and the start in the air. (The rest was liked in version 9.) Alpha Counter is next (Track A).
- 2026-12-28 (Track B): **projectiles and effects, hit sparks and life bars are in Colour Edit**, asked for by the user. See
  [colours.md](../colours.md). Projectiles and effects go with the fighter and online too; sparks and bars are only on the player's own
  screen. **Not yet built on Windows or seen in the running game.** It touches Track A's files a little: `link.*`, `link_wire.*` and `play_online.*` have a
  new packet, `kColours`. It's only for show and older builds drop it, so `kOnlineVersion` stays 7. The fight isn't changed.
  - Checked: 16 host tests; the game's own functions as two PCs, also with the same fighter twice; the menu drawn from the player's files.
  - To check in the game: Ken's Hadoken and fire, both screens online, sparks in the next fight, bars after a restart.
- 2026-12-28 (Track B): **all projectiles and effects are in Colour Edit**, asked for by the user after Akuma's air Hadoken was missing. The right pictures come
  from the game's own list of projectiles, see [colours.md](../colours.md). Several were wrong before: the normal Hadoken, Sean's super, Chun-Li's and Remy's. The colours' packet
  has a new form; the fight isn't changed and `kOnlineVersion` stays 8, but both players need setup to see each other's effects.
  - Checked: 17 host tests; the game's own functions as two PCs; every fighter's menu drawn from the player's files. **Not yet seen in the game.**
- 2026-12-28 (Track A): Settings and the lobby have **the same dip switch menu and one saved set**, extra switches too, which now also count
  in Versus and training. See "One menu, one set" in [dip-switches.md](dip-switches.md). **Not yet in the game**: check that the menu opens
  over the game's own screen, that B closes both, and that a change is there again after a restart.
- 2026-12-28 (Track A): our extra dip switches work in arcade too; the engine's green menu no longer comes up on a controller; the CRT
  filters leave the life bars and gauges sharp. Open: a rectangle in a stage flashes as a match starts (user, also with the filter off).
- 2026-12-28 (Track A): **CRT filters**, see [crt-filter.md](../crt-filter.md): SCAN LINES on the options screen is now CRT FILTER with six kinds, and
  FILTER: SMOOTH is a new one. Checked outside the game (the compiled shader on a software Direct3D 12); not yet seen in the game.
- 2026-12-28 (Track A): **sharp menus**, see [hd-menus.md](../hd-menus.md): Esc, Game, "Drawing size" (720p, 1440p or 4K) and `HD-Menus.bat`,
  which makes AI upscaled main menu characters from the player's own files. Only for show; `kOnlineVersion` stays 10. Checked: the script
  from start to end, and its names against the toolkit's code. **Not yet in the game**: faults in the picture at 4K, and whether the
  characters are replaced.
- 2026-12-28 (Track A): **all pictures of the menus and fights** can be upscaled now, not only the main menu characters (`HD-Menus.bat` again). It
  needs a new build: `src/menu/clean_pictures.cpp` makes the engine recognise them. **PlayStation button icons**: Esc, Controls, "Button icons"
  (`src/menu/button_icons.cpp`); new menus should draw buttons with `Canvas::Button`. Both tested with the real menu files, not yet seen in the
  running game.
- 2026-12-28 (Track B): **Colour Edit is now Colour & Projectile Edit**, on its own branch `combo-edit`, not in `online`, until the user has tried it. A projectile
  can look like another one, with a size that fits; each button is a whole look (colours and projectiles) that can be copied; a new, simpler screen for colours with named parts,
  two tones and ready-made suits; a projectile can be thrown in the menu; Ryu's belt apart from his hair. Combo Edit and Skill Edit, which were on that branch for a
  short while, are gone. Only drawing changes, see [colours.md](../colours.md); `kOnlineVersion` stays 10. No Track A files touched. The user has it on his PC and likes it.
- 2026-12-28 (Track B): the menu goes in steps now: fighter, button, what to change, so nothing is coloured by accident. Projectiles are turned the way they fly
  (Akuma's from the air is drawn flying down). Ryu's belt was skin in looks saved before it had its own colour; those are read as black.
- 2026-12-28 (Track B): **new moves**, on their own branch `new-moves`, not in `online`, until the user has tried them: Sean gets a Hadoken with
  an EX one, Ryu and Ken get theirs in the air. Since then Sean's Shoryuken too, and each move and effect is chosen on the Super Arts' plates (`sub_822D3CF8` and `sub_822D3D40` say no while
  the plates ask, in `rules_hook.cpp`). `kOnlineVersion` is 13 there. See docs/new-moves.md. For Track A: the switch New Moves is the twelfth of ours (last page of the
  match rules), `rules_hook.cpp` turns it on as a fight is made, and `kOnlineVersion` is 11 there. New hooks: `0x8232F210`, `0x8233AA40`,
  `0x82462F08`, `0x82467A50`.
- 2026-12-28 (Track A): `combo-edit` and `new-moves` are merged into `online`, asked for by both users. From here on both tracks go on from `online`.
  Both PCs need the new version (`kOnlineVersion` 13).
- 2026-12-28 (Track A): Esc has a new page, Extras, that makes the HD pictures from inside the game. Arrows and buttons no longer swap (every HD
  picture has a size of its own; players with older ones press Update there). Less glow in the CRT filters HOME TV and CABINET.
- 2026-12-28 (Track A): `0df1d14` doesn't link on Windows: `rex::LaunchWebBrowser` is in the toolkit's headers but not in its ready-made DLL. Fixed
  after it. Check new engine functions against `sdk/lib/rexruntime.lib`.
- 2026-12-28 (Track B): tried by the user and, as he asked, in `online`: Ryu's Shinku Hadoken in the air and Shinku Tatsumaki Senpukyaku, each on a
  plate of its own; Ken's air Hadokens in the colours of fire. Both PCs need the new version (`kOnlineVersion` 14). New hook: `0x82358658`. See docs/new-moves.md.
- 2026-12-28 (Track A): **CRT filters on Vulkan too**: `shaders/final_picture.frag`, the same picture as the Direct3D one on software drivers.
  Not yet seen in the real game on Vulkan. With Direct3D 12 on an Intel chip they still can't show; the Esc menu now says to pick Vulkan.
  To check a PC: `Loaded replacement SPIR-V 3CA0229867680A80` (Vulkan) or `Loaded replacement DXBC 3CA0229867680A80` (Direct3D) in the log.
- 2026-12-28 (Track B): **Move Edit**, on `new-moves`, not in `online` until the user has tried it: a new row on the main menu, up to five versions of each fighter with moves taken off
  or added, chosen by name on the Super Arts' plates. `kOnlineVersion` is 15 there. **For Track A:** Hello and Welcome now carry each player's versions after the 12 bytes that they had
  (`Greeting::moves`, `LinkOptions::moves`, `Link::Moves`, `SharedMoves` in `play_online`), under 900 bytes; `live_intercept.cpp` and `lobby_rules.cpp` ask `moves::TakePad` and
  `moves::OnScreenMessage` after the colour menu's. See docs/new-moves.md. To check in the real game: the main menu with nine rows, the plates, an online match with a version.
- 2026-12-28 (Track A): **Move Edit is in `online`**, and does two more things that Dujean asked for: a special move can be done with another one's motion, and Ryu,
  Ken, Akuma (and Sean for his two new ones) can have each other's Hadoken, Shoryuken and Tatsumaki. See the end of docs/new-moves.md. Both PCs need the new version
  (`kOnlineVersion` 16). New hooks: `0x82358F90`, `0x824656C0`, `0x822FB778`, `0x822FBCF0`. To check in the real game: hits, the fireballs' colours, an online match.
- 2026-12-28 (Track A): asked for by both users, and `kOnlineVersion` is **17**, so both PCs need it. **Borrowed moves** no longer flash and hit like the real ones (two causes, see the end of
  docs/new-moves.md; new hooks `0x822F7888`, `0x822FBD60`, `0x822C9868`, `0x822CA5D0`). **The other player sees projectiles** that look like another one, with their colours and sizes
  (docs/colours.md). `PackEffects` is now `PackLook` in `projectiles.*`. **The chart** has 288 colours; the ready-made suits name theirs. **Esc** has a page Display with Window, Borderless
  and Fullscreen, and a window of any size. **Old HD pictures** update by themselves. To check in the real game: all of these; none has been seen running.
- 2026-12-28 (Track A): **the crash with a borrowed move is fixed** (`Unhandled guest access violation: read of guest 0x0000012C` and `0x00000690`), found in the user's logs: version 17 gave the hit
  to Akuma or Ken, whose flight paths aren't loaded unless he's in the fight (`BringFlightPaths`, see the end of docs/new-moves.md). `kOnlineVersion` is **18**, so that nobody plays with 17.
  Seen by the user in the real game with 17: the lobby's pictures, the window modes and an online match with changed projectiles work. **Not yet seen: the borrowed moves.** Dujean's track goes on with those.
- 2026-12-28 (Track A): **the colour menu after picking a fighter** with all colour packs at once, their looks in Colour Edit, **7 custom looks** for every fighter, **brightness and saturation sliders**, and **Gill** in Colour Edit and Move Edit. See
  docs/colours.md. `kOnlineVersion` is 19: both need this build. To see in the real game: the menu for one and two players and online, a pack's look in a fight, Gill turning around in new colours.
- 2026-12-28 (Track A): **add-ons**, see docs/add-ons.md: colour packs, match packs, Gill and dip switches install with `Install-DLC.bat`. The crash of 2026-12-27 is most likely the game deleting its
  list of packs while they're being read; fixed in `src/menu/add_ons_hook.cpp`, **not yet seen in the real game**. Music packs stay out (they need the title update). `kOnlineVersion` stays 18. To check:
  starting with the packs and pressing Start, each pack in its menu, an online match with only one side having packs, and Gill online.
- 2026-12-28 (Track B): **custom inputs and EX moves for Akuma**, on `new-moves`, not in `online` until the user has tried them. In Move Edit any special move of any fighter can have any input (it was: trade with another
  move), and Akuma can have Ryu's or Ken's EX moves. See docs/new-moves.md. `kOnlineVersion` is **20** there. New hook: `0x8233AA40`.
  Seen by the user in the real game with version 18: Ryu with Ken's Shoryuken and Tatsumaki and with Akuma's Tatsumaki (he can combo after it), Ken and Akuma with each other's moves, Sean's
  Shoryuken: all worked, no crash. **Not yet seen:** every version of the Hadoken (hits, colours, strengths, air), borrowed moves blocked, parried and against a jumping opponent, online with them.
- 2026-12-28 (Track B): **custom inputs and EX moves for Akuma are in `online`**: the user tried them and asked for it. `kOnlineVersion` is **20**, so both PCs need this version. Seen by him in the real game, without a crash:
  Akuma with Ryu's EX moves, Sean's Tackle and three of Remy's moves with other inputs. **Not yet seen:** an online match with them, Akuma with Ken's EX moves (not certain from his log).
  Next, once he has said yes to the pictures: Akuma's Dive Flip for Ryu and Sean's Ryuubikyaku for Ken.
- 2026-12-28 (Track A): **music packs, own DLC from the menu, start with the exe, invites. `kOnlineVersion` is 21: both run Setup.bat.** On top of
  Track B's custom inputs (20).
  - `online_enabled` is on by default, so `sf3tsoereborn.exe` (today `USF3-Online.exe`) is all there is to start. `Online.bat`, `Install-DLC.bat`, `HD-Menus.bat` and
    `scripts/install_dlc.py` are gone; the ones for testing are in `scripts/testing`.
  - Extras: DLC from Downloads or a picked folder, and the music of a pack ([add-ons.md](../add-ons.md)).
  - Main menu: Achievements and Content > DLC Content open the Esc menu (`src/menu/menu_pages.*`). Gone: Join Xbox LIVE Party, Change Storage
    Device, and Gamer Card on all seven screens (`src/menu/tidy_screens.*`).
  - Invite Player in the lobby opens the friends list, with Invite for each one ([meeting-place.md](meeting-place.md)).
  - To check in the real game: all of it. The menus' files were only read back, and the packs unpacked and compared.
- 2026-12-28 (Track A): Content on the main menu has **DLC Content and Match Packs**. The game's own Color Packs page is gone, because its choice of one pack
  doesn't count since the colour menu after picking a fighter (`OnlyMatchPacks` in `src/menu/tidy_screens.cpp`). `kOnlineVersion` stays 21.
- 2026-12-28 (Track A): S.A. Stocks on a plus. Super Arts that need a full gauge (Akuma, Gill, Oro's strong ones) now need and spend the fighter's
  normal number of stocks, and the gauge shows the right numbers up to 9 (`full_gauge.*`, `gauge_numbers.*`). Changes the fight, so the online
  version is 22: both players need this build. Not seen in the real game yet.
- 2026-12-28 (Track B): **moves of the others and two air Hadokens for Akuma**, on `new-moves`, not in `online` until the user has tried them. `kOnlineVersion` is **22** there. Add a move in Move Edit
  has Dive Flip (Ryu, Ken, Sean), Tornado (Ryu, Ken, Akuma), Ryuubikyaku and Dragon Smash (Ken) and Tatsumaki (Sean). New hooks `0x822F75D8` and `0x823B3020`; the drawing goes through
  `src/colours/projectile_hook.cpp` and the new `src/colours/redrawn.*`. Tried in the emulator and with the host tests, see the end of [new-moves.md](../new-moves.md). **Not seen in the real game yet.**
- 2026-12-28 (Track B): **handed over to Track A**, as Dujean asked: what is left of the new moves, in his order, is in [new-moves-next.md](../new-moves-next.md).
- 2026-12-28 (Track A): `new-moves` is merged into `online`, as corysyx asked, with version 23. Its moves still have to be tried in the real game.
- 2026-12-28 (Track A): two controllers on one PC, and a full Controls page in the Esc menu ([controllers.md](../controllers.md)). Tried with made-up
  controllers in the engine's own input code. Not seen in the real game yet.
- 2026-12-28 (Track A): **rematch, ranked and tournament rules, and Music Packs. `kOnlineVersion` is 24: both run Setup.bat.**
  - A rematch starts without picking, and the game clears the picked version then, so edited moves went back to the original (seen in a log of an online
    rematch). `LastPicks` (`src/moves/plates.h`) keeps it until somebody picks again.
  - Ranked matches and tournaments have the arcade rules without new moves; the two PCs didn't agree there, nor in a player match with every switch at its
    default ([dip-switches.md](dip-switches.md)). Y in the switch menu asks before it resets.
  - Content > Music Packs: songs for each stage, the character select and the main menu, at once ([add-ons.md](../add-ons.md)).
  - Tried with the host tests and the game's own code in an emulator. Not seen in the real game yet.
- 2026-12-28 (Track A): Super Arts of each other for Ryu, Ken, Sean and Akuma in Move Edit, ten of them, and Sean's new Shin Dragon Smash. `kOnlineVersion` 25: both PCs need this build.
  - Each added one can have one of four inputs (X in Move Edit). With the input of one of his own, the added one comes out.
  - Tried in the emulator against the real ones ([new-moves.md](../new-moves.md)). Not seen in the real game yet.
- 2026-12-29 (Track A): two fixes in Move Edit, from corysyx's videos. `kOnlineVersion` 26: both PCs need this build. The throw after the Dive Flip works for Ryu, Ken and Sean, and Ken's
  EX Ryuubikyaku no longer gets stuck when he also has the air Hadoken ([new-moves.md](../new-moves.md)). Both seen in the emulator before and after. Not seen in the real game yet.
- 2026-12-29 (Track A): the Dive Flip's throw as Ryu, Ken and Sean moves as Akuma's does, with the blur of the slam, in each fighter's own look ([new-moves.md](../new-moves.md)). Only
  the drawing, so `kOnlineVersion` stays 26. corysyx has seen the EX Ryuubikyaku fixed in the real game. The new poses aren't seen in it yet.
- 2026-12-29 (Track A): **demo mode** for recording, see [demo.md](../demo.md): `Demo.bat`, pick a scene, open a Local Match, and both fighters play it by themselves. `kOnlineVersion`
  stays 26, as it's only in Local Matches. New hooks `0x822ADB10` and `0x822D46B8`. **To check in the real game:** all of it; the character select has only been read, not run.
- 2026-12-29 (Track A): demo mode in the real game picked both fighters, but nobody could join as Player 2 with one controller. Now it joins by itself (`0x82265EA8`). And a lock-out is
  gone, without the demo too: with every controller and the keyboard set to Player 2 in Esc, Controls, the title screen heard nobody, also after a restart. At the start that's put back to normal.
- 2026-12-29 (Track A): a build that's closed while it writes `sf3tsoereborn_manifest.toml` left it empty, and every later build stopped with `KeyError: 'project'`. `build.py` now puts it back.
- 2026-12-29 (Track A): demo mode, after corysyx's recording: the Dive Flip starts before the fireball (it was hit on the way up each time), handicap and stage go by themselves, each scene has its
  stage, and its rules count from the start of the match (the timer still ran). `[demo]` lines in the log say what a scene does.
- 2026-12-29 (Track A): demo mode has scenes 5 to 8: Ken, Sean and Akuma parry a kick and win with the Shin Shoryuken, and Sean does with his Shin Dragon Smash. Each ran to the K.O. from three
  places on the test bench. All four also work in the real game (corysyx recorded them). Local Match only, so the online version stays 26.
- 2026-12-30 (Track A): Colour Edit goes in two steps, a part and then its colour, as approved by corysyx (docs/colours.md, Two steps); every fighter's parts have names; the space of the menus' font
  is wider; menus show keys when the keyboard was used last. Fixed: projectile colours never showed for a look picked after loading, and the ring sparks weren't the ones that show. Checked with
  corysyx's own files on the bench (5021 looks, 34267 parts), not yet in the real game. Only drawing and menus, so the online version stays 26.
- 2026-12-30 (Track A): corysyx could change only one of the Electric Hadoken's two pictures. 9 of the 12 projectiles had colours that the menu didn't reach; now all of them have every colour, and
  those of two pictures have each as a part. The AIR HADOKEN's own colours in the menu are the blue that the fight has. Not yet in the real game. The online version stays 26.
- 2026-12-30 (Track A): **Move Edit: punch or kick, and a question before a clash; Akuma's two air Hadokens always apart**, asked for by corysyx. Every special move and a fighter's own Super Arts can be done with the
  other kind of button; moves that are held or pressed fast follow it. The menu asks NO / YES before a change takes another move off or hides a Super Art; Swap is gone. The second air Hadoken no longer flies on top of
  the first ([new-moves.md](../new-moves.md)). **Both PCs need this version: `kOnlineVersion` is 27.** Versions that were saved before still load. Checked in the emulator, not in the real game yet.
- 2026-12-30 (Track A): **Music Packs menu: fix.** What plays now is at `0x82EF8AC0`; we looked at `0x82F08AC0` (a carry forgotten when the address was
  put together), so in the menus a chosen song never started and X (listen) did nothing. Checked by running the game's own `sub_821E0258` in an
  emulator: it writes there. The log now says `[music] to be heard: ...`. **Not yet heard in the real game.** `kOnlineVersion` stays 27.
  Also found: the arcade songs (`Sound/BGM/o*.xma`) are among the game's files, but its list has none of them. The pieces' numbers are hexadecimal. The packs are called NEW GENERATION (1) and 2ND IMPACT (2) in the menu.
- 2026-12-30 (Track A): **new music menu, and the new name. `kOnlineVersion` stays 27.**
  - Content > Music (was Music Packs): places on the left, five sets on the right: New Generation and 2nd Impact (the music packs), 3rd Strike as in the
    arcade, arranged, and the Online Edition's own (`src/menu/game_sets.*`, `music_choice.*`, `music_draw.*`). A: use, X: listen. Extras in the Esc menu
    has the same five for everything. `data/music-choice.txt` stays as it was, with 3, 4 and 5 as well.
  - The arcade's songs (`Sound/BGM/o*.xma`) are in the game's files but not in its list. The pieces that repeat were measured by comparing them with the long
    file of the same song. Three songs have an empty piece; they're copied without it to `data/music/arcade`, once, on each PC.
  - Shown name: Ultra Street Fighter 3 Third Strike Online (fan project), in `src/name.h`: window, Esc menu, demo, README. File, settings and folders stay
    `sf3tsoereborn`.
  - **Not yet heard or seen in the real game**: each arcade song's loop, its loudness, and whether the character select's arcade song repeats.
- 2026-12-30 (Track A): **the San Francisco pier as a test stage, and HD pictures can be removed or made again. `kOnlineVersion` stays 27.**
  - Esc, Extras, Old stages (test): makes Ken's stage of 2nd Impact from the player's own Double Impact disc (`SFNG2/B0C.PK` on track 3) into
    `data/stages/san-francisco`, in place of Urien's jungle (`Stage/stage13.ppg`, `Colors/bg130.bin`), from the next start on. `src/menu/old_stages.*`, format
    in [old-stages.md](../old-stages.md). Only pictures and colours change, so matches online aren't touched. Never commit or share what it makes.
  - With Music Pack 2 and no song chosen for Mexico, that stage gets `DLC_MP_02_NYC_B`, which by its place should be Ken's song; not confirmed by ear.
  - Extras, HD pictures: "Download and make them again" and "Remove them", both ask first. They take away `mods/hd-menus` and `tools/hd-menus`, nothing else.
  - **Not yet seen in the real game.** To look at: anything of the jungle that still moves in front of the pier, how fast the bridge slides, the edges.
- 2026-12-30 (Track A): **the pier's missing pieces.** The front of the bicycle, the back of the bench, a rail, the ropes and the lamp with its
  flag are on it now. They're in a list of
  their own on the disc ([old-stages.md](../old-stages.md)), with colours from `SFNG2/SF3_2ND.BIN`. A pier made before needs "Make it again..." in Extras.
  The other old stages have such lists too, still to be placed. `kOnlineVersion` stays 27.
- 2026-12-31 (Track A): **where the missing pieces of São Paulo and the Hong Kong street go**, measured from the player's own recordings, in
  [old-stages.md](../old-stages.md). The people have colours of their own, apart from the stage's. Notes only; the game hasn't changed.
- 2026-12-31 (Track A): the same for the indoor stage and the Hidden Shrine, in [old-stages.md](../old-stages.md). Notes only.
- 2026-12-31 (Track A): **the title screen no longer gets stuck when the wrong controller is Player 1.** A PC that showed one Xbox controller twice gave the
  first copy to Player 1 and the second to Player 2, and the title screen only listens to Player 1. Until Player 1 has pressed something, whoever presses
  Start or A on Player 2's controller or keyboard becomes Player 1, for that time only (`FirstPress` in `src/menu/pads.*`). `kOnlineVersion` stays 27.
- 2026-12-31 (Track A): the controller fix worked in the real game: the player's log shows Start on Player 2's controller, then the main menu and a match. The
  arcade files of the first two games confirm the stages' colours. Rule, agreed with the player: everybody uses their own disc for the old stages.
- 2026-12-31 (Track A): **the crash on the San Francisco pier.** Its file had no end mark (`pEND`), so the game's loader (`0x822E7AF8`) read on into memory; the
  player's log has the violation as the fight began. New ones have it, and `MendPier` puts it at the end of one that's already there. Checked by running the
  game's own loader on the game's stage, the old file (stops in the same loop) and the new one (all 57 tiles right). Not yet seen in the real game.
  On the stage page of a versus match (after the handicap; left and right change it, it starts on RANDOM) the pier is MEXICO, ORMECA RUINS, URIEN STAGE.
- 2026-12-31 (Track A): **three faults in the player's recording of the pier.**
  (1) Fighters turned into red squares, or were gone, for single frames. Not the stage. Most likely the engine: with the HD menu pictures it goes over its limit of 768 MB and
  drops old pictures (`CompletedSubmissionUpdated`), but `base_page_hash_cache_` keeps what was in their memory, with nobody watching that memory any more. What the
  game puts there next is then shown as the old HD picture until it's written again. The engine is ready-made, so we raise the limit instead: half of the graphics card's
  memory, 768 to 6144 MB (`PictureRoom` in `src/graphics_card.h`; the log has `[pictures] room`). Found by reading the engine, not reproduced. The real fix, for the
  SDK: forget the page's entry in `Texture::~Texture`.
  (2) A scrap of dots beside the boat: the jungle's one standing picture, in the pier's colours. Its drawing is left out (`src/menu/old_stages_hook.cpp`), the object stays.
  In the emulator all 420 places that the game keeps for a match online were the same with and without, in 120 frames.
  (3) A black strip in the water at the right end when the camera rises: the far picture has all 32 tiles now, and the hook tells the game (`0x8210226C`). The game's
  own loader takes all 62 tiles. Piers made before have 57 and still work as they were; "Make it again..." in Extras gives the new one.
  Also: where everything stands on all 15 stages of 2nd Impact, in [old-stages.md](../old-stages.md). `kOnlineVersion` stays 27. None of it seen in the real game yet.
- 2026-12-31 (Track A): what changes between rounds on the old stages, from two playlists that the player found, in [old-stages.md](../old-stages.md). Notes only.
- 2026-12-31 (Track A): where everything stands on all of New Generation's stages, and what each round has, in [old-stages.md](../old-stages.md). Notes and numbers only.
- 2026-12-31 (Track A): the pier, made again with all its tiles, **seen in the real game**: the player says it looks good, and the log has `the pier, with all its tiles`. No red squares in a recording of two fights with the new room for pictures (5971 MB). The white screen just before "ROUND 1" is in every match on every stage since the first recordings.
- 2026-12-31 (Track A): **all 33 old stages on the game's own STAGE SELECT page. `kOnlineVersion` 28: both PCs need the new version.** Esc, Extras, Old stages makes them all at once from
  the player's own Double Impact disc; no restart. Then right past the game's stages: 2nd Impact's 15, New Generation's 18. Online only those that both PCs have, and none in ranked matches and
  tournaments. Each has its own name, far picture speed and fighter's song. How it works: [old-stages.md](../old-stages.md). The pier isn't in place of the jungle any more; a pier made before the
  31st has to be made again. Also mended: who joined a match that no search had found could keep other switches than the host.
  Checked here: all host tests; the game's own loader, stepping and drawing on every stage in the emulator, with nothing that's kept for online changed. **Not yet seen in the real game**: the page
  itself, a switch between stages, the songs, and any of it online. Still to come: moving people, rounds in another place.
- 2026-12-31 (Track A): **Custom Combo: out of a move, with fireballs, into a Super Art. `kOnlineVersion` 29: both PCs need the new version.** (1) MP + MK during a normal or special on the
  ground that has hit or was blocked (or up to 10 frames before) starts it, and the combo goes on. Not from a miss, a parry, a Super Art, a throw or off the ground. (2) A throw of a fireball that
  hits can be cancelled for the rest of it, the next can be thrown as soon as the last has hit, and it can be the same special again. (3) With a stock left a Super Art ends it, for its usual price.
  Without one there's none. Also gone: moves of a timed Super Art that a custom combo gave away (Q, Oro, Yun). How: [dip-switches.md](dip-switches.md). Checked in the emulator with the real
  fighters' data: every ground normal of all 20, fireballs, Super Arts, 316 random fights, 558 rewinds as online, and nothing different with the switch off. **Not yet in the real game**; the CPU
  with it is untested. Repeated Hadokens are strong (about 60% of a full bar with perfect timing on SHORT); `kOneAtATime` in `StepCombo` is what to change for that.
- 2026-12-31 (Track A): old stages **seen in the real game** (the player's recording): the STAGE SELECT page with all names, and New Generation's burning ruins, right colours and no holes. Mended: the large T of EGYPT
  and MEDITERRANEAN SEA, which is put together from three letters, fell apart, as the game draws the pieces the other way round than we thought; it doesn't matter any more. HERMIT'S GROTTO and
  TRANS-SIBERIAN RAILWAY have their signs. `kOnlineVersion` stays 29. Being made: what moves on the stages.
- 2026-12-31 (Track A): **Custom Combo: the two shadows throw every fireball too. Needs `kOnlineVersion` 30: both PCs need the new version.** The user saw "no effect on projectiles" in the real game: with
  his switches cancels are on all match long, and the fireball fixes of the last version only show up close. Now each fireball in a combo is three, 10 and 20 frames apart, for everybody who throws one. The shadows'
  are see-through and weak, and a combo of nothing but fireballs gets weaker from the 9th on. The log has `[combo]` lines. How: [dip-switches.md](dip-switches.md). Checked in the emulator only, now with
  the game's own shadows, health, stun and combo counter in the fights. **Not yet seen in the real game**: how the shadows' fireballs look, above all.
- 2026-12-31 (Track A): **the old stages move.** 31 of 33 (the pier and the desert ruins stand still on the disc too). `kOnlineVersion` stays 29: nothing that's kept for a match online is touched, so two
  players may even see different things. The stages have to be **made again** in Extras, which says so; until then they stand still as before. `moving.bin` beside a stage's two files has all pictures of
  what moves; `src/menu/old_stage_moving_here.cpp` writes the changed squares over the game's own tiles, between two shown pictures. What moves is in `src/menu/old_stages_moving_{ng,2i}.cpp`,
  from runs of the disc's own programs. How: [old-stages.md](../old-stages.md).
  Checked here by two who hadn't made it: the game's own loader and texture maker in the emulator against a picture put together separately, on all 31; the 420 saved places on eight, with frames taken
  back and rounds; the engine's own notice of written memory; every stage looked at. **Not yet in the real game.** If nothing moves there, the log says why after `[stages]`: `moves`, `stands still` or
  `nothing moves`. Not there: Elena's place in rounds 2 and 3 of 2nd Impact (not on the disc), rounds in another place, what goes on after a K.O., things at a speed between the two pictures.
- 2026-12-31 (Track A): **"Button release input" in Esc, Controls, for each player. Needs `kOnlineVersion` 30: both PCs need the new version.** OFF: a move only comes out by pressing a button, not by letting go of one. It
  goes to the other PC with the buttons of every frame, so a change is good from the next match on, ranked ones too. How, and what was checked: [controllers.md](../controllers.md). **Not yet in the real game**, nor online.
- 2026-12-31 (Track A): **HD pictures on a friend's laptop** (his logs: Store Python, Quadro T1000 with 4 GB). Two faults of ours. On a new PC the first try always ended with "No module named
  'xxhash'". And when the game was closed in the middle, the upscaler went on and held its folder, so each later try ended with "Cannot create a file when that file already exists", also after "Remove
  them". Both are rebuilt here and fixed, and his PC gets out of it by itself. New: downloads go on where they were cut, other ways when the graphics card can't do it, a quick model for slow cards,
  the time left, "Copy report", and a button that installs Python. How: [hd-menus.md](../hd-menus.md). Those who have the pictures keep them. `kOnlineVersion` isn't touched by it.
  **Not yet run on Windows:** finding Python, winget, ending a leftover upscaler, and how fast the T1000 is.
- 2026-12-31 (Track A): **old stages change place between rounds, and things happen at a K.O.** `kOnlineVersion` isn't touched by it, but 30 is needed for the two entries above. Ryu's and Ken's, Yun's and
  Yang's trade places, Dudley's gets dark later, Ibuki's goes from day to dusk to night, Elena's bridge leads to the waterfall, and the beer fair closes. At a K.O.: Ibuki's companions, a vulture, a bear.
  The stages have to be **made again** in Extras once more, which says so (`made` in `stage.txt`). Checked by somebody who hadn't made it: 33 stages made, 8 chains, 18 mixes of old and new folders, all
  in the emulator. **Not yet in the real game.** The moving stages of the last version were: the user's log has 20 things in 1843 pictures, at most 0.24 ms each.
- 2026-12-31 (Track A): **Shin Akuma's red moon on the STAGE SELECT page. Needs `kOnlineVersion` 31: both PCs need the new version.** It's the game's stage 14 with its colours changed by a rule of our own
  (`src/menu/red_moon.cpp`), as in the arcade, whose colours aren't stored here. Everybody has it, without a disc. A recording of a fight there plays back in green. **2nd Impact: Elena's bridge at night leads
  to the waterfall by night in rounds 2 and 3**; the stages have to be made again for it, which Extras says. Both checked in the emulator by somebody who hadn't made them. **Not yet in the real game**, above
  all a Super Art on the red moon. The user's log of 15:45 has the version before running: 33 stages made, a fight on the bridge with all three rounds.
- 2026-12-31 (Track A): **Content > Music: any song in any place, playlists, and the old stages.** Each stage, old stage and menu can have any stage's song of all five sets, or the bonus games', endings'
  and so on, one or several, another one each match. Only on this PC, so `kOnlineVersion` isn't touched by it. Choices from before stay. How: [add-ons.md](../add-ons.md). **Not yet heard in the real game:**
  songs that are one file in a fight, and a playlist moving on, also in a rematch. Known: when online play takes back the very frame that asks for a song, the song begins again.
- 2026-12-31 (Track A): **the version of 16:37 (`0f184bf`) didn't build on Windows**: "unexpected size", in `music_choice.cpp` and `music_draw.cpp`. Microsoft's library 14.51 can't search a list of a type of 3
  bytes whose `==` is the default one. `SongRef` has its own `==` now. Before a push, compile with clang 23 and that library (github.com/microsoft/STL, tag `msvc-build-tools-14.51`): MinGW doesn't show it.
- 2026-12-31 (Track A): **stage 1 of the bigger music menu: the Simple view, and songs go on when online play takes frames back.** On Content > Music left and right change the version of a place's song at once.
  Songs that would be lost need the button twice. Agreed for later, one at a time: an Advanced view, playlists with names, fighters' songs, setups. The restart fix (`src/menu/music_rewind*`): while frames
  are played again the music's calls are only noted, and what's left to do is done once; before, a round's song began again. Only on this PC, `kOnlineVersion` isn't touched. How:
  [add-ons.md](../add-ons.md). Checked by somebody who hadn't made it, in the emulator. **Not yet heard in the real game**, nor over a real connection.
- 2026-12-31 (Track A): **BUTTON RELEASE is a row on the game's own CONTROLS page** (Help & Options, pause menu, character select), as the user had asked; the tick in Esc stays, it's the same setting.
  How: [controllers.md](../controllers.md). **Stage 2 of the music menu:** the order of a place's songs (shuffle, in order, random, repeat one; LT in the Simple view), the Advanced view, all songs in one
  list with favourites and "never play", and copying to other places. How: [add-ons.md](../add-ons.md). `kOnlineVersion` isn't touched by either. Both checked by somebody who hadn't made them, with the menu's own
  script, the emulator and the user's compiler. **Not yet in the real game.** Seen there since the last entry: the build with clang 23, the red moon, fireballs of the shadows, the first music menu.
- 2026-12-31 (Track A): **seven things from an online play test. Needs `kOnlineVersion` 32: both PCs need the new version.**
  1. *Colours change after a rematch*: a fighter's colours load while the cursor still moves, and only a rematch loaded them for the look that was picked. Now they're put right as the fight begins. 2. *The other's projectiles*:
  the switch "their colours online" also hid those, without saying so; it's on BACK now, in Esc > Online too, and a note says when something is hidden. Hit sparks are sent now, and two Uriens or Oros keep a
  colour each. 3. *Old saves* are fine, nothing to convert; an unreadable one is kept as `NN.unread-1.txt`. Two different versions of the game say so on the screen. 4. *Purple background*: the winner's
  buttons after a K.O. started a new custom combo; not any more. 5. *Black shapes*: a borrowed look had no colours for a projectile that ends in the air; it bursts now. 6. *Win screen*: our move of the
  far picture on old stages went on there. 7. *HD pictures*: percent, time left, a line in the log each minute, a quick way for slow cards, small pictures first, and "Delete HD pictures and start again".
  How: [colours.md](../colours.md), [dip-switches.md](dip-switches.md), [old-stages.md](../old-stages.md), [hd-menus.md](../hd-menus.md). `tests/host/two_pcs` plays two PCs against each other with a bad
  line. Each fix has a test that fails without it, and was checked by somebody who hadn't made it. **Not yet in the real game**, nor between two real PCs, and the HD script not on Windows.
- 2026-12-31 (Track A): **stage 3 of the music menu: playlists with names.** START on Content > Music: up to 30 of them, each for as many places as one likes, and five ready-made ones. They go on from stage to
  stage. There's a tab for them where songs are picked for a place. How: [add-ons.md](../add-ons.md). Only what this PC hears: `kOnlineVersion` stays 32. Two others checked it and found that a playlist couldn't
  take the place of several songs; that and the smaller things are put right. **Not yet in the real game.** Next: fighters' songs (stage 4), after the player has tried this.
- 2026-12-31 (Track A): **filters, RANDOM, and three things that move. Needs `kOnlineVersion` 33: both PCs need the new version** (RANDOM draws another stage on an older one).
  1. *DRAW FILTER* (was FILTER) has 13 choices, *CRT FILTER* 15, and *CURVED SCREEN* is a row of its own; all three can be on at once. How: [crt-filter.md](../crt-filter.md). The game's own FILTER byte never gets more
  than its three values. Half the CRT strength no longer shows a second picture at the rim. 2. *RANDOM* on STAGE SELECT draws from the game's stages and the old ones as one list; online only from those that both have:
  [old-stages.md](../old-stages.md). 3. *Old stages*: the parrot in 2nd Impact's grotto lands, the girl in New Generation's antique shop and the sleeper in its grotto move as a round starts. The stages have to be made again for
  that. Compared on software Direct3D 12 and Vulkan, the options screen played by a script, RANDOM's hooks with a stand-in for the game. **Not yet in the real game.** Waiting for the player's choice: the title screen.
- 2027-01-01 (Track A): **the new name on the title screen** (ULTRA on top of the game's own logo, ONLINE on the plate; the user chose the look), made as the game starts from the player's own file, which isn't
  changed; Esc, Extras, "Title screen" puts the original back. How: [hd-menus.md](../hd-menus.md). **A K.O. by a custom combo plays the Super Art's burst of light, in purple**; a Super Art's own stays
  orange. How: [dip-switches.md](dip-switches.md). `kOnlineVersion` **34** (the burst is part of the fight). All host tests pass. **Not yet in the real game.**
- 2027-01-01 (Track A): **the songs of New Generation and 2nd Impact that the music packs don't have** (40: endings, staff rolls, the bonus game, jingles), made on each player's PC from their own Double
  Impact disc, with the old stages or by themselves (Esc, Extras, "Old songs"), and picked in the Music menu like any other. The game plays plain 16-bit sound under the `.xma` name without a hook: shown with its
  own code in an emulator. Nothing of it is in the repository or goes to the other player. Also "Character Select 2", a song of the game's own that no row had. The Dreamcast disc of 3rd Strike has nothing that the
  game lacks (67 songs, same names; 6 compared by sound). How: [add-ons.md](../add-ons.md). `kOnlineVersion` isn't touched. **Not yet in the real game.**
- 2027-01-01 (Track A): **stage 4 of the music menu: character themes, training, win screen.** The Advanced view has a CHARACTERS tab (a song, songs or a playlist for each fighter) and CHARACTER THEMES HERE for each
  stage; TRAINING and WIN SCREEN are places in the MENUS tab. One's own fighter's theme comes before the other's; songs chosen for training before both; Q in arcade mode keeps his song unless it's turned on.
  Nothing plays differently until something is chosen, and only this PC hears it. How: [add-ons.md](../add-ons.md). `kOnlineVersion` isn't touched. **Not yet in the real game.**
- 2027-01-01 (Track A): **stage 5, the last, of the music menu: setups.** START opens SETUPS AND OPTIONS: the whole music kept under names and switched (playlists, favourites and "never play" are shared by all),
  whose theme plays when both fighters have one (MINE/THEIRS), RESET ALL MUSIC, and the playlists. What there is becomes MY MUSIC. Kept in `music-setups.txt` beside the other two files, which stay what plays
  now; built so that a file that's cut off or a crash between two writes loses no setup (a helper who hadn't made it tried for an hour: `setups_break_test`). How: [add-ons.md](../add-ons.md).
  `kOnlineVersion` isn't touched. **Not yet in the real game.**
  Known and left: power lost in the middle of a switch, then an older version started and a song changed there: the setup that was being switched to keeps the other's music.
- 2027-01-01 (Track A): **the program's file is now `USF3-Online.exe`** (`USF3-Online` on Linux and macOS); there is no `sf3tsoereborn.exe` any more. `kOnlineVersion` isn't touched.
  - Only the file's name (CMake `OUTPUT_NAME`; `scripts/game_name.py` for the scripts). The name given to the toolkit stays `sf3tsoereborn`, and the toolkit builds the settings file, the log names
    and the folders from that name and from the exe's *folder*, never from the exe's file name (`rex_app.cpp`: `AppSettingsFolder(GetName())`, `GetName() + ".toml"`, `log_config.app_name`; the one place
    that would use the file's stem, `ResolveConfigPath`, isn't reached because we pass `config_path`). So `sf3tsoereborn.toml`, `logs/sf3tsoereborn_NNN.log`, `data/`, `mods/`, `sessions/`, `online-id`, `online-key` stay.
  - Not renamed: `sf3tsoereborn.toml`. The toolkit takes the toml's name, the logs' names, macOS's settings folder and the default save folder from one name; the toml is also a file of the repository that every
    player's game has written to, so a rename would stop `git pull`; and after a copy, an old version started again would keep its own settings beside the new one's.
  - `build.py` puts the new game and the toolkit's DLLs in place together or not at all (copies first, then renames that are taken back if one fails; DLLs that are the same are left alone, so an open game
    only stops it when something it uses changed), and only then takes `sf3tsoereborn.exe` away. If that one is open it stays with a clear line, and `run.py` (Play.bat) or the next build removes it.
    A build that fails leaves the old game, and Play.bat still starts it.
  - Setup kits from before the name look for `sf3tsoereborn.exe` after the build. For them `build.py` leaves an **empty** file with that name (Windows can't start it) and a small helper removes it half a
    minute after the kit has ended; the kit then says DONE as before. The new kit (tools and code, then the project's own `scripts/setup_game.py`) looks for the new name; with it the kit shouldn't have to be sent again.
  - Windows' graphics choice is saved per exe path: the first start under the new name moves what was saved for the old one (a player's own choice too), restarts once, and removes the old entry when the old file is gone.
  - What each player sees once: Windows Firewall asks again the first time the game goes online (the old permission was for the old file; allow it on private networks). The game starts twice at the very first start
    (graphics card). Per-program settings made by hand in the NVIDIA or AMD app, and recording tools that go by program name, have to be set again. Shortcuts to the old file stop working.
  - Also new words: the exe's description in Task Manager and Properties (version block, no company name), README, issue templates, release title, zip names (`usf3-online-...`), the macOS app's name (bundle id kept).
  - Tested: `tests/scripts/rename_test.py` (also with both real old kits' build step), the kit's own test with stand-ins for winget, git and the build, CMake with the real `CMakeLists.txt` on a stand-in project
    (an old build folder, then the new name; cross-built for Windows, version block read back), host tests. **Not run on Windows**: the helper's wait, the in-use check, the graphics entry move, a whole build.
- **1 Jan 2027, Track A: HD pictures on Vulkan, and honest words about them.** The engine's Vulkan side puts each replacement picture through a pool with pages of 2 MB; larger ones (196 of 577) were dropped without a word. The pool's page is made large enough at the start (`src/video/large_pictures_pool.cpp`, up to about 780 MB more RAM).
  Seen working with a software Vulkan card on Linux only (`tests/vulkan/`); **never on a real Windows PC with Vulkan**. Direct3D 12 never had the limit. Esc > Extras > HD pictures says how many are found, shown and failed; "Ready" needs every picture on the disk; Go on and Delete-and-start-again switch the pictures on;
  after 3 starts without a new picture it waits and says so; a script left behind by an earlier game is ended (only with its folder's lock held, and only a Python that ran before its number was written). See `docs/hd-menus.md`. No memory of the game is changed: `kOnlineVersion` stays 34.
  - Rename, after a second look: the clean-up after a half finished build only touches the game and the toolkit's `rex*` libraries, never a player's own `.old` and `.new` files; the new program takes `sf3tsoereborn.exe` away at its start when the build couldn't.
- **1 Jan 2027, Track A: "Character Select, Arcade" goes round in the right place.** It's one file with a loop inside, and the game can only begin such a song again at its very start. Now the player's PC cuts it into its start and its loop (whole frames copied, nothing encoded again; `src/menu/xma_pieces.*`, `data/music/arcade`): 0 to 28.063 s, then from 8.832 s again. Only the file that was measured is cut.
  Checked with ffmpeg against the whole file (the same to the sample) and with the game's own code in an emulator; not yet heard in the real game. See `docs/add-ons.md`.
- **1 Jan 2027, Track A: a custom combo that's hit as it starts ends cleanly. Needs `kOnlineVersion` 35: both PCs need the new version.** From the play test of that day ("custom combos buggy on start and
  start up frames when hit"). Two causes, both played again in the emulator with the game's own code and all 20 fighters as either player. (1) The buttons and a hit in the same frame: the game keeps the longer of
  the start's stop (50) and the hit's (9) for the one who's hit, so he stood in the hit 40 frames longer, in the dark for 52, in the air too, while the attacker was free; the stock was gone. Now it never began:
  the hit is the usual one to the frame, and the stock is back. (2) A Super Art out of the same press as a combo out of an attack: the fight stopped twice, 100 frames. Now once; it still costs both.
  How: [dip-switches.md](dip-switches.md). `tests/host/custom_combo_test.cpp` fails on the old code. Also tried and fine as they were: both players starting in the same frame or up to 60 apart, the buttons
  while hit, blocking, thrown, at the corners, after the round is decided, and frames taken back and played again around every one of these. **Not yet in the real game**, and the gauge on screen after a start
  that never began wasn't run (the emulator has no such screen; the old code went through the same two steps). Open for the player: whether a combo should be safe from hits for its first frames, as in Alpha 3.
- **1 Jan 2027, evening, Track A: the play test of 17:10 to 17:58. Online version 35: both PCs need this build.** Tested in emulators with the game's own code and in host tests; none of it has been seen in the running game yet.
  - **Gill's colours** show in the fight: his glow repaints him every 4 frames, and now does it in the player's colours (`docs/colours.md`, "Gill glows").
  - **Gill's Resurrection is the computer's only** (`docs/online/dip-switches.md`). Two tests of the game are hooked: the fighter's and the round judge's; with the first one alone the round never ended. An old replay in which a person's Gill got up goes wrong from there.
  - **Choosing a look after picking a fighter**: frames that are played again no longer move the menu back or bring it back, and two players with the same fighter agree on his outfit.
  - **Custom combos**: hit or thrown in the very frame it starts in, it never began (the hit runs as usual, the stock is back); a Super Art out of the same press doesn't get both stops.
  - **Sean stuck in the air**: the Shin Dragon Smash right out of a landing or a special move started with his own animation 67. And a borrowed Super Art cancelled into another one read outside the memory.
  - **Old stages**: what stands in front of the fighters does (Ryu's railing and things on 15 more; `docs/old-stages.md`, "In front of the fighters"). Stages made before have to be made again: by itself once when the disc is found, else Extras, Make them again.
  - **Names of songs**: the old games' songs are named after their own stages, and nine short ones as on the disc. No song was on a wrong stage.
  - Open, for the players: the Shin Dragon Smash with Ryu's hits (a preview was shown), names of three stages, Hugo's song at New Generation's Oktoberfest, a safe start of custom combos.
- **1 Jan 2027, night, Track A: the character select waits for the colours. Online version 36: both PCs need this build.** With "All Super Arts" on (or Super Arts off, or Gill) no Super Art is picked, so the step that our colour menu holds was never needed: the game counted a player as done 40 frames after his fighter's pick, with the menu still open,
  and in training gave player 1's controller to the other side at once, so one press took his look and picked the dummy's fighter. Both wait for the look now, in every mode. A side that nobody is signed in for (the dummy) keeps its pack or custom look too; before, only the outfit's button was kept. `docs/colours.md`, `tests/host/select_waits_test.cpp`.
  Run with the game's own select code in an emulator: 650 selects with random buttons all end, with the look that was shown. Not yet in the running game.
