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
