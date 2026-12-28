    // Where the game compares the number of the battle's type, the type's card is asked instead (runtime/battle_types.cpp):
    // these read the number, and answer the one the code there looks for when the card has the trait (runtime/rec.h)
    // a mission: its people by name, no score, its own end, pause menu and counters
    {"ENG", 0x80063E74u, "mem_read16", "type_if_mission"},
    {"ENG", 0x80070BD0u, "mem_read16", "type_if_mission"},
    {"ENG", 0x80073A5Cu, "mem_read16", "type_if_mission"},
    {"ENG", 0x8007ABCCu, "mem_read16", "type_if_mission"},
    {"ENG", 0x800A313Cu, "mem_read16", "type_if_mission"},
    {"ENG", 0x800A5068u, "mem_read16", "type_if_mission"},
    {"ENG", 0x800A56F4u, "mem_read16", "type_if_mission"},
    {"ENG", 0x800A633Cu, "mem_read16", "type_if_mission"},
    {"ENG", 0x800AEF44u, "mem_read16", "type_if_mission"},
    {"ENG", 0x800AF018u, "mem_read16", "type_if_mission"},
    {"ENG", 0x800AF084u, "mem_read16", "type_if_mission"},
    {"GAME", 0x800F01C4u, "mem_read16", "type_if_mission"},
    {"GAME", 0x800F08E8u, "mem_read16", "type_if_mission"},
    {"GAME", 0x800F11BCu, "mem_read16", "type_if_mission"},
    {"GAME", 0x800F18CCu, "mem_read16", "type_if_mission"},
    // in place of the last member of a player's team that dies a ghost comes: when it does, its model and its effects, and
    // whom a player without a Buddy looks at
    {"ENG", 0x80062C6Cu, "mem_read16", "type_if_ghosts"},
    {"GAME", 0x800E2C18u, "mem_read16", "type_if_ghosts"},
    {"GAME", 0x800E3FD0u, "mem_read16", "type_if_ghosts"},
    {"GAME", 0x80103E5Cu, "mem_read16", "type_if_ghosts"},
    {"ENG", 0x800A01DCu, "mem_read16", "type_if_ghosts"},
    // the match is over once no player's team is left
    {"GAME", 0x800F0A08u, "mem_read16", "type_if_ends_without_players"},
    // a team's three counters on the screen; in the first of these places a mission has a layout of its own
    {"ENG", 0x800A61B0u, "mem_read16", "type_if_mission_or_counters"},
    {"ENG", 0x800A6390u, "mem_read16", "type_if_counters"},
    {"ENG", 0x800A6630u, "mem_read16", "type_if_counters"},
    // which team starts where is drawn
    {"ENG", 0x800710ACu, "mem_read16", "type_if_shuffled_teams"},
    // no weapons lie on the ground at the start
    {"ENG", 0x8007167Cu, "mem_read16", "type_if_bare_ground"},
    // a crate's power-up looks like a question mark
    {"ENG", 0x80093690u, "mem_read16", "type_if_hidden_powerups"},
    // rules can send units: how many are on their way, and the action itself
    {"ENG", 0x80071934u, "mem_read16", "type_if_sends_units"},
    {"GAME", 0x800E33C8u, "mem_read16", "type_if_sends_units"},
    // a team without Buddies stays in and gets new ones
    {"ENG", 0x80078E10u, "mem_read16", "type_if_never_beaten"},
    {"ENG", 0x800A6B64u, "mem_read16", "type_if_never_beaten"},
    // units to be captured: they are no target while they are carried, those of absent teams stay away, their marks on the map,
    // their type's numbers, the sensor that counts them, the zone that gives points for them
    {"ENG", 0x8005A71Cu, "mem_read16", "type_if_captives"},
    {"ENG", 0x8006F8C0u, "mem_read16", "type_if_captives"},
    {"ENG", 0x8008BC08u, "mem_read16", "type_if_captives"},
    {"ENG", 0x8008BD08u, "mem_read16", "type_if_captives"},
    {"ENG", 0x8008C34Cu, "mem_read16", "type_if_captives"},
    {"GAME", 0x800E30F8u, "mem_read16", "type_if_captives"},
    {"GAME", 0x800ED37Cu, "mem_read16", "type_if_captives"},
    {"GAME", 0x800EFA54u, "mem_read16", "type_if_captives"},
    // zones that a team holds: who beats a team takes its zones, their marks on the map and on the screen, their rules' pads
    {"ENG", 0x800616CCu, "mem_read16", "type_if_held_zones"},
    {"ENG", 0x8008C048u, "mem_read16", "type_if_held_zones"},
    {"ENG", 0x8008C468u, "mem_read16", "type_if_held_zones"},
    {"ENG", 0x800A5C28u, "mem_read16", "type_if_held_zones"},
    {"GAME", 0x800EE4ACu, "mem_read16", "type_if_held_zones"},
    // a blow stuns nobody, and a dizzy unit holds on less
    {"ENG", 0x80059E90u, "mem_read16", "type_if_no_stuns"},
    {"ENG", 0x80062604u, "mem_read16", "type_if_no_stuns"},
    // the Buddies a team starts with: three to play with the ball, two where there are captives, or else the level's own
    {"ENG", 0x8007085Cu, "mem_read16", "type_if_ball_or_captives"},
    // the ball: its places, model, sound and marks, and the computers' minds that play it. In the second of these places the code
    // goes on to look for captives with the same number
    {"ENG", 0x8006FE30u, "mem_read16", "type_if_ball"},
    {"ENG", 0x8008C2B8u, "mem_read16", "type_if_ball_or_captives"},
    {"ENG", 0x80070FACu, "mem_read16", "type_if_ball"},
    {"ENG", 0x800834F8u, "mem_read16", "type_if_ball"},
    {"ENG", 0x8008BA98u, "mem_read16", "type_if_ball"},
    {"ENG", 0x800A44ECu, "mem_read16", "type_if_ball"},
    {"ENG", 0x800A48B4u, "mem_read16", "type_if_ball"},
    {"ENG", 0x800A4C48u, "mem_read16", "type_if_ball"},
    {"GAME", 0x800EA85Cu, "mem_read16", "type_if_ball"},
    {"GAME", 0x800EAAD4u, "mem_read16", "type_if_ball"},
    {"GAME", 0x800EB65Cu, "mem_read16", "type_if_ball"},
    {"SYS", 0x8003F7A0u, "mem_read16", "type_if_ball"},
