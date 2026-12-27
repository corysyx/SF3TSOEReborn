# Dip switches: what we know

Found on 2026-12-27 by reading `default.xex` (SHA-256 `1eb11602...cfab6e`). **Not tested in the running game yet.**
All addresses are for the game **without** the title update. A title update moves everything.

## The short version

When a match is set up, the function at `0x8222BF40` does this:

1. Copy the 72-byte default rules from `0x820FF828` into a buffer.
2. If the online check at `0x82494A18` returns 0, and the byte at `0x8335865B` is 0, replace the buffer with the
   player's own saved dip switches.
3. Call `0x82306558` with the buffer in `r3`.

So online matches always get the defaults. `0x82306558` copies the buffer to rule sets 1 to 5, and set 2 is the online
set.

**The planned change:** hook `0x82306558`. For an online match with agreed rules, write the agreed 72 bytes into the
buffer, then call the original. Otherwise change nothing.

## Addresses

| Address | What it is |
|---|---|
| `0x82306558` | Applies a rule set to sets 1 to 5. `r3` = 72-byte rules. **Hook this** |
| `0x8222BF40` | Match setup; picks default or saved rules and calls the function above |
| `0x821F6180` | Starts an online match (sets mode 2). Its one caller is in `0x82217FB8` |
| `0x822D3D90` | Turns the rules into what the fight uses. Online reads set 2 |
| `0x822D4188` | Reads the 72 bytes one by one |
| `0x82494A18` | Looks like "is this an online match?" (0 = no). Confirm in the game |
| `0x83440320` | Six rule sets, 72 bytes each. Set 0 = local, 1 = menu, 2 = online, 3 = replay |
| `0x834403B0` | The online set |
| `0x83435412` | Mode: 0 arcade, 1 versus, 2 online, 3 training, 4 parry training, 5 replay |
| `0x820FF828` | Default rules |

Life, gauge and timer options are separate. They sit at `+0x54` in the 0x208-byte settings blocks at `0x83437C40`, and
online reads block 2. The first version leaves them alone.

## The 72 bytes

Ten pages of seven bytes, then a two-byte sum. Bytes not listed are unused; keep their default value
(**not written down yet**, see "Still to do").
0 is off and 1 is on, except for times, distances, energy and types, which are levels.
Bytes 0 to 48 match how `0x822D4188` uses them. The names of bytes 49 onward come from the order of the game's own
menu text, so **check each one in the game before showing it to players**.

| Byte | Switch | Default |
|---|---|---|
| 0 | Ground parry | 1 |
| 1 | Anti-air parry | 1 |
| 2 | Air parry | 1 |
| 3 | Parry input time | 1 |
| 4 | Red parry | 1 |
| 5 | Red parry input time | 1 |
| 7 | Guard | 1 |
| 8 | Absolute guard | 0 |
| 9 | Guard distance | 1 |
| 10 | Guard (chip) damage | 1 |
| 11 | KO while guarding | 1 |
| 14 | Forward dash | 1 |
| 15 | Back dash | 1 |
| 16 | Jump | 1 |
| 17 | High jump | 1 |
| 18 | Quick standing | 1 |
| 21 | Throw | 1 |
| 22 | Throw tech | 1 |
| 23 | Throw tech controls | 0 |
| 28 | Universal overhead | 1 |
| 29 | Universal overhead controls | 0 |
| 30 | Taunt | 1 |
| 31 | Taunt after KO | 1 |
| 35 | Super Arts | 1 |
| 36 | Special moves | 1 |
| 37 | EX moves | 1 |
| 38 | EX move energy | 2 |
| 42 | Target combo | 1 |
| 43 | Special move / Super Art cancel | 1 |
| 44 | Super Art cancel | 1 |
| 45 | High-jump cancel | 1 |
| 46 | High-jump cancel type | 0 |
| 49 | Air guard | 0 |
| 50 | Auto air recovery | 0 |
| 51 | Knockdowns from air | 0 |
| 52 | Extreme guard damage | 0 |
| 53 | Super gauge max at start | 0 |
| 54 | Super gauge reset each round | 0 |
| 56 | Ground chain combo | 0 |
| 57 | Air chain combo | 0 |
| 58 | Cancel all normal moves | 0 |
| 59 | High jump from all moves | 0 |
| 60 | Dash from all moves | 0 |
| 61 | Special to special cancel | 0 |
| 63 | All Super Arts available | 0 |
| 64 | Super Art to Super Art cancel | 0 |
| 65 | Air combo skill | 1 |
| 66 | Missed moves build gauge | 1 |

## The same functions in title update 0.0.3.3

We tried one title update (package SHA-256 `0c46bb68...6f5f77`). It fits this game, but it isn't the update this project's
`sf3tsoereborn_tu_config.toml` was made for: none of that file's addresses line up with it. We build **without** an
update, so these are only for later.

| Function | No update | Update 0.0.3.3 |
|---|---|---|
| Applies a rule set | `0x82306558` | `0x8232CEF0` |
| Match setup | `0x8222BF40` | `0x82250408` (92% match) |
| Turns rules into fight settings | `0x822D3D90` | `0x822FA688` |
| Reads the 72 bytes | `0x822D4188` | `0x822FAA80` |
| Online check | `0x82494A18` | `0x824BC1C0` |
| Starts an online match | `0x821F6180` | not found yet |

## Still to do

- Read all 72 default bytes at `0x820FF828`. This page gives only the 48 switches. The other 24 are 0 as a placeholder in
  `src/rules/match_rules.cpp`, so until this is done, write only the 48 listed bytes into the game, never the whole block.
- Find out how the two-byte sum (bytes 70 and 71) is worked out and whether the game checks it. If it does, the sum must
  be updated when a switch changes, and `IsValid` must allow that.
- Confirm the highest value of each switch. The limits in the code (3 for bytes 3, 5, 9 and 38, otherwise 1) come from
  the plan, not from the game.
- Confirm in the game that the hook changes an offline match, then an online one.
- Check whether replays of a match with custom rules play back correctly. They store their own rule set.
