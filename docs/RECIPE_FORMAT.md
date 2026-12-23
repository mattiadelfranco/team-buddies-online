# The recipe format (sharing custom levels)

A `.tbmap` (docs/TBMAP_FORMAT.md) is almost all data of the game's disc, so it must not be published. A **recipe** holds
what the level's author made and says where the rest is on the disc. The launcher makes it when a level is published
(`launcher/recipe.h`, `make`), and puts the level together from the player's own disc when it is downloaded (`build`).

- The same recipe gives the same `.tbmap`, byte for byte, on every machine: online play knows a level by its bytes. The
  file it gives is not the author's own `.tbmap` (it is packed anew, without what is left out), but the level in it is the same.
- It runs nothing: a recipe is a list of copies and bytes, with a size limit on everything. What it makes has to pass the
  same checks as any package (`tbmap::parse`).
- 47 real levels gave recipes of 1 to 25 KB, in place of packages of 26 KB to 3.2 MB.

## What it carries

`manifest.json`, the level and `rules/`. **Left out**, and named by `make` so that the launcher can say so: `textures/`,
`music.mp3`, `loading.png` and `units/`.

## Layout

All numbers are little endian.

| Bytes | What |
| --- | --- |
| 4 | `TBRC` |
| u32 | version: **1** |
| u32 | size of the body once unpacked, at most 2 MB |
| 32 | SHA-256 of the `.tbmap` it makes: the level's identity in the catalogue |
| rest | the body, raw deflate (RFC 1951; PHP `gzinflate`) |

The whole file is at most 256 KB. The body:

| Bytes | What |
| --- | --- |
| u16 | how many disc files it copies from, then for each: u16 number, 32 bytes SHA-256 of that file |
| u8 | how many files it makes (2 to 6), then for each: u8 which, u32 size, u32 pieces, the pieces |
| u32 | size of the author's bytes, at most 512 KB |
| rest | the author's bytes, one after the other; nothing may follow |

Which file: 0 `manifest.json` (at most 64 KB), 1 `level.bind` (8 MB), 2 `rules/deathmatch.bin`, 3 `rules/bombball.bin`, 4
`rules/domination.bin`, 5 `rules/capture.bin` (256 KB each). They go in this order; 0 and 1 are always there.

A piece: u16 disc file (its place in the list above; `0xFFFF`: the author's bytes, the next ones not used yet), u32 length,
and for a copy u32 where it starts. The pieces' lengths add up to the file's size. The manifest is never a copy: a server
without the disc can read it, at the start of the author's bytes.

**The disc's files** are numbered alike on every edition: file `f` (0 to 6: TIM, TIM.BND, MDL.BND, PLD, PND, CL2, PTH) of level
`m` (0 to 45) is `7 m + f`; the script of mission `n` (0 to 53) is `322 + n`. A disc whose file has another SHA-256 cannot make
the level, and the launcher says so. The levels' files are the same on the European (SCES-02986) and American discs; the
scripts of the two have not been compared yet.

**The package**: the files in the order above, deflated with the launcher's own packer (greedy, fixed codes), no dates. That
packer's output is part of the format: changing it changes every level's identity, and needs a new version.

## Checking one

- **A server**, without the disc: the sizes and limits above, that nothing is left over, and the manifest's fields.
- **Who approves a level**, with the disc: `is_clean` makes the level and its recipe again. When the two are the same, no piece of
  the disc's levels or scripts was passed off as the author's.
- `tools/tests/recipe_check.cpp` runs all of it on `.tbmap` files, with damaged recipes too.
