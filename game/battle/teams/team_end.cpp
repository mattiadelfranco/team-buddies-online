// team_end.cpp - the end of a battle: who has won and who has lost, and what their screens show then.
// GAME 800F0114-800F22F8, hooked in recomp/teams.inc. The rules that decide that it ends: mode_rules.cpp.
#include "game/battle/map/map_size_routines.h"
#include "game/battle/match/battle.h"
#include "game/battle/maths/calculations.h"
#include "game/hud/big_word.h"
#include "game/battle/sounds/end_music.h"
#include "teams.h"

namespace {

const u32 ENDING_LIST = ra(0x801197D8u), ENDINGS = ra(0x801197F0u);
const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the level's rules decide nothing any more
const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end
const u32 TEXTS = ra(0x80046B14u), MISSION_TEXTS = 892;   // -> the level's texts; in there the addresses of the mission's
const u32 MESSAGE = ra(0x800C049Cu);                 // the text on the screen
const u32 LIST_OF_UNITS = ra(0x8010C230u);
const u32 PAD_ROWS = ra(0x8004A904u), PAD_ROW_BYTES = 16, PADS_BY_CONSOLE = 4;
const u32 LAST_PLACE = ra(0x800B5804u);              // s16: which of the places in LEVEL_PLACES the end is seen at
const u32 LEVEL_PLACES = 4;                          // a part of the level (ROUTINE_LEVEL_PART): how many, then a position each

// the game's routines
const u32 ROUTINE_STEP_ENDING = ra(0x800F09E0u);     // (an ending): it is reached if its conditions hold
const u32 ROUTINE_RESET = ra(0x80072788u);           // (a condition): what it looks at starts again, where it is one of time
const u32 ROUTINE_LIMIT_REACHED = ra(0x800F02C0u);   // () -> 1: the time or the points are up
const u32 ROUTINE_LEVEL_PART = ra(0x800ABD04u);      // (part) -> what the level says there
const u32 ROUTINE_FIRST_UNIT = ra(0x800E38E8u), ROUTINE_NEXT_UNIT = ra(0x800E3D7Cu);   // of all, unit_list.cpp
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);       // () -> room for a small effect, 0 when there is none
const u32 ROUTINE_PUFF = ra(0x80087178u);            // (that room, a place, how wide, how high)
const u32 ROUTINE_SET_CAMERA_MODE = ra(0x800A1F9Cu); // (a camera, camera::mode)

// ---------------------------------------------------------------- the teams that have won

u32 players_in_battle() { return setup::players(MATCH_SETUP); }

void set_flag_before_the_end(u32 flags) {
    const u32 state = battle_end::state(BATTLE_END);
    if (!(state & battle_end::OVER)) battle_end::state.set(BATTLE_END, state | flags);
}

s32 winners_shown() { return (s32)(battle_end::state(BATTLE_END) << 26) >> 26; }   // six bits, with a sign
u32 winner_shown_at(s32 place) { return shown_winner_place(BATTLE_END, (u32)place * 2); }

void show_winner(s32 number) {
    set_flag_before_the_end(battle_end::OVER);
    const s32 count = winners_shown();
    battle_end::state.set(BATTLE_END, (battle_end::state(BATTLE_END) & ~battle_end::WINNERS) | ((u32)(count + 1) & battle_end::WINNERS));
    mem_write16(winner_shown_at(count), (u16)number);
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

// The numbers of the teams an ending makes win, each once
struct Winners {
    u32 numbers[MOST_TEAMS], count = 0;
    void add(u32 number) { numbers[count++] = number; }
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
            teams::show_lost(c, some_ending, number);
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
        if (win) teams::show_lost(c, some_ending, number);
        else if (is_playing(number)) winners.add(number);
        if (number == 31) break;
    }
}

// From the last to the first, each on the results and on its own screen
void show_winners(u32 some_ending, const Winners& winners) {
    const bool for_points = setup::all_points(MATCH_SETUP) != 0, is_draw = for_points && winners.count >= 2;
    for (u32 left = winners.count; left-- > 0;) {
        const u32 number = winners.numbers[left];
        const u32 enemies = game_list::used(team_at(number) + team::ENEMY_LIST);
        if (players_in_battle() == 1 && number == 0 && !enemies) set_flag_before_the_end(battle_end::OVER | battle_end::NO_ENEMY_LEFT);
        if (number < players_in_battle()) {
            big_word::say(is_draw ? big_word::DRAW : big_word::WON, view_of(number));
            show_text_of(some_ending);
        }
        if (!is_draw) show_winner(number);
    }
    // A draw has no winner and is an end all the same: the disc's game marked none there, and the battle was never left
    if (is_draw) set_flag_before_the_end(battle_end::OVER);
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
    call_game(c, ROUTINE_PUFF, spark, place, WIDE, HIGH);
    const bool alone = game_list::used(LIST_OF_UNITS) == 1;
    const s32 aside_x = alone ? 0 : maths::sine((s32)angle) >> 1, aside_z = alone ? 0 : maths::cosine((s32)angle) >> 1;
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
        if (const u32 driver = teams::first_member(team_at(1)))
            if (const u32 its_vehicle = unit::vehicle(driver)) place = its_vehicle + thing::POSITION;
    if (!place && mem_read32(call_game(c, ROUTINE_LEVEL_PART, LEVEL_PLACES))) place = last_place(c);
    call_game(c, ROUTINE_SET_CAMERA_MODE, its_camera, camera::LOOKS_AT_PLACE);
    camera::place.set(its_camera, place);
    battle::look_with_every_camera(camera::LOOKS_AT_PLACE);
}

}  // namespace

bool is_shown_as_winner(u32 number) {
    const s32 count = winners_shown();
    for (s32 i = 0; i < count; i++)
        if ((s16)mem_read16(winner_shown_at(i)) == (s32)number) return true;
    return false;
}

namespace teams {

void look_at_bonus_goals(CPU* c) {
    u32 place = game_list::first(ENDING_LIST);
    while (place != game_list::END) {
        const u32 some_ending = mem_read32(ENDINGS) + place * ending::SIZE;
        place = game_list::next(ENDING_LIST, place);
        if (ending::type(some_ending) == ending::BONUS) call_game(c, ROUTINE_STEP_ENDING, some_ending);
    }
}

// With none left a player alone has lost; with more players, or none, nobody has won
void gather_units(CPU* c) {
    const u32 units = game_list::used(LIST_OF_UNITS);
    if (!units) {
        if (players_in_battle() == 1) set_flag_before_the_end(battle_end::OVER | battle_end::PLAYER_LOST);
        else show_winner(battle_end::NO_TEAM);
        return;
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
}

void end_battle(CPU* c, u32 some_ending) {
    stop_motors();
    for (u32 i = 0; i < ending::condition_count(some_ending); i++) call_game(c, ROUTINE_RESET, ending::conditions(some_ending, i));
    look_at_bonus_goals(c);
    mem_write32(RULES_ARE_DONE, 1);
    gather_units(c);

    Winners winners;
    const bool win = ending::type(some_ending) == ending::WIN;
    const u32 named = settle_named_teams(c, some_ending, winners);
    if (ending::type(some_ending) == ending::LOSE) see_the_winner(c, named);
    play_end_music(named);
    u32 all = 0;
    for (u32 i = 0; i < teams_in_battle(); i++) all |= 1u << (i & 31);
    if (win) see_the_winner(c, all & ~named);
    settle_the_others(c, some_ending, all & ~named, winners);
    show_winners(some_ending, winners);
    give_awards(setup::teams(MATCH_SETUP));
}

void show_lost(CPU* c, u32 some_ending, u32 number) {
    if (number >= players_in_battle()) return;
    const bool time_is_up = call_game(c, ROUTINE_LIMIT_REACHED) && !setup::all_points(MATCH_SETUP) &&
                            setup::has(MATCH_SETUP, battle_trait::IS_MISSION);
    big_word::say(time_is_up ? big_word::TIME_IS_UP : big_word::LOST, view_of(number));
    set_flag_before_the_end(battle_end::OVER | battle_end::PLAYER_LOST);
    if (players_in_battle() == 1) show_text_of(some_ending);
}

void play_end_music(u32 named) {
    const u32 players = players_in_battle();
    const bool a_player = players && named & (players < 32 ? (1u << players) - 1 : ~0u);
    end_music_begin(a_player);
}

void see_the_winner(CPU* c, u32 losers) {
    u32 winner = 0;
    while (winner < players_in_battle() && !is_shown_as_winner(winner)) winner++;
    const bool one_has_won = winner < players_in_battle();
    for (u32 i = 0; i < players_in_battle(); i++) {
        if (i >= 32 || !(losers >> i & 1) || team::alive(team_at(i))) continue;
        if (one_has_won) see_through_eyes_of(c, view_link_at(i), winner);
        else see_from_afar(c, view_of(i));
    }
}

bool no_player_left() {
    u32 left = 0;
    for (u32 i = 0; i < players_in_battle(); i++)
        if (!team::lost(team_at(i))) left += team::alive(team_at(i));
    constexpr u32 BY_THE_CONSOLE = 0xFFFF;
    return (left & BY_THE_CONSOLE) == 0;
}

}  // namespace teams

// ---------------------------------------------------------------- still called by their addresses (recomp/teams.inc)
void team_look_at_bonus_goals(CPU* c) { teams::look_at_bonus_goals(c); }     // GAME 800F0114
void team_gather_units(CPU* c) { teams::gather_units(c); }                   // GAME 800F02FC
void team_end_battle(CPU* c) { teams::end_battle(c, c->r[4]); }              // GAME 800F0BA4
void team_show_winners(CPU* c) {                                             // GAME 800F0F40 (an ending, -> the winners, how many)
    Winners winners;
    for (u32 i = 0; i < c->r[6]; i++) winners.add(mem_read32(winner_place(c->r[5], i * 4)));
    show_winners(c->r[4], winners);
}
void team_show_lost(CPU* c) { teams::show_lost(c, c->r[4], c->r[5]); }       // GAME 800F1148
void team_play_end_music(CPU* c) { teams::play_end_music(c->r[5]); }         // GAME 800F1460: the ending in r4 says nothing here
void team_see_the_winner(CPU* c) { teams::see_the_winner(c, c->r[5]); }      // GAME 800F1524: nor here
u32 team_no_player_left(CPU*) { return teams::no_player_left(); }            // GAME 800F2280
