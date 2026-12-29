# sounds/ - the sounds of the battles

The effects heard in battles: weapons, vehicles, crates, Buddies, explosions. They were made for this port by the project's owner; none is the
disc's. The game reads them from `sounds/` beside the program, or from `maker/` in a release, and plays them in place of the disc's.

- `effects.txt` has a line for each: its name, the disc's sounds it stands for, where it is heard, whether it repeats.
- To change some: `python3 tools/new_sounds.py put <folder with the new files, by the same names>`. They have to be WAV files of 44100 Hz.
- The files are plain, without distance, speed or repetitions: the game adds those (`game/audio/battle_voices.cpp`).
- How long a sound lasts is part of the rules of a battle. Online, all players need the same files: they count in the fingerprint of the
  game's data, and a change to one needs a new `PROTO`.
- Voices and music are still the disc's.
