# Skill Edit

A row on the main menu. For each fighter, every special move and Super Art can be normal, fire, lightning or ice. The choices are kept in
`data/skills/NN.txt` (`NAME = FIRE`), one file per fighter by the game's number.

It's only for show: positions, hits, damage and the gauge are never written.

## What happens in a fight

`sub_82340E78` is one frame of a fighter. After it, `skill_fight.cpp` looks at the fighter (0x82F073C0, 0x474 each):

- **His move.** +0x26 is 4 while attacking, +0x28 is the move's number in the command lists, +0x20F has 0x20 for a Super Art and 0x08 for a
  special. A changed move gets a shadow trail (+0x400 = 2, +0x402 = style 0, which can't hit and ends with the attack) unless it has one
  of its own, and the trail's colours are painted.
- **Ken's flame.** +0x1F0 is an extra picture on top of the fighter; 34 to 38 are the flame of his own EX Shoryuken. His rising moves get it with fire.
- **Who is hit.** +0x26 is 1 (without guarding) or 3. By hand if the other one's attack has touched (+0x2E3), otherwise by what he threw
  last. He's painted for 45 frames after the last hit or until he's free.

Colours are strips of 64 at 0x833478C0, 0x80 each: a fighter has strip 0 or 8, his shadows 4 or 12. The bits at 0x83376F2C say which have changed, and
`sub_8230B4E0` sends those to the graphics card. With 0x83376E68 at 1, strips 0 and 8 are ignored and the 24-bit set is used, so it's 0 while we paint.

## Not yet

- Online and replays: a trail is an object of the fight, so both PCs need the same choices. The hook does nothing there.
- The projectile's own colour (Colour Edit has that), swapping projectiles, Ken's air Hadoken, Sean's Hadoken.
