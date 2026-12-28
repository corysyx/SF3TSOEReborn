# New moves: what's left

Written on 2026-12-28 by Track B for whoever goes on, now Track A. How everything works is in [new-moves.md](new-moves.md); this is only what's still to do. "Dee" is Dujean.

## Where it stands

Branch `new-moves` has `online` in it, plus the moves of the others and Akuma's two air Hadokens, with `kOnlineVersion` 22. **Dee hasn't tried it in the real game yet.** Checked so far only in an
emulator and with `tests/host`. He gets it with `Get New Moves Test`. It goes into `online` when he has tried it and says so.

To look at first when he does: the dive kick's three poses, Ken's Ryuubikyaku, Dragon Smash and Tornado and Sean's Tatsumaki (all redrawn on his PC), the Dive Flip's four ends, each hitting and
blocked, online too, with both PCs on this version. If it crashes: the last lines of the newest file in the logs folder.

## How Dee wants it

- Pictures or a moving preview first; build after his yes. The poses have to look right and be that fighter's own: he turned down a Ken made up of loose pieces.
- Nobody's drawings but the game's own. Previews hold those, so they go to him directly, never into this public repository.
- He plays on a PlayStation pad and reads the chat, not the code: short, plain steps.

## To do, in his order

### 1. Supers between Akuma, Ken, Ryu and Sean

**Done, with a yes to the previews**: ten of them, see [new-moves.md](new-moves.md). Left, as many poses would have to be made: Hyper-Tornado, Shippu-Jinrai-Kyaku, Raging Demon, Ground Smash. Preview and ask first.

### 2. Sean's own super

**Done**: the Shin Dragon Smash. The previews showed the Shin Shoryuken missing; the poses for when it hits were picked afterwards.

### 3. Remy's new super

Blue Nocturne's counter, and when it catches somebody it goes on into Light of Justice and then Supreme Rising Rage Flash, as one combo. **A normal Super Art for one bar like everybody else's**: he
first said three bars and took it back. Preview with pictures and movement first. All of it is Remy's own, so no pose is missing. The damage of both supers together would be too much for one bar: lower it,
and show him the number.

### 4. Four or five new moves each for Yun, Yang, Ibuki, Makoto, Chun-Li, Q and Oro

He wants pictures and moving examples first, moves that fit them, that look right, and nothing broken. He said to look online too. Taking moves from each other as above only works for fighters
drawn over the same body: Yun and Yang are the ones to compare first (`sup.py` in the tools compares outlines). The others need new moves out of their **own** poses: their own special from the air, an EX
or super step as a special, a follow-up to one they have.

Ideas only, from what they do in other games or could do here. **None is checked against their pictures or a source yet:**

| Fighter | Ideas |
|---|---|
| Yun | Yang's Tourouzan, Senkyuutai and Kaihou; Kobokushi out of a run; Tetsuzankou after Zesshou Hohou |
| Yang | Yun's Zesshou Hohou, Tetsuzankou, Nishoukyaku and Kobokushi |
| Ibuki | two or three Kunai at once, a Kunai on the ground, Tsumuji from the air, Kasumi-Gake in the air, a Kunai after Hien |
| Makoto | Hayate in the air, Fukiage after Karakusa, Tsurugi from a short hop, Oroshi after Hayate, a parry-like stance out of Tanden-Renki's pose |
| Chun-Li | Spinning Bird Kick in the air, Tenshoukyaku (rising kicks, from Tensei-Ranka), Lightning Legs in the air, Kikouken in the air, a short Kikou-Shou as a special |
| Q | the head attack turning into the leg attack, Capture + Deadly Blow after a dash, High Speed Barrage while walking, a slap from the air |
| Oro | two Nichirin-Shou, Oniyanma from the air, Jinchuu-Watari into Niouriki, a small Yagyou-Dama as a special, a dash in the air |

The free places in every fighter's command list have to be found first (`kTaken` has those of Ryu, Ken, Sean and Akuma).

### 5. Shin Akuma, the rest

His two air Hadokens are in. His own pictures (`pl15`) aren't in this game. Left: stronger supers for Akuma as a choice. Dee asked for "all Shin Akuma's moves".

### 6. Teleport for Ryu, Ken and Sean

They don't have the pose (752, only Akuma's). It would be redrawn like the dive kick (`src/colours/redrawn.cpp`). Offered, **he hasn't answered**.

### 7. Saved looks on the character select screen

Asked for earlier. See what `src/colours/pick_look*` does by now, then ask him what's still missing.

## Easy to get wrong

- Whatever goes on **outside the move's own code** needs the other fighter's tables too: `sub_822F7888`, `sub_822FB778`, `sub_822FBD60`, `sub_822F75D8` for a button in the middle of a move, and `sub_822F77E0` after the stop of a hit.
- Everything that changes the fight has to come out of the guest's memory, or two PCs drift apart. Raise `kOnlineVersion` with each such change.
- One hook for each address. `tests/host` before each push.
- Moves of the others stay last in `move_table.inc`: what players saved counts from the top.
- Fireballs: `sub_823B3020` makes them, `sub_823AFD00` moves them.
