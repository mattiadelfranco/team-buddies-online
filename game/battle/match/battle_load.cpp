// battle_load.cpp - the rewrite's battle family: a battle is loaded. All it needs is read from the disc, the level is laid
// out, and everything that counts, moves or is drawn is set back to its start. The bar on the screen goes on meanwhile.
#include "game/hud/big_word.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"
#include "game/battle/camera/view_camera.h"
#include <initializer_list>
#include <iterator>

namespace {

// ---------------------------------------------------------------- memory, files and the bar
const u32 ROUTINE_KEEP_MEMORY = ra(0x8003D754u);     // (which end of it): what is taken there from now on ...
const u32 ROUTINE_GIVE_MEMORY = ra(0x8003D7B4u);     // (which end of it): ... is free again
const u32 ROUTINE_READ_FILE = ra(0x8003D0CCu);       // (which of the disc's files, at which end of the memory) -> where it is
const u32 ROUTINE_END_LOADING = ra(0x8003D084u);     // (): waits until it is there
constexpr u32 FIRST_END = 0, LAST_END = 1;
const u32 ROUTINE_GO_ON_WITH_BAR = ra(0x8003B19Cu);  // (how much further)

// What is taken from the last end of the memory goes back when this ends
class ForAWhile {
public:
    explicit ForAWhile(CPU* c) : cpu_(c) { call_game(c, ROUTINE_KEEP_MEMORY, LAST_END); }
    ~ForAWhile() { call_game(cpu_, ROUTINE_GIVE_MEMORY, LAST_END); }
    ForAWhile(const ForAWhile&) = delete;
    ForAWhile& operator=(const ForAWhile&) = delete;

private:
    CPU* cpu_;
};

u32 read_file(CPU* c, u32 number) {
    const u32 file = call_game(c, ROUTINE_READ_FILE, number, LAST_END);
    call_game(c, ROUTINE_END_LOADING);
    return file;
}

void bar(CPU* c, u32 further) { call_game(c, ROUTINE_GO_ON_WITH_BAR, further); }

void call_each(CPU* c, std::initializer_list<u32> routines) {
    for (const u32 routine : routines) call_game(c, routine);
}

// ---------------------------------------------------------------- the picture while it loads
const u32 ROUTINE_PICTURE_MEMORY = ra(0x8003C9CCu);  // (bytes): room for the drawing commands of a picture, twice
const u32 ROUTINE_SHOW_LOADING = ra(0x8003ABB8u);    // (0): the picture with the bar
const u32 ROUTINE_WAIT_DRAWN = ra(0x8001BC08u);      // (0): until all is drawn,
const u32 ROUTINE_WAIT_VBLANK = ra(0x800205ACu);     // (0): and until the screen begins its next picture
const u32 ROUTINE_BEGIN_BAR = ra(0x8003AF1Cu);
const u32 ROUTINE_END_BAR = ra(0x8003B070u);
const u32 ROUTINE_WIPE_PICTURES = ra(0x8003CE14u);   // (0): both of them
const u32 ROUTINE_SET_SCREEN = ra(0x8003C6FCu);      // (which size)
const u32 BAR_IS_SHOWN = ra(0x80043C60u);
const u32 VBLANKS_OF_PICTURE = ra(0x8004906Cu);      // u8: how many there have been since the last picture,
const u32 VBLANKS_WANTED = ra(0x80049074u);          // u8: how many there are to be, at least,
const u32 VBLANKS_BEFORE = ra(0x80049190u);          // u8: and how many the one before took
constexpr u32 LOADING_PICTURE_BYTES = 10400, BATTLE_PICTURE_BYTES = 0x238C0;
constexpr u32 BATTLE_SCREEN = 4;

void wait_for_screen(CPU* c) {
    call_game(c, ROUTINE_WAIT_DRAWN, 0);
    call_game(c, ROUTINE_WAIT_VBLANK, 0);
}

void begin_loading_picture(CPU* c) {
    call_game(c, ROUTINE_KEEP_MEMORY, FIRST_END);
    call_game(c, ROUTINE_PICTURE_MEMORY, LOADING_PICTURE_BYTES);
    call_game(c, ROUTINE_SHOW_LOADING, 0);
    call_game(c, ROUTINE_GIVE_MEMORY, FIRST_END);
    call_game(c, ROUTINE_KEEP_MEMORY, FIRST_END);
    call_game(c, ROUTINE_KEEP_MEMORY, LAST_END);
    call_game(c, ROUTINE_PICTURE_MEMORY, picture_bytes(BATTLE_PICTURE_BYTES));
    wait_for_screen(c);
    mem_write8(VBLANKS_OF_PICTURE, 0);
    call_game(c, ROUTINE_BEGIN_BAR);
}

// ---------------------------------------------------------------- what starts anew with every battle
const u32 BATTLE_CLOCK = ra(0x800C048Cu);            // in steps
const u32 MILLISECONDS = ra(0x800C0490u);            // how long the battle has lasted
const u32 BATTLE_WAITS = ra(0x800C0460u);            // not 0: while its only player looks about
const u32 TURNS = ra(0x800C0464u);                   // how many there have been
const u32 TURNS_PAUSED = ra(0x800C04ACu);
const u32 MATCH_STATE = ra(0x800C0480u);
constexpr u32 PLAYING = 1;
const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end
const u32 ROUTINE_CAMERA_OPTION = ra(0x80043A94u);   // (camera::mode, a player): as if chosen in the options
const u32 ROUTINE_TEXTS_READY = ra(0x800409E0u);     // (): how texts are written
const u32 ROUTINE_SOUND_CHIP_READY = ra(0x8003D940u);
const u32 NEXT_SMALL_PICTURE = ra(0x80048F64u);      // u8: which of 32 places for small pictures is given next
const u32 SAME_IN_BOTH_EARS = ra(0x8004A638u);       // not 0: more than one player looks on, each from elsewhere
const u32 MODEL_COUNT = ra(0x800C05D4u);             // u16
const u32 MODELS = ra(0x800BE0E4u);                  // -> the models of the battle,
const u32 MODEL_GROUPS = ra(0x800BE56Cu);            // and for each group of them -> their numbers
constexpr u32 MODELS_MOST = 290, MODEL_GROUP_COUNT = 9;
const u32 ROUTINE_FILL_WORDS = ra(0x8003D8E8u);      // (from where, with what, how many)
const u32 BASE_SOUNDS = ra(0x800BFF64u);             // for each team: the sound its damaged base makes, 0 none
constexpr u32 BASE_SOUND_COUNT = 8;
const u32 PAD_ROWS = ra(0x8004CE38u);                // a row for each pad
constexpr u32 PAD_ROW_BYTES = 16, PAD_SMALL_MOTOR = 12, PAD_BIG_MOTOR = 13;   // u8 each

void clear_words(CPU* c, u32 from, u32 count) {
    c->r[6] = count;
    call_game(c, ROUTINE_FILL_WORDS, from, 0);
}

void nobody_has_won() {
    battle_end::state.set(BATTLE_END, 0);
    for (u32 i = 0; i < battle_end::winners.count; i++) battle_end::winners.set(BATTLE_END, i, battle_end::NO_TEAM);
    for (u32 i = 0; i < battle_end::second_list.count; i++) battle_end::second_list.set(BATTLE_END, i, battle_end::NO_TEAM);
    battle_end::turns.set(BATTLE_END, 0);
}

void begin_counting(CPU* c) {
    constexpr u32 PLAYERS_BY_GAME = 4;
    mem_write32(BAR_IS_SHOWN, 1);
    mem_write32(BATTLE_CLOCK, 0);
    mem_write32(MILLISECONDS, 0);
    mem_write32(BATTLE_WAITS, 0);
    nobody_has_won();
    for (u32 player = 0; player < (g_six ? MOST_PLAYERS : PLAYERS_BY_GAME); player++)
        call_game(c, ROUTINE_CAMERA_OPTION, camera::FROM_AFAR, player);
    call_game(c, ROUTINE_TEXTS_READY);
    mem_write8(NEXT_SMALL_PICTURE, 0);
    call_game(c, ROUTINE_SOUND_CHIP_READY);
    if (setup::views(MATCH_SETUP) > 1) mem_write32(SAME_IN_BOTH_EARS, 1);
    mem_write16(MODEL_COUNT, 0);
    clear_words(c, MODELS, MODELS_MOST);
    clear_words(c, MODEL_GROUPS, MODEL_GROUP_COUNT);
}

}  // namespace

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
const u32 ROUTINE_BEGIN_STORE = ra(0x80074870u);     // (bytes): the store the rows of every list come from,
const u32 TRIM_STORE = ra(0x800748D4u);              // (): and what is left of it goes back
const u32 ROUTINE_KEEP_FOR_BATTLE = ra(0x8003D868u); // (which end of the memory): what has been taken there stays,
const u32 ROUTINE_LET_GO_AGAIN = ra(0x8003D89Cu);    // (which end of the memory): and from now on it no longer does
const u32 LIST_PICTURES = ra(0x800ADF6Cu), LIST_MODELS = ra(0x800ADA40u), LIST_WATCHERS = ra(0x80074BC4u);
const u32 LIST_UNITS = ra(0x800E3400u), LIST_CRATES = ra(0x800E449Cu), LIST_CLIPS = ra(0x800960B4u);
const u32 LIST_WEAPONS = ra(0x80102FD4u), LIST_SHOTS = ra(0x80106D84u), LIST_GOALS = ra(0x800CEC94u);
const u32 LIST_VEHICLES = ra(0x800F22FCu), LIST_EFFECTS = ra(0x800841DCu), LIST_SPECIAL_CRATES = ra(0x800EA830u);
const u32 LIST_TOYS_OUT = ra(0x800729B0u);
const u32 ROUTINE_BEGIN_TEAM = ra(0x80078A7Cu);      // (its record, its number)
const u32 BEGIN_COUNTS = ra(0x8007B2A0u);            // (): what each player's team has done
const u32 BEGIN_SECTORS = ra(0x8006C32Cu), BEGIN_SCENERY = ra(0x800907FCu);

// Each kind of thing gets its list, all empty; the teams and the groups of the level too. The order counts: it is that of
// their rows in the memory
void make_lists(CPU* c) {
    constexpr u32 STORE_BYTES = 12000;
    call_game(c, FORGET_UNIT_TYPES);
    call_game(c, ROUTINE_READ_LEVEL, setup::map(MATCH_SETUP));
    call_game(c, ROUTINE_BEGIN_STORE, STORE_BYTES);
    call_game(c, ROUTINE_KEEP_FOR_BATTLE, FIRST_END);
    call_each(c, {LIST_PICTURES, LIST_MODELS, LIST_WATCHERS, LIST_UNITS, LIST_CRATES, LIST_CLIPS, LIST_WEAPONS, LIST_SHOTS, LIST_GOALS,
                  LIST_VEHICLES, LIST_EFFECTS, LIST_SPECIAL_CRATES});
    for (u32 number = 0; number < TEAM_PLACES; number++) call_game(c, ROUTINE_BEGIN_TEAM, team_at(number), number);
    call_each(c, {LIST_TOYS_OUT, BEGIN_COUNTS});
    call_game(c, ROUTINE_LET_GO_AGAIN, FIRST_END);
    call_each(c, {TRIM_STORE, BEGIN_SECTORS, BEGIN_SCENERY});
}

// ---------------------------------------------------------------- the pictures every battle has
const u32 OPTIONS = ra(0x8004A9C4u);                 // namespace options
const u32 ROUTINE_READ_PICTURES = ra(0x800A35ECu);   // (options::language): the pictures of the screen, those with words in it
const u32 FIND_DIGITS = ra(0x80094DECu), FIND_BUBBLES = ra(0x8007BA00u), FIND_TARGETS = ra(0x8009F6B4u);   // among those pictures
const u32 FIND_RADAR = ra(0x8008C728u), FIND_DEMO_SIGN = ra(0x8008F7E0u);
const u32 READ_TUTORIAL = ra(0x8011B22Cu), BEGIN_TUTORIAL = ra(0x8011B444u);
const u32 ROUTINE_READ_GROUND = ra(0x800A7CECu);     // (a file): the map's ground and what stands on it
const u32 MAKE_BATTLE_READY = ra(0x800A69D0u);       // battle_steps.cpp
constexpr u32 VIEWS_WITH_RADAR = 2;                  // at most
constexpr u32 FIRST_GROUND_FILE = 513;

void read_pictures(CPU* c) {
    call_game(c, ROUTINE_READ_PICTURES, options::language(OPTIONS));
    call_each(c, {FIND_DIGITS, FIND_BUBBLES, FIND_TARGETS});
    if (setup::views(MATCH_SETUP) <= VIEWS_WITH_RADAR) call_game(c, FIND_RADAR);
    if (setup::tutorial(MATCH_SETUP)) call_game(c, READ_TUTORIAL);
}

// Until the battle is made ready, which gives them those chosen in the menus
void first_colours() {
    constexpr u32 COLOURS[] = {0, 7, 2, 8};
    for (u32 i = 0; i < std::size(COLOURS); i++) team::colour.set(team_at(i), COLOURS[i]);
}

void read_ground(CPU* c) {
    {
        const ForAWhile memory(c);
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
    const ForAWhile memory(c);
    const u32 file = read_file(c, FILE_LEVELS);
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
    call_game(c, READ_MINDS, read_file(c, ball ? FILE_BALL_MINDS : FIRST_MINDS_FILE + setup::map(MATCH_SETUP)));
}

// ---------------------------------------------------------------- models and effects
const u32 READ_SOUNDS = ra(0x8003DA74u), GIVE_TOYS_ICONS = ra(0x800740BCu), READ_MODELS = ra(0x800A401Cu);
const u32 READ_CLIPS = ra(0x800962ACu);              // the units' moves
const u32 FINISH_SHOT_TYPES = ra(0x80107180u), FINISH_WEAPON_TYPES = ra(0x8010341Cu), READ_WEAPON_MODELS = ra(0x801031C4u);
const u32 FINISH_VEHICLE_TYPES = ra(0x800F5D78u), FIND_PROPELLERS = ra(0x800F6870u), READ_POWERUP_MODELS = ra(0x8008364Cu);
const u32 ROUTINE_READ_WORDS = ra(0x80043860u);      // (): the game's words, in the player's language
const u32 PAUSE_PAGE = ra(0x800BC2A4u), PAUSE_ROW = ra(0x800BC2A0u);   // where the pause menu is: u32, and u16
const u32 ROUTINE_FIND_CRATE_PICTURES = ra(0x8009AFB0u); // (how much further on their colours are)
constexpr u32 FIRST_MAP_OF_OTHER_CRATES = 29, LAST_MAP_OF_OTHER_CRATES = 31, OTHER_CRATE_COLOURS = 3;

} // namespace

// ENG 800AE10C (): the words of the battle are read, and the pause menu will open at its beginning
void words_make_ready(CPU* c) {
    mem_write32(PAUSE_PAGE, 0);
    mem_write16(PAUSE_ROW, 0);
    call_game(c, ROUTINE_READ_WORDS);
}

namespace {

void read_models(CPU* c) {
    call_each(c, {READ_SOUNDS, GIVE_TOYS_ICONS});
    bar(c, 10);
    call_game(c, READ_MODELS);
    bar(c, 10);
    call_each(c, {READ_CLIPS, FINISH_SHOT_TYPES, FINISH_WEAPON_TYPES, READ_WEAPON_MODELS, FINISH_VEHICLE_TYPES, FIND_PROPELLERS,
                  READ_POWERUP_MODELS});
    bar(c, 10);
    words_make_ready(c);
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
const u32 LOAD_SCRIPT = ra(0x8006FDA8u);             // (): what the level asks for

} // namespace

// ENG 800A4CEC (): the players get their views, and all that is there from the start comes
void battle_people(CPU* c) {
    if (g_six) six_pad_index(c);                     // the port's: which pad each of six players has
    view_ours::give_views(c);
    if (!setup::tutorial(MATCH_SETUP)) call_game(c, ROUTINE_BEGIN_TEAMS, setup::map(MATCH_SETUP));
    call_each(c, {PLACE_UNITS, LAY_TOYS_DOWN, PLACE_VEHICLES, LOAD_SCRIPT});
}

namespace {

const u32 ROUTINE_LOAD_MUSIC = ra(0x8003E7C0u);      // (its file's name, which of the disc's music)
const u32 ROUTINE_PLAY_MUSIC = ra(0x8003E838u);      // (which song of the file, 1: again and again)
const u32 SONG_OF_LEVEL = ra(0x800BE808u);           // u8
const u32 MISSION_MUSIC = ra(0x80053FE0u), GAME_MUSIC = ra(0x80053FF0u), OTHER_MUSIC = ra(0x80054000u);   // names of files

struct Music { u32 file, folder, song; };

Music music_of_battle() {
    constexpr u32 FINALE = 32, FINALE_SONG = 5, BOSS_MAPS[] = {4, 14, 30}, BOSS_SONG = 7;
    const u32 map = setup::map(MATCH_SETUP);
    if (map == FINALE) return {MISSION_MUSIC, 0, FINALE_SONG};
    for (const u32 boss_map : BOSS_MAPS)
        if (map == boss_map) return {MISSION_MUSIC, 0, BOSS_SONG};
    if (!options::other_music(OPTIONS)) return {GAME_MUSIC, 0, mem_read8(SONG_OF_LEVEL)};
    return {OTHER_MUSIC, 2, mem_read8(SONG_OF_LEVEL)};
}

void play_music(CPU* c) {
    const Music music = music_of_battle();
    call_game(c, ROUTINE_LOAD_MUSIC, music.file, music.folder);
    call_game(c, ROUTINE_PLAY_MUSIC, music.song, 1);
}

constexpr u32 VBLANKS_FOR_A_PICTURE = 2;            // 25 pictures a second

void start_the_clock(CPU* c) {
    call_game(c, ROUTINE_KEEP_FOR_BATTLE, FIRST_END);
    call_game(c, ROUTINE_KEEP_FOR_BATTLE, LAST_END);
    wait_for_screen(c);
    mem_write8(VBLANKS_WANTED, VBLANKS_FOR_A_PICTURE);
    mem_write8(VBLANKS_OF_PICTURE, 0);
    mem_write8(VBLANKS_BEFORE, 0);
    mem_write32(MATCH_STATE, PLAYING);
    mem_write32(TURNS_PAUSED, 0);
    mem_write32(TURNS, 0);
    if (setup::tutorial(MATCH_SETUP)) call_game(c, BEGIN_TUTORIAL);
    constexpr s16 NO_TIME_LIMIT = -1;
    const bool for_points = setup::points_limit(MATCH_SETUP) >= 0;
    setup::steps_left.set(MATCH_SETUP, for_points ? NO_TIME_LIMIT : setup::time_limit(MATCH_SETUP));
}

void say_ready(CPU* c) {
    big_word::find_pictures(c);
    buddy_rules_battle();                            // the battle has been laid out: a Buddy pack's animations that count
    if (setup::tutorial(MATCH_SETUP)) return;
    for (u32 i = 0; i < setup::players(MATCH_SETUP); i++) big_word::say(big_word::READY, view_link::view(view_link_at(i)));
}

// ---------------------------------------------------------------- the scenery, and the picture of what a mission counts
const u32 RUIN_BASES = ra(0x80092CB4u);              // (): on some maps they are in ruins from the start
const u32 SET_UP_GOALS = ra(0x80092D58u);            // (): the scenery round each goal gets the colour of its team
const u32 ROUTINE_FIND_PICTURE = ra(0x8004126Cu);    // (its name, 1: it may be lacking) -> it, 0 none
const u32 COUNTED_PICTURE = ra(0x800C04A4u);         // -> beside the counter of a mission
const u32 SONG_IS_CHOSEN = ra(0x800C04A8u);
const u32 PICTURE_OF_RUBBISH = ra(0x80054010u), PICTURE_OF_LANTERN = ra(0x80054018u), PICTURE_OF_ANKH = ra(0x80054024u);
const u32 FINISH_LOADING = ra(0x80041BE4u);

void set_up_scenery(CPU* c) {
    constexpr u32 MAPS_IN_RUINS[] = {4, 14, 22, 29, 30};
    for (const u32 map : MAPS_IN_RUINS)
        if (setup::map(MATCH_SETUP) == map) call_game(c, RUIN_BASES);
    if (setup::has(MATCH_SETUP, battle_trait::BALL)) call_game(c, SET_UP_GOALS);
}

u32 name_of_counted_picture() {
    switch (setup::map(MATCH_SETUP)) {
    case 1: case 45: return PICTURE_OF_RUBBISH;
    case 19: case 37: return PICTURE_OF_LANTERN;
    default: return PICTURE_OF_ANKH;
    }
}

}  // namespace

// ENG 800A4568 () -> 0: a battle is loaded
bool battle_load(CPU* c) {
    const InsideTheStep step(c, ra(0x800A4594u));
    begin_loading_picture(c);
    begin_counting(c);
    bar(c, 20);
    read_pictures(c);
    {
        const ForAWhile memory(c);
        bar(c, 20);
        make_lists(c);
    }
    first_colours();
    bar(c, 20);
    read_ground(c);
    bar(c, 20);
    {
        const ForAWhile memory(c);
        call_game(c, MAKE_BATTLE_READY);
    }
    bar(c, 5);
    read_level(c);
    {
        const ForAWhile memory(c);
        call_game(c, NAME_TOYS);
        read_minds(c);
    }
    bar(c, 10);
    read_models(c);
    call_game(c, ROUTINE_GIVE_MEMORY, LAST_END);     // all that was taken there since the loading began
    count_teams();
    call_game(c, ROUTINE_END_BAR);
    call_game(c, ROUTINE_WIPE_PICTURES, 0);
    call_game(c, ROUTINE_SET_SCREEN, BATTLE_SCREEN);
    call_each(c, {CLEAR_PARTS_OF_SCREEN, SET_CAMERAS_BACK, BEGIN_FIRST_VIEW});
    battle_people(c);
    play_music(c);
    start_the_clock(c);
    say_ready(c);
    motors_off();
    for (u32 i = 0; i < BASE_SOUND_COUNT; i++) mem_write32(BASE_SOUNDS + 4 * i, 0);
    set_up_scenery(c);
    mem_write32(COUNTED_PICTURE, call_game(c, ROUTINE_FIND_PICTURE, name_of_counted_picture(), 1));
    mem_write32(SONG_IS_CHOSEN, 0);
    call_game(c, FINISH_LOADING);
    c->r[2] = 0;
    return true;
}
