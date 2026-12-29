    // weapons.inc - the rewrite, family OURS_WEAPONS: the routines of the weapon that someone holds that the port has its own
    // code for (game/battle/weapons/weapons_*.cpp). Part of k_entry_hooks (region_pal.inc).
#define WEAPON(address, mine) {"GAME", address, "if (ours_run(c, OURS_WEAPONS, " #address ", weapons::" #mine ")) return;"}
    // how a weapon begins and ends (weapons_life.cpp)
    WEAPON(0x80103084u, take_place),
    WEAPON(0x80105BE0u, take_place),
    WEAPON(0x8010319Cu, give_place_back),
    WEAPON(0x80105C00u, give_place_back),
    WEAPON(0x801046ECu, make_unused),
    WEAPON(0x8010474Cu, make),
    WEAPON(0x801047BCu, end),
    WEAPON(0x80105B84u, leave_battle),
    WEAPON(0x80105C20u, set_owner),
    WEAPON(0x80105BA4u, number),
    WEAPON(0x80105C78u, tell_kind),
    WEAPON(0x80105C48u, shot_speed),
    // what it is in the hands of its owner (weapons_hold.cpp)
    WEAPON(0x80104A7Cu, become),
    WEAPON(0x80105DE4u, find_barrels),
    WEAPON(0x80105C88u, find_barrels_of_boss),
    WEAPON(0x8010611Cu, find_palms),
    WEAPON(0x8010660Cu, safe_distance),
    WEAPON(0x8010663Cu, forget),
    WEAPON(0x80106690u, take_hold),
    WEAPON(0x80106928u, seconds_left),
    // where its shots come out, and what the boss's sucks in (weapons_aim.cpp)
    WEAPON(0x80106218u, place_muzzle),
    WEAPON(0x80106758u, pull_in),
    WEAPON(0x80106984u, show_sucked_in),
    WEAPON(0x80106B44u, show_ready),
    // its step (weapons_step.cpp)
    WEAPON(0x801030CCu, step_all),
    WEAPON(0x80105518u, step),
    // it shoots (weapons_fire.cpp)
    WEAPON(0x80104C8Cu, fire),
    WEAPON(0x80105A04u, may_fire),
#undef WEAPON
