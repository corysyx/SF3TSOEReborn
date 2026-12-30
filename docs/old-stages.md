# Stages of New Generation and 2nd Impact

Made on each PC from the player's own **Street Fighter III: Double Impact** disc (Dreamcast). Nothing made from it is shared or committed.

## On the disc

`SFNG/B*.PK` (New Generation) and `SFNG2/B*.PK` (2nd Impact), on track 3. Squares of 16 by 16, one after another: a 16-bit number, little end first.
With the top bit: the same as square number n. Otherwise that many colours (0: empty), 1555 with the top bit for "there", then 128 bytes with 4 bits a dot
(up to 16 colours) or 256 bytes, in the Dreamcast's order (bits of y and x in turns), stored back to front in each group of 4 or 2. The squares are in the same
order in pages of 512 by 512. Pages 0 and 2 are the far picture, 1 and 3 the near one.

## In the game

`Stage/stageNN.ppg`: for each tile of 128 by 128 `pTEX`, the size (big end first, then up to a multiple of 4), `08 08 02 81`, how many boxes, the boxes, and a zlib stream
with a byte a dot. A box is a row of colours, its first square (0 to 63), and (how wide - 1) << 4 | (how high - 1). `Colors/bgNN0.bin` has the rows: 64 colours each, 1555, little end
first; the first is "nothing there". `sub_822CD028` loads them: `0x821021D0` + 12 * stage has a mask for each of up to three layers, the top bit for the first of 8 by 4 tiles,
and the file has only those that are set. Stage 13 has `FFFFFF38` and `3FFFFFFF`, 64 rows, and little else, so it's the one that the pier stands in for.

## The pieces that stand on a picture (Double Impact disc)

After the squares, at the next multiple of 2048, most `B*.PK` files have a list of pieces that the disc's game draws by itself. Without them a picture has
holes: on the pier the front of the bicycle, the back of the bench, a rail and the ropes. Numbers are little-endian.

- `+0x10` how many 16 by 16 squares, `+0x14` where their dots are. From `+0x22`, 12 bytes for each frame: x, y (signed, from the middle of the picture's
  lower edge on the pier), two bytes, then where its pieces are.
- There: 72, a number, 1, how many pieces; then 8 bytes for each: square, colour row (low 9 bits), x of its middle, y of its middle in 12 bits with the size
  above it (width `8 << (v >> 12 & 3)`, height `8 << (v >> 14)`). Squares go down first, then across. The first piece is on top.
- The dots: a count and offsets, each 4096 bytes when unpacked, written from the end. See `Unpack` in `src/menu/old_stages.cpp`.
- The colours are in the disc's game (`SFNG2/SF3_2ND.BIN`), 64 to a row, the first being "nothing". The pier's start at `0x207D6C` on the disc that was looked
  at; they're found by a square of the picture on others.
- Looked at so far: all of 2nd Impact's stages but Ibuki's (`B07`) and Akuma's (`B0F`), and New Generation's `B00` to `B0B`, have such a list. On those it's
  mostly what moves (people, cars, animals, signs), and the disc's game decides where it stands, so each needs placing by itself.
- The disc's game moves two of the pier's things from where their numbers put them: the lamp with its flag 176 right and 176 up, onto the grey post, and the
  ropes 49 right. Measured from a picture of the whole stage.
