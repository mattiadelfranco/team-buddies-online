# values/ - the numbers the battles are balanced with

The game reads them from `values/` beside the program (a release has them in `maker/`), in the place of the disc's.
Without one of these files the disc's numbers stay for that part.

- `weapons.txt`, `shots.txt`: the weapons and what they shoot.
- `vehicles.txt`, `units.txt`: the vehicles and turrets, the Buddies and animals.
- `toys.txt`, `powerups.txt`: what a crate can hold, and what a power-up does.
- `recipes.txt`: which toys the crates on a pad make.

Each file begins with what its numbers mean. To change one: edit it, save, start the game again. Every number has to be there, on a line
of its own; what follows a `#` is a remark. A file with something wrong ends the game with the line where it is.

`word_...` and `unknown_...` are numbers whose use nobody has found yet.

Online, all the players of a room need the same numbers; the remarks may differ.

`TB_WRITE_VALUES=folder` makes the game write the numbers it has now in that folder, without the names after the `#`.
