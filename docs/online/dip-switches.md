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

**Update:** the switches are set in the game's own Dip Switches screen, and `0x822D4188` is hooked only to log them; see
`src/rules/rules_hook.cpp` and STATUS.md.

**The first plan:** hook `0x82306558`. For an online match with agreed rules, write the agreed 72 bytes into the
buffer, then call the original. Otherwise change nothing.

## Addresses

| Address | What it is |
|---|---|
| `0x82306558` | Applies a rule set to sets 1 to 5. `r3` = 72-byte rules |
| `0x8222BF40` | Match setup; picks default or saved rules and calls the function above |
| `0x821F6180` | Starts an online match (sets mode 2). Its one caller is in `0x82217FB8` |
| `0x822D7408` | Highest page of switches that is open, 0 to 9. **Hooked** to give 9 |
| `0x82291530` | The Dip Switches screen: loads and saves the switches |
| `0x822D3D90` | Turns the rules into what the fight uses. Online reads set 2 |
| `0x822D4188` | Reads the 72 bytes one by one. **Hooked** in `rules_hook.cpp` |
| `0x82494A18` | Looks like "is this an online match?" (0 = no). Confirm in the game |
| `0x83440320` | Six rule sets, 72 bytes each. Set 0 = local, 1 = menu, 2 = online, 3 = replay |
| `0x834403B0` | The online set |
| `0x83435412` | Mode: 0 arcade, 1 versus, 2 online, 3 training, 4 parry training, 5 replay |
| `0x820FF828` | Default rules |

Life, gauge and timer options are separate: see "The extra switches" below.

## The extra switches

A fight also has 0x208 bytes of settings. `0x8222BF40` makes them (the start values are at `0x82103D40`), and `0x82306690` copies
them into the blocks at `0x83437C40`: block 0 or 1 (`0x83431072` says which), 1, 4 and 5. **Not block 2**, and an online fight reads
its options, `+0x54` and on, from block 2 (`0x822D3D90`: `0x834380A4`). So there are two places:

- Round timer and rounds go into the settings just before the copy (`ApplyRounds`).
- The rest go into block 2 while `0x822D3F30` reads it, and out again after (`ApplyOptions`). Up to version 6 they went into the
  copy as well and did nothing: with +3 stocks a fight still had 2 (user, 2026-12-28).

What the fight works out from them is part of the state its rollback saves (`0x821F8128`). Checked by running the game's own
`0x822D3F30` and `0x822C2090`: normal 2 stocks, then 1, 3, 4 and 5 for -1 to +3; length 64 to 128. With "All Super Arts available"
every Super Art has the same gauge, 120 long with 2 stocks (`0x82105580`), instead of its own (`0x82105080`).

| Ours | Switch | Setting | Values, and what they do |
|---|---|---|---|
| 72 | Round timer | `+0x19` | seconds; `0xFF` = no limit |
| 73 | Rounds to win | `+0x1A`, `+0x1B` | rounds needed, less one |
| 74 | Health | `+0x55`, `+0x56` | 0 to 6: -450 to +450 on the fighter's own (about 1100) |
| 75 | S.A. gauge speed | `+0x62` | 0 to 3: 0, 24, 32, 44 of 32 |
| 76 | S.A. gauge length | `+0x60`, `+0x61` | 0 to 16: -8 to +8 steps of 8 |
| 77 | S.A. stocks | `+0x5E`, `+0x5F` | 0 to 10: -2 to +8, always 1 to 9 in all |
| 78 | Stun damage | `+0x66` | 0 to 3: 0, 24, 32, 44 of 32 |
| 79 | Stun gauge length | `+0x64`, `+0x65` | 0 to 4: -16 to +16, always 56 to 72 in all |
| 80 | Stun recovery | `+0x67` | 0 to 3: 0, 20, 32, 44 of 32 |

| 81 | S.A. gauge on block | not one of them | 0 to 4: 0, 2, 5, 10, or a whole stock for each blocked hit |

The last one is ours alone. `0x822C9F00` (on the ground) and `0x822C9BF0` (in the air) decide each hit: 0 parried, 1 blocked,
2 lands. A block then goes through `0x822C8EA8` (r3 the attacker or their projectile, r4 the blocker), which gives the
**attacker** some gauge and the blocker none. We hook it and add the blocker's with the game's own `0x823220A8` (gauge,
player, amount, held). A gauge is at fighter `+0x3CC`: length `+0x16`, filled `+0x18`, most stocks `+0x20`, stocks `+0x22`.
A parry is 3 or 4 there, times 1.2 and the gauge speed. With S.A. gauge speed on NO GAIN, blocks give nothing either.

Where there are two places, they're player 1 and player 2; we set both the same. Different ones would make a handicap.
Not used: `+0x54`, `+0x57`, `+0x5C`, `+0x5D` and `+0x6C` to `+0x70` (unclear), and the damage level at `+0x1C` (does nearly the
same as health).

### Super Arts that need a full gauge, and the gauge's numbers

A gauge's byte `+0x09` is 1 while it counts as full: `0x82341B98` sets it when stocks (`+0x22`) equal the most (`+0x20`), and empties the
gauge when such a Super Art is spent. Akuma's and Gill's own ask for it (`0x82357B78`, `0x82358110`), and so do the strong versions of
Oro's first and third (`0x82358718`: gauge `+0x26`), which `0x82342010` spends with `+0x27` set. With more stocks than normal they all needed
and spent everything. `src/rules/full_gauge.*` goes around both functions, so they take the fighter's normal number from the tables above:
Akuma with +3 needs 2 of 5 and keeps 3, with the part-filled stock. NORMAL and -1 are as before.
The game's own code was run with it for every fighter, Super Art and setting.

### Gill's Resurrection: the computer's only (2027-01-01)

Asked for by the user: a Gill that a person plays is knocked out like anybody; only the computer's Gill, the boss at the end of arcade, gets up again.

- The game's own test is `0x822C16C0` (fighter): Super Arts not switched off (`+0x394`, bits `0xC0000000`), a gauge of his kind (`+8` is 3: all three of
  Gill's Super Arts have it, so it doesn't matter which one was picked) and ready (`+0x0A` is 1). The fighter's routines ask it in two places, as he goes down (`0x8239BF28`)
  and while he lies there (`0x8239C188`). On yes `0x82358C90` starts move `0x15` and the gauge is spent. No input leads there.
  **The judge of the round (`0x822C1378`) asks a copy of its own, `0x822C1638`**, each frame: its yes takes the K.O. back. Both are hooked: with the first
  one alone he lay there and the round never ended (seen in the emulator with the judge running).
- **Hooked** in `rules_hook.cpp`, the rule is `rules/resurrection.h`: the game's yes stands only for a fighter that the computer plays (`+3` of his record is 0,
  from `0x8343102A` + player) and not in training or parry training (mode `0x83435412` 3 or 4), where the dummy would get up again and again. A no is the same no
  as with a gauge that isn't full: he stays down, the gauge isn't spent, and the round ends as any other.
- The record is saved whole for winding back and the mode never changes in a match, so both PCs agree. It changes the fight: `kOnlineVersion` 35.
- **The game's own switch "Super Arts" (35) off** sets those two bits, so it already takes Resurrection away from everybody, the computer too. That stays as
  it is; ours only ever says no more often. There is no switch for Resurrection alone, and we made none.
- Replays: a replay made with an older build in which a person's Gill got up again goes wrong from that K.O. on (he stays down while the recording goes on).
  Replays of the computer's Gill, and all new ones, are as recorded.
- Checked with the game's own code in the emulator, Gill knocked out with a full gauge: a person's as player 1 (versus) and player 2 (online, and arcade) got up
  before and stays down now, with the stock still there and the test asked just twice; the computer's in arcade gets up before and now, on either side; the
  dummy in training stays down now. `tests/host/full_gauge_test.cpp` has the rule. **Not yet in the real game**; the end of the round after it (win pose,
  the next round) wasn't run. With the judge running, the K.O. is decided in the same frame, and everything after it is the same, as for a Gill without a full gauge.

The screen shows picture `0x4D` + stocks and `0x51` (none stored) or `0x54` + the most, from the list at `0x82E488F8`, 140 bytes each
(`0x82200F70`). There are only pictures for 0 to 4 and 1 to 3, so 5 stocks showed a small blue 1, and a most of 5 a red 2 or a II.
`src/rules/gauge_numbers.*` makes the others from the timer's digits in the same file (`hirez/hud/main`), sized and tinted.

Looked at for the same kind of mistake, and fine: round marks (4 places a side), round names (1 to 6 and FINAL), EX move energy (20, 40 or 60,
never more than the shortest gauge), block gauge. Not mistakes, but limits of the game's own: a stun gauge is always 56 to 72 long and a Super Arts
Gauge 64 to 128, so for many fighters the longest setting is the same as the one before it, and the shortest too.

## One menu, one set

The game's own Dip Switches screen (Settings, `dip.gfx`) sends `GetDIPData` as it opens and `SaveDIPData` as it closes, both to
`0x82291530`. As it opens, the lobby's menu is drawn over it and takes the controller, with the same switches and the extra ones. B closes
ours and is passed on, so the game's screen closes as well; what that one saves is put right straight after (`SaveRules`).
The host's changes in a lobby are saved the same way. The game's 48 go into the player's own data (+0xD0C4), the extra ones into
`data/dip-switches.txt`. A match starts with them, and so do arcade, Versus and training, but not trials
(`FightExtras`). Up to 2026-12-28 arcade was left out, so our extra switches did nothing there while the game's own worked.

## Custom Combo (byte 82), and what a fighter's record holds

`src/rules/custom_combo.*`. MP + MK with a stored Super Art: one stock less, and while the Super Arts Gauge runs empty (240, 360 or 600
frames) that fighter's moves cancel into each other. A hit, a throw or the end of the round ends it; blocking doesn't. There are
no EX moves meanwhile. What was in the gauge before comes back at the end.

It starts like a Super Art, with the three things their move scripts start with: the screen goes dark (`0x82391D08`, frames), the flash
(`0x823A5300`, fighter and place), and everybody else stands still (`0x822F91A8`, script command 61: own frames, the other's frames).
The flash wants its fighter to attack, so for that call alone the fighter says so. It also asks for a stock (gauge `+0x14`), which is
taken back, and tells the gauge on screen. The time doesn't run while a fighter is frozen (`+0x3F8`, 2 then 1).
In the air it's asked for at the taunt check `0x8235A000`, and only starts from a jump, not from an attack.

**Out of an attack.** MP + MK up to 10 frames before a normal or special move hits or is blocked, or any time later in that move, starts it too
(`CancelCombo`, before each frame of a fighter). A stop of a hit is waited for. The fighter stands first (what `0x82399960` sets, then one frame of
`0x8239E3D8`), as his picture goes on during the stop at the start. The other fighter's hit stun waits meanwhile, so the combo counter goes on.
Not out of a move that missed or was parried, a Super Art (`+0x350`, bits `0x60`), a throw, or off the ground. That leaves out a few normals that hop: Hugo's
crouching HP and HK, Q's HP and crouching HK. With the switch off or no stock the buttons do what they always did.

**Hit as it starts** (fixed 2027-01-01, from an online play test: "custom combos buggy on start and start up frames when hit"; the log had a combo that
started "standing free" and was over as hit 17 ms later). A fighter's frame comes before the game looks for hits, so the buttons and a hit can fall into the same frame. The
command that stops the fight gave him -50 and the other one 50; the hit then gave the attacker its own 9, and the game keeps the longer of two stops for the one who's hit
(`0x82341828`, in `+0x44` and `+0x314`). So he stood in the hit for 49 frames in the dark, the attacker was free after 9 and could hit again for nothing, and the stock was gone.
In the emulator, all 20 fighters as either player: 40 frames more in the hit than without the buttons, 52 frames of dark. Now:

- `+0x46F` of the fighter counts his frames since the start, 1 to 50, then 0 (`kSince`; 0xFF out of an attack until the fight is stopped).
- Hit or thrown **in the frame that it began in**: it never began (`End::kNever`). The stock is back, and everything below is taken back as well. That's what the game does
  with a move that's pressed in the frame of a hit, and with a Super Art that's hit before its flash.
- Hit **later, while the fight still stops** (something that wasn't stopped; the shadows of the other one's own combo, mostly): the combo is over and the stock is spent, as always, and
  the stop ends for everybody (`EndStart`): his own stop goes, so that his next frame takes the hit's from `+0x314` as after any hit; the other one's `+0x3F8` goes, and his stop too
  unless it's the hit's own (`+0x31E` of the one who's hit is 1 when a fighter's body hit him); what both have out and their shadows' fireballs go on; the dark (object `0xC2`, frames left
  at `+0x9A`, `0x82391BA0`) gets one frame left and ends by itself; and the flash (object `0x29`) is marked at `+0x6F2`, which has `0x823A4E20` see a fighter who doesn't attack.
- Once his own stop is over nothing of this is done, nor when the stop on him is the other one's (both started: his is 50, not -50).

**A Super Art out of the same press** (same day; the log had "starts out of a special move" and "it ended: a Super Art" in one frame). Out of an attack the fighter stands and the game does
one frame of him before the fight stops, and the motion of a Super Art with both mediums as its button brings it out right there, or in his own frame after it. Our stop was then
on the Super Art's first frame, and its own came on top: 100 frames, the dark twice. Now the fight isn't stopped when the combo is gone after that frame, and a Super Art that ends a
combo within its 50 frames takes our stop back (`SuperInCombo::CameOut`). It costs both, as before: a stock for the combo, which is what lets it come out of a move that can't be
cancelled, and the Super Art's own price. With one stock it's the combo alone.

**Not once the round is decided** (fixed 2026-12-31, from an online play test: "the Super Art finish background, but purple"). The game lets the winner press buttons after a K.O. or when the
time is up, and still asks `0x823598B8`. So both mediums started a new combo there: the dark screen and a Super Art's flash (`0x823A5300`; its colours are row 57 of the list, which is purple), and a
stock was gone for the next round. `PressCombo` now asks `0x833C3E50` and the other one's health, as `CancelCombo` did.

**The finish itself** was never wrong: object `0x85`, made only by `0x8233FAE0`. Each hit has a class (`+0x2E4`, from the table at `0x821008C8`), the one who's hit keeps it (`+0x31C`), and
`0x822C1378` puts the loser's into `0x83431098` at the K.O.: `0x80` or `0x100` for a Super Art, `0x800` for the Raging Demon. A custom combo's hits, its shadows' and their fireballs have the class of the move. The
burst is `Stage/Ake3rd.ppg`, orange, with colours of its own in the file: no row of the list, so neither the old stages, the red moon nor Colour Edit reach it. Genei Jin and the like count as a Super Art, as always.

**A custom combo's K.O. has it too, in purple** (2027-01-01, as the user chose from a picture). `0x822C1378` decides the round once a frame, and right after it the game makes the burst if it was by a Super
Art. Our hook of it makes the same object (`0x8233FAE0`, 0) when somebody is down (`[0x834305C0]` is 2, and `+2` is 0: 1 is a K.O. of both), the loser's class of hit is none of `0x980`, and the winner's combo still runs: also by a shadow's
hit or a fireball. Not for a K.O. of both, the time, or a combo of the one who loses. The game's own flag for a Super Art's finish stays off, so the mark of the win and the voice are those of the move.
In the emulator it goes through the same steps as the game's own, 120 frames, and puts the stage back. It's in the fight's memory, so both need it: `kOnlineVersion` 34.

**Its colours** (`src/rules/combo_finish_look.*`, the look alone; pictures only). The fight marks the burst's object with a 1 at `+0x6F1` when it's a custom combo's, and then the burst is purple; without the
mark it's the game's own orange. The file has three rows of 64 colours (`pPAL`: 1 bit and three times 5, the big end first, not packed). `0x822E68D8` makes a texture of each as the match is loaded
(`0x823714A0`, the same as for the stage's rows: 256 by 1, four bytes a colour, each part times 255 / 31; it fills all 256 from whatever follows in the file, and the tiles use numbers up to 54) and keeps
their numbers at `[0x83376DE4] + 4`. `0x822CF620` draws the burst, called only from `0x822CE294`. There the game's thread notes the three numbers and whether an object `0x85` that's in use has the mark.
The thread that draws looks at that after each shown picture, finds the textures (as the old stages do for theirs, now shared in `src/menu/colour_rows.h`) and writes them if they aren't what they should be.
It knows nothing beforehand: what's there and isn't the purple that it wrote last is the game's own, which it keeps to put back, and purple is made from it (red to blue, `0.66 red + 0.34 blue +
0.12 (green - blue)` to red, `0.38 green + 0.62 blue` to green). So a Super Art's K.O. in the next round is orange again, and a new match's textures are never taken for ours. `0x82371618` lets go of a row's
texture: before it does, a write is waited for and the note is dropped. The change comes a picture late at most, behind the white that the object puts over the screen for its first five frames
(`0x822E47F0` at depth `0x45`, the burst's is `0x46`; colours at `0x820F7F50`, each for as long as `0x820F7E24` says: 4 + 1 frames of `0xFFFFFFFF`). When the textures aren't as expected it stays orange,
with one line in the log. Nothing that the rollback saves is written, and the file in memory isn't touched. Not chosen: other textures' numbers for the time of the draw, which would need three more
textures made and let go of in the game's own lists for each match. `tests/host/combo_finish_look_test.cpp` checks the colours, with the game's file as an argument its real rows too.

**What touched whom.** `0x822C9250` runs when an attack got to somebody (hit, blocked, parried, or two fireballs that meet). Right after it a hit or block is noted
in the attacker's record. `+0x2E3` isn't good enough: throwing a fireball sets it as well. A fireball counts for the special move that its thrower is in.

**Fireballs.** What was wrong: throwing one can be cancelled only for 4 to 12 frames after it's out, mostly before it hits; no other of the
same command can be thrown while it fades away, 10 to 28 frames after the hit (`0x822CC590`: `+0x334`, eight numbers of objects); and a special move is
done only once until the next normal (`0x8338AB20`, 36 bytes for each player). So in a combo a fireball that hits opens the cancel for the
rest of the throw, one that only fades away (`+0x26` of the object is 2) isn't counted, and commands that throw one (`0x0800` of what the command is)
can be done again. There's still only one of each on its way, and none is given out when the game has no object left.

**The shadows throw as well** (2026-12-31, second round). The user still saw "no effect on projectiles". He had chains, all cancels and special to special on for the whole match,
so the combo's own switches changed nothing for him, and what the fireball fixes above give is only there up close: from the middle of the screen on, the first one has
to get there before the next, with a combo or without (Ryu, his settings, 380 frames: 15 against 8 up close, 6 against 6 from afar). The game's shadows only repeat what the body does.
So now each shadow throws every fireball too, 10 and 20 frames later, from where the fighter was, as in V-ism.

- A fireball is an object of 0x700 bytes, made by `0x823B3020` (thrower, record 0 to 242 of the table at `0x820CCCF0`, 0x1C bytes each). It takes place, side and more
  from the thrower's record. Ours calls it for the fighter while his record says that he's at his shadow's place (`ShadowThrow`).
- What to throw and when is in the last 48 frames that the game keeps for each fighter (`0x8342FF80`, 0x300 for each, 0x10 a frame, saved by the rollback, moved along by
  `0x822C0E38`, which we hook). Byte `+0x0E` of a frame is written as 0 and never read: there's the record's number plus one. So it's always in step with the pictures of the shadows.
- Byte `+0x6F0` of the object marks it (nothing in the game reads or writes from `0x6E0` on, and all of it is cleared when it's let go of): 1 from a shadow, 2 one of many.
  `+0x246` = 4 makes it see-through like the shadows. Its colours stay, so the player's choice for them counts too.
- It isn't in the thrower's list (`+0x334`), so it never keeps him from throwing, during the combo or after. That list is also how a Super Art's stop gets to
  fireballs (`0x822CC430`), so `StopShots` stops ours. The computer's fighters look for fireballs in that list as well: they won't see a shadow's one coming.
- A hit does a quarter of the power, as the other hits of shadows, no stun, no damage through a block, no gauge, and nobody stands still for it (`0x822FBF78`, `WeakenHit`): the
  stop of a hit stays 13 frames with three of them.
- Not for what a Super Art throws, not after the combo is over, in a round that's over, or while a Super Art of the other fighter stops the fight. At most 6 of each player are out, and none
  with 48 objects or fewer free.
- **Power.** From the 9th of his own in one combo on, his own do half and those of the shadows after the 16th nothing but the hit. Out of a crouching MK, with perfect timing (in the emulator, Super Arts Gauge aside, of
  160 for a whole life bar; short, medium, long): Ryu 51, 57, 69, Ken 54, 59, 70, Akuma 66, 71, 82. It was 51, 64, 78 / 51, 64, 80 / 76, 99, 130 before, without them.
- The log says when a combo starts, out of what, how it ended and how many fireballs there were, own and shadows': lines with `[combo]`.

**A Super Art ends it**, with a stock left, from wherever it can come out. `SuperInCombo` goes around the three places where the game asks for one
(`0x82358658`, and `0x82357B78` and `0x82358110` for those that need a full gauge): the combo is over for as long as it asks, and comes back when none came
out. A timed one starts from the gauge as it was before the combo. The shadows go, and the gauge on screen is told (`+0x25` of it = 4), as it
waits for a gauge that isn't in use any more and would never see that.

**No Super Art for nothing.** As the gauge is in use, the game took the combo for a Super Art with a timer. Q could do the two moves that follow Total Destruction
(commands with `0x1000`), Oro's punches were the grabs of Kishin-Riki and Yun had Genei Jin's normals, when that was the one picked. All off now
(`0x822F95E0` is the script command that asks).

- The switches `0x822D4188` makes are two words for each player: `0x833C3E58` and `0x833C3F58`. **A set bit is a switch that's off.**
  Each fighter gets a copy at the start of a round, at `+0x394` and `+0x398`, and the fight reads that copy. So one fighter can have
  switches of their own; training mode does it too (`0x8232E680`). Ours clears `0x01300006` of `+0x398`.
- A fighter's record is `0x474` bytes at `0x82F073C0`, and the rollback saves both whole. Bytes `0x468` to `0x473` are never used by the
  game: the frames left are at `+0x468`, the gauge's own `+0x13` at `+0x46A`, what the attack has touched at `+0x46B`, how long both mediums still count
  at `+0x46C`, fireballs of his own and of his shadows at `+0x46D` and `+0x46E` (for the power and the log), and the frames since the start at `+0x46F`. The rest is free.
- `+0x24` 4 = fighting; `+0x26` 0 free, 1 hit or guarding (`+0x28` 4 to 7 = guarding), 2 throwing, 3 thrown, 4 attacking; `+0x68`
  height; `+0x390` input (byte `0x10` LP+LK, `0x11` MP+MK, `0x12` HP+HK); `+0x221` what the move may be cancelled into now
  (`0x40` Super Art, `0x20` special, `0x10` target combo, `0x08` chain, `0x02` dash, `0x01` high jump); `+0x2E3` it touched.
- `0x823416F8` is a frame of a fighter; `0x8239C460` one of any attack, with the one cancel check, `0x8239C5E0`.
- A gauge (`+0x3CC`): `+0x0A` 1 = a Super Art can start, `0xFF` = one runs; `+0x10` 1 = ready, 2 = in use; `+0x12` the same for EX;
  `+0x13` 1 = with a timer, like Genei Jin; `+0x2A` what comes back into it after that. `0x82342010` is its frame, `0x822C5C78` the one on
  screen, which looks at `+0x13` when `0x8343514C` (+ player) has news: 4 = a Super Art. A combo makes the gauge one with a timer.
- Shadows: `+0x400` = 2 starts style `+0x402` of the table at `0x820F7FB8` (20 bytes each). We use `0x10`, Seiei Enbu's: two, 10 and
  20 frames behind, that do the fighter's moves again and hit. They come from the last 48 frames kept for each fighter at `0x8342FF80`
  (place, picture, attack), so they work for everybody. `0x01`, Genei Jin's, is only to look at. Ours are given its blue (`+0x3C` 11, `+0x246` 4) as
  they start, at `0x8233ED90`. Both last while the gauge is in use.
- Effects are numbered from `0x820F2568` (their frame) and, for scripts, from `0x820F2900` (what makes them). The scripts are in
  `assets/Player/PS2_Chdat.ppx`: zlib after each `pCMP`.
- Checked by running the game's own `0x82342010` and `0x822C5C78` (gauge), `0x82341828` and `0x823A4E20` (start), `0x8233E998` and `0x82393618` (shadows) and `0x822C9250` (a move touches) with it.
- 2026-12-31, the new parts in whole fights in the emulator, from the pressed buttons on: every normal of the 20 fighters into a combo and on, every
  fireball into the next one, and the Super Arts on the ground against the same ones without a combo (stocks, gauge, timer: the same). Random fights with it on,
  and frames played again from the 420 saved places: the same. With the switch off: the same as before. **Not yet in the real game.**

Next: **Alpha Counter**, forward + any punch + any kick while guarding (the user's choice, as in Alpha 3), one stock.

## The 72 bytes

Ten pages of seven bytes, then a two-byte sum. Bytes not listed are unused; keep their default value
(all 72 are in `src/rules/match_rules.cpp`).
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

## Checked in the game file

- `0x822D4188` reads exactly the 48 bytes listed above and nothing else, so the bytes and the list agree.
- It never reads the sum (bytes 70 and 71), and `0x82306558` compares only the first 70. Leave the sum at 0.
- The highest values come from the game's own table at `0x820FF7E0`: 3 for bytes 3, 5, 9, 38 and 65, otherwise 1.

## Still to do

- Confirm in the game that the hook changes an offline match, then an online one.
- Check whether replays of a match with custom rules play back correctly. They store their own rule set.

## Where they count (2026-12-28)

| Match | Rules |
|---|---|
| Arcade, Local Match (first fight and rematch), training | this player's switches |
| Player match | the host's |
| Ranked, tournament | arcade, without the new moves (`ArcadeRules`) |

- Local Match starts at `0x821F5FA0` and its rematch at `0x821F6BA0`. Both copy the player's switches to the rule sets (`0x8222BF40`), and `0x822D3D90`
  then takes set 1 and block 1. Checked by running those functions in an emulator.
- To Xbox Live a tournament is a player match (context `0x800A` = 1). The game's own settings of the match (`*0x83358604`, +0x24) say 1 player, 2
  ranked, 3 tournament, 4 the replay channel.
- With every switch at its default the host had no rules at all and the friend had the defaults, where "New Moves" is on: the two PCs didn't agree. Now both read them from the same text.
- Y in the menu asks once more before it puts all switches back. In one log all of them had gone back to normal that way.
