# 3rd Strike Online Edition: online play with your own match rules

Status: approved. Date: 27 December 2026.

## What we're making

A fork of SF3TSOEReborn (the PC version of the Xbox 360 Online Edition) where two friends can play over the
internet using the game's original rollback, with the host choosing the system direction (dip switch) settings.

**Why:** the original game has great rollback and dozens of dip switches, but as far as we know the two were never
available together online.

## Goals

1. Two PCs connect with a short join code. No Xbox Live and no account.
2. Matches use the game's own rollback (GGPO), not a replacement.
3. The host sets the rules, the other player sees and accepts them, and both games use exactly the same rules.

## Not in the first version

- Public matchmaking, ranked, leaderboards, replay uploads
- Lobbies of more than two players, spectators
- Playing against Xbox 360, PS3 or RPCS3 players
- New characters, balance changes or graphics work

## What would make it a failure

- Rules that differ between the two PCs, even once, without the game noticing
- Online that feels worse than playing the original in RPCS3
- Sharing any Capcom game files

## What the players see

Press F4 and open the new **Online** tab.

    ONLINE                                    Not connected
    [ Host ]     [ Join ]  code: ________

    MATCH RULES                       Preset: 2nd Impact Style
      Ground parry ................ ON
      Parry timing ................ Normal
      Guard damage ................ ON
      High-jump type .............. 2nd Impact      * changed
      Ground chain combos ......... OFF
    [ Save as preset ]   [ Reset to arcade default ]

1. The host presses Host and sends the code to their friend.
2. The friend enters the code and presses Join.
3. Both see the match rules. Anything changed from arcade default is marked.
4. The friend presses Accept. Any later change by the host clears the Accept.
5. The rules lock and the game's own online match starts at character select.
6. After the match, the host can change the rules without reconnecting.

Presets to ship: Arcade Default, 2nd Impact Style, No Parry, Chaos. Players can save their own.
Only settings we have found and tested in this version of the game are shown.

## Approaches considered

**A. Bring back the original online (chosen).** Supply what Xbox Live used to supply, and let the game's own online
code and rollback run the match.
Good: original rollback and match flow. Bad: dip switches must be pushed into an online match.

**B. Link two copies of offline Versus.** This is how doa4-online's private matches work. Dip switches would already apply, because
offline Versus uses them. Bad: it starts out with input delay and no rollback. Dwreckgg later added rollback, but it was
a large job built around DOA4's internals. **This is the fallback** if A stalls.

**C. Mod the PS3 version in RPCS3.** Online already works there. Rejected: not a standalone game.

**D. Build on 3SX.** Rejected: based on the PS2 version, not the Online Edition.

## How it will work

**Base.** Start from tag v0.2.0-beta, which is newer than the main branch, with the title update. Use the matching
ReXGlue toolkit (tag sf3-latest-nightly-20261031-c1cf3fa5) unchanged if the game can replace the Xbox Live functions itself,
as it already does for sign-in. Fork the toolkit only if that fails (Part 1, Task 3).

**1. Xbox Live replacement (adapt Dwreckgg/doa4-online, MIT).** Dwreckgg brought back DOA4's own Xbox Live lobbies in a
game made with the same toolkit, which is the job we have. What we take, in this order:
- *The hook table in their toolkit fork* (`live_hooks`, about 600 lines). It lets a game log and answer every Xbox Live
  call. Their toolkit has a different folder layout from ours, so this is ported by hand, not copied.
- *The call log.* It shows exactly what the game asks Xbox Live for, and in what order.
- *The sign-in, session, search and address answers* (`src/retail/rp_*`). Most of these files contain no DOA4 memory
  addresses. `rp_live.cpp` has 11 and needs those parts replaced.
- *The local test store* (`rp_meet`), which lets two copies on one PC find each other with no server.
- NX1recomp and Xenia netplay are the references where 3rd Strike asks for something DOA4 doesn't.

Not taken: costumes, shop, ranks, chat, lobby drawing and match hooks. Those are tied to DOA4.

**2. Connection between two PCs (also from doa4-online).** Join codes, router port opening (UPnP / NAT-PMP), public
address lookup (STUN), the version check, and the direct path between players. The game's own match traffic is carried
over this one connection. The first version has no server, so a few strict home networks won't connect.
Later option: run our own copy of their Go server, which adds a relay and public lobbies. We never connect to
Dwreckgg's live server.

**Rollback.** DOA4 had none, so Dwreckgg built one by saving and restoring the whole game. That code is tied to DOA4.
3rd Strike should already have GGPO, so we don't need it in approach A. It is the reference if we have to use B.

**3. Match rules.** Find where the game keeps its system direction settings, by changing one switch at a time offline
and comparing memory. 3SX's readable code is a guide to what the settings mean, not to where they are. No 3SX code is
copied, because its AGPL licence would then cover this project.
- The host sends the full set of rules with a version number and a checksum.
- Both games write them before the match sets itself up, never during a match.
- Both read them back and compare checksums. If they differ, the match does not start.
- Each player's own offline settings are put back afterwards.

**4. Safety checks.** Both players need the same build, title update and game files, or the connection is refused with
a plain message. Rules never apply to any mode other than a match between the two connected players.

## Order of work, and how we know each step is done

| # | Step | Done when |
|---|------|-----------|
| 0 | Build the unchanged fork | It runs offline on both PCs |
| 1 | Port the hook table and log what the game asks Xbox Live for | We have a list of every online call it makes, in order |
| 2 | Two copies on one PC | They reach character select and finish a match |
| 3 | Two PCs over the internet | Ten matches in a row without a desync |
| 4 | Find the dip switches | One switch (ground parry) can be turned off from the F4 menu offline |
| 5 | Rules online | A match with ground parry off works the same on both PCs |
| 6 | All tested switches, presets, Accept screen | Every switch shown has been checked in an online match |

**Decision point after step 2:** if the original online can't finish a match on one PC, switch to approach B.

## Risks

- **Game files.** Nothing can be built without the Xbox 360 version and its title update. The PS3 files don't work.
- **The dip switches may be hard to find,** or the game may reset them for online matches. Then we look for that reset.
- **Rollback in the recompiled game is untested.** It needs both PCs to calculate exactly the same thing.
- **Extra hidden checks** in the game's online mode may appear only when we get to step 2.

## Sharing it

Only source code goes on GitHub. No game files, no generated game code and no built game. Credit SF3TSOEReborn,
ReXGlue, Dwreckgg's doa4-online and its sources, NX1recomp and Xenia, and keep their licence notices.

## Left to the builder

Exact menu layout and wording, how rules are stored on disk, log format, and how code is split into files.
