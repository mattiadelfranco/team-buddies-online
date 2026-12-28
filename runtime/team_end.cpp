// team_end.cpp - the end of a battle: who has won and who has lost, what their screens show then, and what a mission that
// was won opens. GAME 800F0114-800F22F8, hooked in recomp/teams.inc. The rules that decide that it ends: mode_rules.cpp.
#include "teams.h"

namespace {

const u32 ENDING_LIST = ra(0x801197D8u), ENDINGS = ra(0x801197F0u);
const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the level's rules decide nothing any more
const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end
const u32 TEXTS = ra(0x80046B14u), MISSION_TEXTS = 892;   // -> the level's texts; in there the addresses of the mission's
const u32 MESSAGE = ra(0x800C049Cu);                 // the text on the screen
const u32 MILLISECONDS = ra(0x800C0490u);            // how long the battle has lasted
const u32 LIST_OF_UNITS = ra(0x8010C230u);
const u32 PAD_ROWS = ra(0x8004A904u), PAD_ROW_BYTES = 16, PADS_BY_CONSOLE = 4;
const u32 SINE_AND_COSINE = ra(0x80014E9Cu);         // for each angle two s16
const u32 LAST_PLACE = ra(0x800B5804u);              // s16: which of the places in LEVEL_PLACES the end is seen at
const u32 LEVEL_PLACES = 4;                          // a part of the level (ROUTINE_LEVEL_PART): how many, then a position each

// the game's routines
const u32 ROUTINE_BONUS_GOALS = ra(0x800F0114u), ROUTINE_UNITS_LEFT = ra(0x800F02FCu);   // these seven are further down
const u32 ROUTINE_SHOW_WINNERS = ra(0x800F0F40u), ROUTINE_LOST = ra(0x800F1148u), ROUTINE_MUSIC = ra(0x800F1460u);
const u32 ROUTINE_SEE_THE_WINNER = ra(0x800F1524u), ROUTINE_OPEN = ra(0x800F1C48u), ROUTINE_KEEP_RESULT = ra(0x800F2090u);
const u32 ROUTINE_GIVE_AWARDS = ra(0x8007AB94u);     // (how many teams), team_counts.cpp
const u32 ROUTINE_STEP_ENDING = ra(0x800F09E0u);     // (an ending): it is reached if its conditions hold
const u32 ROUTINE_RESET = ra(0x80072788u);           // (a condition): what it looks at starts again, where it is one of time
const u32 ROUTINE_LIMIT_REACHED = ra(0x800F02C0u);   // () -> 1: the time or the points are up
const u32 ROUTINE_BIG_WORD = ra(0x800A5EA4u);        // (which, a view): a word over its picture
const u32 ROUTINE_LEVEL_PART = ra(0x800ABD04u);      // (part) -> what the level says there
const u32 ROUTINE_FIRST_UNIT = ra(0x800E38E8u), ROUTINE_NEXT_UNIT = ra(0x800E3D7Cu);   // of all, unit_list.cpp
const u32 ROUTINE_FIRST_MEMBER = ra(0x800790E4u);    // (a team) -> its first member, 0 none
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);       // () -> room for a small effect, 0 when there is none
const u32 ROUTINE_PUFF = ra(0x80087178u);            // (that room, a place, how wide, how high)
const u32 ROUTINE_SET_CAMERA_MODE = ra(0x800A1F9Cu); // (a camera, camera::mode)
const u32 ROUTINE_CAMERA_OPTION = ra(0x80043A94u);   // (camera::mode, a player or -1 for all): as if chosen in the options
const u32 ROUTINE_STOP_MUSIC = ra(0x8003E9CCu), ROUTINE_LOAD_MUSIC = ra(0x8003E7C0u);  // (); (its file's name, 1)
const u32 ROUTINE_PLAY_MUSIC = ra(0x8003E838u);      // (which song of the file, 0)
const u32 ROUTINE_PROGRESS = ra(0x800431E4u);        // () -> what the story's player has done so far (progress)
const u32 ROUTINE_MARK_MISSION = ra(0x800430A4u);    // (progress, a mission, 0: it is won, 1: with all it asks for besides)
const u32 ROUTINE_KEEP_BEST = ra(0x80043048u);       // (the mission's row in there, a mission_result, was it won)

enum BigWord : u32 { WORD_WON = 4, WORD_LOST = 5, WORD_TIME_IS_UP = 6, WORD_DRAW = 7 };   // guessed from when they are shown

// ---------------------------------------------------------------- the teams that have won

u32 players_in_battle() { return setup::players(MATCH_SETUP); }

void set_flag_before_the_end(u32 flags) {
    const u32 state = battle_end::state(BATTLE_END);
    if (!(state & battle_end::OVER)) battle_end::state.set(BATTLE_END, state | flags);
}

s32 winners_shown() { return (s32)(battle_end::state(BATTLE_END) << 26) >> 26; }   // six bits, with a sign
u32 winner_shown_at(s32 place) { return shown_winner_place(BATTLE_END, (u32)place * 2); }

constexpr u32 NO_TEAM = 9;                           // what the results take for a winner when nobody is
void show_winner(u32 number) {
    set_flag_before_the_end(battle_end::OVER);
    const s32 count = winners_shown();
    battle_end::state.set(BATTLE_END, (battle_end::state(BATTLE_END) & ~battle_end::WINNERS) | ((u32)(count + 1) & battle_end::WINNERS));
    mem_write16(winner_shown_at(count), (u16)number);
}

bool is_shown_as_winner(u32 number) {
    const s32 count = winners_shown();
    for (s32 i = 0; i < count; i++)
        if ((s16)mem_read16(winner_shown_at(i)) == (s32)number) return true;
    return false;
}

bool is_playing(u32 number) { return team::alive(team_at(number)) && !team::lost(team_at(number)); }

constexpr s32 NO_TEXT = -1;
s32 text_number(u32 some_ending, ending::Option which) { return (s8)ending::unlock_options(some_ending, which); }

// The mission has a text for each way it can end
void show_text_of(u32 some_ending) {
    const bool lost = ending::type(some_ending) == ending::LOSE;
    const s32 which = text_number(some_ending, lost ? ending::TEXT_WHEN_LOST : ending::TEXT_WHEN_WON);
    if (which == NO_TEXT) return;
    setup::end_text.set(MATCH_SETUP, (u16)which);
    mem_write32(MESSAGE, mem_read32(mem_read32(TEXTS) + MISSION_TEXTS + (u32)which * 4));
}

u32 view_of(u32 number) { return view_link::view(view_link_at(number)); }

// The teams an ending makes win are kept on the stack, from the fifth on elsewhere (winner_place, rec.h)
struct Winners {
    u32 list, count = 0;
    void add(u32 number) { mem_write32(winner_place(list, count++ * 4), number); }
};

// Every team the ending is about wins or loses with it. -> a bit for each of them
u32 settle_named_teams(CPU* c, u32 some_ending, Winners& winners) {
    const bool win = ending::type(some_ending) == ending::WIN, all = ending::team_count(some_ending) == -1;
    const auto how_many = [&] { return all ? (s32)teams_in_battle() : (s32)ending::team_count(some_ending); };
    u32 named = 0;
    for (s32 i = 0; i < how_many(); i++) {
        const u32 number = all ? (u32)i : (u32)ending::teams(some_ending, (u32)i);
        if (win) {
            if (all ? !is_playing(number) : !team::alive(team_at(number))) continue;
            winners.add(number);
        } else {
            call_game(c, ROUTINE_LOST, some_ending, number);
        }
        named |= 1u << (number & 31);
    }
    return named;
}

// The others have the opposite of what it says
void settle_the_others(CPU* c, u32 some_ending, u32 others, Winners& winners) {
    const bool win = ending::type(some_ending) == ending::WIN;
    for (u32 number = 0; others >> number; number++) {
        if (!(others >> number & 1)) continue;
        if (win) call_game(c, ROUTINE_LOST, some_ending, number);
        else if (is_playing(number)) winners.add(number);
        if (number == 31) break;
    }
}

void stop_motors() {
    constexpr u32 SMALL_MOTOR = 12, BIG_MOTOR = 13;
    for (u32 i = 0; i < PADS_BY_CONSOLE; i++) {
        mem_write8(PAD_ROWS + i * PAD_ROW_BYTES + SMALL_MOTOR, 0);
        mem_write8(PAD_ROWS + i * PAD_ROW_BYTES + BIG_MOTOR, 0);
    }
    if (g_six) six_motors_off();
}

// ---------------------------------------------------------------- the picture at the end

// The place of the level that the end is seen at, 0: it has none
u32 last_place(CPU* c) {
    const u32 places = call_game(c, ROUTINE_LEVEL_PART, LEVEL_PLACES);
    return places + 4 + (u32)(s32)(s16)mem_read16(LAST_PLACE) * position::SIZE;
}

// Within the battlefield
void keep_on_map(u32 one, const Field<s16>& along, const Field<s16>& on_map) {
    const s32 at = along(one), most = on_map(MAP_MOST);
    if ((at < 0 ? -at : at) > most) along.set(one, at > 0 ? (s16)most : on_map(MAP_LEAST));
}

void bring_near(CPU* c, u32 one, u32 middle, u32 angle) {
    constexpr s32 NEAR = 0x3FFFFF;                   // squared
    const u32 place = one + thing::POSITION;
    const s32 x = (s16)map_sub16((u16)position::x(place), (u16)position::x(middle));
    const s32 z = (s16)map_sub16((u16)position::z(place), (u16)position::z(middle));
    if ((s32)((u32)(x * x) + (u32)(z * z)) <= NEAR) return;
    const u32 spark = call_game(c, ROUTINE_NEW_SPARK);
    constexpr u32 WIDE = 512, HIGH = 256;
    c->r[6] = WIDE;
    c->r[7] = HIGH;
    call_game(c, ROUTINE_PUFF, spark, place);
    const bool alone = game_list::used(LIST_OF_UNITS) == 1;
    const u32 sine_and_cosine = mem_read32(SINE_AND_COSINE + angle * 4);
    const s32 aside_x = alone ? 0 : (s32)(sine_and_cosine << 16) >> 17, aside_z = alone ? 0 : (s32)sine_and_cosine >> 17;
    position::x.set(place, (s16)(position::x(middle) + aside_x));
    position::y.set(place, position::y(middle));
    position::z.set(place, (s16)(position::z(middle) + aside_z));
    keep_on_map(place, position::x, position::x);
    keep_on_map(place, position::z, position::z);
}

// A view of a team that is gone goes to the first winner that has a view
void see_through_eyes_of(CPU* c, u32 link, u32 winner) {
    const u32 a_view = view_link::view(link), winners_link = view_link_at(winner), a_team = team_at(winner);
    view::camera.set(a_view, view_link::camera(winners_link));
    follow_in_view(c, a_view, team::units(a_team, game_list::first(a_team + team::members.offset)));
    view_link::camera.set(link, view_link::camera(winners_link));
}

// With no winner to look at it looks at the level's place for it
void see_from_afar(CPU* c, u32 a_view) {
    constexpr u32 MAP_OF_VEHICLE = 4;                // a mission where the second team is a vehicle
    const u32 its_camera = view::camera(a_view);
    u32 place = 0;
    if (setup::map(MATCH_SETUP) == MAP_OF_VEHICLE)
        if (const u32 driver = call_game(c, ROUTINE_FIRST_MEMBER, team_at(1)))
            if (const u32 its_vehicle = unit::vehicle(driver)) place = its_vehicle + thing::POSITION;
    if (!place && mem_read32(call_game(c, ROUTINE_LEVEL_PART, LEVEL_PLACES))) place = last_place(c);
    call_game(c, ROUTINE_SET_CAMERA_MODE, its_camera, camera::LOOKS_AT_PLACE);
    camera::place.set(its_camera, place);
    call_game(c, ROUTINE_CAMERA_OPTION, camera::LOOKS_AT_PLACE, ~0u);
}

// ---------------------------------------------------------------- the story

bool is_bit_set(u32 word, u32 bit) { return bit < 32 && word >> bit & 1; }

bool all_missions_won(CPU* c, u32 some_ending) {
    for (u32 i = 0; i < ending::mission_count(some_ending); i++)
        if (!is_bit_set(progress::won(call_game(c, ROUTINE_PROGRESS)), ending::missions(some_ending, i))) return false;
    return true;
}

void mark_mission(CPU* c, u32 its_progress, u32 how) {
    c->r[6] = how;
    call_game(c, ROUTINE_MARK_MISSION, its_progress, setup::map(MATCH_SETUP));
}

}  // namespace

// ---------------------------------------------------------------- the routines

// GAME 800F0114 (): the mission's bonus goals are looked at a last time
bool team_look_at_bonus_goals(CPU* c) {
    u32 place = game_list::first(ENDING_LIST);
    while (place != game_list::END) {
        const u32 some_ending = mem_read32(ENDINGS) + place * ending::SIZE;
        place = game_list::next(ENDING_LIST, place);
        if (ending::type(some_ending) == ending::BONUS) call_game(c, ROUTINE_STEP_ENDING, some_ending);
    }
    return true;
}

// GAME 800F02FC (): the units that are left stand in a circle where the end is seen. With none left a player alone has lost;
// with more players, or none, nobody has won
bool team_gather_units(CPU* c) {
    const u32 units = game_list::used(LIST_OF_UNITS);
    if (!units) {
        if (players_in_battle() == 1) set_flag_before_the_end(battle_end::OVER | battle_end::PLAYER_LOST);
        else show_winner(NO_TEAM);
        return true;
    }
    constexpr u32 ALL_ROUND = 4096;
    const u32 apart = ALL_ROUND / units;
    u32 one = call_game(c, ROUTINE_FIRST_UNIT), angle = 0;
    const u32 middle = last_place(c);
    for (u32 i = 0; i < units; i++) {
        angle = (angle + apart) % ALL_ROUND;
        if (!(unit::state_flags(one) & unit::DYING)) bring_near(c, one, middle, angle);
        one = call_game(c, ROUTINE_NEXT_UNIT, one);
    }
    return true;
}

// GAME 800F0BA4 (an ending whose conditions hold): the battle is over
bool team_end_battle(CPU* c) {
    const u32 some_ending = c->r[4];
    stop_motors();
    for (u32 i = 0; i < ending::condition_count(some_ending); i++) call_game(c, ROUTINE_RESET, ending::conditions(some_ending, i));
    call_game(c, ROUTINE_BONUS_GOALS);
    mem_write32(RULES_ARE_DONE, 1);
    call_game(c, ROUTINE_UNITS_LEFT);

    constexpr u32 ROOM_FOR_WINNERS = 16;
    const StackRoom stack(c, ROOM_FOR_WINNERS);
    Winners winners{stack.address()};
    const bool win = ending::type(some_ending) == ending::WIN;
    const u32 named = settle_named_teams(c, some_ending, winners);
    if (ending::type(some_ending) == ending::LOSE) call_game(c, ROUTINE_SEE_THE_WINNER, some_ending, named);
    call_game(c, ROUTINE_MUSIC, some_ending, named);
    u32 all = 0;
    for (u32 i = 0; i < teams_in_battle(); i++) all |= 1u << (i & 31);
    if (win) call_game(c, ROUTINE_SEE_THE_WINNER, some_ending, all & ~named);
    settle_the_others(c, some_ending, all & ~named, winners);
    c->r[6] = winners.count;
    call_game(c, ROUTINE_SHOW_WINNERS, some_ending, winners.list);
    call_game(c, ROUTINE_GIVE_AWARDS, setup::teams(MATCH_SETUP));
    return true;
}

// GAME 800F0F40 (an ending, -> the numbers of the teams that win, how many): from the last to the first, each on the
// results and on its own screen
bool team_show_winners(CPU* c) {
    const u32 some_ending = c->r[4], list = c->r[5], count = c->r[6];
    for (u32 left = count; left-- > 0;) {
        const u32 number = mem_read32(winner_place(list, left * 4));
        const u32 enemies = game_list::used(team_at(number) + team::ENEMY_LIST);
        if (players_in_battle() == 1 && number == 0 && !enemies) set_flag_before_the_end(battle_end::OVER | battle_end::NO_ENEMY_LEFT);
        const bool for_points = setup::all_points(MATCH_SETUP) != 0;
        if (number < players_in_battle()) {
            call_game(c, ROUTINE_BIG_WORD, for_points && count >= 2 ? WORD_DRAW : WORD_WON, view_of(number));
            show_text_of(some_ending);
        }
        if (!for_points || count == 1) show_winner(number);
    }
    return true;
}

// GAME 800F1148 (an ending, the number of a team that has lost)
bool team_show_lost(CPU* c) {
    const u32 some_ending = c->r[4], number = c->r[5];
    if (number >= players_in_battle()) return true;
    const u32 its_view = view_of(number);
    const bool time_is_up = call_game(c, ROUTINE_LIMIT_REACHED) && !setup::all_points(MATCH_SETUP) &&
                            setup::has(MATCH_SETUP, battle_trait::IS_MISSION);
    call_game(c, ROUTINE_BIG_WORD, time_is_up ? WORD_TIME_IS_UP : WORD_LOST, its_view);
    set_flag_before_the_end(battle_end::OVER | battle_end::PLAYER_LOST);
    if (players_in_battle() == 1) show_text_of(some_ending);
    return true;
}

// GAME 800F1460 (an ending, a bit for each team it names): one song if a player is among them, another if not
bool team_play_end_music(CPU* c) {
    const u32 named = c->r[5], players = players_in_battle();
    const bool a_player = players && named & (players < 32 ? (1u << players) - 1 : ~0u);
    const u32 MUSIC_OF_END = ra(0x80049080u), MUSIC_NOW = ra(0x800BD8D4u), NAME_OF_FILE = ra(0x800C65E4u);
    mem_write32(MUSIC_NOW, mem_read32(MUSIC_OF_END));
    call_game(c, ROUTINE_STOP_MUSIC);
    call_game(c, ROUTINE_LOAD_MUSIC, NAME_OF_FILE, 1);
    call_game(c, ROUTINE_PLAY_MUSIC, a_player ? 1 : 2);
    return true;
}

// GAME 800F1524 (an ending, a bit for each team that loses): the views of players whose team is gone get something to look at
bool team_see_the_winner(CPU* c) {
    const u32 losers = c->r[5];
    u32 winner = 0;
    while (winner < players_in_battle() && !is_shown_as_winner(winner)) winner++;
    const bool one_has_won = winner < players_in_battle();
    for (u32 i = 0; i < players_in_battle(); i++) {
        if (i >= 32 || !(losers >> i & 1) || team::alive(team_at(i))) continue;
        if (one_has_won) see_through_eyes_of(c, view_link_at(i), winner);
        else see_from_afar(c, view_of(i));
    }
    return true;
}

// GAME 800F1A50 (the ending that ended a mission): if the player has won, that is kept with what it opens. Its bonus goals
// open more; a mission that has none counts as done with all of them
bool team_keep_progress(CPU* c) {
    const u32 some_ending = c->r[4];
    if (!setup::story(MATCH_SETUP)) return true;
    constexpr u32 ROOM = 16;
    const StackRoom stack(c, ROOM);
    const u32 opened = stack.address(), rest = opened + 8;    // two words with a bit for each thing opened; nobody reads the rest
    mem_write32(opened, 0);
    mem_write32(opened + 4, 0);
    mem_write32(rest, ~0u);
    const auto open = [&](u32 its_ending, u32 its_progress) {
        c->r[6] = opened;
        c->r[7] = rest;
        call_game(c, ROUTINE_OPEN, its_ending, its_progress);
    };
    if (is_shown_as_winner(0)) {
        const u32 its_progress = call_game(c, ROUTINE_PROGRESS);
        mark_mission(c, its_progress, progress::WON);
        open(some_ending, its_progress);
        u32 bonus_goals = 0;
        for (u32 place = game_list::first(ENDING_LIST); place != game_list::END;) {
            const u32 other = mem_read32(ENDINGS) + place * ending::SIZE, type = ending::type(other);
            place = game_list::next(ENDING_LIST, place);
            if (type != ending::BONUS && type != ending::SPENT) continue;
            bonus_goals++;
            if (type == ending::BONUS) continue;
            open(other, its_progress);
            mark_mission(c, call_game(c, ROUTINE_PROGRESS), progress::WON_WITH_BONUS);
        }
        if (!bonus_goals) mark_mission(c, call_game(c, ROUTINE_PROGRESS), progress::WON_WITH_BONUS);
    }
    c->r[6] = rest;
    call_game(c, ROUTINE_KEEP_RESULT, some_ending, opened);
    return true;
}

// GAME 800F1C48 (an ending that was reached, progress, -> two words for what is opened): its texts for the results, and
// what it opens once the missions it asks for are won
bool team_open(CPU* c) {
    const u32 some_ending = c->r[4], its_progress = c->r[5], opened = c->r[6];
    const s32 text = text_number(some_ending, ending::TEXT_WHEN_WON), text_of_prize = text_number(some_ending, ending::TEXT_OF_PRIZE);
    if (text_of_prize != NO_TEXT) {
        const auto& kept = ending::type(some_ending) == ending::SPENT ? setup::bonus_prize_text : setup::prize_text;
        kept.set(MATCH_SETUP, (u16)text_of_prize);
    }
    if (text != NO_TEXT) setup::end_text.set(MATCH_SETUP, (u16)text);
    if (!all_missions_won(c, some_ending)) return true;
    for (u32 i = 0; i < ending::unlock_count(some_ending); i++) {
        const u32 what = ending::unlocks(some_ending, i), word = what < 32 ? 0 : 1, bit = 1u << (what & 31);
        progress::opened.set(its_progress, word, progress::opened(its_progress, word) | bit);
        mem_write32(opened + word * 4, mem_read32(opened + word * 4) | bit);
    }
    return true;
}

// GAME 800F2090 (): what the mission's result is made of, kept if it is the best so far. All of it is numbers of one byte,
// which go round
bool team_keep_result(CPU* c) {
    constexpr u32 ROOM = mission_result::SIZE;
    const StackRoom stack(c, ROOM);
    const u32 result = stack.address();
    for (u32 at = 0; at < 8; at++) mem_write8(result + at, 0);
    setup::map_of_result.set(MATCH_SETUP, setup::map(MATCH_SETUP));
    const auto add = [result](const Field<u8>& to, u32 more) { to.set(result, (u8)(to(result) + more)); };
    using namespace team_count;
    for (u32 i = 0; i < TEAMS_BY_GAME; i++) {
        add(i == 0 ? mission_result::own_killed : mission_result::enemies_killed, kills(counts_of(0), i));
        if (i != 0) add(mission_result::killed_by_enemies, kills(counts_of(i), 0));
        add(mission_result::scenery_wrecked, counted(counts_of(i), SCENERY_WRECKED));
        add(mission_result::others_killed, counted(counts_of(i), OTHERS_KILLED) + counted(counts_of(i), GHOSTS_KILLED));
    }
    add(mission_result::bases_wrecked, counted(counts_of(0), BASES_WRECKED));
    mission_result::seconds.set(result, mem_read32(MILLISECONDS) / 1000);
    mission_result::best_seconds.set(result, ~0u);
    const u32 row = call_game(c, ROUTINE_PROGRESS) + progress::MISSIONS + setup::map(MATCH_SETUP) * mission_result::SIZE;
    c->r[6] = is_shown_as_winner(0);
    call_game(c, ROUTINE_KEEP_BEST, row, result);
    return true;
}

// GAME 800F2280 () -> 1: none of the teams that players steer has a member left in the battle
bool team_no_player_left(CPU* c) {
    u32 left = 0;
    for (u32 i = 0; i < players_in_battle(); i++)
        if (!team::lost(team_at(i))) left += team::alive(team_at(i));
    constexpr u32 BY_THE_CONSOLE = 0xFFFF;
    c->r[2] = (left & BY_THE_CONSOLE) == 0;
    return true;
}
