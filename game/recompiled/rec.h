// rec.h - interface between the recompiled game code and the native runtime.
#pragma once
#include <cstdint>
#include <cstring>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

// What the recompiled code takes from the runtime. On Windows a library must say so (TB_MODULE: the game's code library,
// recomp/module/) and the program that it is loaded into must offer it (TB_ENGINE); elsewhere, and with both linked
// into one program, names are enough.
#if defined _WIN32 && defined TB_MODULE
#define REC_API __declspec(dllimport)
#elif defined _WIN32 && defined TB_ENGINE
#define REC_API __declspec(dllexport)
#else
#define REC_API
#endif

struct CPU {
    u32 r[32];
    u32 hi, lo;
    u32 pc;        // interpreter / diagnostics only
    u32 cop0[32];  // 12 = SR, 13 = CAUSE, 14 = EPC
    u32 escape;    // pending non-local return target (see recomp: "escapes"), 0 = none
};

REC_API extern CPU g_cpu;

// ------------------------------------------------------------------ timing
// g_cycles counts executed guest instructions; the scheduler converts to CPU cycles.
REC_API extern u64 g_cycles;
REC_API extern u64 g_next_event;
REC_API void rt_events(CPU* c);

#define CYCLES(n) (g_cycles += (n))
#define SAFEPOINT() do { if (g_cycles >= g_next_event) rt_events(c); } while (0)

// ------------------------------------------------------------------ memory
// Main RAM: 16 MB, eight times the PlayStation's 2 MB, for custom levels (maps/*.tbmap) bigger than the game's own.
// The game finds its size at start (bios.cpp: the SN startup's RAM size word) and gives what is above its 2 MB to its
// heap. 16 MB is the most the console's DMA can reach: its addresses, and the GPU's linked lists, are 24 bits.
constexpr u32 RAM_BYTES = 0x01000000, RAM_MASK = RAM_BYTES - 1;
// The top 2 MB are the port's: the game is told its RAM ends below them (bios.cpp), so its heap and stack never reach them.
constexpr u32 PORT_RAM = 0x80000000u + RAM_BYTES - 0x200000;
// The units of the teams, Buddies and ghosts, a place of 932 bytes each (unit_places.h): twelve teams of twelve, and one more
// for each team, whose ghost comes while the member it comes for still has its place
const u32 TEAM_UNITS = PORT_RAM + 0x100000, TEAM_UNIT_PLACES = 12 * (12 + 1);
// The units placed by a level (PLD block 6: farmers, legionnaires, yetis, mechs ...) live in a pool of 9 places
// (GAME 800E0F5C); custom levels may place more: 24 places of 904 bytes at PORT_RAM (recomp.cpp patches, all builds).
const u32 NPC_UNITS = PORT_RAM, NPC_PLACES = 24;
// BATTLE SELECT's map table with the custom levels' own battles (cdrom.cpp maps_table): 16 KB after the units
const u32 MAPS_TABLE = PORT_RAM + 0x10000, MAPS_TABLE_BYTES = 0x4000;
// LEVELS.BIN (every map's settings, the crate zones' among them) with a custom level's own crate zone rows (cdrom.cpp
// zones_levels): 64 KB after the map table
const u32 LEVELS_COPY = PORT_RAM + 0x20000, LEVELS_COPY_BYTES = 0x10000;
// the toys of the piles only a pad of 3 x 3 squares holds (big_pad.cpp): 13 words after LEVELS_COPY,
// then 3 words per team from + 0x40 on (big_pad_ai.cpp)
const u32 BIG_PAD_TOYS = PORT_RAM + 0x30000;
// a custom level's places for models, 290 in the game (model_places.cpp): 12 bytes each and three u16 of lists. As many
// things as a level may have (tbmap_level.cpp) and what else a battle draws. MAP_SECT_BIG, below, ends before them
const u32 MODEL_PLACES = PORT_RAM + 0x48000, MODEL_PLACE_COUNT = 2048 + 256;
REC_API void model_places();   // ENG 800ADA40: the game has just laid out its own
// and its places for what others may watch, 480 in the game: three tables of a word a place, and three u16 of lists
const u32 WATCHED_PLACES = PORT_RAM + 0x54000, WATCHED_COUNT = 2048 + 512;
REC_API void watched_places();        // ENG 80074BC4: the game has just laid out its own
REC_API u32 watched_table(u32 table);   // where one of the game's three tables is in this battle
REC_API void zones_levels(CPU* c);   // USA ENG 8006DDC8 (a0 the map's record, a1 LEVELS.BIN): a custom level's own crate zones
// a custom level's own crate zones drop as often as they are set to (crate_zones.cpp); on other levels these give back
// the last argument. zone: the game's record of it; stream: 0 the red crates, 1 the blue ones
void zones_own(bool own);                                     // this battle's level has them (zones_levels)
REC_API u32 zone_budget(u32 budget);                          // the most crates a stream drops
REC_API u32 zone_wait(u32 zone, u32 stream, u32 ticks);       // ticks to its next crate, 0 now
REC_API bool unit_pools_full(u32 type);   // ENG 8006D3C8: no place for one more placed unit of this type (it is left out, as when a pool is full)
bool placed_units_full(u32 type);   // the same, for one that a rule sends

// ------------------------------------------------------------------ the rewrite
// Families of the game's routines the port has code of its own for (game/recompiled/ours.cpp). A routine of ours stands behind
// an entry hook in its family's recomp/*.inc, "if (ours(OURS_CRATES) && crate_fall(c)) return;": it takes its
// arguments from the registers and RAM as the game's does and leaves the same RAM, in the same layout; the game's own
// runs while its family is off. Declare such a routine here, below, under its family's name: the game's code library
// is compiled with this header alone.
// A family that is finished and proven is on for everyone (OURS_FOR_ALL, below), and never off again. TB_OURS="tutorial"
// or "all" turns more of them on (test harness).
// tools/same_run.py GAME GAME DISC --env-b TB_OURS=tutorial is the proof that a family not yet on for everyone leaves
// the memory the game's own leaves; for a change to one that is on for everyone, the game built before it:
// tools/same_run.py BEFORE AFTER DISC. A game does not start with a word in TB_OURS that changes nothing (ours.cpp).
// tools/same_routines.py is the second, routine by routine on cases drawn at random: a family lists its routines and
// how to draw their cases in its *_test.cpp (routine_test.h).
// The game copies places and directions with two bytes nobody filled, so that what an earlier routine left on the stack
// ends up in its records, and ours leaves something else there. So every routine's place on the stack is zeros when it starts
// (recomp.cpp, clear_frame).
enum : u32 {
    OURS_RULES = 1 << 0, OURS_CRATES = 1 << 1, OURS_SHOTS = 1 << 2, OURS_WEAPONS = 1 << 3, OURS_VEHICLES = 1 << 4,
    OURS_UNITS = 1 << 5, OURS_TEAMS = 1 << 6, OURS_AI = 1 << 7, OURS_PHYSICS = 1 << 8, OURS_VIEW = 1 << 9,
    OURS_BATTLE = 1 << 10, OURS_TUTORIAL = 1 << 11, OURS_LISTS = 1 << 12, OURS_EFFECTS = 1 << 13, OURS_START = 1 << 14,
    OURS_TYPES = 1 << 15, OURS_TURN = 1 << 16, OURS_GROUND = 1 << 17, OURS_SCENERY = 1 << 18,
    OURS_BODIES = 1 << 19, OURS_MODELS = 1 << 20,
    OURS_SPECIES = 1 << 21, OURS_SOUNDS = 1 << 22
};
// The families that run as the port's own code for everyone. A family comes here when all its routines are written and
// whole battles and a snapshot carried on leave the same memory with it on as with it off (tools/same_run.py). OURS_TURN
// alone does not: it counts how long sounds last in steps of the battle, where the game asks the sound chip, so that online
// play can play steps again (battle_replay.h).
constexpr u32 OURS_FOR_ALL =
    OURS_SHOTS | OURS_UNITS | OURS_WEAPONS | OURS_CRATES | OURS_TEAMS | OURS_LISTS | OURS_BATTLE | OURS_AI |
    OURS_VIEW | OURS_RULES | OURS_EFFECTS | OURS_PHYSICS | OURS_VEHICLES | OURS_TYPES |
    OURS_TURN | OURS_SCENERY | OURS_BODIES | OURS_MODELS | OURS_SPECIES | OURS_GROUND | OURS_START | OURS_SOUNDS;
// The players' game (its program, TB_ENGINE, and its library of the game's code, TB_MODULE) has those families on from
// the moment it is compiled: of "if (ours(OURS_SHOTS)) { mine(c); return; }" and the game's own routine after it the
// compiler keeps the call of ours alone, so the routines of the game's that a family replaces are not in that game.
// A game built whole from the disc (build.sh, build_mac.sh, build.bat) keeps every one of them: TB_OURS_CHECK
// and the routine tests, which run the game's own beside ours, work there only (ours.cpp, ours_start).
#if defined TB_ENGINE || defined TB_MODULE
constexpr u32 OURS_WITHOUT_THE_GAMES_OWN = OURS_FOR_ALL;
#else
constexpr u32 OURS_WITHOUT_THE_GAMES_OWN = 0;
#endif
REC_API extern u32 g_ours;
static inline bool ours(u32 family) { return (OURS_WITHOUT_THE_GAMES_OWN & family) != 0 || (g_ours & family) != 0; }

// Another form of the hook: "if (ours_run(c, OURS_SHOTS, 0x8010A050u, mine)) return;". It runs `mine` in the place of the
// game's routine at that address when the family is on; `mine` gives back what the routine leaves in v0, or nothing.
// With it each call a battle makes can be compared with the game's own (ours_check.cpp, TB_OURS_CHECK).
REC_API void ours_run_checked(CPU* c, u32 family, u32 routine, u32 (*mine)(CPU*));
REC_API void ours_run_checked(CPU* c, u32 family, u32 routine, void (*mine)(CPU*));
template <class Result> static inline bool ours_run(CPU* c, u32 family, u32 routine, Result (*mine)(CPU*)) {
    if (!ours(family)) return false;
    ours_run_checked(c, family, routine, mine);
    return true;
}

// OURS_SHOTS (recomp/shots.inc, game/battle/weapons/shots_*.cpp): what flies out of a weapon
namespace shots {
REC_API u32 damage(CPU* c);
REC_API u32 burn_fuse(CPU* c);
REC_API u32 square_to_both(CPU* c);
REC_API void gain_speed(CPU* c);
REC_API void lose_speed(CPU* c);
REC_API void direction(CPU* c);
REC_API void follow_velocity(CPU* c);
REC_API void slow_by_drag(CPU* c);
REC_API void stop(CPU* c);
REC_API void angles_to_look_along(CPU* c);
REC_API void bend_path(CPU* c);
REC_API void send_off(CPU* c);
REC_API void add_push(CPU* c);
REC_API u32 take_place(CPU* c);
REC_API u32 make_and_launch(CPU* c);
REC_API void step_all(CPU* c);
REC_API void give_place_back(CPU* c);
REC_API u32 make(CPU* c);
REC_API u32 make_unused(CPU* c);
REC_API void end(CPU* c);
REC_API u32 tell_kind(CPU* c);
REC_API u32 tell_sort(CPU* c);
REC_API u32 is_no_blow(CPU* c);
REC_API u32 launch(CPU* c);
REC_API void forget(CPU* c);
REC_API void leave_battle(CPU* c);
REC_API void end_blow(CPU* c);
REC_API u32 make_blow(CPU* c);
REC_API void end_second_blow(CPU* c);
REC_API u32 make_second_blow(CPU* c);
REC_API void end_third_blow(CPU* c);
REC_API u32 make_third_blow(CPU* c);
REC_API void end_blast(CPU* c);
REC_API u32 make_blast(CPU* c);
REC_API void forget_striker(CPU* c);
REC_API u32 launch_blast(CPU* c);
REC_API void end_puddle(CPU* c);
REC_API u32 make_puddle(CPU* c);
REC_API u32 launch_puddle(CPU* c);
// shots_contact.cpp
REC_API u32 blow_damage(CPU* c);
REC_API void strike(CPU* c);
REC_API void first_place(CPU* c);
REC_API u32 step_blow(CPU* c);
REC_API void move_blow(CPU* c);
REC_API u32 sort_of_blow(CPU* c);
REC_API u32 blow_touches(CPU* c);
REC_API void spark(CPU* c);
REC_API u32 sort_of_second_blow(CPU* c);
REC_API u32 third_blow_touches(CPU* c);
REC_API u32 sort_of_third_blow(CPU* c);
REC_API u32 step_blast(CPU* c);
REC_API u32 blast_touches(CPU* c);
REC_API u32 step_puddle(CPU* c);
// shots_target.cpp
REC_API u32 choose_prey(CPU* c);
REC_API u32 best_in_list(CPU* c);
REC_API u32 best_in_sector(CPU* c);
REC_API u32 find_prey(CPU* c);
REC_API u32 player_as_prey(CPU* c);
REC_API void meet_ground(CPU* c);
// shots_flight.cpp, shots_step.cpp
REC_API void seek(CPU* c);
REC_API u32 stay_on_map(CPU* c);
REC_API void move(CPU* c);
REC_API void place_body(CPU* c);
REC_API void leave_fire(CPU* c);
REC_API u32 step(CPU* c);
// shots_fire.cpp, shots_ray.cpp, shots_contact.cpp
REC_API void leave_weapon(CPU* c);
REC_API void burst(CPU* c);
REC_API u32 step_ray(CPU* c);
REC_API void strike_at_once(CPU* c);
REC_API u32 shot_touches(CPU* c);
}

// crates: what the crates do (crates.h, recomp/crates.inc)
REC_API void crate_order_box(CPU* c);
REC_API void crate_zone_nearest(CPU* c);
REC_API void crate_count_loose(CPU* c);
REC_API void crate_pad_leave(CPU* c);
REC_API void crate_pad_fill(CPU* c);
REC_API void crate_size(CPU* c);
REC_API void crate_pad_of(CPU* c);
REC_API void crate_first_ahead(CPU* c);
REC_API void crate_square_middle(CPU* c);
REC_API void crate_on_square(CPU* c);
REC_API void crate_top(CPU* c);
REC_API void crate_blue_on_pad(CPU* c);
REC_API void crate_squares_taken(CPU* c);
REC_API void crate_zone_open(CPU* c);
REC_API void crate_toy(CPU* c);
REC_API void crate_toy_place(CPU* c);
REC_API void crate_begin(CPU* c);
REC_API void crate_end(CPU* c);
REC_API void crate_leave_all(CPU* c);
REC_API void crate_set_holder(CPU* c);
REC_API void crate_picked_up(CPU* c);
REC_API void crate_into_vehicle(CPU* c);
REC_API void crate_out_of_vehicle(CPU* c);
REC_API void crate_make_black(CPU* c);
REC_API void crate_zone_begin(CPU* c);
REC_API void crate_zone_drop(CPU* c);
REC_API void crate_zone_step(CPU* c);
REC_API void crate_put_on_pad(CPU* c);
REC_API void crate_join_neighbours(CPU* c);
REC_API void crate_join_two(CPU* c);
REC_API void crate_scatter_above(CPU* c);
REC_API void crate_pad_destroyed(CPU* c);
REC_API void crate_put_down(CPU* c);
REC_API void crate_open(CPU* c);
REC_API void crate_throw(CPU* c);
REC_API void crate_hit(CPU* c);
REC_API void crate_break_up(CPU* c);
REC_API void crate_follow_vehicle(CPU* c);
REC_API void crate_come_to_rest(CPU* c);
REC_API void crate_swing_down(CPU* c);
REC_API void crate_move(CPU* c);
REC_API void crate_stop_at(CPU* c);
REC_API void crate_list_begin(CPU* c);
REC_API void crate_sky_begin(CPU* c);
REC_API void crate_take_place(CPU* c);
REC_API void crate_give_back_place(CPU* c);
REC_API void crate_step_all(CPU* c);
REC_API void crate_remove_all(CPU* c);
REC_API void crate_step_sky(CPU* c);
REC_API void crate_nearest(CPU* c);
REC_API void crate_black_opened(CPU* c);
REC_API void crate_drop_pile(CPU* c);
REC_API void crate_records(CPU* c);
REC_API void crate_pads_begin(CPU* c);
REC_API void crate_pad_records(CPU* c);
REC_API void crate_record_begin(CPU* c);
REC_API void crate_kind(CPU* c);
REC_API void crate_sort(CPU* c);
REC_API void crate_thing_gone(CPU* c);
REC_API void crate_says_no(CPU* c);
REC_API void crate_pad_record_begin(CPU* c);
REC_API void crate_pad_end(CPU* c);
REC_API void crate_pad_follows_order(CPU* c);
REC_API void crate_pad_kind(CPU* c);
REC_API void crate_pad_sort(CPU* c);
REC_API void crate_pad_says_no(CPU* c);
REC_API void crate_zone_end(CPU* c);
REC_API void crate_zone_lost_one(CPU* c);
REC_API void crate_toys_begin(CPU* c);
REC_API void crate_any_toy(CPU* c);
REC_API void crate_make_blue(CPU* c);

// units: how a unit on foot moves (units.cpp, unit_*.cpp, recomp/units.inc)
REC_API u32 unit_carries(CPU* c);
REC_API u32 unit_top_speed(CPU* c);
REC_API void unit_footing_on_ground(CPU* c);
REC_API void unit_footing_in_air(CPU* c);
REC_API void unit_no_push(CPU* c);
REC_API u32 unit_jump(CPU* c);
REC_API u32 unit_warmth_kept(CPU* c);
REC_API u32 unit_type_push(CPU* c);
REC_API void unit_steer(CPU* c);
REC_API void unit_sidestep(CPU* c);
REC_API void unit_step(CPU* c);
REC_API u32 unit_pick_target(CPU* c);
REC_API u32 unit_best_target(CPU* c);
REC_API u32 unit_take_target(CPU* c);
REC_API u32 unit_face_target(CPU* c);
REC_API void unit_aim(CPU* c);
REC_API void unit_look_for_seat(CPU* c);
REC_API void unit_get_in(CPU* c);
REC_API void unit_get_out(CPU* c);
REC_API void unit_equip(CPU* c);
REC_API void unit_press_fire(CPU* c);
REC_API void unit_set_control(CPU* c);
REC_API u32 unit_find_clip(CPU* c);
REC_API u32 unit_find_gait(CPU* c);
REC_API void unit_choose_move(CPU* c);
REC_API void unit_animate(CPU* c);
REC_API void unit_ask_moves(CPU* c);
REC_API void unit_hands_overhead(CPU* c);
REC_API void unit_set_holder(CPU* c);
REC_API void unit_grab(CPU* c);
REC_API u32 unit_take_harm(CPU* c);
REC_API void unit_dizzy_step(CPU* c);
REC_API void unit_hold_step(CPU* c);
REC_API void unit_life_step(CPU* c);
REC_API void unit_throw(CPU* c);
REC_API void unit_thrown_step(CPU* c);
REC_API void unit_mark_thrown(CPU* c);
REC_API void unit_struck(CPU* c);
REC_API u32 unit_strike(CPU* c);
REC_API void unit_die(CPU* c);
REC_API void unit_hit(CPU* c);
REC_API void unit_let_go_when_dizzy(CPU* c);
REC_API void unit_stand_idle(CPU* c);
REC_API void unit_look_about(CPU* c);
REC_API void unit_look_while_waiting(CPU* c);
REC_API void unit_sound_steps(CPU* c);
REC_API void unit_feel_ground(CPU* c);
REC_API void unit_place_load(CPU* c);
REC_API u32 unit_is_at_square(CPU* c);
REC_API void unit_round(CPU* c);
REC_API u32 unit_begin(CPU* c);
REC_API void unit_find_bones(CPU* c);
REC_API void unit_dying_step(CPU* c);
REC_API void unit_turn(CPU* c);
REC_API void unit_swollen_step(CPU* c);
REC_API void unit_type_from_disc(CPU* c);
REC_API void unit_set_team(CPU* c);
REC_API void unit_end_as_walker(CPU* c);
REC_API void unit_pain_step(CPU* c);
REC_API u32 unit_is_on_foot(CPU* c);
REC_API u32 unit_give_order(CPU* c);
REC_API u32 unit_take_order(CPU* c);
REC_API void unit_forget_as_walker(CPU* c);
REC_API void unit_new_picture(CPU* c);
REC_API void unit_idle_move(CPU* c);
REC_API u32 unit_hidden_from(CPU* c);
REC_API u32 unit_say(CPU* c);
REC_API void unit_tunnel_ahead(CPU* c);
REC_API void unit_nearest_stop(CPU* c);
REC_API void unit_next_stop(CPU* c);
REC_API void unit_come_back(CPU* c);
REC_API u32 unit_make_bare(CPU* c);
REC_API void unit_end(CPU* c);
REC_API u32 unit_kind(CPU* c);
REC_API u32 unit_sort(CPU* c);
REC_API void unit_leave(CPU* c);
REC_API void unit_forget(CPU* c);
REC_API void unit_end_common(CPU* c);
REC_API u32 unit_lift_crate(CPU* c);
REC_API u32 unit_put_down(CPU* c);
REC_API void unit_place_to_put_down(CPU* c);   // unit_carry.cpp
REC_API u32 unit_open_crate(CPU* c);
REC_API u32 unit_strike_in_turn(CPU* c);
REC_API void unit_hold_up(CPU* c);
REC_API u32 unit_hop(CPU* c);
REC_API void unit_begin_robbery(CPU* c);
REC_API void unit_rob(CPU* c);
REC_API void unit_robbery_step(CPU* c);
REC_API void unit_taunt(CPU* c);
REC_API void unit_boast(CPU* c);
REC_API void unit_boast_of_death(CPU* c);
REC_API u32 unit_take_powerup(CPU* c);
REC_API void unit_begin_powerup(CPU* c);
REC_API void unit_end_powerup(CPU* c);
REC_API u32 unit_arrive(CPU* c);
REC_API void unit_show_outcome(CPU* c);
REC_API void unit_burst(CPU* c);
REC_API void unit_fall_step(CPU* c);
REC_API void unit_pull(CPU* c);
REC_API void unit_any_stop(CPU* c);
REC_API u32 units_colour_tables(CPU* c);
REC_API void units_round(CPU* c);
REC_API void units_make_all(CPU* c);
REC_API u32 units_begin_lists(CPU* c);
REC_API void units_set_edges(CPU* c);
REC_API u32 units_place_for_buddy(CPU* c);
REC_API u32 units_place_for_animal(CPU* c);
REC_API u32 units_place_for_placed(CPU* c);
REC_API void units_buddy_is_gone(CPU* c);
REC_API void units_animal_is_gone(CPU* c);
REC_API void units_placed_is_gone(CPU* c);
REC_API void units_return_is_over(CPU* c);
REC_API u32 units_place_for_return(CPU* c);
REC_API u32 units_first(CPU* c);
REC_API u32 units_first_animal(CPU* c);
REC_API u32 units_first_placed(CPU* c);
REC_API u32 units_next(CPU* c);
REC_API u32 units_next_animal(CPU* c);
REC_API u32 units_next_placed(CPU* c);
REC_API u32 units_nearest_buddy(CPU* c);
REC_API void unit_types_make(CPU* c);
REC_API void unit_types_choose_models(CPU* c);
REC_API void unit_type_measure(CPU* c);

// A place for each family that has no routine yet, so that two families never add theirs at the same line: put the
// declarations under your family's two lines and keep the blank line after them.

// OURS_AI: how the computer's Buddies think and what they are told to do (recomp/ai.inc, game/battle/ai/ai_*.cpp)
// its routines:
REC_API u32 ai_sense_vote(CPU* c);
REC_API u32 ai_sense_most(CPU* c);
REC_API void ai_senses_ready(CPU* c);
REC_API u32 ai_mind_construct_fresh(CPU* c);
REC_API void ai_mind_start(CPU* c);
REC_API void ai_mind_think(CPU* c);
REC_API u32 ai_mind_choose(CPU* c);
REC_API void ai_mind_enter_state(CPU* c);
REC_API void ai_mind_give_order(CPU* c);
REC_API void ai_mind_give_order_about(CPU* c);
REC_API void ai_mind_drop_order(CPU* c);
REC_API u32 ai_mind_construct(CPU* c);
REC_API void ai_mind_destroy(CPU* c);
REC_API void ai_mind_attach(CPU* c);
REC_API void ai_mind_forget_all(CPU* c);
REC_API void ai_mind_forget_thing(CPU* c);
REC_API void ai_mind_release_pad(CPU* c);
REC_API u32 ai_mind_reach(CPU* c);
REC_API u32 ai_mind_blast_radius(CPU* c);
REC_API u32 ai_mind_path_next(CPU* c);
REC_API u32 ai_mind_path_take(CPU* c);
REC_API u32 ai_mind_path_add(CPU* c);
REC_API void ai_mind_path_clear(CPU* c);
REC_API u32 ai_mind_path_goes_through(CPU* c);
REC_API u32 ai_mind_pain_now(CPU* c);
REC_API void ai_mind_feel_pain(CPU* c);
REC_API void ai_mind_set_point(CPU* c);
REC_API u32 ai_mind_weapon_word_184(CPU* c);
enum : u32 { // the things a mind watches, by where their link is in its record (mind, game_records.h)
    AI_WATCH_FRIEND = 200, AI_WATCH_CRATE = 204, AI_WATCH_ENEMY = 208, AI_WATCH_ITEM = 220, AI_WATCH_ATTACKER = 224,
    AI_WATCH_VEHICLE = 228, AI_WATCH_OTHER_CRATE = 232, AI_WATCH_THING_244 = 244, AI_WATCH_THING_248 = 248
};
REC_API void ai_mind_watch(CPU* c, u32 link);
template <u32 link> static inline void ai_mind_watch(CPU* c) { ai_mind_watch(c, link); }
REC_API u32 ai_goals_make_list(CPU* c);
REC_API u32 ai_goals_take_battle_memory(CPU* c);
REC_API void ai_goals_clear_list(CPU* c);
REC_API u32 ai_goal_take_memory(CPU* c);
REC_API void ai_goal_begin(CPU* c);
REC_API u32 ai_goal_construct(CPU* c);
REC_API u32 ai_goal_construct_and_begin(CPU* c);
REC_API void ai_goal_destroy(CPU* c);
REC_API u32 ai_goal_says_no(CPU* c);
REC_API u32 ai_goal_says_yes(CPU* c);
REC_API u32 ai_goal_begin_to_act(CPU* c);
REC_API u32 ai_goal_root_begin_to_act(CPU* c);
REC_API u32 ai_goal_start(CPU* c);
REC_API u32 ai_goal_step(CPU* c);
REC_API u32 ai_goal_make_parts(CPU* c);
REC_API u32 ai_goal_get_free(CPU* c);
REC_API u32 ai_goal_to_start(CPU* c);
REC_API u32 ai_goal_acting(CPU* c);
REC_API u32 ai_goal_finish(CPU* c);
REC_API u32 ai_goal_note_the_time(CPU* c);
REC_API u32 ai_goal_make_about(CPU* c);
REC_API u32 ai_goal_make_on_the_way(CPU* c);
REC_API u32 ai_goal_make(CPU* c);
REC_API void ai_walk_ahead(CPU* c);
REC_API u32 ai_faces_thing(CPU* c);
REC_API u32 ai_faces_place(CPU* c);
REC_API void ai_walk_to(CPU* c);
REC_API void ai_walk_to_pad_square(CPU* c);
REC_API void ai_walk_along(CPU* c);
REC_API void ai_facing_of(CPU* c);
REC_API u32 ai_stand_beside(CPU* c);
REC_API u32 ai_nearest_thing(CPU* c);
REC_API u32 ai_first_in_line(CPU* c);
REC_API u32 ai_thing_at(CPU* c);
REC_API void ai_pad_square_middle(CPU* c);
REC_API u32 ai_places_within(CPU* c);
REC_API u32 ai_unit_within(CPU* c);
REC_API u32 ai_next_step_within(CPU* c);
REC_API void ai_step_away_from(CPU* c);
REC_API u32 ai_time_to_place(CPU* c);
REC_API u32 ai_time_to_next_step(CPU* c);
REC_API u32 ai_share_aside(CPU* c);
REC_API u32 ai_share_ahead(CPU* c);
REC_API u32 ai_would_touch_body(CPU* c);
REC_API void ai_choose_firing(CPU* c);
REC_API void ai_press_to_fire(CPU* c);
REC_API u32 ai_hits_from(CPU* c);
REC_API u32 ai_can_hit(CPU* c);
REC_API u32 ai_route_join_round(CPU* c);
REC_API u32 ai_route_join_along(CPU* c);
REC_API u32 ai_route_step_round(CPU* c);
REC_API u32 ai_route_follow(CPU* c);
REC_API u32 ai_route_shorter_way(CPU* c);
REC_API u32 ai_route_place_of_point(CPU* c);
REC_API u32 ai_route_next_of_round(CPU* c);
REC_API u32 ai_way_find(CPU* c);
REC_API u32 ai_way_order_beside(CPU* c);
REC_API u32 ai_way_order_along(CPU* c);
REC_API u32 ai_way_go_straight(CPU* c);
REC_API u32 ai_way_free_side(CPU* c);
REC_API u32 ai_way_two_sides(CPU* c);
REC_API u32 ai_go_make(CPU* c);
REC_API u32 ai_go_make_to_place(CPU* c);
REC_API u32 ai_go_begin_to_act(CPU* c);
REC_API u32 ai_go_act(CPU* c);
REC_API u32 ai_go_is_done(CPU* c);
REC_API u32 ai_go_is_possible(CPU* c);
REC_API u32 ai_go_finish(CPU* c);
REC_API void ai_go_destroy(CPU* c);
REC_API void ai_carry_begin(CPU* c);
REC_API u32 ai_carry_begin_to_act(CPU* c);
REC_API u32 ai_carry_act(CPU* c);
REC_API u32 ai_carry_is_done(CPU* c);
REC_API u32 ai_carry_is_possible(CPU* c);
REC_API u32 ai_carry_is_stuck(CPU* c);
REC_API u32 ai_carry_get_free(CPU* c);
REC_API u32 ai_build_act(CPU* c);
REC_API u32 ai_crate_act(CPU* c);
REC_API u32 ai_crate_is_possible(CPU* c);
REC_API void ai_step_begin(CPU* c);
REC_API u32 ai_step_make_to_place(CPU* c);
REC_API u32 ai_step_begin_to_act(CPU* c);
REC_API u32 ai_step_act(CPU* c);
REC_API u32 ai_step_is_done(CPU* c);
REC_API u32 ai_step_is_possible(CPU* c);
REC_API u32 ai_step_is_stuck(CPU* c);
REC_API void ai_turn_begin(CPU* c);
REC_API u32 ai_turn_act(CPU* c);
REC_API u32 ai_turn_is_done(CPU* c);
REC_API u32 ai_turn_is_possible(CPU* c);
REC_API u32 ai_turn_is_stuck(CPU* c);
REC_API u32 ai_turn_get_free(CPU* c);
REC_API void ai_take_over_begin(CPU* c);
REC_API u32 ai_take_over_is_possible(CPU* c);
REC_API u32 ai_take_over_act(CPU* c);
REC_API void ai_skill_begin(CPU* c);
REC_API u32 ai_skill_begin_to_act(CPU* c);
REC_API u32 ai_skill_is_possible(CPU* c);
REC_API u32 ai_skill_is_done(CPU* c);
REC_API u32 ai_skill_act(CPU* c);
REC_API void ai_fight_begin(CPU* c);
REC_API u32 ai_fight_act(CPU* c);
REC_API u32 ai_fight_is_done(CPU* c);
REC_API u32 ai_fight_is_possible(CPU* c);
REC_API u32 ai_fight_is_stuck(CPU* c);
REC_API u32 ai_fight_get_free(CPU* c);
REC_API u32 ai_state_act(CPU* c);
REC_API u32 ai_say_act(CPU* c);
REC_API u32 ai_goal_act_nothing(CPU* c);
REC_API u32 ai_free_member_act(CPU* c);
REC_API u32 ai_order_friend_act(CPU* c);
REC_API u32 ai_order_team_act(CPU* c);
REC_API u32 ai_keep_attitude_act(CPU* c);
REC_API u32 ai_drop_attitude_act(CPU* c);
REC_API void ai_vehicle_begin(CPU* c);
REC_API u32 ai_vehicle_make_to_place(CPU* c);
REC_API void ai_vehicle_destroy(CPU* c);
REC_API u32 ai_vehicle_begin_to_act(CPU* c);
REC_API u32 ai_vehicle_act(CPU* c);
REC_API u32 ai_vehicle_is_done(CPU* c);
REC_API u32 ai_vehicle_is_possible(CPU* c);
REC_API u32 ai_vehicle_is_stuck(CPU* c);
REC_API u32 ai_vehicle_get_free(CPU* c);
REC_API u32 ai_vehicle_finish(CPU* c);
REC_API void ai_vehicle_turn_begin(CPU* c);
REC_API u32 ai_vehicle_turn_act(CPU* c);
REC_API u32 ai_vehicle_turn_is_done(CPU* c);
REC_API u32 ai_vehicle_turn_is_possible(CPU* c);
REC_API void ai_fly_begin(CPU* c);
REC_API u32 ai_fly_make_to_place(CPU* c);
REC_API u32 ai_fly_act(CPU* c);
REC_API u32 ai_fly_to_step_act(CPU* c);
REC_API u32 ai_fly_to_thing(CPU* c);
REC_API u32 ai_fly_turn_to_angle(CPU* c);
REC_API u32 ai_fly_is_done(CPU* c);
REC_API u32 ai_fly_is_possible(CPU* c);
REC_API u32 ai_sign_act(CPU* c);
REC_API u32 ai_look_act(CPU* c);
REC_API u32 ai_tell_friend_act(CPU* c);
REC_API u32 ai_others_take_enemy_act(CPU* c);
REC_API u32 ai_others_take_crate_act(CPU* c);
REC_API u32 ai_others_take_item_act(CPU* c);
REC_API u32 ai_others_take_vehicle_act(CPU* c);
REC_API u32 ai_others_take_163_act(CPU* c);
REC_API u32 ai_others_take_thing_248_act(CPU* c);
REC_API void ai_forget_states(CPU* c);
REC_API void ai_load_states(CPU* c);
REC_API void ai_load_senses(CPU* c);
REC_API u32 ai_load_senses_of_time(CPU* c);
REC_API void ai_set_question(CPU* c);
REC_API void ai_load_orders(CPU* c);
REC_API u32 ai_nearest_of_all(CPU* c);
REC_API u32 ai_nearest_of_teams(CPU* c);
REC_API u32 ai_nearest_of_row(CPU* c);
REC_API u32 ai_nearest_treasured(CPU* c);
REC_API u32 ai_empty_square(CPU* c);
REC_API void ai_choose_square(CPU* c);
REC_API void ai_build_next_item(CPU* c);
REC_API u32 ai_find_friend_act(CPU* c);
REC_API u32 ai_find_friend_is_possible(CPU* c);
REC_API u32 ai_find_enemy_act(CPU* c);
REC_API u32 ai_find_enemy_is_possible(CPU* c);
REC_API u32 ai_find_item_is_possible(CPU* c);
REC_API u32 ai_find_item_act(CPU* c);
REC_API u32 ai_find_thing_is_possible(CPU* c);
REC_API u32 ai_find_thing_act(CPU* c);
REC_API u32 ai_enemy_as_friend_act(CPU* c);
REC_API u32 ai_enemy_as_friend_is_possible(CPU* c);
REC_API u32 ai_enemy_as_item_act(CPU* c);
REC_API u32 ai_enemy_as_item_is_possible(CPU* c);
REC_API u32 ai_enemy_as_crate_act(CPU* c);
REC_API u32 ai_enemy_as_crate_is_possible(CPU* c);
REC_API u32 ai_enemy_as_vehicle_act(CPU* c);
REC_API u32 ai_enemy_as_vehicle_is_possible(CPU* c);
REC_API u32 ai_find_what_it_looks_at_act(CPU* c);
REC_API u32 ai_find_vehicle_is_possible(CPU* c);
REC_API u32 ai_find_vehicle_act(CPU* c);
REC_API u32 ai_place_is_possible(CPU* c);
REC_API u32 ai_place_act(CPU* c);
REC_API void ai_play_begin(CPU* c);
REC_API u32 ai_play_act(CPU* c);
REC_API u32 ai_play_is_possible(CPU* c);
REC_API u32 ai_play_is_done(CPU* c);
REC_API u32 ai_gait_act(CPU* c);
REC_API u32 ai_flags_act(CPU* c);
REC_API u32 ai_flags_is_possible(CPU* c);
REC_API u32 ai_mark_act(CPU* c);
REC_API void ai_make_whole(CPU* c);
REC_API void ai_plane_begin(CPU* c);
REC_API u32 ai_plane_begin_to_act(CPU* c);
REC_API u32 ai_plane_act(CPU* c);
REC_API u32 ai_plane_is_possible(CPU* c);
REC_API u32 ai_plane_is_done(CPU* c);

// OURS_WEAPONS: the weapon in a unit's hands, from picking it up to the shot leaving it
// (recomp/weapons.inc, game/battle/weapons/weapons_*.cpp)
namespace weapons {
REC_API u32 tell_kind(CPU* c);
REC_API u32 take_place(CPU* c);
REC_API void give_place_back(CPU* c);
REC_API u32 make_unused(CPU* c);
REC_API u32 make(CPU* c);
REC_API void end(CPU* c);
REC_API void leave_battle(CPU* c);
REC_API void set_owner(CPU* c);
REC_API u32 number(CPU* c);
REC_API u32 shot_speed(CPU* c);
REC_API u32 become(CPU* c);
REC_API void find_barrels(CPU* c);
REC_API void find_barrels_of_boss(CPU* c);
REC_API void find_palms(CPU* c);
REC_API u32 safe_distance(CPU* c);
REC_API void forget(CPU* c);
REC_API void take_hold(CPU* c);
REC_API u32 seconds_left(CPU* c);
REC_API void place_muzzle(CPU* c);
REC_API void pull_in(CPU* c);
REC_API void show_sucked_in(CPU* c);
REC_API void show_ready(CPU* c);
REC_API void step_all(CPU* c);
REC_API u32 step(CPU* c);
REC_API u32 fire(CPU* c);
REC_API u32 may_fire(CPU* c);
}

// OURS_VEHICLES (recomp/vehicles_ours.inc, game/battle/vehicles/vehicles_*.cpp): what a vehicle or a turret does, driven or empty
namespace vehicles_ours {
// vehicles_life.cpp
REC_API u32 create(CPU* c);
REC_API u32 take_place(CPU* c);
REC_API u32 make(CPU* c);
REC_API void give_place_back(CPU* c);
REC_API void end(CPU* c);
REC_API void leave_battle(CPU* c);
REC_API void forget(CPU* c);
REC_API void step_all(CPU* c);
REC_API u32 nearest(CPU* c);
REC_API u32 nearest_of_species(CPU* c);
REC_API u32 is_there_one(CPU* c);
REC_API u32 which_seat(CPU* c);
REC_API u32 which_crate(CPU* c);
REC_API u32 taken_seats(CPU* c);
REC_API u32 empty_seats(CPU* c);
REC_API u32 hidden_from(CPU* c);
REC_API u32 friction(CPU* c);
REC_API u32 tell_kind(CPU* c);
REC_API u32 tell_sort(CPU* c);
REC_API void does_nothing(CPU* c);
// vehicles_seats.cpp
REC_API void seat_taken(CPU* c);
REC_API void seat_left(CPU* c);
REC_API void place_seats(CPU* c);
REC_API void place_riders(CPU* c);
REC_API u32 half_round(CPU* c);
REC_API u32 can_look(CPU* c);
REC_API u32 pick_up(CPU* c);
REC_API void drop_crates(CPU* c);
// vehicles_guns.cpp
REC_API void step_gun(CPU* c);
REC_API void begin_to_shoot(CPU* c);
REC_API void stop_shooting(CPU* c);
REC_API void step_weapons(CPU* c);
REC_API void step_sounds(CPU* c);
REC_API void sound_of_turning(CPU* c);
// vehicles_step.cpp
REC_API u32 step(CPU* c);
REC_API void blow_up(CPU* c);
REC_API void set_length_to_one(CPU* c);
REC_API void smoke(CPU* c);
REC_API void is_hit(CPU* c);
REC_API void sound_of_engine(CPU* c);
// vehicles_turret.cpp
REC_API u32 make_turret(CPU* c);
REC_API void end_turret(CPU* c);
REC_API void turret_forgets(CPU* c);
REC_API void turret_is_hit(CPU* c);
REC_API u32 nearest_enemy(CPU* c);
REC_API u32 step_turret(CPU* c);
REC_API void steer_turret(CPU* c);
// vehicles_wheels.cpp
REC_API void before_steps(CPU* c);
REC_API u32 make_moving(CPU* c);
REC_API void end_moving(CPU* c);
REC_API u32 step_moving(CPU* c);
REC_API void turn_gun(CPU* c);
REC_API void move_wheels(CPU* c);
REC_API void stay_on_ground(CPU* c);
// vehicles_frame.cpp
REC_API void find_turn(CPU* c);
REC_API void find_axes(CPU* c);
REC_API void find_axes_of_walker(CPU* c);
REC_API void fall_asleep(CPU* c);
REC_API void stay_on_map(CPU* c);
REC_API void angles_of_turn(CPU* c);
REC_API void trail_of_wheels(CPU* c);
REC_API void middle_of_front(CPU* c);
REC_API void count_steep_wheels(CPU* c);
REC_API void kick_back(CPU* c);
REC_API void push_all(CPU* c);
REC_API void untangle(CPU* c);
// vehicles_touch.cpp
REC_API void stay_off_things(CPU* c);
// vehicles_drive.cpp
REC_API u32 make_four_wheels(CPU* c);
REC_API void end_four_wheels(CPU* c);
REC_API void steer_four_wheels(CPU* c);
REC_API void turn_radius_of_wheels(CPU* c);
REC_API u32 make_two_wheels(CPU* c);
REC_API void end_two_wheels(CPU* c);
REC_API void steer_two_wheels(CPU* c);
REC_API void find_axes_of_two_wheels(CPU* c);
REC_API u32 make_tracked(CPU* c);
REC_API void end_tracked(CPU* c);
REC_API void steer_tracks(CPU* c);
REC_API void turn_radius_of_tracks(CPU* c);
REC_API void sound_of_tracks(CPU* c);
// vehicles_hover.cpp
REC_API u32 make_hover(CPU* c);
REC_API void end_hover(CPU* c);
REC_API void steer_hover(CPU* c);
REC_API void stop_turning(CPU* c);
REC_API u32 make_saucer(CPU* c);
REC_API void end_saucer(CPU* c);
REC_API void steer_saucer(CPU* c);
REC_API void float_over_ground(CPU* c);
// vehicles_walker.cpp
REC_API u32 make_walker(CPU* c);
REC_API void end_walker(CPU* c);
REC_API void steer_walker(CPU* c);
REC_API void walker_stays_on_ground(CPU* c);
REC_API void move_legs(CPU* c);
REC_API void begin_move(CPU* c);
REC_API void step_moves(CPU* c);
REC_API void step_kick(CPU* c);
// vehicles_flight.cpp
REC_API u32 make_aeroplane(CPU* c);
REC_API void end_aeroplane(CPU* c);
REC_API void steer_aeroplane(CPU* c);
REC_API void fly_aeroplane(CPU* c);
REC_API void move_parts_of_aeroplane(CPU* c);
REC_API void come_back(CPU* c);
REC_API u32 make_helicopter(CPU* c);
REC_API void end_helicopter(CPU* c);
REC_API void steer_helicopter(CPU* c);
REC_API void fly_helicopter(CPU* c);
REC_API void move_parts_of_helicopter(CPU* c);
REC_API void come_back_slowly(CPU* c);
REC_API void stop_turning_in_air(CPU* c);
REC_API void look_for_edge(CPU* c);
REC_API void turn_radius_in_air(CPU* c);
REC_API u32 speed_to_lean(CPU* c);
// vehicles_boss.cpp
REC_API u32 make_boss(CPU* c);
REC_API void end_boss(CPU* c);
REC_API u32 crew_gets_in(CPU* c);
REC_API void throw_crew_out(CPU* c);
REC_API void fling_crew(CPU* c);
REC_API u32 step_boss(CPU* c);
REC_API void move_legs_of_boss(CPU* c);
REC_API void begin_move_of_boss(CPU* c);
REC_API void step_legs_of_boss(CPU* c);
REC_API void boss_forgets(CPU* c);
REC_API void leap(CPU* c);
REC_API void leap_at_unit(CPU* c);
REC_API void step_leap(CPU* c);
REC_API void mend(CPU* c);
REC_API void throw_caught(CPU* c);
REC_API void announce(CPU* c);
REC_API u32 who_tells(CPU* c);
REC_API void tell_of_boss(CPU* c);
}

// OURS_TEAMS: a team's members, score and what the screen says of them
// its routines (team_*.cpp, recomp/teams.inc):
REC_API void team_place_level_units(CPU* c);
REC_API void team_begin_battle(CPU* c);
REC_API void team_add_first_unit(CPU* c);
REC_API void team_take_pads(CPU* c);
REC_API void team_all_against_all(CPU* c);
REC_API void team_carry_out_order(CPU* c);
REC_API void team_begin(CPU* c);
REC_API void team_take_pad(CPU* c);
REC_API void team_set_pad(CPU* c);
REC_API void team_add_points(CPU* c);
REC_API u32 team_first();                             // -> the record of the first team (team_table.h)
REC_API u32 team_colour_in_game(u32 place);           // (where a colour is, or would be, in the game's table) -> it (shared/team_colours.h)
REC_API u32 team_make(CPU* c);
REC_API void team_make_all(CPU* c);
REC_API void team_give_unit(CPU* c);
REC_API u32 team_add_member(CPU* c);
REC_API u32 team_remove_member(CPU* c);
REC_API u32 team_add_enemy(CPU* c);
REC_API u32 team_remove_enemy(CPU* c);
REC_API u32 team_add_ally(CPU* c);
REC_API u32 team_first_member(CPU* c);
REC_API u32 team_next_member(CPU* c);
REC_API u32 team_member_place(CPU* c);
REC_API u32 team_unit_is_enemy(CPU* c);
REC_API u32 team_vehicle_is_enemy(CPU* c);
REC_API u32 team_base_is_enemy(CPU* c);
REC_API u32 team_unit_is_ally(CPU* c);
REC_API u32 team_vehicle_is_ally(CPU* c);
REC_API u32 team_base_is_ally(CPU* c);
REC_API u32 team_has_unit(CPU* c);
REC_API u32 team_has_vehicle(CPU* c);
REC_API u32 team_has_base(CPU* c);
REC_API void team_set_free_build(CPU* c);
REC_API u32 team_member_of_computer(CPU* c);
REC_API u32 team_member_of_player(CPU* c);
REC_API u32 team_member_in_view(CPU* c);
REC_API u32 team_member_bound_for(CPU* c);
REC_API void team_fill(CPU* c);
REC_API u32 team_first_of_its_group(CPU* c);
REC_API void team_count_death(CPU* c);
REC_API void team_count_wreck(CPU* c);
REC_API void team_count_up(CPU* c);
REC_API void team_count_order(CPU* c);
REC_API void team_give_awards(CPU* c);
REC_API void team_counts_begin(CPU* c);
REC_API void team_views_leave(CPU* c);
REC_API void team_views_step(CPU* c);
REC_API u32 team_in_the_lead(CPU* c);
REC_API void team_look_at_bonus_goals(CPU* c);
REC_API void team_gather_units(CPU* c);
REC_API void team_end_battle(CPU* c);
REC_API void team_show_winners(CPU* c);
REC_API void team_show_lost(CPU* c);
REC_API void team_play_end_music(CPU* c);
REC_API void team_see_the_winner(CPU* c);
REC_API void team_keep_progress(CPU* c);
REC_API void team_open(CPU* c);
REC_API void team_keep_result(CPU* c);
REC_API u32 team_no_player_left(CPU* c);

// OURS_START: how a battle begins, without the game's menus (battle_start.cpp), and the loop that plays it until it is left
// (match_turn.cpp); recomp/battle_start.inc
REC_API bool battle_start(CPU* c);
REC_API bool match_play(CPU* c);

// OURS_BATTLE: what a battle holds is made ready, and the round of it all once a step
// its routines (battle_steps.cpp, recomp/battle_steps.inc):
REC_API void battle_make_ready(CPU* c);
REC_API void battle_step(CPU* c);
REC_API void battle_shuffle(CPU* c);
REC_API void battle_chatter(CPU* c);
REC_API void battle_last_meeting(CPU* c);
REC_API u32 battle_toy_out(CPU* c);         // battle_toy_out.cpp, and the next
REC_API void battle_hidden_toys_out(CPU* c);
REC_API u32 battle_load(CPU* c);            // battle_load.cpp, and the next
REC_API void battle_people(CPU* c);
namespace battle_files {
REC_API void read_pictures(CPU* c);          // battle_pictures.cpp
REC_API void read_models(CPU* c);            // battle_models.cpp
}
REC_API void message_begin(CPU* c);          // battle_steps.cpp, and the next
REC_API void message_step(CPU* c);
REC_API void battle_place_vehicles(CPU* c);  // placed_tank.cpp
REC_API void view_big_word(CPU* c);          // big_word.cpp
REC_API void battle_ball_step(CPU* c);       // battle_ball.cpp, and the next
REC_API void battle_ball_in_goal(CPU* c);

REC_API void words_make_ready(CPU* c);       // battle_load.cpp
REC_API void level_lay_out(CPU* c);          // level_layout.cpp, and the next four
REC_API void crate_zone_rows_read(CPU* c);
REC_API void level_hidden_toys_read(CPU* c);
REC_API void level_places_choose(CPU* c);
REC_API void level_backdrop_begin(CPU* c);

namespace items {                            // battle_items.cpp
REC_API void prepare(CPU* c);
REC_API u32 lay_out_list(CPU* c);
REC_API void lay_down_the_levels(CPU* c);
REC_API u32 put(CPU* c);
REC_API void end(CPU* c);
REC_API void hit(CPU* c);
REC_API u32 tell_kind(CPU* c);
REC_API u32 tell_sort(CPU* c);
REC_API u32 tell_warmth_kept(CPU* c);
REC_API void step_all(CPU* c);
REC_API u32 nearest_between(CPU* c);
REC_API u32 nearest_of_sorts(CPU* c);
}

// OURS_PHYSICS: what moves and hits what, and how it bounces
// its routines (recomp/physics.inc, game/battle/physics/physics_*.cpp):
namespace physics {
REC_API u32 body_begin(CPU* c);
REC_API void direction(CPU* c);
REC_API u32 body_holds(CPU* c);
REC_API void body_move(CPU* c);
REC_API void body_set_offset(CPU* c);
REC_API u32 body_edge_at(CPU* c);
REC_API u32 body_has_shape(CPU* c);
REC_API void body_set_box(CPU* c);
REC_API void body_set_line(CPU* c);
REC_API void body_turn(CPU* c);
REC_API u32 body_radius(CPU* c);
REC_API void body_make_single(CPU* c);
REC_API void bodies_follow(CPU* c);
REC_API void bodies_follow_turned(CPU* c);
REC_API u32 level_bodies_begin(CPU* c);
REC_API void level_bodies_shrink(CPU* c);
REC_API u32 body_of_level(CPU* c);
REC_API void body_end(CPU* c);
REC_API u32 name_within(CPU* c);
REC_API u32 body_of_mesh(CPU* c);
REC_API u32 ball_and_ball(CPU* c);
REC_API u32 ball_and_pillar(CPU* c);
REC_API u32 ball_and_box(CPU* c);
REC_API u32 ball_and_line(CPU* c);
REC_API u32 pillar_and_pillar(CPU* c);
REC_API u32 pillar_and_box(CPU* c);
REC_API u32 pillar_and_line(CPU* c);
REC_API u32 line_and_box(CPU* c);
REC_API u32 box_and_box(CPU* c);
REC_API u32 line_meets_body(CPU* c);
REC_API void sectors_begin(CPU* c);
REC_API u32 sector_of_place(CPU* c);
REC_API u32 sector_nearest(CPU* c);
REC_API u32 crate_at_place(CPU* c);
REC_API u32 item_at_place(CPU* c);
REC_API u32 sector_list_around(CPU* c);
REC_API void sector_ahead(CPU* c);
REC_API u32 sector_list_within(CPU* c);
REC_API u32 scenery_around(CPU* c);
REC_API void sector_add_line(CPU* c);
REC_API void sector_add(CPU* c);
REC_API void sector_remove(CPU* c);
REC_API u32 sector_count(CPU* c);
REC_API u32 nearest_in_sector(CPU* c);
REC_API u32 nearest_scenery_in_sector(CPU* c);
REC_API void thing_change_sector(CPU* c);
REC_API void thing_change_to_nearest_sector(CPU* c);
REC_API u32 things_touched(CPU* c);
REC_API u32 bodies_touched(CPU* c);
REC_API u32 pairs_touched(CPU* c);
REC_API u32 things_at_place(CPU* c);
REC_API u32 thing_on_line(CPU* c);
REC_API u32 first_on_way(CPU* c);
REC_API void ground_ends_on_way(CPU* c);
REC_API u32 thing_in_sight(CPU* c);
}

// OURS_MODELS: the models, the moves and the animations of the ground that a battle reads from the disc
// its routines (recomp/models.inc, game/battle/models/models_*.cpp, game/battle/map/ground_animations.cpp):
namespace models {
REC_API void forget_lists(CPU* c);
REC_API u32 lay_out_lists(CPU* c);
REC_API u32 make_room(CPU* c);
REC_API u32 new_clip(CPU* c);
REC_API u32 new_gait(CPU* c);
REC_API void free_gait(CPU* c);
REC_API void read_moves(CPU* c);
REC_API void finish_moves(CPU* c);
REC_API void show_order(CPU* c);
REC_API u32 read_model(CPU* c);
REC_API void set_picture_place(CPU* c);
}
namespace terrain {
REC_API void forget_animations(CPU* c);
REC_API void lay_out_animations(CPU* c);
REC_API u32 make_room_for_animations(CPU* c);
REC_API u32 new_animation(CPU* c);
REC_API u32 empty_animation(CPU* c);
REC_API void read_animation(CPU* c);
REC_API u32 start_animation(CPU* c);
}
// OURS_GROUND: the ground, a net of squares: how it leans, of what kind it is, what explosions do to it and what moves on it, and
// the sums with angles that all the battle uses. Its routines (recomp/ground.inc, game/battle/map/ground_*.cpp):
namespace terrain {
REC_API void direction_at(CPU* c);
REC_API u32 is_too_steep(CPU* c);
REC_API u32 kind_of_ground(CPU* c);
REC_API void keep_on_map(CPU* c);
REC_API void set_part_in_use(CPU* c);
REC_API void place_beside(CPU* c);
REC_API u32 part_of_level_at(CPU* c);
REC_API u32 nearest_scenery(CPU* c);
REC_API void keep_square(CPU* c);
REC_API void make_crater(CPU* c);
REC_API void step_moving_squares(CPU* c);
REC_API void colour_pad(CPU* c);
REC_API void step_lava(CPU* c);
REC_API void drop_gravestone(CPU* c);
REC_API u32 matrix_of_angles(CPU* c);
REC_API u32 matrix_of_angles_y_last(CPU* c);
REC_API u32 matrix_of_angles_z_last(CPU* c);
REC_API void unpack_bone(CPU* c);
REC_API void stretch_matrix(CPU* c);
REC_API void take_away_along(CPU* c);
REC_API void read_level(CPU* c);
REC_API void read_terrain(CPU* c);
REC_API void read_kinds(CPU* c);
REC_API void measure_blocks(CPU* c);
REC_API void fold_squares(CPU* c);
REC_API void direct_squares(CPU* c);
REC_API void light_corners(CPU* c);
REC_API u32 area_between(CPU* c);
}

// OURS_TUTORIAL: the lessons, as their script tells them (recomp/tutorial.inc, game/battle/tutorial/tutorial_*.cpp)
namespace tutorial {
REC_API void begin_lesson(CPU* c);
REC_API u32 ask(CPU* c);
REC_API void step(CPU* c);
REC_API void use_pads(CPU* c);
}

// OURS_EFFECTS: what is seen of a battle beside its things: smoke, sparks, flashes, craters, bolts (recomp/effects.inc)
namespace effects {
// effects_lists.cpp
REC_API void prepare(CPU* c);
REC_API u32 lay_out_lists(CPU* c);
REC_API u32 take_memory(CPU* c);
REC_API void lay_out_sources(CPU* c);
REC_API u32 new_effect(CPU* c);
REC_API u32 new_source(CPU* c);
REC_API u32 new_small_effect(CPU* c);
REC_API void free_effect(CPU* c);
REC_API void free_small_effect(CPU* c);
REC_API void end_small_effect(CPU* c);
REC_API void step_all(CPU* c);
REC_API void stop_steam_sounds(CPU* c);
REC_API void begin_steam_sounds(CPU* c);
// effects_steam.cpp
REC_API void step_source(CPU* c);
REC_API u32 read_source(CPU* c);
REC_API void begin_steam_sound(CPU* c);
REC_API void stop_steam_sound(CPU* c);
// effects_kinds.cpp
REC_API u32 make_puff(CPU* c);
REC_API u32 step_puff(CPU* c);
REC_API void end_puff(CPU* c);
REC_API u32 make_flash(CPU* c);
REC_API u32 step_flash(CPU* c);
REC_API void end_flash(CPU* c);
REC_API u32 make_feather(CPU* c);
REC_API u32 step_feather(CPU* c);
REC_API void end_feather(CPU* c);
REC_API u32 make_spark(CPU* c);
REC_API u32 step_spark(CPU* c);
REC_API void end_spark(CPU* c);
REC_API void end_cloud(CPU* c);
// effects_clouds.cpp
REC_API u32 make_cloud(CPU* c);
REC_API u32 step_cloud(CPU* c);
// effects_small.cpp
REC_API u32 make_mark(CPU* c);
REC_API u32 make_burst(CPU* c);
REC_API u32 step_burst(CPU* c);
REC_API u32 make_edge_glow(CPU* c);
REC_API u32 make_glow(CPU* c);
REC_API u32 step_glow(CPU* c);
REC_API u32 make_piece(CPU* c);
REC_API u32 step_piece(CPU* c);
REC_API u32 make_bolt(CPU* c);
REC_API u32 step_bolt(CPU* c);
// effects_show.cpp
REC_API void show(CPU* c);
REC_API void show_hit(CPU* c);
REC_API void show_launch(CPU* c);
REC_API void show_end(CPU* c);
REC_API void show_smoke(CPU* c);
}

// OURS_BODIES: how things move, are hurt, warm up and flash, invisible units, tunnels (recomp/bodies.inc)
namespace bodies {
// bodies_life.cpp
REC_API void heal(CPU* c);
REC_API void change_whole_life(CPU* c);
REC_API u32 lose_life(CPU* c);
REC_API u32 share_of_life(CPU* c);
REC_API u32 percent_of_life(CPU* c);
REC_API void use_ammunition(CPU* c);
REC_API void add_ammunition(CPU* c);
REC_API void begin_flash(CPU* c);
REC_API void point_out(CPU* c);
REC_API u32 step_flash(CPU* c);
REC_API void launch_over(CPU* c);
REC_API void note_ending(CPU* c);
REC_API void forget_touched(CPU* c);
REC_API u32 always(CPU* c);
REC_API void drop_bell(CPU* c);
REC_API void end_armed_thing(CPU* c);
// bodies_warmth.cpp
REC_API void warmth_step(CPU* c);
REC_API void take_heat(CPU* c);
// bodies_move.cpp
REC_API void body_step(CPU* c);
REC_API u32 length_of_step(CPU* c);
REC_API u32 is_beside(CPU* c);
REC_API void run_over(CPU* c);
// bodies_weapon.cpp
REC_API u32 drop_weapon(CPU* c);
REC_API void take_weapon(CPU* c);
REC_API void fire(CPU* c);
// bodies_unseen.cpp
REC_API void show_again(CPU* c);
REC_API u32 fade_away(CPU* c);
REC_API u32 is_hidden_from(CPU* c);
// bodies_tunnels.cpp
REC_API void tunnel_step(CPU* c);
REC_API void hole_step(CPU* c);
REC_API u32 enter_tunnel_here(CPU* c);
REC_API void whole_step(CPU* c);
}

// OURS_VIEW: what a view takes in, how its camera moves, and what its player's pad says
// its routines (recomp/view.inc, game/battle/camera/view_*.cpp):
namespace view_ours {
REC_API void set_matrices(CPU* c);
REC_API void share_out_screen(CPU* c);
REC_API void set_picture(CPU* c);
REC_API void cut_to_screen(CPU* c);
REC_API void set_sides(CPU* c);
REC_API u32 ball_outside(CPU* c);
REC_API void find_blocks_in_view(CPU* c);
REC_API void set_camera_mode(CPU* c);
REC_API void step_camera(CPU* c);
REC_API void aim_at_face(CPU* c);
REC_API u32 ground_height(CPU* c);
REC_API u32 is_on_map(CPU* c);
REC_API u32 is_ground_between(CPU* c);
REC_API u32 is_in_ground(CPU* c);
REC_API void step_view(CPU* c);
REC_API void clear_parts_of_screen(CPU* c);
REC_API u32 take_part_of_screen(CPU* c);
REC_API void begin_first_view(CPU* c);
REC_API void clear_views(CPU* c);
REC_API void set_cameras_back(CPU* c);
REC_API u32 take_camera(CPU* c);
REC_API void set_mode_of_player(CPU* c);
REC_API void look_about(CPU* c);
REC_API void read_controller(CPU* c);
REC_API void step_motors(CPU* c);
REC_API u32 keep_to_lesson(CPU* c);
}

// OURS_LISTS: the lists the things of a battle are kept in, who watches whom, what all things have, the toys,
// and the models they are drawn as;
// its routines (recomp/lists.inc, game/battle/*/lists_*.cpp):
namespace lists {
REC_API void forget_rows(CPU* c);
REC_API void store_begin(CPU* c);
REC_API void store_trim(CPU* c);
REC_API void lay_out(CPU* c);
REC_API u32 take_place(CPU* c);
REC_API void give_back_place(CPU* c);
REC_API void chain_begin(CPU* c);
REC_API void chain_put_first(CPU* c);
REC_API void chain_take_out(CPU* c);
REC_API u32 watcher_begin(CPU* c);
REC_API void watcher_end(CPU* c);
REC_API void watcher_join_anew(CPU* c);
REC_API void watch(CPU* c);
REC_API void unwatch(CPU* c);
REC_API u32 watcher_has_number(CPU* c);
REC_API u32 watch_make_ready(CPU* c);
REC_API void watcher_join(CPU* c);
REC_API void watcher_leave(CPU* c);
REC_API void watcher_give_back_number(CPU* c);
REC_API void unwatch_all(CPU* c);
REC_API void unwatched_by_all(CPU* c);
REC_API void tell_watchers(CPU* c);
REC_API void watch_in_chains(CPU* c);
REC_API void unwatch_wholly(CPU* c);
REC_API void chain_drop_one(CPU* c);
REC_API void chain_drop(CPU* c);
REC_API void watch_begin_program(CPU* c);
REC_API void set_touched(CPU* c);
REC_API u32 thing_begin(CPU* c);
REC_API void thing_end(CPU* c);
REC_API void thing_leaves(CPU* c);
REC_API void toys_read(CPU* c);
REC_API u32 toy_numbered(CPU* c);
REC_API void toys_choose_icons(CPU* c);
REC_API void toys_share_icons(CPU* c);
REC_API void toys_read_names(CPU* c);
REC_API void toy_tell_name(CPU* c);
REC_API u32 toy_find(CPU* c);
REC_API u32 models_read(CPU* c);
REC_API u32 model_copy(CPU* c);
REC_API u32 model_add(CPU* c);
REC_API u32 model_find(CPU* c);
REC_API u32 model_named(CPU* c);
REC_API u32 model_number_named(CPU* c);
REC_API void models_make_row(CPU* c);
REC_API void models_fill_row(CPU* c);
REC_API void model_change_colours(CPU* c);
REC_API void mesh_change_colours(CPU* c);
REC_API void figures_make_ready(CPU* c);
REC_API u32 figure_new(CPU* c);
REC_API void figure_end(CPU* c);
REC_API void figure_set_model(CPU* c);
REC_API void figures_begin_program(CPU* c);
REC_API u32 poses_keep(CPU* c);
REC_API void bones_take_pose(CPU* c);
REC_API void pose_of_bone(CPU* c);
REC_API void bones_make_ready(CPU* c);
REC_API u32 bones_new(CPU* c);
REC_API void bones_end(CPU* c);
REC_API void bones_begin_program(CPU* c);
// lists_program.cpp
REC_API void sectors_begin_program(CPU* c);
REC_API void rounds_begin_program(CPU* c);
REC_API void teams_begin_program(CPU* c);
REC_API void units_begin_program(CPU* c);
REC_API void crates_begin_program(CPU* c);
REC_API void pads_begin_program(CPU* c);
REC_API void special_crates_begin_program(CPU* c);
REC_API void conditions_begin_program(CPU* c);
REC_API void sensors_begin_program(CPU* c);
REC_API void rules_begin_program(CPU* c);
REC_API void endings_begin_program(CPU* c);
}

// OURS_SPECIES: the units that are more than a plain Buddy: some of the Buddies, and the animals
// its routines (recomp/species.inc, game/battle/buddies/species_*.cpp):
namespace species {
REC_API u32 new_buddy(CPU* c);
REC_API u32 new_placed_unit(CPU* c);
REC_API u32 commando_begin(CPU* c);
REC_API void cyborg_end(CPU* c);
REC_API u32 cyborg_begin(CPU* c);
REC_API u32 cyborg_arrive(CPU* c);
REC_API void cyborg_hurt_step(CPU* c);
REC_API void ninja_end(CPU* c);
REC_API u32 ninja_begin(CPU* c);
REC_API u32 ninja_lift(CPU* c);
REC_API u32 ninja_strike(CPU* c);
REC_API u32 ninja_hop(CPU* c);
REC_API u32 ninja_arrive(CPU* c);
REC_API void medic_end(CPU* c);
REC_API u32 medic_begin(CPU* c);
REC_API u32 medic_strike(CPU* c);
REC_API void medic_step(CPU* c);
REC_API void sneak_end(CPU* c);
REC_API u32 sneak_begin(CPU* c);
REC_API u32 sneak_arrive(CPU* c);
REC_API void superbuddy_end(CPU* c);
REC_API u32 superbuddy_begin(CPU* c);
REC_API void superbuddy_step(CPU* c);
REC_API void die_with_weapon(CPU* c);
REC_API u32 superbuddy_arrive(CPU* c);
REC_API void superbuddy_hold_load(CPU* c);
REC_API u32 superbuddy_hop(CPU* c);
REC_API void ghost_end(CPU* c);
REC_API u32 ghost_begin(CPU* c);
REC_API void ghost_step(CPU* c);
REC_API u32 can_do_nothing(CPU* c);
REC_API u32 quadruped_make_bare(CPU* c);
REC_API u32 quadruped_begin(CPU* c);
REC_API void quadruped_end(CPU* c);
REC_API u32 answers_unit(CPU* c);
REC_API u32 sorted_as_ghost(CPU* c);
REC_API void animal_leaves(CPU* c);
REC_API void quadruped_step(CPU* c);
REC_API u32 four_lift(CPU* c);
REC_API u32 four_put_down(CPU* c);
REC_API u32 four_use_crate(CPU* c);
REC_API u32 sniff_crate(CPU* c);
REC_API u32 toss_crate(CPU* c);
REC_API u32 smash_crate(CPU* c);
REC_API void four_step_left(CPU* c);
REC_API void four_step_right(CPU* c);
REC_API void four_find_bones(CPU* c);
REC_API void quadruped_die(CPU* c);
REC_API void four_puff(CPU* c);
REC_API void four_burn_fuse(CPU* c);
REC_API void kicker_end(CPU* c);
REC_API u32 kicker_begin(CPU* c);
REC_API void four_step(CPU* c);
REC_API u32 always_can(CPU* c);
REC_API u32 four_strike(CPU* c);
REC_API void four_die(CPU* c);
REC_API void pack_animal_end(CPU* c);
REC_API u32 pack_animal_begin(CPU* c);
REC_API u32 pack_animal_strike(CPU* c);
REC_API void pack_animal_hold_load(CPU* c);
REC_API void careful_puncher_end(CPU* c);
REC_API u32 careful_puncher_begin(CPU* c);
REC_API u32 two_strike(CPU* c);
REC_API void puncher_end(CPU* c);
REC_API u32 puncher_begin(CPU* c);
REC_API u32 two_strike_loud(CPU* c);
REC_API u32 house_animal_begin(CPU* c);
REC_API void house_animal_end(CPU* c);
REC_API u32 sorted_as_animal(CPU* c);
REC_API void house_animal_step(CPU* c);
REC_API void house_animal_hold_load(CPU* c);
REC_API u32 house_animal_put_down(CPU* c);
REC_API u32 biped_make_bare(CPU* c);
REC_API u32 biped_begin(CPU* c);
REC_API void biped_end(CPU* c);
REC_API u32 two_lift(CPU* c);
REC_API u32 two_put_down(CPU* c);
REC_API u32 two_use_crate(CPU* c);
REC_API u32 two_open_crate(CPU* c);
REC_API void two_step_left(CPU* c);
REC_API void two_step_right(CPU* c);
REC_API void two_step(CPU* c);
REC_API void two_die(CPU* c);
REC_API void house_shakes(CPU* c);
REC_API void spends_nothing(CPU* c);
REC_API void house_animal_comes_out(CPU* c);
REC_API void two_flicker(CPU* c);
REC_API void two_meet_boss(CPU* c);
REC_API u32 fighter_begin(CPU* c);
REC_API void fighter_end(CPU* c);
REC_API u32 fighter_strike(CPU* c);
}

// OURS_SCENERY: houses, trees and the teams' bases, and the marks that go with a thing, puffs, stars and glows
// its routines (recomp/scenery.inc, game/battle/map/scenery_*.cpp, game/battle/effects/marks.cpp):
namespace marks {
REC_API u32 begin_puff(CPU* c);
REC_API void end_mark(CPU* c);
REC_API u32 step_puff(CPU* c);
REC_API void end_star(CPU* c);
REC_API u32 begin_star(CPU* c);
REC_API u32 step_star(CPU* c);
REC_API u32 begin_star_round_head(CPU* c);
REC_API u32 step_star_round_head(CPU* c);
REC_API u32 begin_seat_mark(CPU* c);
REC_API u32 step_seat_mark(CPU* c);
REC_API u32 begin_over_head(CPU* c);
REC_API void end_over_head(CPU* c);
REC_API u32 step_over_head(CPU* c);
REC_API u32 step_rising_mark(CPU* c);
REC_API u32 make_glow(CPU* c);
REC_API u32 step_glow(CPU* c);
REC_API void step_nothing(CPU* c);
}
namespace scenery_ours {
REC_API u32 make(CPU* c);
REC_API void end(CPU* c);
REC_API u32 tell_kind(CPU* c);
REC_API u32 tell_sort(CPU* c);
REC_API void leave(CPU* c);
REC_API u32 tell_points(CPU* c);
REC_API void forget(CPU* c);
REC_API void is_ordered_about(CPU* c);
REC_API void begin_level(CPU* c);
REC_API void read_types(CPU* c);
REC_API void set_type(CPU* c);
REC_API void measure(CPU* c);
REC_API void ruin_bases(CPU* c);
REC_API void set_up_goals(CPU* c);
REC_API void choose_gifts(CPU* c);
REC_API void moves(CPU* c);
REC_API void moves_no_more(CPU* c);
REC_API void step_all(CPU* c);
REC_API u32 step_one(CPU* c);
REC_API void swing_one(CPU* c);
REC_API u32 spring_one(CPU* c);
REC_API void is_hit(CPU* c);
REC_API void breaks(CPU* c);
REC_API void lets_crates_out(CPU* c);
REC_API void charger_gone(CPU* c);
REC_API void chargers_warned(CPU* c);
REC_API void becomes_hangar(CPU* c);
REC_API void mount_turrets(CPU* c);
REC_API void leave_hole(CPU* c);
REC_API void hangar_steps(CPU* c);
REC_API void holes_step(CPU* c);
REC_API void bring_beside(CPU* c);
REC_API u32 find_with(CPU* c);
REC_API void comes_in(CPU* c);
REC_API void goes_out(CPU* c);
REC_API u32 count_with(CPU* c);
REC_API u32 first_met(CPU* c);
REC_API void push_off(CPU* c);
}

// OURS_TYPES: the types of the vehicles, weapons and shots a battle needs, made ready as it is loaded
// its routines (recomp/types.inc, game/battle/models/types_*.cpp):
namespace types {
REC_API u32 find_vehicle_type(CPU* c);
REC_API void list_vehicles(CPU* c);
REC_API void list_weapons(CPU* c);
REC_API void list_shots(CPU* c);
REC_API void vehicle_from_row(CPU* c);
REC_API void weapon_from_row(CPU* c);
REC_API void shot_from_row(CPU* c);
REC_API void finish_vehicles(CPU* c);
REC_API void find_propellers(CPU* c);
REC_API void set_weapon_colours(CPU* c);
REC_API void set_weapon_moves(CPU* c);
REC_API void begin_vehicle_list(CPU* c);
REC_API void begin_weapon_list(CPU* c);
REC_API void begin_shot_list(CPU* c);
REC_API void end_list(CPU* c);
REC_API void weapons_list(CPU* c);
REC_API void weapons_memory(CPU* c);
REC_API void shots_list(CPU* c);
REC_API void shots_memory(CPU* c);
}

// OURS_RULES: the step of a battle's rules and who has won
// its routines (mode_rules.cpp, recomp/mode_rules.inc):
REC_API void mode_condition(CPU* c);
REC_API void mode_action(CPU* c);
REC_API void mode_sensors(CPU* c);
REC_API void mode_map_sensor(CPU* c);
REC_API void mode_count_vehicles(CPU* c);
REC_API void mode_count_items(CPU* c);
REC_API void mode_count_unit(CPU* c);
REC_API void mode_count_vehicle(CPU* c);
REC_API void mode_count_item(CPU* c);
REC_API void mode_zone_sensor(CPU* c);
REC_API void mode_rules(CPU* c);
REC_API void mode_run_rule(CPU* c);
REC_API void mode_switch_objects(CPU* c);    // mode_objects.cpp, and the next
REC_API void mode_turn_objects(CPU* c);
REC_API void mode_endings(CPU* c);
REC_API void mode_ending(CPU* c);
REC_API void match_turn(CPU* c);                     // match_turn.cpp: what the rules run in
REC_API void level_outlines_read(CPU* c);            // level_ways.cpp, and those up to level_tunnel_nearest
REC_API void level_rounds_read(CPU* c);
REC_API void level_lands_read(CPU* c);
REC_API u32 level_round_numbered(CPU* c);
REC_API u32 level_round_nearest(CPU* c);
REC_API u32 level_land_crossed(CPU* c);
REC_API void level_tunnels_read(CPU* c);
REC_API u32 level_tunnel_at(CPU* c);
REC_API u32 level_tunnel_between(CPU* c);
REC_API void level_tunnel_mouth(CPU* c);
REC_API void level_tunnel_middle(CPU* c);
REC_API u32 level_tunnel_nearest(CPU* c);
REC_API void level_common_read(CPU* c);              // level_start.cpp, and the next three
REC_API void level_minds_read(CPU* c);
REC_API void level_powerups_read(CPU* c);
REC_API void level_worn_models_read(CPU* c);
REC_API void timed_powerups_begin(CPU* c);           // timed_powerups.cpp
REC_API void timed_powerups_read(CPU* c);
REC_API void timed_powerups_step(CPU* c);
REC_API void special_crate_record(CPU* c);           // special_crates.cpp, and the rest of these
REC_API void special_crates_begin(CPU* c);
REC_API void special_crates_wait(CPU* c);
REC_API void special_crate_first(CPU* c);
REC_API void special_crate_time(CPU* c);
REC_API void special_crate_team(CPU* c);
REC_API void special_crate_take(CPU* c);
REC_API void special_crate_free(CPU* c);
REC_API void special_crate_begin(CPU* c);
REC_API void special_crate_end(CPU* c);
REC_API void special_crate_put(CPU* c);
REC_API void special_crate_throw(CPU* c);
REC_API void special_crate_set_holder(CPU* c);
REC_API void special_crate_step(CPU* c);
REC_API void special_crate_tell_minds(CPU* c);
REC_API void mode_conditions_memory(CPU* c);  // mode_lists.cpp, and the rest of these
REC_API void mode_conditions_list(CPU* c);
REC_API void mode_condition_take(CPU* c);
REC_API void mode_clocks_in_steps(CPU* c);
REC_API void mode_sensors_memory(CPU* c);
REC_API void mode_sensors_list(CPU* c);
REC_API void mode_sensor_take(CPU* c);
REC_API void mode_sensor_first(CPU* c);
REC_API void mode_sensor_next_of(CPU* c);
REC_API void mode_sensor_first_of(CPU* c);
REC_API void mode_rule_record(CPU* c);
REC_API void mode_rules_memory(CPU* c);
REC_API void mode_rules_list(CPU* c);
REC_API void mode_rule_take(CPU* c);
REC_API void mode_rule_free(CPU* c);
REC_API void mode_rule_end(CPU* c);
REC_API void mode_rule_first(CPU* c);
REC_API void mode_rule_next(CPU* c);
REC_API void mode_ending_clear(CPU* c);
REC_API void mode_endings_memory(CPU* c);
REC_API void mode_endings_list(CPU* c);
REC_API void mode_ending_take(CPU* c);
REC_API void mode_ending_free(CPU* c);
REC_API void mode_ending_end(CPU* c);
REC_API void mode_vehicles_list(CPU* c);
REC_API void mode_vehicles_memory(CPU* c);
REC_API void mode_sensor_read(CPU* c);        // mode_script.cpp, and the rest of these
REC_API void mode_sensor_read_lists(CPU* c);
REC_API void mode_script_load(CPU* c);       // mode_load.cpp, and the next ten
REC_API void mode_load_rule(CPU* c);
REC_API void mode_load_type_change(CPU* c);
REC_API void mode_load_sensor(CPU* c);
REC_API void mode_load_condition(CPU* c);
REC_API void mode_load_ending(CPU* c);
REC_API void mode_load_ground_animation(CPU* c);
REC_API void mode_load_scenery_change(CPU* c);
REC_API void mode_load_steam(CPU* c);
REC_API void mode_condition_on_counter(CPU* c);
REC_API void mode_condition_on_clock(CPU* c);
REC_API void mode_zone_sensor_read(CPU* c);
REC_API void mode_zone_sensor_read_lists(CPU* c);
REC_API void mode_counter_new(CPU* c);
REC_API void mode_clock_new(CPU* c);
REC_API void mode_rule_read(CPU* c);
REC_API void mode_rule_read_lists(CPU* c);
REC_API void mode_ending_read(CPU* c);
REC_API void mode_ending_no_units(CPU* c);
REC_API void mode_ending_time(CPU* c);
REC_API void mode_limit_reached(CPU* c);
REC_API void mode_ending_spent(CPU* c);
REC_API void mode_nearest_crate_zone(CPU* c);  // mode_deeds.cpp, and the rest of these
REC_API void mode_switch_crate_zones(CPU* c);
REC_API void mode_rule_forget(CPU* c);
REC_API void mode_send_units(CPU* c);
REC_API void mode_bring_vehicles(CPU* c);
REC_API void mode_take_unit_away(CPU* c);
REC_API void mode_drop_black_crates(CPU* c);
REC_API void mode_paint_for_nobody(CPU* c);
REC_API void mode_show_owner(CPU* c);
REC_API void mode_hand_zones_over(CPU* c);
REC_API void mode_give_first_zones(CPU* c);
REC_API void mode_nearest_zone_of(CPU* c);
REC_API void mode_count_not_of(CPU* c);

// Lists of a match's rules that the game has room for four in (recomp/mode_limits.inc). The first four stay where they were,
// so that a match which needs no more is the same as ever; the others have their place here. offset: in bytes from the list
const u32 MATCH_LIST_ROOM = 4;
const u32 MORE_SHOWN_WINNERS = PORT_RAM + 0x70000;   // u16 each: up to 31 in all, the most their count holds
const u32 MORE_WINNERS = PORT_RAM + 0x70040;         // u32 each: up to 12 in all, the most teams there are (team_table.h)
inline u32 match_list_place(u32 list, u32 offset, u32 entry_bytes, u32 more) {
    const u32 room = MATCH_LIST_ROOM * entry_bytes;
    return offset < room ? list + offset : more + (offset - room);
}
inline u32 winner_place(u32 list, u32 offset) { return match_list_place(list, offset, 4, MORE_WINNERS); }
inline u32 shown_winner_place(u32 list, u32 offset) { return match_list_place(list, offset, 2, MORE_SHOWN_WINNERS); }
// The level's file has the numbers of its start actions one after another, and is there until they are done: from the fifth on
// they are read from it, and what the game copies there is what is there already
const u32 LEVEL_START_ACTIONS = 40;
inline u32 start_action_place(u32 list, u32 offset, u32 level_header) {
    const u32 in_file = level_header + LEVEL_START_ACTIONS;
    return match_list_place(list, offset, 4, in_file + MATCH_LIST_ROOM * 4);
}
// The zones a place lies in are listed (GAME 800EC824) on the stack of whoever asks, with room for two: from the third on the
// list goes on here. It is read before anyone asks again
const u32 MORE_ZONES_HERE = PORT_RAM + 0x7A000;      // u32 each: up to 2048, the most records of a level's script
inline u32 zone_here_place(u32 list, u32 offset) { return offset < 8 ? list + offset : MORE_ZONES_HERE + (offset - 8); }
// A rule, a sensor or an ending with a longer list than its record has room for goes on in more records, its parts
// (tbmap.h, split_script). Which goes on in which is kept here while the level is played. Only the port's own engine
// knows of them, so a level with parts is always run by it.
const u32 SCRIPT_RECORDS_MOST = 2048;
const u32 PART_AFTER = PORT_RAM + 0x7C000;           // u16 for each record of each kind: the number of its next part + 1, 0 none
const u32 SCRIPT_HAS_PARTS = PART_AFTER + 3 * SCRIPT_RECORDS_MOST * 2;     // u32: how many there are
const u32 FIRST_PART = SCRIPT_HAS_PARTS + 4;         // u32 for each kind: the number of its first part ...
const u32 PART_COUNT = FIRST_PART + 3 * 4;           // ... and how many follow. After them come the records the game adds
REC_API u32 script_loaded(u32 level_header);
REC_API u32 mode_zones_at(CPU* c);
REC_API u32 mode_sensor_takes_type(CPU* c);
REC_API u32 counted_unit_place(u32 some_sensor, u32 offset);   // where a sensor keeps a unit it counted (mode_rules.cpp)
REC_API void mode_team_alone(CPU* c);

REC_API extern u8* g_ram;
REC_API extern u8 g_scratch[1024]; // data cache used as scratchpad

REC_API u8 io_read8(u32 a);
REC_API u16 io_read16(u32 a);
REC_API u32 io_read32(u32 a);
REC_API void io_write8(u32 a, u8 v);
REC_API void io_write16(u32 a, u16 v);
REC_API void io_write32(u32 a, u32 v);

static inline u8 mem_read8(u32 a) {
    u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) return g_ram[p & RAM_MASK];
    if ((p & 0xFFFFFC00) == 0x1F800000) return g_scratch[p & 0x3FF];
    return io_read8(a);
}
static inline u16 mem_read16(u32 a) {
    u32 p = a & 0x1FFFFFFF;
    u16 v;
    if (p < RAM_BYTES) { memcpy(&v, g_ram + (p & (RAM_MASK & ~1u)), 2); return v; }
    if ((p & 0xFFFFFC00) == 0x1F800000) { memcpy(&v, g_scratch + (p & 0x3FE), 2); return v; }
    return io_read16(a);
}
static inline u32 mem_read32(u32 a) {
    u32 p = a & 0x1FFFFFFF;
    u32 v;
    if (p < RAM_BYTES) { memcpy(&v, g_ram + (p & (RAM_MASK & ~3u)), 4); return v; }
    if ((p & 0xFFFFFC00) == 0x1F800000) { memcpy(&v, g_scratch + (p & 0x3FC), 4); return v; }
    return io_read32(a);
}
static inline bool rules_are_ours() { return ours(OURS_RULES) || mem_read32(SCRIPT_HAS_PARTS) != 0; }

// The operations of a level's conditions that the game doesn't have (rule_operations.cpp says what each one does). A level
// that uses one runs on either engine: the game's asks ours for these alone.
const u32 FIRST_NEW_OPERATION = 32, OPERATIONS_END = 36;
const u32 OWNER_OF_THE_ZONE = 0xFFFF;              // in place of a team's number: the team that owns the zone of sensor A
static inline bool is_new_operation(u32 some_condition) {
    const u32 OPERATION = 12;                      // condition::operation: the game's code has no game_records.h
    return mem_read32(some_condition + OPERATION) >= FIRST_NEW_OPERATION;
}
REC_API bool new_operation_holds(u32 some_condition);
REC_API void new_operation_act(u32 some_condition);

// What sets the types of battle apart (battle_types.cpp has a card for each type). recomp/battle_types.inc puts these in
// the place of the game's own comparisons.
namespace battle_trait {
enum BattleTrait : u32 {
    IS_MISSION,            // people with a name, no limit of points; an end, a pause menu and counters of its own
    GHOSTS,                // in place of the last member of a player's team that dies a ghost comes
    ENDS_WITHOUT_PLAYERS,  // it is over once no player's team is left
    SHOWS_COUNTERS,        // the screen has three counters for each team
    SHUFFLED_TEAMS,        // which team starts where is drawn
    BARE_GROUND,           // no weapons lie on the ground at the start
    HIDDEN_POWERUPS,       // a crate's power-up looks like a question mark
    SENDS_UNITS,           // the level's rules can send units
    NEVER_BEATEN,          // a team without Buddies stays in and gets new ones
    CAPTIVES,              // units to be captured
    HELD_ZONES,            // zones that a team holds
    NO_STUNS,              // a blow stuns nobody
    BALL,                  // a ball, and minds of the computers that play with it
};
}
REC_API bool battle_type_has(u32 type, u32 trait);
// The number of a type that no code looks for
const u16 NO_BATTLE_TYPE = 0xFFFF;
// asked: the number the game's code compares the type's with. It gets that one when the type has the trait
inline u16 battle_type_as(u32 trait, u16 asked, u16 type) {
    if (battle_type_has(type, trait)) return asked;
    return type == asked ? NO_BATTLE_TYPE : type;
}
inline u16 type_if_mission(u32 at) { return battle_type_as(battle_trait::IS_MISSION, 0, mem_read16(at)); }
inline u16 type_if_ghosts(u32 at) { return battle_type_as(battle_trait::GHOSTS, 1, mem_read16(at)); }
inline u16 type_if_ends_without_players(u32 at) { return battle_type_as(battle_trait::ENDS_WITHOUT_PLAYERS, 1, mem_read16(at)); }
inline u16 type_if_counters(u32 at) { return battle_type_as(battle_trait::SHOWS_COUNTERS, 1, mem_read16(at)); }
inline u16 type_if_mission_or_counters(u32 at) { return battle_type_as(battle_trait::IS_MISSION, 0, type_if_counters(at)); }
inline u16 type_if_shuffled_teams(u32 at) { return battle_type_as(battle_trait::SHUFFLED_TEAMS, 1, mem_read16(at)); }
inline u16 type_if_bare_ground(u32 at) { return battle_type_as(battle_trait::BARE_GROUND, 1, mem_read16(at)); }
inline u16 type_if_hidden_powerups(u32 at) { return battle_type_as(battle_trait::HIDDEN_POWERUPS, 1, mem_read16(at)); }
inline u16 type_if_sends_units(u32 at) { return battle_type_as(battle_trait::SENDS_UNITS, 0, mem_read16(at)); }
inline u16 type_if_never_beaten(u32 at) { return battle_type_as(battle_trait::NEVER_BEATEN, 3, mem_read16(at)); }
inline u16 type_if_captives(u32 at) { return battle_type_as(battle_trait::CAPTIVES, 2, mem_read16(at)); }
inline u16 type_if_held_zones(u32 at) { return battle_type_as(battle_trait::HELD_ZONES, 3, mem_read16(at)); }
inline u16 type_if_no_stuns(u32 at) { return battle_type_as(battle_trait::NO_STUNS, 4, mem_read16(at)); }
inline u16 type_if_ball(u32 at) { return battle_type_as(battle_trait::BALL, 4, mem_read16(at)); }
inline u16 type_if_ball_or_captives(u32 at) { return battle_type_as(battle_trait::BALL, 4, type_if_captives(at)); }
// debugging aid: writes to [g_watch_lo, g_watch_lo + g_watch_len) are reported (TB_WATCH)
REC_API extern u32 g_watch_lo, g_watch_len;
REC_API void watch_hit(u32 a, u32 v, int size);

static inline void mem_write8(u32 a, u8 v) {
    u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) {
        if ((p & RAM_MASK) - g_watch_lo < g_watch_len) watch_hit(a, v, 1);
        g_ram[p & RAM_MASK] = v;
        return;
    }
    if ((p & 0xFFFFFC00) == 0x1F800000) { g_scratch[p & 0x3FF] = v; return; }
    io_write8(a, v);
}
static inline void mem_write16(u32 a, u16 v) {
    u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) {
        if ((p & (RAM_MASK & ~1u)) - g_watch_lo < g_watch_len) watch_hit(a, v, 2);
        memcpy(g_ram + (p & (RAM_MASK & ~1u)), &v, 2);
        return;
    }
    if ((p & 0xFFFFFC00) == 0x1F800000) { memcpy(g_scratch + (p & 0x3FE), &v, 2); return; }
    io_write16(a, v);
}
static inline void mem_write32(u32 a, u32 v) {
    u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) {
        if ((p & (RAM_MASK & ~3u)) - g_watch_lo < g_watch_len) watch_hit(a, v, 4);
        memcpy(g_ram + (p & (RAM_MASK & ~3u)), &v, 4);
        return;
    }
    if ((p & 0xFFFFFC00) == 0x1F800000) { memcpy(g_scratch + (p & 0x3FC), &v, 4); return; }
    io_write32(a, v);
}

// recomp.cpp: a routine has just taken its place on the stack. While the game draws, its stack is in the console's fast memory,
// 1 KB with nothing below it, and the C library's sprintf takes a place that begins before that memory does (the seconds over a
// lit ball in Bomb Ball). It only uses the upper part of it, so that is all there is to clear
static inline void clear_frame(CPU* c, u32 bytes) {
    constexpr u32 FAST_MEMORY = 0x1F800000;
    const u32 begins = c->r[29], ends = begins + bytes;
    const bool begins_before_it = begins < FAST_MEMORY && ends > FAST_MEMORY;
    for (u32 at = begins_before_it ? FAST_MEMORY : begins; at < ends; at += 4) mem_write32(at, 0);
}

// ------------------------------------------------------------------ instruction helpers
static inline void op_mult(CPU* c, u32 a, u32 b) {
    s64 r = (s64)(s32)a * (s64)(s32)b;
    c->lo = (u32)r;
    c->hi = (u32)((u64)r >> 32);
}
static inline void op_multu(CPU* c, u32 a, u32 b) {
    u64 r = (u64)a * b;
    c->lo = (u32)r;
    c->hi = (u32)(r >> 32);
}
static inline void op_div(CPU* c, u32 a, u32 b) {
    s32 n = (s32)a, d = (s32)b;
    if (d == 0) { c->hi = a; c->lo = n >= 0 ? 0xFFFFFFFFu : 1u; }
    else if (a == 0x80000000u && d == -1) { c->lo = 0x80000000u; c->hi = 0; }
    else { c->lo = (u32)(n / d); c->hi = (u32)(n % d); }
}
static inline void op_divu(CPU* c, u32 a, u32 b) {
    if (b == 0) { c->lo = 0xFFFFFFFFu; c->hi = a; }
    else { c->lo = a / b; c->hi = a % b; }
}
static inline u32 op_lwl(u32 r, u32 a) {
    u32 w = mem_read32(a & ~3u);
    switch (a & 3) {
    case 0: return (r & 0x00FFFFFF) | (w << 24);
    case 1: return (r & 0x0000FFFF) | (w << 16);
    case 2: return (r & 0x000000FF) | (w << 8);
    default: return w;
    }
}
static inline u32 op_lwr(u32 r, u32 a) {
    u32 w = mem_read32(a & ~3u);
    switch (a & 3) {
    case 0: return w;
    case 1: return (r & 0xFF000000) | (w >> 8);
    case 2: return (r & 0xFFFF0000) | (w >> 16);
    default: return (r & 0xFFFFFF00) | (w >> 24);
    }
}
static inline void op_swl(u32 a, u32 r) {
    u32 al = a & ~3u, m = mem_read32(al);
    switch (a & 3) {
    case 0: m = (m & 0xFFFFFF00) | (r >> 24); break;
    case 1: m = (m & 0xFFFF0000) | (r >> 16); break;
    case 2: m = (m & 0xFF000000) | (r >> 8); break;
    default: m = r; break;
    }
    mem_write32(al, m);
}
static inline void op_swr(u32 a, u32 r) {
    u32 al = a & ~3u, m = mem_read32(al);
    switch (a & 3) {
    case 0: m = r; break;
    case 1: m = (m & 0x000000FF) | (r << 8); break;
    case 2: m = (m & 0x0000FFFF) | (r << 16); break;
    default: m = (m & 0x00FFFFFF) | (r << 24); break;
    }
    mem_write32(al, m);
}

// ------------------------------------------------------------------ coprocessors
REC_API u32 cop0_read(CPU* c, u32 reg);
REC_API void cop0_write(CPU* c, u32 reg, u32 v);
REC_API void cop0_rfe(CPU* c);

REC_API u32 gte_read_data(u32 reg);
REC_API void gte_write_data(u32 reg, u32 v);
REC_API u32 gte_read_ctrl(u32 reg);
REC_API void gte_write_ctrl(u32 reg, u32 v);
REC_API void gte_command(u32 op);

// ------------------------------------------------------------------ fine screen positions (PGXP)
// RTPS / RTPT round a vertex's place on the screen to whole pixels; gte.cpp also works out where it really is. That
// travels with the rounded word: every 32-bit word of RAM and the scratchpad may have a note (PgxpFine) saying where
// the screen position kept there really is, and a register remembers the address its value was loaded from. A store
// copies the note when the value is still the one noted, and drops the note otherwise. The notes are never read by
// the game: nothing emulated changes.
// value: the word noted; gen: the frame, 0 = none. A screen position: dx, dy what x and y lost, w the depth. Any other
// number the GTE made or takes (a model's place before the camera): dx what it lost, dy the same of its upper half
struct PgxpFine { u32 value, gen; float dx, dy, w; };
// FINE_GTE + 4n: the GTE's data register n, as an address; FINE_GTE + 128 + 4n: its control register n
constexpr u32 FINE_WORDS = (RAM_BYTES >> 2) + 1024, FINE_GTE = 0x1F800800;
REC_API extern PgxpFine* g_fine_page[FINE_WORDS >> 10];
REC_API extern u32 g_fine_src[32];
REC_API void fine_put(u32 slot, const PgxpFine& f);
static inline u32 fine_slot(u32 a) {
    const u32 p = a & 0x1FFFFFFF;
    if (p < RAM_BYTES) return p >> 2;
    if ((p & 0xFFFFF000) == 0x1F800000) return (RAM_BYTES >> 2) + ((p & 0xFFF) >> 2);
    return FINE_WORDS;
}
static inline const PgxpFine* fine_at(u32 a, u32 v) {
    const u32 s = fine_slot(a);
    if (s >= FINE_WORDS) return nullptr;
    const PgxpFine* pg = g_fine_page[s >> 10];
    return pg && pg[s & 1023].gen && pg[s & 1023].value == v ? pg + (s & 1023) : nullptr;
}
// The note of a screen position, whatever is in the bits of its word that the console's GPU does not read: the routine that draws
// a crate (ENG 8009B988) keeps there which sides of the picture a corner is beyond
constexpr u32 FINE_SCREEN_BITS = 0x07FF07FF; // y, x
static inline const PgxpFine* fine_screen_at(u32 a, u32 v) {
    const u32 s = fine_slot(a);
    if (s >= FINE_WORDS) return nullptr;
    const PgxpFine* pg = g_fine_page[s >> 10];
    return pg && pg[s & 1023].gen && !((pg[s & 1023].value ^ v) & FINE_SCREEN_BITS) ? pg + (s & 1023) : nullptr;
}
// the value v, which came from the address src, was stored at a
static inline void fine_copy(u32 a, u32 src, u32 v) {
    const u32 d = fine_slot(a);
    if (d >= FINE_WORDS) return;
    if (const PgxpFine* f = fine_screen_at(src, v)) { fine_put(d, *f); return; }
    if (PgxpFine* pg = g_fine_page[d >> 10]) pg[d & 1023].gen = 0;
}
REC_API void rt_hook_frustum_planes(CPU* c); // after ENG 800AAA14 (the recompiler's return hooks): widescreen side planes

// the loaded map's size (map_size.cpp): the game's own maps are 64 x 64 tiles and its code said so everywhere; the
// recompiler's patches (recomp/map_size.inc) put these in the place of its numbers, so that a custom level can be
// 16 to 120 tiles a side, in eights. On a 64 x 64 map every patched statement computes what the game's own did.
REC_API extern u32 g_map_w, g_map_h;           // tiles
#define MAP_W g_map_w
#define MAP_H g_map_h
#define MAP_HX (g_map_w << 8)                  // half the map in world units, 512 a tile (16384)
#define MAP_HZ (g_map_h << 8)
#define MAP_BW (g_map_w >> 3)                  // blocks of 8 x 8 tiles in a row, rows of them (8)
#define MAP_BH (g_map_h >> 3)
#define MAP_VROW ((g_map_w + 1u) * 8u)         // bytes of a row of corners (520) and of a row of tiles (1024)
#define MAP_TROW (g_map_w * 16u)
#define MAP_BIG (g_map_w != 64u || g_map_h != 64u)
#define MAP_NS (MAP_BW * MAP_BH)                // the objects' sectors, one a block (64)
// The blocks in view and those of all the views together (view_blocks.cpp): a bit a block, 32 / MAP_BW rows of blocks a
// word. On a map of another size than 64 x 64 the table of the sectors is here too, 108 bytes each, at the most 15 x 15.
constexpr u32 VIEW_BLOCK_WORDS = 8;
const u32 VIEW_BLOCKS = PORT_RAM + 0x40000, VIEW_BLOCKS_OF_ALL = VIEW_BLOCKS + VIEW_BLOCK_WORDS * 4, MAP_SECT_BIG = PORT_RAM + 0x41000;
REC_API void map_size_level(u32 terrain_file);
REC_API void map_size_reset();
namespace view_blocks {
REC_API u32 words();               // how many this map takes
REC_API u32 rows_from(u32 z);      // how many rows of blocks the word has that begins at this z
REC_API bool any();                // whether one is in view
REC_API u32 count();
REC_API u32 number_of(u32 which);  // the which-th of those in view, from 0: its row * MAP_BW + its column
REC_API bool holds(u32 place);     // whether the block of the position at this address is in view
REC_API void set_each(bool seen);
REC_API void forget_all_views();   // the picture begins,
REC_API void add_to_all_views();   // a view's blocks were found,
REC_API void give_all_views();     // and the last view is done: from here on those of all of them are in view
}
// the difference of two places, which the game's code cuts to 16 bits: a 64 x 64 map is 32768 units wide and it fits;
// on a bigger one two places can be further apart, and the difference is held at the most 16 bits take, so that
// what is far stays far, on the right side
static inline u32 map_d16(u32 d) {
    if (!MAP_BIG) return d;
    const s32 v = (s32)d;
    return (u32)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
}
// the same where the game subtracts two places it read as 16 bits and then keeps 16 bits of the result
static inline u32 map_sub16(u32 a, u32 b) {
    if (!MAP_BIG) return a - b;
    const s32 v = (s32)(s16)a - (s32)(s16)b;
    return (u32)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
}

// a camera's place (three 16-bit numbers at a) as the game has just stored it: on a big map the camera can stand past
// the edge, where the number stops at -32768, which the game then cannot negate; one more keeps the ground in view
static inline void map_eye(u32 a) {
    if (!MAP_BIG) return;
    for (u32 k = 0; k < 6; k += 2)
        if (mem_read16(a + k) == 0x8000u) mem_write16(a + k, 0x8001u);
}

// more than four players (six.cpp); called from the recompiler's patches (recomp.cpp: k_patches), only with g_six on
REC_API extern bool g_six;
REC_API void six_session(int players);
REC_API bool six_hill_level();   // Battle Hill online with 3 or 4 teams (s_small): the added bases' hooks run with these too
REC_API bool six_hill();
REC_API void six_more_land(CPU* c);
REC_API void six_objects(u32 names, u32 models);
u32 six_added_scenery(u32 number);
REC_API void six_ground();
REC_API void six_house(CPU* c);
REC_API void six_bases(CPU* c);
REC_API u32 six_zones(u32 list);
REC_API void six_crates(CPU* c);
REC_API void six_before_spawn(CPU* c);
REC_API void six_spawn(CPU* c);
REC_API void six_perm(CPU* c);
REC_API void six_humans(CPU* c);
REC_API void six_pad_index(CPU* c);
REC_API void six_pads();
REC_API u32 six_options(u32 player);
REC_API void six_options_init();
REC_API void six_camera_all(u32 mode);
REC_API void six_motors_off();
// the most buddies a team can have in this battle, 4 as in the game to 12 (tbmap.h, MOST_MEMBERS; six.cpp)
REC_API extern s32 g_team_max;
REC_API void team_max_battle(u32 begins);
inline bool team_has_room(u32 members) { return members < (u32)g_team_max; }
// what the minds of a team's buddies (a computer's, and a player's own that build by themselves) are told of its size. The
// game's weights are for 4: from 3 on building comes last, who guards in a vehicle never returns to it, and a weapon nobody
// finishes stays ordered; at 4 it ends. So with a larger limit a team of 3 or more hears 1, the size that builds most, until it
// is full. With 4 it is the game's own number
// ENG 8005B54C: the strength stars of the team whose buddy is hit. The game keeps those of four teams, with other things
// after them (own: what it read there); the others have theirs here (battle_start.cpp)
const u32 TEAMS_WITH_STARS = 4, TEAMS_BESIDE_THOSE = 8;   // in the battle's record, and after them (tbmap.h, MOST_TEAMS)
REC_API extern u8 g_more_stars[TEAMS_BESIDE_THOSE];
inline u32 team_stars(u32 team, u32 own) {
    return team < TEAMS_WITH_STARS ? own : team < TEAMS_WITH_STARS + TEAMS_BESIDE_THOSE ? g_more_stars[team - TEAMS_WITH_STARS] : 0;
}
inline u32 team_known(u32 n) { return g_team_max == 4 || n < 3 ? n : n < (u32)g_team_max ? 1 : 4; }
// the battle has the extended limits (BattleSetup.more): the lists below are the long ones on any map. Set in the menus on every
// machine in the same frame, and by nothing until the next menus: never in the story
REC_API extern s32 g_battle_more;
// OURS_TURN: a turn of the match (match_turn.cpp), and the sounds and the music in it, in the battle's own time.
// The sounds being played, kept by the port (sound_steps.cpp, recomp/sound_steps.inc): how long each lasts is counted in steps
// of the battle, for the rules ask whether a sound is still being played, and the sound chip's answer is another one on each
// machine and when a step is played again
const u32 PLAYED_SOUNDS = PORT_RAM + 0x7F100;        // the list of them (game_records.h, played_sound): 24 of 24 bytes
REC_API void sounds_clear(CPU* c);                   // the game's routines; what each is for is in sound_steps.cpp
REC_API void sounds_prepare(CPU* c);
REC_API void sounds_step(CPU* c);
REC_API void sounds_mute(CPU* c);
REC_API void sounds_unmute(CPU* c);
void sounds_count();                                 // the two halves of the step: what the rules see of it ...
void sounds_play(CPU* c);                            // ... and what the sound chip and the CD are told
// OURS_SOUNDS: which sound is meant by what is asked for (battle_sounds.h). The port's own code calls it as C++; these are for
// the game's own routines that still ask
REC_API void sound_start(CPU* c);
REC_API void sound_move(CPU* c);
REC_API void sound_stop(CPU* c);
REC_API u32 sound_of_battle(CPU* c);
REC_API u32 sound_of_vehicle(CPU* c);
REC_API u32 sound_of_weapon(CPU* c);
REC_API u32 sound_of_voice(CPU* c);
REC_API u32 sound_of_menu(CPU* c);
REC_API u32 sound_people(CPU* c);
REC_API u32 sound_voice_of_shot(CPU* c);
// What is to be heard after the end of the battle (game_records.h, end_music; end_music.cpp): 8 bytes
const u32 END_MUSIC = PORT_RAM + 0x7F340;
// the lists that then, or on a custom level, have more places (battle_lists.cpp). A figure for every unit there can be (156, 24 and 32)
const u32 ANIMAL_UNITS = PORT_RAM + 0x9A000, ANIMAL_PLACES = 32;
const u32 FIGURE_PLACES = PORT_RAM + 0x14C000, FIGURE_COUNT = TEAM_UNIT_PLACES + NPC_PLACES + ANIMAL_PLACES;
const u32 UNIT_RETURNS = PORT_RAM + 0xAB000, UNIT_RETURN_COUNT = NPC_PLACES + ANIMAL_PLACES;
const u32 LINK_HEADS = PORT_RAM + 0xAE000, LINK_HEAD_COUNT = 2 * WATCHED_COUNT;
const u32 LINK_PLACES = PORT_RAM + 0xC0000, LINK_COUNT = 4096;
REC_API u32 figure_places();   // ENG 800ADF6C, a battle is being laid out: how many
REC_API u32 figures_at();
REC_API u32 animal_places();   // GAME 800E3400, the same
REC_API u32 animals_at();
REC_API u32 animals_now();     // how many places this battle has
const u32 CRATE_UNITS = PORT_RAM + 0x80000, CRATE_COUNT = 200;
REC_API u32 crate_places();    // GAME 800E449C: how many crates this battle can have on the map, 45 or CRATE_COUNT
REC_API u32 crates_at();       // where they are, 240 bytes each
REC_API u32 crates_most();     // how many places there are
REC_API u32 crates_dropped_most();   // with so many on the map none drops from the sky, 40 in the game
// The other things of a battle, for the extended limits alone. X_places: how many a battle that starts gets; X_most: how many
// this one has. The game takes the memory of the vehicles, their guns, the shots and the effects by those numbers; the
// things on the ground and the small effects have a fixed address, and more of them are in PORT_RAM.
const u32 ITEM_UNITS = PORT_RAM + 0xA2000, ITEM_COUNT = 192;
const u32 SMALL_EFFECTS = PORT_RAM + 0xAC000, SMALL_EFFECT_COUNT = 200;
REC_API u32 vehicle_places();        // 18 or 64
REC_API u32 vehicles_most();
REC_API u32 vehicle_size();          // bytes of the record of each: 1540, and 1832 in the mission whose boss is one
REC_API bool vehicles_full();        // GAME 800F23F4, a vehicle is about to be made: there is no room for it and its guns
REC_API u32 gun_places();            // the guns mounted on them, two on each at most: 28 or 128
REC_API u32 guns_most();
REC_API u32 shot_places();           // whatever flies or lies to explode: 70 or 256
REC_API u32 shots_most();
REC_API u32 item_places();           // weapons, hearts and the like that lie on the ground: 48 or ITEM_COUNT
REC_API u32 items_most();
REC_API u32 items_at();
REC_API u32 effect_places();         // smoke, sparks, flashes: 120 or 512
REC_API u32 effects_most();
REC_API u32 small_effect_places();   // 50 or SMALL_EFFECT_COUNT
REC_API u32 small_effects_most();
REC_API u32 small_effects_at();
// ENG 8006CA58, 8006CD34, 8006D21C and 8006DAAC list what a body touches in a room of 32 pointers on their caller's stack. They
// wrote on past it when more crates than that lay on top of each other, and the caller went on with what was there.
const u32 TOUCHES_MOST = 32;
REC_API u32 picture_bytes(u32 game_bytes); // the memory for one picture's drawing commands
REC_API u32 unit_return_places();
REC_API u32 unit_returns_at();
REC_API u32 unit_returns_most();
REC_API void link_places();    // ENG 80074BC4: the game has just laid out its own
REC_API u32 link_heads_at();
REC_API u32 links_at();
REC_API u32 mind_places();
REC_API u32 mind_bytes(u32 size);
REC_API bool group_full(u32 group);     // ENG 80078D34, a unit joins a group
REC_API u32 group_count(u32 group);     // ENG 80078D8C, one has left it: how many are in its list
bool animals_full(u32 type);   // is a placed unit of this type an animal, and no place left for one?
bool can_be_placed(u32 type);  // does the game know how to make one of this type that comes from no crate? Not for a few
// the computer's buddies that got stuck, after WATCHED_PLACES: 32 bytes for each unit of the teams (ai_detour.cpp)
const u32 AI_STUCK = PORT_RAM + 0x60000;
REC_API void ai_detour_reset();      // a battle is being laid out
REC_API u32 ai_gave_up(u32 unit);    // GAME 800D0528: the steps aside did not free it. Always 0, the routine's answer
// GAME 800D6F00: it is walking, with that count of being stuck. The count it is to have: 54 and it gives up
REC_API u32 ai_walks(u32 unit, u32 count);
// GAME 800D36A4: unit walks from a point to another. The first place to go to round what is in the way is written at out
// (x, y, z), which is returned; 0: as the game does
REC_API u32 ai_detour(u32 unit, u32 from, u32 to, u32 out);
// how to walk to a place that is only passed: as to any other, not until a weapon reaches it
inline u32 ai_passes(u32 walk) { return walk == 128 || walk == 210 ? 122 : walk; }
REC_API void six_menu_maps();
REC_API bool six_not_over(CPU* c);
// hud_source.cpp: the battle HUD's routines, hooked at entry (a0) and just before they return (recomp/region_*.inc),
// and the text a number of it was formatted into
enum { HUD_SRC_NONE, HUD_SRC_ICON, HUD_SRC_PODS, HUD_SRC_STATS, HUD_SRC_STATS_ICON, HUD_SRC_TIMER, HUD_SRC_MARK, HUD_SRC_RADAR, HUD_SRC_MAP, HUD_SRC_SCORES, HUD_SRC_ZONES, HUD_SRC_BARS, HUD_SRC_WORD, HUD_SRC_PAGE };
REC_API void hud_src_enter(int src, u32 a0);
REC_API void hud_src_leave(int src);
REC_API void hud_src_text(u32 str);
// hud_views.cpp: a view begins, with its camera and its player's view record (0 none)
REC_API void hud_src_view(u32 picture, u32 camera, u32 view);
// the same file: the game comes to its radar, its map of three or four views, its scores and its signs of Domination's
// zones, and the port reads from the records what is to be seen there. True: the game has nothing to draw
REC_API bool hud_radar(CPU* c);
REC_API bool hud_map(CPU* c);
REC_API bool hud_scores(CPU* c);
REC_API bool hud_zones(CPU* c);
REC_API bool hud_zones_of_view(CPU* c);
// hd_words.cpp: a routine that writes in a battle begins (HD_AT_*), HD_AT_VIEW with the view; its texts and numbers
enum { HD_AT_NONE, HD_AT_VIEW, HD_AT_SCREEN };
REC_API void hd_word_place(int at, u32 view);
REC_API void hd_word_view_end(CPU* c);
REC_API void hd_word_screen_end(CPU* c);
REC_API void hd_word_world(bool on);
REC_API void hd_word_world_end(CPU* c);
REC_API void hd_word_line(CPU* c);
REC_API void hd_word_box(int x, int y, int wide, int h);
REC_API void hd_word_box_end(CPU* c);
REC_API void hd_word_text(CPU* c, u32 pad);
REC_API void hd_word_text_end(u32 pos);
REC_API void hd_word_number(CPU* c);
REC_API void hd_word_number_end();
// hd_front.cpp: a frame of the menus begins and ends; a picture, a wide one, a bar, a line of text
REC_API void hd_front_begin();
REC_API void hd_front_end();
REC_API void hd_front_picture(CPU* c);
REC_API void hd_front_wide(CPU* c);
REC_API void hd_front_bar(CPU* c);
REC_API void hd_front_text(CPU* c);
// team_name.cpp: TEAM EDIT begins a frame
REC_API void team_name_frame(CPU* c);
// the same for a mission's words and the park (HD_BRIEFING, HD_PARK)
REC_API void hd_page_title(u32 index);
REC_API void hd_page_wrap(CPU* c);
REC_API void hd_page_briefing(CPU* c);
REC_API void hd_page_park(u32 names); // the font of the names
REC_API void hd_page_end();
REC_API void hd_page_text(CPU* c);
REC_API void hd_page_text_end(u32 pos);
REC_API void hd_page_picture(CPU* c, u32 records);
REC_API void hd_page_prompt(CPU* c);
REC_API void hd_page_turn(CPU* c, int part);
REC_API void hd_page_medal(CPU* c);
REC_API void hd_page_medal_end();
// loading_screen.cpp: a load begins, how long the game's bar is to be, the disc is done
REC_API void loading_screen_begins(int map, bool mission = false);
REC_API void loading_screen_bar(int target);
REC_API void loading_screen_disc_done();
REC_API void hud_src_bar(CPU* c); // a mission's health bar
// hd_source.cpp (trial, TB_HD): a view's drawing, a square of the ground written, the object whose parts come next, a part
REC_API void hd_src_view(u32 part_of_screen, u32 view);
REC_API void hd_src_view_end(CPU* c);
REC_API void hd_src_park();
REC_API void hd_src_park_end();
REC_API void hd_src_prop();
REC_API void hd_src_square(u32 entry);
REC_API void hd_src_object(u32 object);
REC_API void hd_src_objects_end(CPU* c); // of some kinds
REC_API void hd_src_part();
REC_API void hd_src_part_end(CPU* c);
REC_API void hd_src_mesh(CPU* c);
REC_API void hd_src_view_opens();     // the packet that gives a view its part of the screen comes next
REC_API void hd_src_ground();         // the ground's routine begins: the view's camera is set
REC_API void hd_src_ground_end(CPU* c);
REC_API void hd_src_sky();            // the game's sky of shaded cells begins
REC_API void hd_src_far();            // the game's backdrop, or the strip under the rim, begins...
REC_API void hd_src_far_end(CPU* c);  // ...and ends
// hd_effect.cpp (the same trial): a thing on the ground, a sprite at a place, the sight, a wave, a puff, a crate that has landed
REC_API void hd_fx_sprite(CPU* c);
REC_API void hd_fx_sprite_end(CPU* c);
REC_API void hd_fx_shade(CPU* c);
REC_API void hd_fx_shade_end(CPU* c);
REC_API void hd_fx_ring(CPU* c);
REC_API void hd_fx_ring_end(CPU* c);
REC_API void hd_fx_sight(CPU* c);
REC_API void hd_fx_sight_end(CPU* c);
REC_API void hd_fx_chosen(u32 corners);
REC_API void hd_fx_chosen_end(CPU*);
REC_API void hd_fx_effect(u32 effect);   // the game draws one of its effects (effects.h), which the port draws from the battle's memory
REC_API void hd_fx_small_effect(u32 effect);
REC_API void hd_fx_effect_end(CPU* c);
REC_API void hd_fx_leave_out_thing(); // the crates a pad waits for, which the port draws from the battle's memory
REC_API void hd_fx_next_crates_end(CPU* c);
// hd_over.cpp: a mark on the picture begins and ends: the binoculars' corners; the health of the one a medic or a mechanic aims at
REC_API void hd_over_sight(CPU* c);
REC_API void hd_over_sight_end(CPU* c);
REC_API void hd_over_bar(CPU* c);
REC_API void hd_over_bar_end(CPU* c);
// a routine that both the HD look and the marks hook has one return hook: the ends of both (hd_source.cpp)
REC_API void hd_all_view_end(CPU* c);
REC_API void hd_all_sight_end(CPU* c);
// battle_mouse.cpp: the mouse aims: a view's camera set; a unit with its pad read, before its pose and at the end of its
// update; the target the game found for it; the way it walks from where it looks
REC_API void mouse_aim_view(u32 player);
REC_API void mouse_aim_unit(u32 u);
REC_API u32 mouse_aim_pose(u32 u);
REC_API void mouse_aim_unit_end(CPU* c);
REC_API u32 mouse_aim_target(u32 u, u32 target);
REC_API u32 mouse_aim_step(u32 u, u32 turn);
// buddy_pick.cpp: a unit with its pad read; the buddy a player goes on to, instead of `next`
REC_API void buddy_pick_unit(u32 u);
REC_API u32 buddy_pick_next(u32 player, u32 next);
REC_API bool six_match_step();
REC_API u32 six_view();
// online, every battle: the teams' bases in a drawn order (six.cpp); called from the recompiler's patches only while
// netplay_active() or pack_fixed_starts()
REC_API bool netplay_active();
REC_API u32 netplay_frame();
// Four Fords, a 47th map in BATTLE SELECT (cdrom.cpp: built at start from the disc); called from the recompiler's
// patches (recomp.cpp: k_patches), the ones that change something only with g_extra on. extra_on: it is the map
// picked; extra_level_hash: the built level's hash (0: none)
REC_API extern bool g_extra;
REC_API bool extra_on();
REC_API u32 extra_index();   // 0: none, 1: Four Fords, 2: the 48th map
REC_API bool pack_on();      // a custom level (maps/*.tbmap) is picked
inline bool more_lists() { return pack_on() || g_battle_more; }   // this battle has the longer lists
REC_API bool pack_two_teams();      // ... made from a map with first units for two teams (BUDDIES.DAT entry 956)
int pack_team_max();                // ... and its "buddies": the most a team can have, 0 not said
REC_API bool pack_fixed_starts();   // ... and it says "starts": "fixed": team n starts at base n (six.cpp: bases_online)
REC_API u64 extra_level_hash();
// a custom level's placed vehicles (placed_tank.cpp), by the last field of their record in the PND's list: PLACED_TOYS
// follows the toys (the reader sets PLACED_TOYS_MARK in the vehicle's index until placed_tanks gives it the toys' one),
// PLACED_VEHICLE + n is vehicle n. placed_vehicle: a record is read, its type's vehicle written at `at`
const u32 PLACED_TOYS = 1, PLACED_TOYS_MARK = 0x4000, PLACED_VEHICLE = 0x100, VEHICLES = 84;
REC_API void placed_vehicle(u32 field, u32 at, u32 vehicle);
REC_API void placed_tanks();
// a turret built from crates is carried and placed by hand (turret_kit.cpp); called from the recompiler's patches
REC_API bool turret_kit(u32 crate);
REC_API u32 turret_kit_open(u32 crate, u32 flags);
REC_API u32 turret_kit_item(u32 crate, u32 item);
REC_API bool turret_kit_pack(CPU* c, u32 crate, u32 toy, u32 who);
REC_API bool turret_place(CPU* c, u32 crate, u32 toy, u32 who, u32& place);
REC_API bool turret_kit_draw(CPU* c);
REC_API void turret_team(CPU* c);
void turret_joins(u32 turret, u32 who);   // the same for the port's own code: what came out, who opened the crate, 0 either
REC_API bool turret_toy(u32 toy);     // a toy that is a turret; a computer's team may build one more (big_pad_ai.cpp)
REC_API bool turret_room(u32 team);
// a custom level's pads of 3 x 3 squares (big_pad.cpp); called from the recompiler's patches
REC_API bool big_pad();
REC_API u32 big_pad_width(u32 width);
REC_API u32 big_pad_more();
REC_API u32 big_pad_toy(u32 at);
REC_API void big_pad_toys();
REC_API void big_pad_fit();
REC_API u32 big_pad_item(u32 crate, u32 place);
REC_API void big_pad_tiles(CPU* c, u32 pad, u32 on);
REC_API u32 big_pad_tile(u32 tile, u32 first);
REC_API bool big_pad_put_down(u32 unit, s32 ahead, u32 at);
REC_API void big_pad_settle(u32 at, u32& rx, u32& rz);
REC_API u32 big_pad_reach(u32 crate, u32 axis);
REC_API bool big_pad_apart(u32 a, u32 b, u32 side);
REC_API bool big_pad_join(CPU* c, u32 crate);
// ... the computer's teams build on them (big_pad_ai.cpp)
REC_API u32 big_pad_order(u32 team, u32 order);
REC_API u32 big_pad_known(u32 order);
REC_API bool big_pad_sides(u32 order, u32& wide, u32& high, u32& deep);
REC_API bool big_pad_shape(CPU* c);
REC_API u32 big_pad_weapon(u32 weapon);
REC_API bool big_pad_red(u32 order);
REC_API bool big_pad_done(CPU* c);
REC_API u32 big_pad_break(u32 unit, u32 crate);
REC_API bool big_pad_put(CPU* c);
// The units that the rules send (sent_units.cpp)
REC_API bool sent_unit_left_out(u32 type);
REC_API u32 sent_unit_group(u32 type, u32 index);
const u32 TYPES_WITH_MOVES = PORT_RAM + 0x71000;     // u32 each: up to 62, every type there is
REC_API u32 types_with_moves_list(u32 stack_list);
// a custom level's own toys in its hidden crates (hidden_toys.cpp): the battle's list of toys gets them; the place in
// that list of the crate whose record is at rec (place: the one the game took)
REC_API void hidden_toys();
REC_API u32 hidden_toy_place(u32 rec, u32 place);
// the base a custom level's placed turret or vehicle names (the field before that one, 1 for the first; 0 none), and the
// team that starts there, or `nearest` (recomp/region_*.inc: ENG 800A5E90, 800A640C)
inline u32 placed_base(u32 field) { return field <= 6u ? field : 0u; }
REC_API u32 placed_team(u32 base, u32 nearest);
REC_API bool team_ally(u32 team, u32 other);   // two teams' records: has team the other for an ally? (GAME 800FC968)
REC_API u32 extra_file(u32 file);
u32 map_toys(u32 file, u32 toys);   // the TOYS row for a battle on this map (cdrom.cpp)
REC_API u32 extra_rec(u32 file);   // the map whose battle records BATTLE SELECT reads for file (a custom level's own, in MAPS_TABLE)
REC_API void maps_table();         // MNU 800CC0E4: the map table loaded; the copy with the custom levels' battles
// a weapon's or a shot's record with a weapon set's numbers (weapon_set.cpp): the game reads one at a time
const u32 WEAPON_SET_RECORD = PORT_RAM + 0x38000;
REC_API void weapon_set_crates();          // ENG 800A4858, before anything reads the battle's toys
REC_API void weapon_set_battle_toys();     // ENG 800A4858, after hidden_toys
REC_API void weapon_set_weapon(CPU* c);   // GAME 801044B4
REC_API void weapon_set_weapon_end(CPU* c);   // and its end
REC_API void weapon_set_shot(CPU* c);     // GAME 80107588
REC_API void weapon_set_thrown(CPU* c);   // GAME 8010BA54
REC_API void weapon_set_trail(CPU* c);          // GAME 8010BE04
REC_API void weapon_set_end_effect(CPU* c);     // GAME 8010C83C
REC_API void weapon_set_toys(CPU* c);        // ENG 80073FE4
REC_API void weapon_set_names_end(CPU* c);   // the end of ENG 800742E8
REC_API void weapon_set_sound_load(CPU* c);   // SYS 8003F8A0
// the animations of a Buddy pack that count in the rules (buddy_rules.cpp): their frames, then copies of the records of the moves
const u32 BUDDY_RULES_STATE = PORT_RAM + 0xDA000, BUDDY_RULES_STATE_BYTES = 0x10000;
REC_API void buddy_rules_battle();        // ENG 800A4568, a battle has been laid out
// power-ups made of effects (powerup_set.cpp, recomp/powerup.inc): the effects of up to 256 units, 64 bytes each
const u32 POWERUP_STATE = PORT_RAM + 0x6C000, POWERUP_STATE_BYTES = 0x4000;
REC_API extern s32 g_powerups;   // this battle has such power-ups; 0: the game's own rules, and nothing is written
REC_API void powerup_battle();
REC_API bool powerup_take(CPU* c);
REC_API void powerup_tick(u32 unit);
REC_API void powerup_drop(u32 unit);
REC_API u32 powerup_among(u32 unit, u32 own, u32 first, u32 second, u32 third);
REC_API u32 powerup_ticks(u32 unit, u32 toy);
REC_API u32 powerup_speed_of(u32 unit, u32 speed);
REC_API u32 powerup_reload_of(u32 unit, u32 ticks);
REC_API u32 powerup_damage_of(u32 unit, u32 damage);
int powerup_toy_shown(u32 unit);
// What the game's code asks of a unit, answered with the effects it has. In a battle without such power-ups each gives
// back what the game had. The two fields are unit::powerup and unit::powerup_ticks of game_records.h, which includes this file.
const u32 UNIT_POWERUP = 820, UNIT_POWERUP_TICKS = 822;
// the toy of the power-up the unit has, when the game looks for one of these toys (0: no other)
inline u16 powerup_slot(u32 unit, u32 first, u32 second = 0, u32 third = 0) {
    const u16 own = mem_read16(unit + UNIT_POWERUP);
    return g_powerups ? (u16)powerup_among(unit, own, first, second, third) : own;
}
// for how many steps of the rules it still has that power-up
inline u16 powerup_left(u32 unit, u32 toy) {
    return g_powerups ? (u16)powerup_ticks(unit, toy) : mem_read16(unit + UNIT_POWERUP_TICKS);
}
inline u32 powerup_speed(u32 unit, u32 speed) { return g_powerups ? powerup_speed_of(unit, speed) : speed; }
// the wait before its weapon shoots again; no wait stays none
inline u16 powerup_reload(u32 unit, u32 ticks) { return (u16)(g_powerups && ticks ? powerup_reload_of(unit, ticks) : ticks); }
inline u32 powerup_damage(u32 unit, u32 damage) { return g_powerups && damage ? powerup_damage_of(unit, damage) : damage; }
// The memory for what is loaded (battle_storage.cpp, recomp/battle_storage.inc): what is known of its blocks and marks; and the
// port's answers to the game's own routines that take some
const u32 STORAGE_LISTS = PORT_RAM + 0x75400, STORAGE_LISTS_BYTES = 0x1600;
REC_API void storage_begin(CPU* c);
REC_API void storage_take(CPU* c);
REC_API void storage_give_back(CPU* c);
REC_API void storage_keep_of_last(CPU* c);
REC_API void storage_begin_last_at(CPU* c);
REC_API void storage_mark(CPU* c);
REC_API void storage_back_to_mark(CPU* c);
// vehicles beside the disc's 84 (vehicle_set.cpp): their types' addresses in the battle, and the row one is made from
const u32 VEHICLES_DISC = 84, VEHICLES_NEW = 64;
const u32 VEHICLE_TYPES = PORT_RAM + 0x72000, VEHICLE_ROW = VEHICLE_TYPES + 4 * VEHICLES_NEW;   // 64 words, then 44
// a battle with more toys and vehicles than the game's lists hold (battle_toys.cpp): the places the list of toys can have,
// 13 of them the pads' (BIG_PAD_TOYS); the count and the toys after those; and where the lists made from them are then
const u32 BATTLE_TOYS = 64, BATTLE_VEHICLES = 32, BATTLE_WEAPONS = 32;
const u32 MORE_TOYS = PORT_RAM + 0x75000, BATTLE_LIST = PORT_RAM + 0x75200;   // 47 words; 256 numbers of 16 bits
REC_API u32 battle_toys_more();        // how many places the list has after the game's 18
REC_API u32 battle_toy(u32 address);        // where a place of the list is, from its address after the game's own ones
u32 toy_built_by(u32 item);            // the record of the toy that a pile of the kind `item` (from 1) builds in this battle, 0 none
const u32 SPLINTER_COLOURS = 16;       // scenery_colours.cpp: what the splinters of a broken thing of the scenery are coloured with
void splinter_colours(u32 thing, u16* colours);
REC_API void splinter_colours_at(u32 thing, u32 at);
REC_API void battle_toys_clear();      // the battle's toys were read: none of these yet
bool battle_toys_add(u32 toy);         // one more place; false: there are 64
void battle_toys_drop();               // ... and the last one added goes
u32 battle_toys_of(u32 toy_class);          // how many toys of a class the game's loaders count, for vehicles the placed ones too
REC_API u32 battle_picture(u32 found, u32 tim, u32 flags);   // SYS 80040BE4, a model's picture (tim), 0 not found loaded: another's record when there is no room
REC_API u32 battle_list(u32 frame);       // the frame a routine's list of kinds is in: its own, or for a long one the port's RAM
REC_API u32 vehicle_count();                         // 84 and the new ones
REC_API u32 vehicle_like(u32 number);                // the disc's vehicle it is made from; itself for the disc's
REC_API u32 vehicle_folder(u32 folder);              // a model's folder in BUDDIES.DAT, for a new one that of the vehicle it is like
REC_API u32 vehicle_slot(u32 slot, u32 table);       // where a type's address is, from its place in the game's table
REC_API u32 vehicle_number(u32 type);                // a type's own number: its +300 is that of the vehicle it is like
REC_API void vehicle_types_clear();                  // GAME 800F6B44
REC_API void vehicle_row_made(CPU* c);               // GAME 800F6E58
REC_API void vehicle_engine(u32 type);               // GAME 800F737C, its engine's sound; and its end
REC_API void vehicle_engine_end(u32 type);
REC_API u32 vehicle_toy(u32 number);                 // ... whose toy the type names: its own if it has one
REC_API void vehicle_sounds(CPU* c);                 // SYS 8003F6BC
REC_API void game_file_load(CPU* c);                 // SYS 8003D234, 8003D0CC (disc_files.cpp)
REC_API void game_file_size(CPU* c);                 // SYS 8003CFC0
REC_API u32 extra_type(u32 file, u32 type);
REC_API u32 extra_last(u32 type);
REC_API u32 extra_last_menu();
REC_API void extra_pick(CPU* c);
REC_API void extra_off();
REC_API void extra_label(CPU* c);
REC_API void bases_online(CPU* c);
REC_API void bases_online_end(CPU* c);
// the language set for the European disc, from the recompiler's hooks (recomp/region_pal.inc: SYS): 0 English, 1 Italian, 2 Spanish,
// whatever a story's save says; -1: the save's, or else the game's language screen (platform_common.cpp)
REC_API int rt_language();

// ------------------------------------------------------------------ control flow
REC_API void rt_call(CPU* c, u32 addr);                 // indirect / cross-overlay call
REC_API void rt_jump(CPU* c, u32 target, u32 ra_entry); // indirect jump that left the function
REC_API void rt_bios(CPU* c, u32 vector);               // A0/B0/C0 kernel call (function number in t1)
REC_API void rt_syscall(CPU* c, u32 pc);
REC_API void rt_break(CPU* c, u32 pc);
REC_API void rt_invalid(CPU* c, u32 pc);

// ------------------------------------------------------------------ tables emitted by recomp
typedef void (*RecFn)(CPU*);
struct RecFunc {
    u32 addr;
    int img;
    RecFn fn;
    u32 sig0, sig1;
};
struct RecCheck { u32 a, w; };
struct RecImage {
    const char* name;
    u32 base, end;
    int nchk;
    RecCheck chk[8];
};
#ifdef TB_ENGINE
// the game's program without the recompiled code (build_mac.sh engine, build.sh engine): that code is a library next
// to it, made from the player's disc (tools/build_module.sh) and loaded at start (game_module.cpp)
extern const RecFunc* g_rec_funcs;
extern int g_rec_func_count;
extern const RecImage* g_rec_images;
extern int g_rec_image_count;
void module_load();
#else
extern const RecFunc g_rec_funcs[];
extern const int g_rec_func_count;
extern const RecImage g_rec_images[];
extern const int g_rec_image_count;
#endif
// what the library gives the program (recomp/module/module.cpp). abi: MODULE_ABI, raised when this header changes in a
// way that code recompiled before cannot follow; region: MODULE_REGION, which both must share
// 2: the code carries the notes on fine screen positions (fine_copy, g_fine_src); without them nothing is the 3D world's
const u32 MODULE_ABI = 2;
#define MODULE_REGION "region_pal.inc"
struct RecModule {
    u32 abi;
    const char* region;
    const RecFunc* funcs;
    const int* func_count;
    const RecImage* images;
    const int* image_count;
};

// The game this build was recompiled from (g_rec_images[0] is the boot executable): its file on the disc
// ("SCES_029.86") and its code ("SCES-02986": the save folder).
const char* game_exe();
const char* game_code();
