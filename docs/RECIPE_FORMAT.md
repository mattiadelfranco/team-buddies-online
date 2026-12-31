# The recipe format (sharing custom levels)

What a level's author sends to the maps server is not the `.tbmap` (docs/TBMAP_FORMAT.md) but a **recipe**: the level's files with nothing
of the game's disc in them, and the list of its pictures and music, which are files of their own beside it. The launcher makes it when a
level is published (`launcher/services/recipe.h`, `make`), and puts the level together when it is downloaded (`build`). Neither needs the disc.

- **Nothing of the disc.** A level made with the disc's files has the disc's pictures and models. Before it is sent they are changed for
  what the port has: a small drawing of ours for each picture of the ground, by which the game knows it again, and the measures of the
  models (`shared/level_of_ours.h`). It plays and looks the same. The author's own `.tbmap` is only read. A level with a picture of the
  ground that is neither the disc's nor in `textures/` cannot be shared.
- The same recipe gives the same `.tbmap`, byte for byte, on every machine: online play knows a level by its bytes.
- It runs nothing: a recipe is a list of files with a size limit on everything. What it makes has to pass the same checks as any
  package (`tbmap::parse`).
- 704 test levels gave recipes of 16 to 85 KB (pictures and music apart).

## What it carries

`manifest.json`, the level, `rules/`, `weapons.json`, `units/` and `hd/`, and by name the author's own pictures and music: `loading.png`,
`music.mp3`, `textures/`. Those are files of their own beside the recipe, known by their SHA-256, so that a server can keep each once and
who approves a level can look at it and listen to it. A picture of `textures/` drawn in the place of one of the disc's is called after what
is on the ground now; one for a picture of the disc's models is **left out**, as the model is not there, and `make` counts it so that the
launcher can say so.

Pictures and music are written anew before they are sent (`clean_png`, `clean_mp3`): only the pixels and the palette of a PNG,
only the sound frames of an MP3. Text, tags, cover pictures and anything hidden after or between them go; the picture and the
sound stay exactly the same. `build` refuses a file that is not already clean.

## Layout

All numbers are little endian.

| Bytes | What |
| --- | --- |
| 4 | `TBRC` |
| u32 | version: **2** |
| u32 | size of the body once unpacked, at most 16 MB |
| 32 | SHA-256 of the `.tbmap` it makes: the level's identity in the catalogue |
| rest | the body, raw deflate (RFC 1951; PHP `gzinflate`) |

The whole file is at most 4 MB. The body:

| Bytes | What |
| --- | --- |
| u16 | how many files (2 to 512), then for each: u8 length of its name, the name, u32 size (never 0) |
| u16 | how many files are beside it (at most 1024), then for each: u8 kind (0 `loading.png`, 1 `music.mp3`, 2 `textures/<hash>.png`), u64 the texture's hash (else 0), u32 size, 32 bytes SHA-256. At most one of kinds 0 and 1, in the order of kind and hash; music at most 24 MB, all together 32 MB |
| u32 | size of all files' bytes |
| rest | the files' bytes, one after the other; nothing may follow |

The files, in this order, each once: `manifest.json` (at most 64 KB), `level.bind` (8 MB), `rules/deathmatch.bin`, `rules/bombball.bin`,
`rules/domination.bin`, `rules/capture.bin` (256 KB each), `weapons.json` (1 MB), then those of `units/` (64 KB each) and of `hd/` (8 MB each) by name. The first two
are always there. A name in the two folders has 1 to 64 letters, digits, `-` and `_`, and one dot between them. A server reads the
manifest at the start of the bytes.

**The package**: the files in the order above, deflated with the launcher's own packer (greedy, fixed codes), then the pictures and
the music as they are, no dates; at most 32 MB. That
packer's output is part of the format: changing it changes every level's identity, and needs a new version.

## The first version

Launchers up to 0.19 wrote version **1**, which says where a level's files are on the disc: who has no disc cannot play such a level. It is
still read (`needs_disc`), never written. The file is at most 256 KB, its body 2 MB:

| Bytes | What |
| --- | --- |
| u16 | how many disc files it copies from, then for each: u16 number, 32 bytes SHA-256 of that file |
| u8 | how many files it makes (2 to 6), then for each: u8 which, u32 size, u32 pieces, the pieces |
| | the files beside it, as in version 2 |
| u32 | size of the author's bytes, at most 512 KB |
| rest | the author's bytes, one after the other; nothing may follow |

Which file: 0 to 5, the first six of the order above; 0 and 1 are always there. A piece: u16 disc file (its place in the list above;
`0xFFFF`: the author's bytes, the next ones not used yet), u32 length, and for a copy u32 where it starts. The pieces' lengths add up to
the file's size. The manifest is never a copy.

The disc's files (SCES-02986) go by number: file `f` (0 to 6: TIM, TIM.BND, MDL.BND, PLD, PND, CL2, PTH) of level
`m` (0 to 45) is `7 m + f`; the script of mission `n` (0 to 53) is `322 + n`. A disc whose file has another SHA-256 cannot make
the level, and the launcher says so.

**Made anew**: a level of the first version is made of the second by its author, with **Update for 0.20** on the Community page (`update_make` in
`launcher/services/community.cpp`). From the author's `.tbmap` the launcher works out the package that 0.19 published (`package_with_disc`): when its
SHA-256 is the published one, the file is that very level, and its recipe is made from it, without the disc. Without that file the level is put
together from the published recipe, with the disc. The server marks the new version as the same as the old one (`renews`) when texts, pictures and music
are; it cannot compare the level, so a person approves it. Or who approves levels opens the `.tbreview` of one with the disc, and the launcher writes its recipe of the second version beside
it (`.tbrecipe`), for the server to add.

## Which one a launcher gets

| What the launcher says | Which | What it gets |
| --- | --- | --- |
| nothing | up to 0.19 | the levels of the first version |
| `recipe=2` | 0.20.0-beta1 | both, but for those that need a newer game |
| `recipe=2&launcher=<its version>` | from 0.20.0-beta2 on | all of them, each with what it needs: those it cannot get are shown, with why |

Each level comes with its `recipe_version` and with `needs`, the oldest version of the game it plays on. The author's launcher works that out from what the
level uses (`launcher/services/map_needs.h`) and sends it with the recipe (`?needs=`). An update never takes a level from who has an
older game: of each level the server offers the newest version that the launcher can play.

## Checking one

- **A server**: the sizes and limits above, that nothing is left over, the manifest's fields, and that the files beside it are the ones
  named, by size and SHA-256.
- **Who approves a level**: `is_clean` makes the level and its recipe again. When the two are the same, there is nothing of the disc's in it. It
  says nothing of the pictures and the music: whose they are is for a person to judge.
- `tools/tests/recipe_check.cpp` runs all of it on `.tbmap` files, with damaged recipes too, and `tools/tests/level_of_ours_check.cpp`
  looks for the disc's data in the levels made anew. With `--published <recipe>` it checks a level against the recipe that 0.19 made of it.
