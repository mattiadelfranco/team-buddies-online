# values/ - the numbers and tables of the battles

The game reads them from `values/` beside the program (a release has them in `maker/`). All of them have to be there.

What the battles are balanced with, a record for each thing:

- `weapons.txt`, `shots.txt`: the weapons and what they shoot.
- `vehicles.txt`, `units.txt`: the vehicles and turrets, the Buddies and animals.
- `toys.txt`, `powerups.txt`: what a crate can hold, and what a power-up does.
- `recipes.txt`: which toys the crates on a pad make.
- `maps.txt`: the settings of each map.

How the computer's Buddies decide:

- `senses.txt`, `senses_of_time.txt`: what they ask themselves about the world, and what each answer is worth.
- `orders.txt`: what they can do about it.
- `minds.txt`: which sense leads to which order, for each type of unit on each map.

The rest:

- `battles.txt`: which battles each map has. `first_units.txt`: who each team begins with.
- `scenery.txt`: the types of scenery.
- `voices.txt`: how often and how long a Buddy speaks, whether or not there is a recording of it. `weapon_sounds.txt`: which sounds a weapon has.
- `numbers_*.txt`: numbers that belong to no thing, by subject.

Each file begins with what is in it. To change a number: edit it, save, start the game again. A line that begins with `#` is a remark. A file
with something wrong ends the game with the line where it is.

`word_...` and `unknown_...` are numbers whose use nobody has found yet.

Online, all the players of a room need the same numbers.
