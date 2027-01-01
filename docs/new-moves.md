# New moves

Asked for by the user (Track B), on its own branch `new-moves` until he has tried it.

| Who | Move | How |
|---|---|---|
| Sean | Hadoken, with an EX one | down, down-forward, forward + punch (two punches: EX) |
| Ryu, Ken | Hadoken in the air, one at a time, and an EX one with two hits | the same, in a jump |
| Ken | his Hadokens burn the other fighter: only the look, but the EX one is Akuma's strongest fire Hadoken, three hits | as before |
| Ryu | lightning instead of fire in his EX Hadoken, and in the Shinku Hadoken | as before |

Switch **New Moves** in the match rules (on unless it's turned off). Arcade, versus, training and online; never in the trials.
`kOnlineVersion` is 13 because of it: both PCs need the same moves.

Sean's is Ken's in every frame, hit and bit of gauge: the same animation with Sean's drawings, voice and boxes, and the same projectile
(records 40 to 43). The air one is Akuma's: his timing, path, projectile (114 to 116) and landing, with Ryu's and Ken's own drawings.
Its fireball is Akuma's in blue.

## How

Nothing in the game's code changes. `src/moves/new_moves.cpp` makes longer copies of three of a fighter's lists in memory that the game
never uses (0x8350EC40 to 0x83510000, the same address on every PC) and points the game at them, or back at its own when it's off:

- commands (`0x82E3E598`): 56 for each fighter. Sean's places from 33 and Ryu's and Ken's 47 are free. The game only makes ready as many as
  it thinks a fighter has (`sub_8233E450`), so before `sub_8233AA40` reads a fighter's inputs, `sub_8233A768` is run for the new one if
  it's found turned off;
- Sean's tackle (place 28) is back, down, forward, with or without the diagonals, and came out for any Hadoken within a sixth of a second of
  a step back. With the new moves on, its half circle has to go through down-back;
- lines from a command and strength to an animation (`0x82DF4984`);
- attacks (`0x820F92B0`, copied to `0x83372D20` and from there to the fighter by `sub_8232F210`).

The air move runs Akuma's function (`sub_82465A78`, number 25) with Akuma's paths, set for just that call. Ryu's and Ken's own tables have
an unused number there.

The colours are in `src/colours/projectile_hook.cpp` (`PrepareNewThrown`): Sean's file has black where the others have the blue of the
Hadoken, and nobody else has Akuma's pictures, so both get rows of their own, for each player two of the free ones.

The pictures for the air throw are those of the heavy punch in a jump, but with Akuma's open hand for the fist (`WithOpenHand` in
`src/colours/fighter_picture.cpp`). They're made from the player's own files as a fight loads and lent to the game only while it draws the
move, so the punch keeps its fist. Skin and gloves have the same colour numbers in all three files, so the hand follows every outfit.

What a hit is (fire, electricity) and how hard it is come from the game's list of hits (`0x82C56B80`, 16 bytes each; bits 4 and 5 of the second
byte: 1 fire, 2 electricity). Two fighters share some of them, so they stay as they are, and `sub_822FBF78`, which gives a fireball its hit,
is followed by a change to that one fireball (`FireballOf`). The number of hits is set as it appears (`sub_823AFD00`). What's drawn for them is in
`AllLivened`, in the fighter's own colours.

## Checked

The game's own code in an emulator, frame by frame: Sean's four against Ken's, the air ones of Ryu and Ken against Akuma's (states, timing,
path, projectile, gauge, landing), and their old moves with and without the new ones. Not checked there: hits, which are the game's own
from the projectile on, and the computer as an opponent, which never uses the new moves.

## Sean's Shoryuken

Ken's in every frame, height, box and hit, without the fire, on the motion of the Dragon Smash, which is off while it's chosen (`ReplacedCommand`). Sean's file has every drawing of it at the same numbers as Ken's.

- Command place 33 is Ken's (28); his Hadoken is at 34, as the lower place wins. Move number 17, line 5 of his list.
- The animation is copied to our room with Sean's pictures and voice. The third half of a step counts through the flames that Ken's heavy and EX ones have, so it's 0.
- Paths, boxes and hits are lists of the fighter's own, so for each frame of the move (`sub_82463350`) he borrows Ken's (`UppercutTables`), and `sub_82469AD8` runs it. His hits don't burn (`sub_822FBF78`).
- The room is for the two fighters who are there: Sean's part is twice as big, and Ryu's goes where the other one isn't.
- Checked in the emulator against Ken's: the same but for one dot of rounding.

## Move Edit (`src/moves/move_list.*`, `move_editor*`, `move_screen.*`)

A row on the main menu, under COLOUR & PROJECTILE. For each fighter the player makes up to five versions: any special move or Super Art taken off, any of the new moves added, and a name.

- `move_table.inc` has every fighter's moves: which of his 56 commands each one is, its motion, and the pictures and times of its animation for the preview. All of it was read from the game. The names of the Super Arts are the game's; which command belongs to which Super Art comes from `sub_822C22F8`.
- Gill has his four special moves and two of his Super Arts. His Resurrection isn't there: it comes by itself, and since 2027-01-01 only for the computer's Gill (`docs/online/dip-switches.md`). All six were tried in the emulator: on, off, and the special
  moves with each other's motions.
- Taking a move off: its command gets the game's own mark for one that the fighter doesn't have (0xFFFF), each time before `sub_8233AA40` reads his inputs. Tried in the emulator for nearly every move of all 19: the move is gone, and what else its motion can be (a Shoryuken in a double quarter circle) comes out as before.
- Kept in `data/custom-moves.txt`. The first time Ryu, Ken and Sean have one called NEW MOVES, with all of theirs.
- One motion does one move: turning a move on turns off another one that has the same motion at that time (Sean's Shoryuken and his Dragon Smash).
- **Online** both PCs need the same versions, or the fight would come apart. So each side's come with the Hello and the Welcome (`Greeting::moves`): nobody is connected without them. Both use what was sent then until the next connection. The names aren't sent.

## Choosing one (`src/moves/plates.*`, `plates_hook.cpp`)

After a fighter is picked who has versions, the plates of the Super Arts show ORIGINAL and their names. Up and down go round them, any punch or kick (or Start) takes the one in front.

- With "All Super Arts" the game leaves the plates out (`sub_822DC0F0` asks `sub_822D3CF8` and `sub_822D3D40`). While it asks for a fighter who has versions, both say no. When a Super Art has to be picked too, that comes first and then the same plates again.
- `sub_822DDF18(player, buttons just pressed)` is one frame of picking there. `0x834357FC` (two bytes for each player) is the row and `0x834350C2` which way the plates turn. Our choice is in the same two bytes (`Keep`), and once it's made in `0x8343544C`, the last Super Art (`KeepChoice`). The game saves both with its state, so online it's wound back with everything else.
- Objects of type 0x4F are the plates, 0x50 (`sub_8236C040`) the names on them, 0x32 the arrows. Sharp pictures are drawn by `sub_821FDC60(object, entry)`: a list at `0x82EFC698` of at most 256, 0x38 bytes each. The names are the entries at `0x82E59D40`, 0x8C bytes each, by `3 * (20 * player + fighter) + Super Art`. Our words are pieces of those same sheets. They have no numbers and no Q, so those are put together from parts of letters.
- `HasNewMoves(player, choice)`: the lists are shared by both fighters, so what differs between them is asked for each player. It's decided again each time that a fighter is set up (`sub_8232F210`).
- The computer's fighter is always the original. Online the other player's plates only say CHOOSING.

## Ryu's two Super Arts

Each comes out with whatever Super Art was picked: `sub_82358658` (may a Super Art come out now) is asked by the game first, and only after a no with ours, for which the command's place is lent to his gauge for that call.

- **In the air** (place 38): Akuma's command, path, times and fireball (record 118), with the poses of Ryu's own air Hadoken. With Electricity on it's drawn as his electric Hadoken, turned and bigger, else as Akuma's in blue.
- **On the ground** (place 23, down, down-back, back, twice, and a kick): his EX Tatsumaki after the flash of a Super Art, four times round. `HoldSpin` keeps him at the height of the EX one (13 dots) until the last hit. The pose of the flash has to last longer than the flash (about 50 frames): while everything stands still his attack's own code isn't run, he'd miss the start of his jump and never land.
- Checked in the emulator: both come out, end and use the stock like his own; his three own Super Arts are the same to the frame. **Not checked: hitting somebody.**

Ken's air Hadokens, EX too, have the shape of Akuma's. With Fire on they're in the shades of his fire (`InShades`), else in blue. There's no electricity in Ryu's hands any more while he charges the Shinku Hadoken: the user didn't like it.

## Another input, another version (`src/moves/versions.*`)

Both are in Move Edit: X on a move opens the list of inputs, Y goes through the versions. Asked for by the user of Track B.

**Inputs.** Any special move of any fighter can be done with any of nine motions, with a punch or a kick; the first six in the air. "Its own input" is what everybody
starts with. PUNCH and KICK are two tabs on the screen; Y gives a move its own input back. Light, medium, heavy and EX stay what they are.

- **Super Arts** too: twice forward or twice back, punch or kick. A 360 or 720 and those in the air keep the motion and only change the button. With All Super Arts on the game has a list of inputs of
  its own, and a fighter's own three keep those (`HasAllSupers`).
- **Not** Akuma's Teleport, Raging Demon and Ground Smash, which are several buttons at once or in turn. And not the two that only Ryu has as new ones, in the air and the spinning one.
- **Used already.** Before a change that another move would lose by, the menu asks (`ClashOf`, `MoveEditor::Question`): changing an input, adding a move, putting one back. No changes nothing. With yes the
  other move is taken off. His own Super Arts can share an input, as only the one that he picks is there (Gill has both, so his can't). One of his own and an added one can both stay on; the
  question says which one comes out then: the added one, or his own before Ryu's new ones.
- **Moves that go by a button while they run** (`kGoByButtons`): held (Tackle, Hayate, Metallic Sphere, Dashing Head Attack, EX Monster Lariat, Denjin Hadouken, Hammer Frenzy) or pressed fast (Denji Blast,
  A.X.E., Lightning Legs, Rolling Thunder, Magnetic Storm, Shinryu-Ken, Shoryu-Cannon, Kasumi-Suzaku). With the other kind of button they waited for the old one. `TurnedButtons` trades punches and
  kicks in the fighter's inputs for each frame of such a move. Buttons that choose what comes next stay: a punch or a kick after the Dive Flip, the Ducking or the Tsumuji.
- Not the same, but near: a Shoryuken's motion and a half circle have a Hadoken's in them, a full circle has most. The game takes the harder one first (`PutInOrder`). For Akuma a Shoryuken's motion with two
  buttons is the Teleport, unless he has EX moves.

- Every motion is somebody's in the game already (`kWithMotion`: addresses of commands). `sub_8233AA40` reads the inputs of the player at `0x834366F8`, for each frame. Only while it
  runs, `OwnInputs` puts those commands in the fighter's list. So two players with the same fighter can have it differently, and nothing of it is left behind.
- The game remembers for each place how far it is in the command (`0x83436720 + 28 * (56 * player + place)`). When that's in another command than the one to read, `ToStart` sets
  the step to 0 and the hook has the game make the command ready again (`sub_8233A768`).
- `sub_82358F90(fighter)` goes through the places and starts the first one that's done. Before it, `Arrange` writes what the command does: the move's number for four strengths
  (at the fighter's `+0x390`, then `+0xF6`), the EX flag (`+0x1D6`), the buttons (`+0x246`). After it, `Settle` corrects the line at `+0x3C8`, which leads to the animation.
- The first one that's done wins, and a Shoryuken's motion has a Hadoken's in it when the stick rolls on. When a changed input would hide behind another one, `PutInOrder` moves them.
- Twelve's N.D.L. is two commands; with another input it's one.

**Versions.** The Hadoken, Shoryuken and Tatsumaki (ground and air) of Ryu, Ken and Akuma, each for each of the three; Sean's two new ones too.

- All three have the same drawings at the same numbers, from `0x0A20`, `0x3940` and `0x4760`. Only the landing of the Shoryuken (486 and 487; Ken 811 and 812)
  and the first three pictures of the Tatsumaki in the air (864, 880, 912) are elsewhere.
- `Settle` sets the line to the other fighter's own. That's all there is to remember: `DonorNow` sees from it whose move is being done, and it's saved and
  wound back with everything else. For each frame of it the fighter borrows all 24 addresses that belong to the other one (`Borrowed`), and the other one's code
  runs (`sub_82462F08`, `sub_82467A50`, `sub_824656C0`).
- `sub_822FB778` takes in a step of the animation. Right after it the picture's number is made the fighter's own, and Ken's flames go. `sub_822FBCF0`
  says which sound: his own voice. Ken's Shoryuken doesn't burn from anybody else.
- Akuma has no EX moves of his own: his versions don't take any gauge from the others.
- **EX moves for Akuma** are a choice in Move Edit: off, Ryu's or Ken's (`ExOf`). They're for the Hadoken, the Shoryuken and both Tatsumakis, and take gauge like theirs. A move that has
  another one's version always has that one's EX. Two punches after a Shoryuken's motion are the game's own Teleport too: with EX moves on that takes all three punches, or two kicks as before.

- **Outside the move's own code.** While a hit freezes the fight and while he lands, the game goes on with the animation itself (`sub_822F7888`, `sub_822FB778`, `sub_822FBD60`).
  He borrowed nothing then, so the numbers of the other fighter's pictures came through, which aren't loaded: he flashed, up to 22 frames. Now it goes by whose
  animation he's in (`AnimationOwner`).
- **What the hit does.** How far and how the opponent flies, and the damage, go by the attacker's number (`sub_822CA5D0` copies it with the hit, `sub_822C9868` is the damage).
  So Akuma's Tatsumaki from Ryu threw like Ryu's. The number is the owner's for those two calls (`AttackOwner`, also for the fireballs).
- **The list of flight paths** (`0x83372CC0`, four bytes for each fighter's number) only has the two fighters who are there; `sub_822BFFD0` fills it as a fight is made. Anybody else's is 0, and
  `sub_82320748` then reads from address 0: the game stopped when the one whose version it is wasn't in the fight. `BringFlightPaths` puts it there first.

**Checked** with the game's own code in an emulator, from the pressed buttons on: every version, strength, fighter and both players, against the real one: the
same in every frame (step, place, height, hit, boxes' numbers). Tackle and Roll, a charge motion, moves in the air, new moves, and two Ryus with different settings.
And in whole fights, hitting and blocked: the other one's flight, the times and the pictures are the same, but for 1 or 2 dots sideways and 1 to 3 points of life.
Those 2 dots can decide whether somebody just out of reach still blocks. **Not checked: the running game.**

The inputs: 392 picked at random over all fighters, from the pressed buttons on. The right move came each time, but for 23 full circles that were pressed too slowly (Hugo's own needs to be as
fast). Akuma's EX moves: each of the four, Ryu's, Ken's and off, and the Teleport: the right one starts. **Not checked: the running game, and those EX moves to their end.**

A version is 11 bytes when it's sent, 18 for the four who can have each other's Super Arts. In the file a line can have `~inputs:versions[:inputs of added Super Arts[:of his own]]` before the name; the older ones are still read.

When Sean lands from his Shoryuken without holding down, his chewing-gum pose (811 and 812) showed for four frames. It's 330 and 409 now.

## Moves of the others (`TakenFor`, `src/colours/redrawn.*`)

What can be added in Move Edit: Akuma's **Dive Flip** for Ryu, Ken and Sean, with everything after it (nothing: the slide, a punch: the palm, a kick: the dive kick, and the throw);
Sean's **Tornado** for Ryu, Ken and Akuma; his **Ryuubikyaku** and **Dragon Smash** for Ken; Ryu's **Tatsumaki** for Sean. EX and every strength included.

- The fighter gets the other one's command at a place of his that's free (`kTaken`). From there on it's a borrowed version, as above: line, 24 table addresses and move code are the
  other one's while it runs.
- `sub_822F75D8` goes to another animation in the middle of a move, as a button after the Dive Flip asks for. It isn't called from the move's code, so it needs the other one's tables too.
- **Pictures.** Ryu, Ken, Sean and Akuma are drawn over the same body, so most pictures are there already. 93 aren't. They're made on the player's PC as a fight starts, from the other one's
  picture and his own head, hands and belt, with his own colours (`Redraw`; under half a second for all of them). Nothing of the game is in the repository.
- Dragon Smash has the Shoryuken's input and Tornado the Tatsumaki's: adding one takes the other off, unless it gets its own input.

**Two air Hadokens for Akuma**, as Shin Akuma has them. `sub_823B3020` makes a fireball, and is called twice. The second one flies at 6.25 across and 2.5 down for each frame, not 5 and 4.5
(`IsSecondFireball`, `FlyFurther`). Until version 27 both flew the same way in about 4 of 10 throws and looked like one: the second one was only looked for behind the first in the game's memory, but the
game gives out the place that came free last. Shin Akuma's own pictures and supers aren't in this version of the game.

**Checked** in the emulator, from the buttons on, against the real one: every strength and EX of each, alone, hitting and blocked, and all four ends of the Dive Flip. 153 comparisons:
151 the same in every frame (3 dots sideways allowed). In the other two (Ken's and Sean's hard flip with the palm, passing over the opponent) the opponent's own standing move changes a frame apart. The two fireballs: both ways round, hitting, blocked, and past the opponent. **Not checked: the running game.**

**Two mistakes that corysyx filmed** (2026-12-28, fixed in version 26):

- *The Dive Flip's throw as Ryu, Ken or Sean left him standing in the air.* A throw is state 2, not 4, so `TakenNow` didn't see it and the game looked for Akuma's throw among the fighter's own.
  `TakenNow` also counts state 2 now, and `sub_8238F418` (a frame of a throw) has Akuma's tables. The line at `+0x3C8` is always the one of the move that's on, so his own throws stay his own.
- *Ken's EX Ryuubikyaku with the air Hadoken added turned into his EX Tatsumaki and never landed.* Both are move number 25 (Sean's other strengths are 19), and `InAirHadoken` only looked at the
  number. The emulator didn't have the air Hadoken then, so it couldn't show.

**The throw's own pictures** (2026-12-29, asked for by corysyx): the poses of Akuma's 989 to 1001, from his hands on the other one to the slam with the blur of the arm, for Ryu, Ken and Sean
(`Throw` and `Slam` in `src/colours/redrawn.cpp`). For 988 they have their own (582). Only the movement is Akuma's: hair, beads, rope, sandals and torn cloth go, and `StrokesFor` draws a neck, the
fighter's collar and lapels, clean hems and a plain belt. The head is his own from a flip in a jump, turned by quarters where he's upside down. `CloseGaps` closes what would show through him.
`kBehind` and `kCuff` draw the far arm that Akuma's hair covers. `Ink` puts the edge round skin, gloves and jacket in the colours the game's own pictures use for it.
Only the drawing changes, so the online version doesn't. There are 168 numbers for pictures of our own in one run of the game; when they're used up, what comes later is drawn with the close ones.

The emulator now has the air Hadoken, and random fights check that nobody hangs in the air or stays in a move. With the old code they find the second mistake.

## Super Arts of the others, and Sean's new one (`IsShared`, `LentSuper`, `StepSmash` in `src/moves/versions.*`)

What can be added in Move Edit, to whichever of Ryu, Ken, Sean and Akuma hasn't got it: Shinkuu Hadouken, Shin Shoryuken, Denjin Hadouken, Shoryu-Reppa, Shinryu-Ken, Hadou-Burst, Shoryu-Cannon,
Messatsu-Gouhadou, Messatsu-Goushoryu and Messatsu-Gourasen. Sean also gets the **Shin Dragon Smash**, which nobody had.

- Each costs one stock of the gauge that the player picked. Up to four can be added, as there are four inputs: twice forward or twice back, punch or kick. An added one starts with the first
  that no other added one has. When one of his own has the same input, the added one comes out: it's looked for first.
- `sub_82358658(fighter)` asks whether a Super Art comes out, `sub_82358718` whether the one that the gauge has does. Places 20 to 27 are for them. `LentSuper` gives the gauge the added one's place for that
  one question; those kept at a place of 28 or more (`kTaken`) trade with 23 for as long. After that it's a borrowed version: line, tables and code of the other one.
- `sub_822F77E0` goes on in an animation when the stop of a hit is over. It isn't called from the move's code either, so it's a third place that needs the other one's tables.
- Ryu's scripts (list 8) hold the poses of a charged Denjin Hadoken, so `AnimationOwner` has their range too.
- The Shin Shoryuken has other poses when it hits, and only Ryu has those (815, 843 to 847). `LookOf` has the stand-ins, and those for the Shinkuu Hadouken's glow, Akuma's ways to get ready and the turning Shinryu-Ken.
- Gouhadou's fireball is in Akuma's picture file. `PrepareProjectiles` lends it, with his colours, to the other three.

**The Shin Dragon Smash** is Ryu's Shin Shoryuken up to its last hit, with Sean's own poses (`SmashPicture`). It's told from it by the fourth of the four lines, which are the same and of which the game never uses
the last. When the last hit lands, `StepSmash` makes it Sean's own Dragon Smash in the air: 38 frames up with the opponent at his side, then a hit of the EX one, and the opponent goes down at 14 dots a frame. It's all in the game's own
memory, and is worked out again each frame from the speed that he has. When the Shin Shoryuken would miss or be blocked, it goes on as that one does. It takes 63 where the Shin Shoryuken takes 58 (of 160, on Alex).

**He hung in the air** (2027-01-01, a match of corysyx's; fixed in version 35). `DonorNow` told the part that's his own from Ryu's by the animation that he's in: one of Sean's own
attacks or landings meant "the Dragon Smash in the air, nothing is borrowed". But he's in one of those too as the Super Art starts right out of a landing (after his Dragon Smash, a Dive Flip, a
blocked Shin Dragon Smash) or out of a special move of his own. His own code then started move 20 with his own animation 67, the strike of the EX Dragon Smash: both fists up, a few dots above
the ground, drifting backwards, with a hit in it, and no end. The round couldn't end either, as the game waits for the winner to stand. Now it goes by the move's number, which `StepSmash` sets
to his own (24) at the last hit. Found and checked in the emulator with the game's own end of a round (life that runs out, slow motion, win pose), which the earlier checks didn't have.

**One Super Art out of another** (found 2027-01-01 by fights with random buttons, fixed in version 35). With a stock left the game lets a Super Art be cancelled into another one right after its first
hit, which nobody could do with one Super Art. The move is the new one at once, the animation the old one until the stop of the hit is over; then `sub_822F77E0` goes on in it. That went by the move's
owner (`DonorNow`): Ryu's Shin Shoryuken into Ken's Shoryu-Reppa or Shinryu-Ken looked for Ryu's animation 68 in Ken's list, read outside of the game's memory, and the emulator stopped there; the real game
wasn't tried. Now it goes by whose animation he's in (`GoesOnAs`), and the second Super Art comes out.

**Checked** in the emulator, from the buttons on, against the real ones: 186 comparisons, near, middle and far, hitting and blocked. 154 are the same in every frame, with the same damage. The others are only at the edge of the
screen, 2 dots apart, as each fighter has his own width there. Then fights with random inputs on both sides and up to four added each. **Not checked: the running game.**

Not in: Hyper-Tornado, Shippu-Jinrai-Kyaku, Raging Demon, Ground Smash. Too many of their poses are missing for the others.

## Punch or kick, checked (2026-12-30, version 27)

In the emulator, from the pressed buttons on, against the move with its own button, frame by frame: all special moves of the 20 fighters (light, medium, heavy, two buttons; tapped, held and pressed fast), their own
Super Arts with punch, kick, twice forward and twice back, on both sides and as both players, and the added Super Arts. The same, but for a dot where he walked back a step first. 719 fights with random settings and
buttons: nobody hangs or crashes. Akuma's two fireballs: 1152 throws, always two apart. **Not checked: the running game**, and Oro's Hadoken in the air with its own button, which the emulator can't do.
