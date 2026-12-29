// battle_load.cpp - the rewrite's battle family: a battle is loaded. All it needs is read from the disc, the level is laid
// out, and everything that counts, moves or is drawn is set back to its start. It says how far it is (loading_progress.h).
#include "battle.h"
#include "battle_routines.h"
#include "loading_progress.h"
#include "game/battle/crates/big_pad_routines.h"
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/lists.h"
#include "game/battle/models/figures.h"
#include "game/battle/rules/rules.h"
#include "pictures.h"
#include "game/battle/weapons/weapon_routines.h"
#include "game/data/disc_files.h"
#include "game/hud/big_word.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/sounds/heard.h"
#include "game/battle/sounds/sound_steps.h"
#include "game/battle/teams/teams.h"
#include "game/battle/map/team_palettes.h"
#include "game/battle/buddies/units.h"
#include "game/battle/camera/view_camera.h"
#include <initializer_list>
#include <iterator>

namespace {

void call_each(CPU* c, std::initializer_list<u32> routines) {
    for (const u32 routine : routines) call_game(c, routine);
}

// ---------------------------------------------------------------- the screen
const u32 ROUTINE_PICTURE_MEMORY = ra(0x8003C9CCu);  // (bytes): room for the drawing commands of a picture, twice
const u32 ROUTINE_SET_SCREEN = ra(0x8003C6FCu);      // (which size): and it is wiped
const u32 MENUS_BAR_IS_SHOWN = ra(0x80043C60u);      // drawn over every picture by the game
constexpr u32 BATTLE_PICTURE_BYTES = 0x238C0;
constexpr u32 BATTLE_SCREEN = 4;

void wait_for_screen(CPU* c) {
    pictures::wait_until_drawn(c);
    pictures::wait_for_vblank(c);
}

// What the menus showed is over, and there is room for the battle's pictures
void leave_the_menus(CPU* c) {
    mem_write32(MENUS_BAR_IS_SHOWN, 0);
    battle_storage::mark(battle_storage::BELOW);
    battle_storage::mark(battle_storage::ABOVE);
    call_game(c, ROUTINE_PICTURE_MEMORY, picture_bytes(BATTLE_PICTURE_BYTES));
    wait_for_screen(c);
    pictures::count_from_here();
}

// ---------------------------------------------------------------- what starts anew with every battle
const u32 BATTLE_CLOCK = ra(0x800C048Cu);            // in steps
const u32 MILLISECONDS = ra(0x800C0490u);            // how long the battle has lasted
const u32 BATTLE_WAITS = ra(0x800C0460u);            // not 0: while its only player looks about
const u32 TURNS = ra(0x800C0464u);                   // how many there have been
const u32 TURNS_PAUSED = ra(0x800C04ACu);
const u32 MATCH_STATE = ra(0x800C0480u);
constexpr u32 PLAYING = 1;
const u32 OPTIONS = ra(0x8004A9C4u);                 // namespace options
const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end
const u32 ROUTINE_PICTURES_READY = ra(0x800409E0u);  // (): the pictures of things find their places in the picture memory anew
const u32 NEXT_SMALL_PICTURE = ra(0x80048F64u);      // u8: which of 32 places for small pictures is given next
const u32 SAME_IN_BOTH_EARS = ra(0x8004A638u);       // not 0: more than one player looks on, each from elsewhere
const u32 NEXT_SOUND = ra(0x8004A678u);              // u16: which number the next one gets that is played (sound_steps.cpp)
const u32 SECONDS_FOR_VOICES = ra(0x8004A65Cu);      // u16: how long the battle has lasted (battle_sounds.cpp)
const u32 MODEL_COUNT = ra(0x800C05D4u);             // u16
const u32 MODELS = ra(0x800BE0E4u);                  // -> the models of the battle,
const u32 MODEL_GROUPS = ra(0x800BE56Cu);            // and for each group of them -> their numbers
constexpr u32 MODELS_MOST = 290, MODEL_GROUP_COUNT = 9;
const u32 BASE_SOUNDS = ra(0x800BFF64u);             // for each team: the sound its damaged base makes, 0 none
constexpr u32 BASE_SOUND_COUNT = 8;
const u32 PAD_ROWS = ra(0x8004CE38u);                // a row for each pad
constexpr u32 PAD_ROW_BYTES = 16, PAD_SMALL_MOTOR = 12, PAD_BIG_MOTOR = 13;   // u8 each

void clear_words(u32 from, u32 count) {
    for (u32 i = 0; i < count; i++) mem_write32(from + 4 * i, 0);
}

// Nothing is heard and no song is played, as the battle's own are still to be loaded
void begin_sounds() {
    music::stop();
    sounds::clear();
    mem_write16(NEXT_SOUND, 0);
    mem_write16(SECONDS_FOR_VOICES, 0);
    mem_write32(SAME_IN_BOTH_EARS, setup::views(MATCH_SETUP) > 1);
}

void nobody_has_won() {
    battle_end::state.set(BATTLE_END, 0);
    for (u32 i = 0; i < battle_end::winners.count; i++) battle_end::winners.set(BATTLE_END, i, battle_end::NO_TEAM);
    for (u32 i = 0; i < battle_end::second_list.count; i++) battle_end::second_list.set(BATTLE_END, i, battle_end::NO_TEAM);
    battle_end::turns.set(BATTLE_END, 0);
}

void begin_counting(CPU* c) {
    mem_write32(BATTLE_CLOCK, 0);
    mem_write32(MILLISECONDS, 0);
    mem_write32(BATTLE_WAITS, 0);
    nobody_has_won();
    battle::look_with_every_camera(camera::FROM_AFAR);
    call_game(c, ROUTINE_PICTURES_READY);
    mem_write8(NEXT_SMALL_PICTURE, 0);
    begin_sounds();
    mem_write16(MODEL_COUNT, 0);
    clear_words(MODELS, MODELS_MOST);
    clear_words(MODEL_GROUPS, MODEL_GROUP_COUNT);
}

}  // namespace

void battle::look_with_every_camera(u32 mode) {
    for (u32 player = 0; player < options::camera_mode.count; player++) options::camera_mode.set(OPTIONS, player, (u8)mode);
    if (g_six) six_camera_all(mode);                 // the port's fifth and sixth player
}

void motors_off() {
    constexpr u32 PADS_BY_GAME = 4;
    for (u32 pad = 0; pad < PADS_BY_GAME; pad++) {
        mem_write8(PAD_ROWS + pad * PAD_ROW_BYTES + PAD_SMALL_MOTOR, 0);
        mem_write8(PAD_ROWS + pad * PAD_ROW_BYTES + PAD_BIG_MOTOR, 0);
    }
    if (g_six) six_motors_off();
}

namespace {

// ---------------------------------------------------------------- room for all a battle holds
const u32 FORGET_UNIT_TYPES = ra(0x800C8444u);       // (): no type of unit is in this battle yet
const u32 ROUTINE_READ_LEVEL = ra(0x80083304u);      // (the map): what the level's file says of the whole battle
const u32 LIST_UNITS = ra(0x800E3400u), LIST_CRATES = ra(0x800E449Cu), LIST_CLIPS = ra(0x800960B4u);
const u32 LIST_WEAPONS = ra(0x80102FD4u), LIST_SHOTS = ra(0x80106D84u), LIST_GOALS = ra(0x800CEC94u);
const u32 LIST_EFFECTS = ra(0x800841DCu), LIST_SPECIAL_CRATES = ra(0x800EA830u);
const u32 LIST_TOYS_OUT = ra(0x800729B0u);
const u32 ROUTINE_BEGIN_TEAM = ra(0x80078A7Cu);      // (its record, its number)
const u32 BEGIN_COUNTS = ra(0x8007B2A0u);            // (): what each player's team has done
const u32 BEGIN_SECTORS = ra(0x8006C32Cu), BEGIN_SCENERY = ra(0x800907FCu);

// Each kind of thing gets its list, all empty; the teams and the groups of the level too. The order counts: it is that of
// their rows in the memory
void make_lists(CPU* c) {
    constexpr u32 STORE_PLACES = 12000;
    call_game(c, FORGET_UNIT_TYPES);
    call_game(c, ROUTINE_READ_LEVEL, setup::map(MATCH_SETUP));
    lists::begin_store(STORE_PLACES);
    figures::begin_battle_of_bones();
    figures::begin_battle_of_figures();
    lists::begin_battle_of_watchers();
    call_each(c, {LIST_UNITS, LIST_CRATES, LIST_CLIPS, LIST_WEAPONS, LIST_SHOTS, LIST_GOALS});
    rules::list_vehicles();
    call_each(c, {LIST_EFFECTS, LIST_SPECIAL_CRATES});
    for (u32 number = 0; number < TEAM_PLACES; number++) call_game(c, ROUTINE_BEGIN_TEAM, team_at(number), number);
    call_each(c, {LIST_TOYS_OUT, BEGIN_COUNTS});
    lists::trim_store();
    call_each(c, {BEGIN_SECTORS, BEGIN_SCENERY});
}

// ---------------------------------------------------------------- the pictures every battle has
const u32 ROUTINE_READ_PICTURES = ra(0x800A35ECu);   // (options::language): the pictures of the screen, those with words in it
const u32 FIND_DIGITS = ra(0x80094DECu), FIND_BUBBLES = ra(0x8007BA00u), FIND_TARGETS = ra(0x8009F6B4u);   // among those pictures
const u32 FIND_RADAR = ra(0x8008C728u), FIND_DEMO_SIGN = ra(0x8008F7E0u);
const u32 ROUTINE_READ_GROUND = ra(0x800A7CECu);     // (a file): the map's ground and what stands on it
constexpr u32 VIEWS_WITH_RADAR = 2;                  // at most
constexpr u32 FIRST_GROUND_FILE = 513;

void read_pictures(CPU* c) {
    call_game(c, ROUTINE_READ_PICTURES, options::language(OPTIONS));
    call_each(c, {FIND_DIGITS, FIND_BUBBLES, FIND_TARGETS});
    if (setup::views(MATCH_SETUP) <= VIEWS_WITH_RADAR) call_game(c, FIND_RADAR);
}

// Until the battle is made ready, which gives them those chosen in the menus
void first_colours() {
    constexpr u32 COLOURS[] = {0, 7, 2, 8};
    for (u32 i = 0; i < std::size(COLOURS); i++) team::colour.set(team_at(i), COLOURS[i]);
}

void read_ground(CPU* c) {
    {
        const battle_storage::ForAWhile memory;
        call_game(c, ROUTINE_READ_GROUND, FIRST_GROUND_FILE + setup::map(MATCH_SETUP));
    }
    call_game(c, FIND_DEMO_SIGN);
}

// ---------------------------------------------------------------- the level
const u32 LAY_LEVEL_OUT = ra(0x800702F4u);           // (the map, the levels): the level's own part of the file
const u32 LIST_UNIT_TYPES = ra(0x800E2BB8u);         // (their rows): these list the types the battle needs
const u32 LIST_VEHICLE_TYPES = ra(0x800F6B44u);
const u32 LIST_WEAPON_TYPES = ra(0x80103DF0u);
const u32 LIST_SHOT_TYPES = ra(0x80107214u);
const u32 MARK_UNIT_TYPES = ra(0x800E3EE4u);         // (): those that need their model and their mind
const u32 MAKE_MOVES = ra(0x800958A4u);              // (their rows): each type of unit gets its moves
const u32 NAME_TOYS = ra(0x800742E8u);               // ()
const u32 READ_MINDS = ra(0x800834BCu);              // (a file): how the computer's units think
constexpr u32 FILE_LEVELS = 956, FILE_BALL_MINDS = 958, FIRST_MINDS_FILE = 959;

void read_level(CPU* c) {
    enum Part : u32 { LEVELS, UNITS, VEHICLES, WEAPONS, SHOTS, MOVES };
    const battle_storage::ForAWhile memory;
    const u32 file = load_disc_file(FILE_LEVELS, battle_storage::ABOVE);
    call_game(c, LAY_LEVEL_OUT, setup::map(MATCH_SETUP), parted_file::part(file, LEVELS));
    call_game(c, LIST_UNIT_TYPES, parted_file::part(file, UNITS));
    weapon_set_crates();                             // the toys are known, the vehicles' models not loaded yet
    placed_tanks();
    hidden_toys();
    weapon_set_battle_toys();
    big_pad_fit();
    call_game(c, LIST_VEHICLE_TYPES, parted_file::part(file, VEHICLES));
    call_game(c, LIST_WEAPON_TYPES, parted_file::part(file, WEAPONS));
    call_game(c, LIST_SHOT_TYPES, parted_file::part(file, SHOTS));
    call_game(c, MARK_UNIT_TYPES);
    call_game(c, MAKE_MOVES, parted_file::part(file, MOVES));
}

void read_minds(CPU* c) {
    const bool ball = setup::has(MATCH_SETUP, battle_trait::BALL);
    call_game(c, READ_MINDS, load_disc_file(ball ? FILE_BALL_MINDS : FIRST_MINDS_FILE + setup::map(MATCH_SETUP), battle_storage::ABOVE));
}

// ---------------------------------------------------------------- models and effects
const u32 GIVE_TOYS_ICONS = ra(0x800740BCu), READ_MODELS = ra(0x800A401Cu);
const u32 READ_CLIPS = ra(0x800962ACu);              // the units' moves
const u32 FINISH_WEAPON_TYPES = ra(0x8010341Cu), READ_WEAPON_MODELS = ra(0x801031C4u);
const u32 FINISH_VEHICLE_TYPES = ra(0x800F5D78u), FIND_PROPELLERS = ra(0x800F6870u), READ_POWERUP_MODELS = ra(0x8008364Cu);
const u32 ROUTINE_FIND_CRATE_PICTURES = ra(0x8009AFB0u); // (how much further on their colours are)
constexpr u32 FIRST_MAP_OF_OTHER_CRATES = 29, LAST_MAP_OF_OTHER_CRATES = 31, OTHER_CRATE_COLOURS = 3;

void read_models(CPU* c) {
    sounds::load();
    call_game(c, GIVE_TOYS_ICONS);
    loading::go_on(10);
    call_game(c, READ_MODELS);
    loading::go_on(10);
    call_each(c, {READ_CLIPS, FINISH_WEAPON_TYPES, READ_WEAPON_MODELS, FINISH_VEHICLE_TYPES, FIND_PROPELLERS,
                  READ_POWERUP_MODELS});
    loading::go_on(10);
    battle::read_words();
    const u32 map = setup::map(MATCH_SETUP);
    const bool others = map >= FIRST_MAP_OF_OTHER_CRATES && map <= LAST_MAP_OF_OTHER_CRATES;
    call_game(c, ROUTINE_FIND_CRATE_PICTURES, others ? OTHER_CRATE_COLOURS : 0);
}

// ---------------------------------------------------------------- the teams, the views and the music
const u32 CLEAR_PARTS_OF_SCREEN = ra(0x800ACCC4u), SET_CAMERAS_BACK = ra(0x800A1C48u), BEGIN_FIRST_VIEW = ra(0x8009F62Cu);

// How many teams there are as long as the level has not said it: a match has two at least
void count_teams() {
    constexpr u32 LEAST = 2;
    const u32 views = setup::views(MATCH_SETUP);
    mem_write32(TEAM_COUNT, g_six ? MOST_TEAMS : views < LEAST ? LEAST : views);
}

const u32 ROUTINE_BEGIN_TEAMS = ra(0x8007075Cu);     // (the map): each team, with its pad, its base and its first units
const u32 PLACE_UNITS = ra(0x8006F5E4u), LAY_TOYS_DOWN = ra(0x80071650u), PLACE_VEHICLES = ra(0x800A8780u);   // (): the level's own

} // namespace

void battle::bring_people(CPU* c) {
    if (g_six) six_pad_index(c);                     // the port's: which pad each of six players has
    view_ours::give_views(c);
    call_game(c, ROUTINE_BEGIN_TEAMS, setup::map(MATCH_SETUP));
    call_each(c, {PLACE_UNITS, LAY_TOYS_DOWN, PLACE_VEHICLES});
    rules::load_script(c);                           // what the level asks for
}

namespace {

const u32 SONG_OF_LEVEL = ra(0x800BE808u);           // u8

struct Song { const char* file; u32 number; };

Song song_of_battle() {
    constexpr u32 FINALE = 32, FINALE_SONG = 5, BOSS_MAPS[] = {4, 14, 30}, BOSS_SONG = 7;
    const u32 map = setup::map(MATCH_SETUP);
    if (map == FINALE) return {"TEAMBUDM", FINALE_SONG};
    for (const u32 boss_map : BOSS_MAPS)
        if (map == boss_map) return {"TEAMBUDM", BOSS_SONG};
    return {"TEAMBUDG", mem_read8(SONG_OF_LEVEL)};
}

void play_music(CPU* c) {
    if (options::other_music(OPTIONS)) return;       // a second file of songs, which this disc does not have
    const Song song = song_of_battle();
    music::play(song.file, song.number, music::AGAIN_AND_AGAIN);
}

void start_the_clock(CPU* c) {
    wait_for_screen(c);
    pictures::begin_rhythm();
    mem_write32(MATCH_STATE, PLAYING);
    mem_write32(TURNS_PAUSED, 0);
    mem_write32(TURNS, 0);
    constexpr s16 NO_TIME_LIMIT = -1;
    const bool for_points = setup::points_limit(MATCH_SETUP) >= 0;
    setup::steps_left.set(MATCH_SETUP, for_points ? NO_TIME_LIMIT : setup::time_limit(MATCH_SETUP));
}

void say_ready(CPU* c) {
    big_word::find_pictures(c);
    buddy_rules_battle();                            // the battle has been laid out: a Buddy pack's animations that count
    for (u32 i = 0; i < setup::players(MATCH_SETUP); i++) big_word::say(big_word::READY, view_link::view(view_link_at(i)));
}

// ---------------------------------------------------------------- the scenery, and the picture of what a mission counts
const u32 RUIN_BASES = ra(0x80092CB4u);              // (): on some maps they are in ruins from the start
const u32 SET_UP_GOALS = ra(0x80092D58u);            // (): the scenery round each goal gets the colour of its team
const u32 ROUTINE_FIND_PICTURE = ra(0x8004126Cu);    // (its name, 1: it may be lacking) -> it, 0 none
const u32 COUNTED_PICTURE = ra(0x800C04A4u);         // -> beside the counter of a mission
const u32 SONG_IS_CHOSEN = ra(0x800C04A8u);
const u32 PICTURE_OF_RUBBISH = ra(0x80054010u), PICTURE_OF_LANTERN = ra(0x80054018u), PICTURE_OF_ANKH = ra(0x80054024u);

void set_up_scenery(CPU* c) {
    constexpr u32 MAPS_IN_RUINS[] = {4, 14, 22, 29, 30};
    for (const u32 map : MAPS_IN_RUINS)
        if (setup::map(MATCH_SETUP) == map) call_game(c, RUIN_BASES);
    if (setup::has(MATCH_SETUP, battle_trait::BALL)) call_game(c, SET_UP_GOALS);
    team_palettes::make_for_scenery(c);
}

// ---------------------------------------------------------------- the pads
const u32 ROUTINE_READ_PADS = ra(0x80041614u);       // ()
const u32 PADS_THERE = ra(0x8004A98Cu);              // u8 for each pad:
constexpr u32 PADS = 8, IS_THERE = 1, IS_PLAYED_WITH = 4, IS_MISSED = 8;
const u32 PORTS_WITH_FOUR = ra(0x8004CED0u);         // u8: a bit for each of the console's two ports that has room for four pads;
constexpr u32 PORTS = 0x0F, AS_IT_BEGAN = 4;         // and so many bits further up, how it was when the battle began

// Which pads the battle is played with. One that goes away from now on stops it (match_turn.cpp)
void note_pads(CPU* c) {
    call_game(c, ROUTINE_READ_PADS);
    for (u32 pad = 0; pad < PADS; pad++) mem_write8(PADS_THERE + pad, mem_read8(PADS_THERE + pad) & IS_THERE);
    const u32 players = setup::players(MATCH_SETUP);
    for (u32 i = 0; i < players; i++) {
        const u32 pad = view::pad(view_link::view(view_link_at(i))), what = mem_read8(PADS_THERE + pad);
        mem_write8(PADS_THERE + pad, (u8)(what | (what & IS_THERE || pad < players ? IS_PLAYED_WITH : IS_MISSED)));
    }
    const u32 ports = mem_read8(PORTS_WITH_FOUR);
    mem_write8(PORTS_WITH_FOUR, (u8)(ports << AS_IT_BEGAN | (ports & PORTS)));
}

// ---------------------------------------------------------------- what a mission counts
u32 name_of_counted_picture() {
    switch (setup::map(MATCH_SETUP)) {
    case 1: case 45: return PICTURE_OF_RUBBISH;
    case 19: case 37: return PICTURE_OF_LANTERN;
    default: return PICTURE_OF_ANKH;
    }
}

}  // namespace

void battle::load(CPU* c) {
    if (g_six) six_humans(c);                        // a battle of more than four: how many play
    const InsideTheStep step(c, ra(0x800A4594u));
    const loading::Load load(setup::map(MATCH_SETUP));
    leave_the_menus(c);
    begin_counting(c);
    loading::go_on(20);
    read_pictures(c);
    {
        const battle_storage::ForAWhile memory;
        loading::go_on(20);
        make_lists(c);
    }
    first_colours();
    loading::go_on(20);
    read_ground(c);
    loading::go_on(20);
    {
        const battle_storage::ForAWhile memory;
        make_ready(c);
    }
    loading::go_on(5);
    read_level(c);
    {
        const battle_storage::ForAWhile memory;
        call_game(c, NAME_TOYS);
        read_minds(c);
    }
    loading::go_on(10);
    read_models(c);
    battle_storage::back_to_mark(battle_storage::ABOVE);     // all that was taken there since the loading began
    count_teams();
    call_game(c, ROUTINE_SET_SCREEN, BATTLE_SCREEN);
    call_each(c, {CLEAR_PARTS_OF_SCREEN, SET_CAMERAS_BACK, BEGIN_FIRST_VIEW});
    bring_people(c);
    play_music(c);
    start_the_clock(c);
    say_ready(c);
    motors_off();
    for (u32 i = 0; i < BASE_SOUND_COUNT; i++) mem_write32(BASE_SOUNDS + 4 * i, 0);
    set_up_scenery(c);
    mem_write32(COUNTED_PICTURE, call_game(c, ROUTINE_FIND_PICTURE, name_of_counted_picture(), 1));
    mem_write32(SONG_IS_CHOSEN, 0);
    note_pads(c);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/battle_steps.inc)
u32 battle_load(CPU* c) { battle::load(c); return 0; }                                        // ENG 800A4568
void battle_people(CPU* c) { battle::bring_people(c); }                                       // ENG 800A4CEC
void words_make_ready(CPU*) { battle::read_words(); }                                         // ENG 800AE10C
