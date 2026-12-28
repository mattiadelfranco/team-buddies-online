# Power-ups made of effects

A power-up of the game is a piece of its code, and a unit has one place for a power-up that lasts: a second one ends the
first. The port can also give a unit a **list of effects**, each with its own strength and time, up to 7 at once, beside
the game's own power-up (`game/battle/items/powerup_set.cpp`, `recomp/powerup.inc`).

They come with a weapon set ([TBWEAPONS_FORMAT.md](TBWEAPONS_FORMAT.md)): a `.tbweapons` file, or a custom level's own
`weapons.json`. The set of the battle counts, online too, with the same rules as its weapons. The story keeps its own.

## In `weapons.json`

`"powerups"`, beside `"weapons"`, `"shots"` and `"toys"`: the new ones by number, 23 to 255 (the disc's are 0 to 22). A
toy gives one with `"powerup"`. This set makes the game's shield toy (68) a shield for 10 seconds and 30% more speed for
20, and has a toy of its own that does the same:

```json
{
  "powerups": {
    "23": {"effects": [
      {"effect": "shield", "seconds": 10},
      {"effect": "speed", "percent": 30, "seconds": 20}
    ]}
  },
  "toys": {
    "68": {"powerup": 23},
    "180": {"powerup": 23, "like": 64, "name_en": "RUSH"}
  }
}
```

A toy with `"powerup"` that is not one of the game's power-ups (62 to 81, 83) needs `"like"`, one of those: it has its
picture, or one of its own (`"icon_png"`). It has no `"weapon"` and no `"icon"`. A level gives it with its
crates (`"crates"` of [TBMAP_FORMAT.md](TBMAP_FORMAT.md)) or its timed power-ups (`"powerups"` there, another thing with
the same name: when and where they fall).

An effect may have `"for": "team"`: every buddy of the team gets it, not only the one that takes the toy. The effects that
last take `"seconds"`, 1 to 1000; without it they last until the unit dies. A name or a number out of place refuses the
whole set, with a line in the log.

| Effect | Strength | What it does |
| --- | --- | --- |
| `speed` | `percent`, -90 to 200 | how much faster or slower the unit moves |
| `damage_taken` | `percent`, -100 to 400 | how much more or less each hit takes |
| `reload` | `percent`, -90 to 400 | how much longer or shorter the wait between shots and after a burst is |
| `life_per_second` | `points`, -1000 to 1000 | life that comes back each second; below 0 it hurts, but never kills |
| `shield`, `frenzy`, `fast_feet`, `super_vision`, `phreak`, `fishy`, `heavy_boots`, `jet_pack`, `rocket_boots` | none | what the game's own power-up of that name does (`fast_feet` is the double speed), without its sound |
| `heal`, `ammo`, `base_life` | `points`, from 1 | at once: life, ammunition, life of the team's base |
| `freeze`, `teleport` | none | at once: as the game's own |

Percentages of the same kind from different toys add up. The same toy taken again starts its effects again.
