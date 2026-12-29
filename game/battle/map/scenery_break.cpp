// scenery_break.cpp - the rewrite, family OURS_SCENERY: the life of a thing of the scenery is over. It bursts, a base takes its
// team's pad and sign along, what it hides and holds comes out, and a wreck of it stays, or nothing.
#include "game/battle/sounds/battle_sounds.h"
#include "scenery.h"
#include "shared/team_colours.h"
#include <cctype>
#include <string>

namespace scenery_ours {
namespace {

const u32 ROUTINE_COUNT_WRECK = ra(0x8007AA14u); // (a team or 0, a thing it has broken)
const u32 ROUTINE_COME_OUT = ra(0x8006BCC0u);    // (a unit that is in a thing of the scenery)
const u32 ROUTINE_FLYING_SPARK = ra(0x800874C0u); // (a small effect, a place, its colour): it flies off upwards, anywhere
const u32 ROUTINE_CHANGE_SECTOR = ra(0x80075994u); // (a thing, OUT_OF_ALL or 0): it is in the sector where it stands, or in none
const u32 ROUTINE_MAKE_CRATER = ra(0x800AC1F0u); // (-> a place, how wide, how deep, how much it hurts)
const u32 ROUTINE_DROP_PRIZE = ra(0x80076188u);  // (a thing that is gone): what it leaves behind, if it is one that does
const u32 ROUTINE_PUT_ITEM = ra(0x800729E0u);    // (toy, for which unit or 0, -> a place) -> item, 0: there was no room
const u32 ROUTINE_HEAL = ra(0x80075FD0u);        // (a thing, how much life it gets back)
const u32 ROUTINE_OUT_OF_TOUCH = ra(0x80081BE0u); // (a thing): nothing can touch it any more
const u32 ROUTINE_PLACE_FOR_CRATE = ra(0x800E4744u); // (): a free place in the list of crates
const u32 ROUTINE_NEW_CRATE = ra(0x800E6708u);   // (its place, 1): the crate, 0 none
const u32 CRATE_LIST = ra(0x8011603Cu);          // the list (game_list) of the crates on the map

constexpr shots::Method LEAVE_BATTLE = (shots::Method)6;   // places in the table of a thing's routines:
constexpr shots::Method THROW = (shots::Method)12;         // a crate's: (an angle, how fast, how fast upwards)
constexpr u32 OUT_OF_ALL = 1;
constexpr u32 BASE_BREAKS = 20;             // a sound

const u32 TEXTS_AT = ra(0x80046B14u);            // -> the level's texts, the address of each
const u32 OPTIONS = ra(0x8004A9C4u);             // namespace options
const u32 HINT = ra(0x800C0498u), HINT_SINCE = ra(0x800C045Cu);   // the text at the foot of the screen, and the step it came in
const u32 MESSAGE = ra(0x800C049Cu);             // the text in the middle of it
void show_message(u32 which) { mem_write32(MESSAGE, mem_read32(mem_read32(TEXTS_AT) + 4 * which)); }

void play(u32 sound, u32 one) { sounds::play(sound, one + thing::POSITION); }

// ---------------------------------------------------------------- what is seen of it
u32 colour_of(u16 in_palette) {                  // 5 bits of each there, red lowest; 8 of each here
    const u32 red = in_palette & 31, green = in_palette >> 5 & 31, blue = in_palette >> 10 & 31;
    return red << 3 | green << 11 | blue << 19;
}

void burst(CPU* c, u32 one) {
    constexpr u32 SIZE_OF_A_SPLINTER = 256;
    const u32 size = scenery_type::blast(scenery::type(one));
    effects::make_mark_at(effects::take_small_effect(c), one + thing::POSITION, size, (s32)size / 2);

    u16 colours[SPLINTER_COLOURS];
    splinter_colours(one, colours);
    for (u32 i = 0; i < size / SIZE_OF_A_SPLINTER; i++) {
        const u32 colour = colour_of(colours[random_number() % SPLINTER_COLOURS]);
        const u32 splinter = effects::take_small_effect(c);
        shots::call_game(c, ROUTINE_FLYING_SPARK, splinter, one + thing::BODY + body::POSITION, colour);
    }
}

// All around and upwards
void scatter_leaves(CPU* c, u32 one) {
    constexpr u32 LEAVES_OF_A_TREE = 6;
    const u32 its_body = one + thing::BODY;
    const s32 radius = physics::radius_of(its_body);
    const StackRoom room(c, 2 * position::SIZE);
    const u32 place = room.address(), speed = room.at(position::SIZE);
    for (u32 i = 0; i < LEAVES_OF_A_TREE; i++) {
        const s32 around = (s32)(random_number() & 0xFFF), from_upright = (s32)(random_number() & 0x3FF);
        const s32 out = shots::sine(from_upright);
        const Vector way = {out * shots::sine(around) >> 12, -shots::cosine(from_upright) - 15, out * shots::cosine(around) >> 12};
        write_vector(speed, way);
        write_vector(place, {thing::x(one) + (way.x * radius >> 13), middle_height(its_body), thing::z(one) + (way.z * radius >> 13)});
        shots::call_game(c, ROUTINE_SHOW, LEAVES, place, speed);
    }
}

// ---------------------------------------------------------------- what comes out of it
void let_crates_out(CPU* c, u32 one) {
    constexpr u32 RADIUS = 128, HEIGHT = 256, SPEED = 60, IN_BATTLE = 0x10;
    constexpr s32 UPWARDS = -150, ABOVE = 256, BETWEEN_TWO = 256;
    const u32 WAY_TO_MIDDLE = ra(0x80053E2Cu);   // a position: half a crate upwards
    u32 angle = 0;
    for (u32 left = scenery::hidden_crates(one); left; left--) {
        if (game_list::used(CRATE_LIST) >= crates_dropped_most()) continue;
        const u32 out = shots::call_game(c, ROUTINE_NEW_CRATE, shots::call_game(c, ROUTINE_PLACE_FOR_CRATE), 1);
        if (!out) continue;
        const u32 its_body = out + crate::BODY;
        body::shape.set(its_body, body::PILLAR);
        body::radius.set(its_body, RADIUS);
        body::radius_squared.set(its_body, RADIUS * RADIUS);
        body::pillar_height.set(its_body, HEIGHT);
        shots::call_game(c, ROUTINE_BODY_OFFSET, its_body, WAY_TO_MIDDLE);
        crate::facing.set(out, (s16)(crate::facing(out) + BETWEEN_TWO));
        copy_place(out + crate::POSITION, one + thing::POSITION);
        crate::y.set(out, (s16)(body::y(one + thing::BODY) - ABOVE));
        shots::call_method(c, thing::routines(out), THROW, out, angle, SPEED, (u32)UPWARDS);
        set_flag(crate::state, out, crate::LOOSE | IN_BATTLE);
        shots::call_game(c, ROUTINE_BODY_FOLLOWS, out);
        angle = (angle + BETWEEN_TWO) & 0xFFF;
    }
}

// Each sort of gift in a ring of its own, thrown higher than the one before
void leave_gifts(CPU* c, u32 one) {
    constexpr s32 UPWARDS = 75, HIGHER = 32;
    constexpr u16 PACE = 30;
    const u32 type = scenery::type(one);
    if (!scenery_type::gift_count(type)) return;
    if ((random_number() & 0xFFF) >= scenery_type::gives_chance(type) || setup::tutorial(MATCH_SETUP)) return;
    for (u32 i = 0; i < scenery_type::gift_count(type); i++) {
        const u32 gift = scenery_type::gift(type, i), from_angle = random_number(), many = scenery_gift::how_many(gift);
        for (u32 which = 0; which < many; which++) {
            const u32 item = shots::call_game(c, ROUTINE_PUT_ITEM, scenery_gift::toy(gift), 0, one + thing::POSITION);
            if (!item) continue;
            thing::heading.set(item, (u16)((which * 4096 / many + from_angle) & 0xFFF));
            thing::pace.set(item, PACE);
            item::speed_y.set(item, (s16)((-UPWARDS - (s32)i * HIGHER) * 64));
        }
    }
}

// ---------------------------------------------------------------- a team's base
constexpr u32 PLAYER_LOST = 253, PLAYER_LOST_HINT = 254;   // among the level's texts
constexpr u32 LAST_BASE = 233, BASE_OF_COLOUR = 244, BEACON_GONE = 229;

// The disc names its own colours only. A text begins with how it lies on the screen and ends with its line
void tell_base_of(u32 colour) {
    if (!team_colours::is_of_port((int)colour)) return show_message(BASE_OF_COLOUR + colour);
    const u32 WRITTEN = PORT_RAM + 0x61480;
    constexpr const char *BEFORE[] = {"_C", "_CBASE ", "_CBASE "}, *AFTER[] = {" BASE DESTROYED\r", " DISTRUTTA\r", " DESTRUIDA\r"};
    const u32 language = std::min<u32>(options::language(OPTIONS), 2);
    std::string name = team_colours::of((int)colour).names[language];
    for (char& letter : name) letter = (char)toupper(letter);
    const std::string text = BEFORE[language] + name + AFTER[language];
    for (u32 i = 0; i <= text.size(); i++) mem_write8(WRITTEN + i, (u8)text.c_str()[i]);
    mem_write32(MESSAGE, WRITTEN);
}

// Alone against the computer the player is told whose base it was
void tell_lone_player(u32 its_team) {
    constexpr u32 MAP_OF_LAST_BASE = 30;
    if (team::number(its_team) == 0) {
        mem_write32(HINT, mem_read32(mem_read32(TEXTS_AT) + 4 * PLAYER_LOST));
        mem_write32(HINT_SINCE, mem_read32(BATTLE_CLOCK));
        show_message(PLAYER_LOST_HINT);
    } else {
        if (setup::map(MATCH_SETUP) == MAP_OF_LAST_BASE) show_message(LAST_BASE);
        else tell_base_of(team::colour(its_team));
    }
}

void make_crater(CPU* c, u32 one, u32 width, u32 depth, u32 harm) {
    shots::call_game(c, ROUTINE_MAKE_CRATER, one + thing::POSITION, width, depth, harm);
}

void break_base_of(CPU* c, u32 one, u32 its_team) {
    play(BASE_BREAKS, one);
    if (setup::players(MATCH_SETUP) == 1 && !setup::tutorial(MATCH_SETUP) && !has(one, scenery::CHARGER)) tell_lone_player(its_team);
    make_crater(c, one, 1000, 3000, 0);
    make_crater(c, one, 500, 0, 400);
    const u32 its_pad = scenery::base(one), sign = pad::base_sign(its_pad);
    if (!has(one, scenery::NO_TEAM_COLOUR) && sign) shots::call_method(c, thing::routines(sign), LEAVE_BATTLE, sign);
    if (!has(one, scenery::CHARGER)) shots::call_game(c, ROUTINE_PAD_DESTROYED, its_pad);
}

// ---------------------------------------------------------------- a charger, a base that several teams share
template <class Do> void for_each_other_charger(u32 but_not, Do what) {
    for_each([&](u32 one) {
        if (one != but_not && has(one, scenery::CHARGER)) what(one);
    });
}

// The teams of the computer have another one from now on, or with the last they all lose their pads
void charger_is_gone(CPU* c, u32 one) {
    constexpr u32 FIRST_OF_COMPUTER = 1, PADS_OF_GAME = 4;
    u32 other = 0;
    for_each_other_charger(one, [&](u32 charger) {
        if (!other && watcher::number(charger) != watcher::NO_NUMBER) other = charger;   // one that is still there
    });
    for (u32 number = FIRST_OF_COMPUTER; number < PADS_OF_GAME; number++) {
        if (!other) shots::call_game(c, ROUTINE_PAD_DESTROYED, pad_at(number));
        else if (pad::base_thing(pad_at(number)) == one) pad::base_thing.set(pad_at(number), other);
    }
}

// ---------------------------------------------------------------- what is left of it
// Its second mesh. It is a new thing for whoever watched it, and it has a little life of its own
void become_a_wreck(CPU* c, u32 one) {
    constexpr s16 LIFE = 100, SMOKES_FOR = 160;
    constexpr u32 ALL_OF_IT = 1000;
    lists::leave(c, one);
    lists::join_anew(one);
    thing::life.set(one, LIFE);
    clear_flag(scenery::flags, one, scenery::BASE | scenery::BASE_SIGN);
    shots::call_game(c, ROUTINE_HEAL, one, ALL_OF_IT);
    shots::call_game(c, ROUTINE_OUT_OF_TOUCH, one);
    measure_body(c, one);
    scenery::smoke_steps.set(one, SMOKES_FOR);
    for (u32 axis = 0; axis < scenery::STRETCHED; axis++) {
        scenery::lean.set(one, axis, 0);
        scenery::bend.set(one, axis, 0);
    }
    start_moving(one);
}

// The hangar's owner stands where it was
void let_owner_out(CPU* c, u32 one) {
    const u32 group = team_of_hangar(3), owner = new_guard(c, unit_type::MECH_BOSS, group);
    thing::x.set(owner, body::x(one + thing::BODY));
    thing::z.set(owner, body::z(one + thing::BODY));
    thing::y.set(owner, ground_height(c, one + thing::POSITION));
    join_group(c, owner, group);
}

} // namespace

void warn_other_chargers(u32 one) {
    for_each_other_charger(one, [](u32 charger) {
        if (const u32 its_pad = scenery::base(charger)) pad::event_at.set(its_pad, mem_read32(BATTLE_TIME));
    });
}

void break_down(CPU* c, u32 one) {
    shots::call_game(c, ROUTINE_COUNT_WRECK, scenery::attacker(one), one);
    if (const u32 inside = scenery::inhabitant(one)) shots::call_game(c, ROUTINE_COME_OUT, inside);
    if (mem_read32(HANGAR_AT) == one) mem_write32(HANGAR_AT, 0);
    let_crates_out(c, one);
    burst(c, one);
    shots::call_game(c, ROUTINE_CHANGE_SECTOR, one, OUT_OF_ALL);

    const u32 its_team = has(one, scenery::BASE) ? team_of_base(one) : 0;
    if (its_team) break_base_of(c, one, its_team);
    else make_crater(c, one, scenery_type::blast(scenery::type(one)), 2500, 0);
    if (has(one, scenery::GENERATOR)) play(BASE_BREAKS, one);
    if (has(one, scenery::CHARGER)) charger_is_gone(c, one);

    shots::call_game(c, ROUTINE_DROP_PRIZE, one);
    leave_gifts(c, one);
    if (!has(one, scenery::WRECKED) && is_of_type_with(one, scenery_type::SHEDS_LEAVES)) scatter_leaves(c, one);
    thing::y.set(one, ground_height(c, one + thing::POSITION));
    set_flag(scenery::flags, one, scenery::WRECKED);
    if (has(one, scenery::HANGAR)) {
        clear_flag(scenery::flags, one, scenery::HANGAR);
        let_owner_out(c, one);
    }
    if (has(one, scenery::BLINKS)) show_message(BEACON_GONE);
    clear_flag(scenery::flags, one, scenery::BLINKS | scenery::GENERATOR);

    const bool leaves_a_wreck = model::mesh_count(figure::model(thing::skeleton(one))) >= 2;
    if (leaves_a_wreck) become_a_wreck(c, one);
    else shots::call_method(c, thing::routines(one), LEAVE_BATTLE, one);
}

// ENG 80090820 (it)
void breaks(CPU* c) { break_down(c, c->r[4]); }

// ENG 80091E38 (it)
void lets_crates_out(CPU* c) { let_crates_out(c, c->r[4]); }

// ENG 80093720 (a charger that is gone)
void charger_gone(CPU* c) { charger_is_gone(c, c->r[4]); }

// ENG 8009355C (a charger that was hit)
void chargers_warned(CPU* c) { warn_other_chargers(c->r[4]); }

} // namespace scenery_ours
