// unit_hit.cpp - the rewrite's units family: what a hit does to a unit: a shot, a blow, a thrown unit, a vehicle, a ball.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_FLASH = ra(0x80076790u);           // (a thing, 1, 0)
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);      // (a thing): it was invisible and comes in sight in a ring of puffs
const u32 ROUTINE_SET_ENDING = ra(0x80078A50u);      // (a thing, how it would go if it died now: 0 or ENDS_IN_PIECES)
const u32 ROUTINE_WARM = ra(0x80076714u);            // (a thing, by how many degrees, 0), below 0 colder, until it is a block of ice
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud)
const u32 ROUTINE_COUNT_FOR_TEAM = ra(0x8007AA5Cu);  // (a team, what, how many): for the numbers at the battle's end
const u32 ROUTINE_SHOT_ENDS_ON = ra(0x8008591Cu);    // (a kind of thing, a shot): the sparks of a shot on one of that kind
const u32 ROUTINE_PUSH_OF_SHOT = ra(0x8010C194u);    // (a shot, -> the body it hit, -> the speed to throw that at)
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);        // (x, z) -> the angle of that direction
const u32 ROUTINE_FEEL_PAIN = ra(0x800CD96Cu);       // (a mind, how much)
const u32 ROUTINE_BLAME = ra(0x800CDAA8u);           // (a mind, whom)
const u32 ROUTINE_FEAR = ra(0x800CD8BCu);            // (a mind, whom)
const u32 ROUTINE_SET_ATTITUDE = ra(0x800CCD58u);    // (a mind, an attitude, for how many steps)
const u32 ROUTINE_TIE = ra(0x800725A4u), ROUTINE_UNTIE = ra(0x80074B50u); // (who points, at what)
const u32 ROUTINE_LET_WEAPON_GO = ra(0x80077EC8u);   // (a unit, 1: it dies)
const u32 ROUTINE_STEAL_WEAPON = ra(0x80064DE8u);    // (a unit, who struck it): one of the thieves takes what it has in its hands
const u32 ROUTINE_BOAST = ra(0x8006173Cu);           // (a unit, with which voice, the colour of whom it hit)
const u32 ROUTINE_CRY_OUT = ra(0x800619ECu);         // (a unit, the voice of what hit it)
const u32 ROUTINE_BACK_IN_PLACE = ra(0x80076970u);   // (a unit): if it was launched it is not any more
const u32 ROUTINE_UNIT_IN_VIEW = ra(0x80079E54u);    // (a team) -> its unit that a view follows, 0 none
const u32 ROUTINE_CLEAR_VIEW = ra(0x800A0AA0u);      // (a view)
const u32 ROUTINE_PANEL_OF = ra(0x80093C90u);        // (a panel, a unit, which view)
const u32 ROUTINE_TEAM_PANEL_OF = ra(0x8007BA7Cu);   // (a panel, its view, a unit, which view)
const u32 USUAL_TEMPERATURE = ra(0x800B57C8u);       // in degrees
const u32 MIND_CLOCK = ra(0x800BDF9Cu);              // the clock minds go by
const u32 TEAMS_THAT_SCORE = ra(0x800BE814u);        // how many; the others are not played by anyone
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

// ---------------------------------------------------------------- the game's numbers
constexpr s32 A_DEGREE = 64;                         // of unit::warmth
constexpr s32 BRITTLE = -100 * A_DEGREE, HOT = 50 * A_DEGREE, THAWS_FROM = 101;
constexpr u32 ENDS_IN_PIECES = 0x20000;
constexpr u32 DEADLY = 999;                          // more than any unit's life
constexpr u32 BLOW_SOUND = 26, BLOW_LOUDNESS = 2048;
constexpr u32 STRANGER_HIT_VOICE = 57, OWN_SIDE_VOICE = 43, BRUISER_VOICE = 54, SPARKS_VOICE = 53;
constexpr s32 HARD = 20;                             // life
constexpr s32 BREAKS_ICE = 8;                        // a weaker blow does not
constexpr u32 SHAKING_STEPS = 20, SHAKING_A_LIFE = 4;
constexpr u32 ANTI_BULK_SHOT = 68;                   // number of a type of shot,
constexpr s32 ANTI_BULK_TIMES = 5;                   // which hurts these two types of unit so many times as much
constexpr u32 BULKY = 5, BULKY_PLACED = 39;
constexpr u32 MEDIC = 3, MEDIC_PLACED = 41;
constexpr s32 COLD_TAKES = 75;                       // of unit::life_to_come
constexpr s32 PAIN_LASTS = 1000;                     // on the minds' clock
constexpr u32 PUMPED_FULL = 3072;                    // of unit::swollen: the next shot bursts it
constexpr u32 DIZZY_A_LIFE = 64;
constexpr s16 BATTLE_WITHOUT_STUNS = 4;              // setup::battle_type; there a unit lets go less easily, too
constexpr u32 HARM_TO_OWN_SIDE = 14;                 // one of the counts of a team
constexpr u32 RAM_HARD_HARM = 40;
constexpr s32 RUN_OVER_UPWARDS = -8960, RUN_OVER_SPEED = 35;
constexpr u32 BALL_HARM = 30, BALL_WARMS = 200;
constexpr u32 SCARED_STEPS = 100, SCARED_ATTITUDE = 9, SCARED_ATTITUDE_STEPS = 75;
constexpr u32 LET_FLY_SPEED = 128;
constexpr s32 LET_FLY_UPWARDS = -128;
constexpr u32 RUMBLES_FROM = 15, RUMBLE_LEAST = 60, RUMBLE_MOST = 255;

u32 type_number(u32 buddy) { return unit_type::number(unit::type(buddy)); }
bool is_medic(u32 one) { return type_number(one) == MEDIC || type_number(one) == MEDIC_PLACED; }
bool is_bulky(u32 one) { return type_number(one) == BULKY || type_number(one) == BULKY_PLACED; }
s32 usual_temperature() { return (s32)mem_read32(USUAL_TEMPERATURE); }
s32 usual_warmth() { return usual_temperature() * A_DEGREE; }

// Something that was shot or that strikes, and what the game's routines for its kind say of it
struct Shot {
    u32 record, owner;
    s32 harm;                                        // how much life it takes
    bool is_blow;                                    // struck by hand or foot, not shot
    Shot(CPU* c, u32 what)
        : record(what), owner(shot::owner(what)), harm((s32)call_own(c, what, own_routine::HARM)),
          is_blow(call_own(c, what, own_routine::IS_BLOW) != 0) {}
};

// What has come of a hit when all is counted
struct Outcome {
    bool in_pieces;                                  // so cold that it breaks
    u32 felt;                                        // how much life it took, for its player's pad
};

void take_harm(CPU* c, u32 buddy, u32 harm) { call_own(c, buddy, own_routine::TAKE_HARM, harm); }

// A hit this hard also makes it lose its aim
void take_felt_harm(CPU* c, u32 buddy, s32 harm, Outcome& outcome) {
    if (harm >= HARD) unit::state.set(buddy, unit::state(buddy) | unit::LOOKS_AHEAD);
    outcome.felt = (u32)harm;
    take_harm(c, buddy, (u32)harm);
}

// Whoever burnt it stays the one who gets the credit for its death; else it is the last who hit it
void credit(u32 buddy, u32 team) {
    if (unit::warmth(buddy) <= HOT || !team || !unit::struck_by(buddy)) unit::struck_by.set(buddy, team);
}

u32 team_of_owner(CPU* c, u32 owner) {
    if (!owner) return 0;
    const ThingKind kind = kind_of(c, owner);
    if (kind == KIND_UNIT) return unit::team(owner);
    if (kind != KIND_VEHICLE) return 0;
    const u32 gunner = vehicle::gunner(owner);
    return gunner ? unit::team(gunner) : 0;
}

void shake_its_view(u32 buddy, const Shot& shot) {
    const u32 its_view = unit::state_flags(buddy) & unit::LOOKS_ABOUT ? unit::view(buddy) : 0;
    const u32 its_camera = its_view ? view::camera(its_view) : 0;
    if (!its_camera) return;
    u16 strength = (u16)((u32)shot.harm * SHAKING_A_LIFE);
    if (!strength) {
        const s32 degrees = unit::warmth(shot.record) >> 6;
        strength = (u16)(degrees < 0 ? -degrees : degrees);
    }
    camera::shaking_steps.set(its_camera, SHAKING_STEPS);
    camera::shaking.set(its_camera, strength);
}

void feel_temperature(CPU* c, u32 buddy, s32 temperature) {
    c->r[6] = 0;
    call_game(c, ROUTINE_WARM, buddy, (u32)temperature);
    if (!(unit::body_flags(buddy) & unit::IN_ICE)) return;
    if (temperature < usual_warmth()) {              // degrees against 64ths, as the game has it: the usual is 0
        unit::life_to_come.set(buddy, (s16)(unit::life_to_come(buddy) - COLD_TAKES));
    } else if (temperature >= THAWS_FROM) {
        unit::body_flags.set(buddy, unit::body_flags(buddy) & ~unit::IN_ICE);
        unit::warmth.set(buddy, (s16)usual_warmth());
    }
}

void forget_old_pain(u32 its_mind) {
    const u32 now = mem_read32(MIND_CLOCK);
    if ((s32)(now - mind::hurt_at(its_mind)) <= PAIN_LASTS) return;
    mind::hurt_at.set(its_mind, now);
    mind::pain.set(its_mind, 0);
}

// Whatever they hit with their hands, medics stun
void stun_at_once(CPU* c, u32 buddy) {
    const u32 type = unit::type(buddy);
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::STUNNED);
    unit::stunned_steps.set(buddy, unit_type::stun_steps(type));
    unit::dizzy.set(buddy, (u16)(unit_type::stun_limit(type) * DIZZY_A_LIFE));
    call_own(c, buddy, own_routine::NO_PUSH);
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::IN_AIR | unit::JUMPED);
}

void hurt_by_shot(CPU* c, u32 buddy, const Shot& shot, u32 owner_team, Outcome& outcome) {
    const u32 type = shot::type(shot.record), its_mind = buddy + unit::MIND;
    shake_its_view(buddy, shot);
    s32 harm = shot.harm;
    if (type && (u16)shot_type::number(type) == ANTI_BULK_SHOT && is_bulky(buddy)) harm = (s16)(harm * ANTI_BULK_TIMES);
    take_felt_harm(c, buddy, harm, outcome);
    if (!harm) {
        outcome.in_pieces = false;
    } else if (owner_team == unit::team(buddy)) {
        c->r[6] = 1;
        call_game(c, ROUTINE_COUNT_FOR_TEAM, owner_team, HARM_TO_OWN_SIDE);
    }
    if (type && shot_type::temperature(type) != usual_temperature()) feel_temperature(c, buddy, shot_type::temperature(type));
    call_game(c, ROUTINE_FEEL_PAIN, its_mind, (u32)shot.harm);
    forget_old_pain(its_mind);
    call_game(c, ROUTINE_BLAME, its_mind, shot.owner);

    if (unit::swollen(buddy) >= PUMPED_FULL && !shot.is_blow && harm > 0) take_harm(c, buddy, DEADLY);
    unit::dizzy.set(buddy, (u16)(unit::dizzy(buddy) + (u32)shot.harm * DIZZY_A_LIFE));
    if (setup::battle_type(SETUP) != BATTLE_WITHOUT_STUNS && shot.is_blow && shot.owner && is_medic(shot.owner)) stun_at_once(c, buddy);
    if (!(unit::state_flags(buddy) & unit::DYING) && !shot.is_blow) {
        c->r[6] = unit::thrown_x.at(buddy);
        call_game(c, ROUTINE_PUSH_OF_SHOT, shot.record, body::x.at(buddy + unit::BODY));
    }
}

void struck_by_shot(CPU* c, u32 buddy, const Shot& shot, Outcome& outcome) {
    if (shot.is_blow) {
        c->r[6] = BLOW_LOUDNESS;
        call_game(c, ROUTINE_SOUND, BLOW_SOUND, unit::x.at(buddy));
        if ((u32)shot.harm < BREAKS_ICE) outcome.in_pieces = false;
    }
    if ((s32)team::number(unit::team(buddy)) >= (s32)mem_read32(TEAMS_THAT_SCORE)) say(c, buddy, STRANGER_HIT_VOICE);
    const u32 owner_team = team_of_owner(c, shot.owner);
    if (owner_team) credit(buddy, owner_team);
    if (!is_unharmed(buddy)) hurt_by_shot(c, buddy, shot, owner_team, outcome);

    call_game(c, ROUTINE_SHOT_ENDS_ON, (u32)kind_of(c, buddy), shot.record);
    if (shot.owner && call_own(c, shot.owner, own_routine::SORT) == SORT_BUDDY && unit::goal_unit(shot.owner) == buddy)
        unit::not_hit_steps.set(shot.owner, 0);
}

void struck_by_unit(CPU* c, u32 buddy, u32 other, Outcome& outcome) {
    const u32 its_mind = buddy + unit::MIND;
    outcome.in_pieces = false;
    forget_old_pain(its_mind);
    call_game(c, ROUTINE_BLAME, its_mind, other);
    call_game(c, ROUTINE_FEEL_PAIN, its_mind, 1);
}

// It is thrown up and out of the way even where nothing hurts it. A vehicle that does not ram on purpose takes as much
// life as `leftover`: the game has set no number for it, and uses what its caller was counting with.
void run_over(CPU* c, u32 buddy, u32 by_vehicle, u32 leftover, Outcome& outcome) {
    const u32 ramming = vehicle::ramming(by_vehicle);
    const u32 harm = ramming == vehicle::RAMS ? vehicle_type::ram_force(vehicle::type(by_vehicle))
                     : ramming == vehicle::RAMS_HARD ? RAM_HARD_HARM : leftover;
    if (!is_unharmed(buddy)) {
        if (harm >= (u32)HARD) unit::state.set(buddy, unit::state(buddy) | unit::LOOKS_AHEAD);
        outcome.felt = harm;
        take_harm(c, buddy, harm);
    }
    unit::speed_y.set(buddy, (s16)RUN_OVER_UPWARDS);
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::SPUN | unit::IN_AIR);
    const s32 away_x = unit::x(buddy) - unit::x(by_vehicle), away_z = unit::z(buddy) - unit::z(by_vehicle);
    const Flat away = direction_at(call_game(c, ROUTINE_ANGLE_OF, (u32)away_x, (u32)away_z));
    unit::speed_x.set(buddy, (s16)(away.x * RUN_OVER_SPEED >> 6));
    unit::speed_z.set(buddy, (s16)(away.z * RUN_OVER_SPEED >> 6));
}

void struck_by_ball(CPU* c, u32 buddy, u32 ball) {
    if (!(crate::flags(ball) & crate::BALL) || is_unharmed(buddy)) return;
    take_harm(c, buddy, BALL_HARM);
    c->r[6] = 0;
    call_game(c, ROUTINE_WARM, buddy, BALL_WARMS);
    credit(buddy, special_crate::team(ball));
}

void shake_its_pad(u32 buddy, u32 felt) {
    unit::rumble_steps.set(buddy, (u8)(unit::rumble_steps(buddy) + 1 + (felt >> 2)));
    if (felt < RUMBLES_FROM) return;
    const u32 wanted = RUMBLE_LEAST + 2 * felt, strength = wanted > RUMBLE_MOST ? RUMBLE_MOST : wanted;
    if (unit::rumble(buddy) < strength) unit::rumble.set(buddy, (u8)strength);
}

// What anything that hits a unit does to its life, its speed and its mind
void struck(CPU* c, u32 buddy, u32 what, u32 leftover) {
    if (!(unit::state_flags(buddy) & unit::DYING) && unit::warmth(buddy) >= usual_warmth()) {
        c->r[6] = 0;
        call_game(c, ROUTINE_FLASH, buddy, 1);
    }
    call_game(c, ROUTINE_SHOW_AGAIN, buddy);
    Outcome outcome{unit::warmth(buddy) < BRITTLE, 0};
    call_game(c, ROUTINE_SET_ENDING, buddy, outcome.in_pieces ? ENDS_IN_PIECES : 0);
    switch (kind_of(c, what)) {
    case KIND_SHOT: struck_by_shot(c, buddy, Shot(c, what), outcome); break;
    case KIND_UNIT: struck_by_unit(c, buddy, what, outcome); break;
    case KIND_VEHICLE: run_over(c, buddy, what, leftover, outcome); break;
    case KIND_CRATE: struck_by_ball(c, buddy, what); break;
    default: break;
    }
    if (outcome.in_pieces) {
        take_harm(c, buddy, DEADLY);
        call_game(c, ROUTINE_SET_ENDING, buddy, ENDS_IN_PIECES);
    }
    if (outcome.felt) shake_its_pad(buddy, outcome.felt);
}

// ---------------------------------------------------------------- who hit it, and what both say of it
void remember_attacker(CPU* c, u32 buddy, u32 attacker, u32 shot) {
    if (unit::last_attacker(buddy)) call_game(c, ROUTINE_UNTIE, buddy, unit::last_attacker(buddy));
    call_game(c, ROUTINE_TIE, buddy, attacker);
    unit::last_attacker.set(buddy, attacker);
    unit::attack_age.set(buddy, 0);
    unit::attack_voice.set(buddy, (u8)shot_type::voice(shot::type(shot)));
}

void boast(CPU* c, u32 attacker, u32 buddy) {
    c->r[6] = setup::colours(SETUP, team::number(unit::team(buddy)));
    call_game(c, ROUTINE_BOAST, attacker, unit::attack_voice(buddy));
}

void cry_out(CPU* c, u32 buddy) { call_game(c, ROUTINE_CRY_OUT, buddy, unit::attack_voice(buddy)); }

// In the story's missions some types have words of their own for a blow of theirs
void enjoy_blow(CPU* c, u32 attacker) {
    switch (type_number(attacker)) {
    case 0: case 33: case 36: case 37: say(c, attacker, BRUISER_VOICE); break;
    case 31: case 38: say(c, attacker, SPARKS_VOICE); break;
    }
}

void hit_by_unit(CPU* c, u32 buddy, u32 attacker, u32 shot) {
    const bool is_own_side = unit::team(attacker) == unit::team(buddy);
    remember_attacker(c, buddy, attacker, shot);
    if (is_own_side) say(c, buddy, OWN_SIDE_VOICE);
    else if (setup::versus(SETUP)) boast(c, attacker, buddy);
    else if (call_own(c, shot, own_routine::IS_BLOW)) enjoy_blow(c, attacker);
    else cry_out(c, buddy);
}

void hit_from_vehicle(CPU* c, u32 buddy, u32 by_vehicle, u32 shot) {
    const u32 gunner = vehicle::gunner(by_vehicle);
    if (!gunner || call_own(c, gunner, own_routine::SORT) != SORT_BUDDY || unit::team(gunner) == unit::team(buddy)) return;
    remember_attacker(c, buddy, gunner, shot);
    if (setup::versus(SETUP)) boast(c, gunner, buddy);
    else cry_out(c, buddy);
}

void hit_by_someone(CPU* c, u32 buddy, u32 owner, u32 shot) {
    if (owner != buddy && call_own(c, owner, own_routine::SORT) == SORT_BUDDY) hit_by_unit(c, buddy, owner, shot);
    else if (kind_of(c, owner) == KIND_VEHICLE) hit_from_vehicle(c, buddy, owner, shot);
}

// It throws away what it carries and what it has in its hands, and runs. The crate stays tied to it and `holds_up` as it was:
// the game forgets those here, where in other places it does not.
void frighten(CPU* c, u32 buddy, u32 owner) {
    const u32 its_mind = buddy + unit::MIND;
    c->r[6] = SCARED_ATTITUDE_STEPS;
    call_game(c, ROUTINE_SET_ATTITUDE, its_mind, SCARED_ATTITUDE);
    call_game(c, ROUTINE_FEAR, its_mind, owner);
    unit::scared_steps.set(buddy, SCARED_STEPS);
    if (unit::carries(buddy)) {
        fling_carried(c, buddy, LET_FLY_SPEED, LET_FLY_UPWARDS);
        unit::carries.set(buddy, 0);
    }
    if (unit::in_hand(buddy)) call_game(c, ROUTINE_LET_WEAPON_GO, buddy, 0);
}

// The view of its team goes back to the unit it followed, with all its panels
void give_view_back(CPU* c, u32 followed) {
    const u32 its_view = unit::view(followed);
    call_game(c, ROUTINE_CLEAR_VIEW, its_view);
    view::unit.set(its_view, followed);
    if (kind_of(c, followed) != KIND_UNIT) return;
    const auto set_panel = [&](u32 which) {
        c->r[6] = view::place(its_view);
        call_game(c, ROUTINE_PANEL_OF, its_view + view::PANELS + which * view::PANEL_BYTES, followed);
    };
    for (u32 which = 0; which < view::PANEL_COUNT - 1; which++) set_panel(which);
    c->r[6] = followed;
    c->r[7] = view::place(its_view);
    call_game(c, ROUTINE_TEAM_PANEL_OF, its_view + view::TEAM_PANEL, its_view);
    set_panel(view::PANEL_COUNT - 1);
}

// Hit on its way into the battle, it is in it at once
void end_arrival(CPU* c, u32 buddy) {
    const u32 followed = call_game(c, ROUTINE_UNIT_IN_VIEW, unit::team(buddy));
    if (followed) give_view_back(c, followed);
    unit::state_flags.set(buddy, unit::state_flags(buddy) & ~(unit::JUST_BORN | unit::HELPLESS));
    unit::body_flags.set(buddy, unit::body_flags(buddy) & ~unit::SPUN);
    call_game(c, ROUTINE_BACK_IN_PLACE, buddy);
}

void hit_by_shot(CPU* c, u32 buddy, u32 shot) {
    const u32 owner = shot::owner(shot);
    if (owner) hit_by_someone(c, buddy, owner, shot);
    const bool is_blow = call_own(c, shot, own_routine::IS_BLOW) != 0;
    if (!is_blow && shot_type::flags(shot::type(shot)) & shot_type::FRIGHTENS) frighten(c, buddy, owner);
    else if (is_blow && owner && call_own(c, owner, own_routine::SORT) == SORT_BUDDY) call_game(c, ROUTINE_STEAL_WEAPON, buddy, owner);
    if (unit::state_flags(buddy) & unit::JUST_BORN) end_arrival(c, buddy);
}

// The more dizzy, the less it holds on to; its limit is another in a battle in which nobody is stunned
bool holds_on(u32 buddy) {
    const u32 dizzy = unit::dizzy(buddy), limit = unit_type::stun_limit(unit::type(buddy));
    return setup::battle_type(SETUP) == BATTLE_WITHOUT_STUNS ? dizzy * 10 < limit : dizzy < limit / 4;
}

void let_go_when_dizzy(CPU* c, u32 buddy) {
    if (holds_on(buddy)) return;
    if (unit::carries(buddy)) {
        fling_carried(c, buddy, LET_FLY_SPEED, 0);
        unit::carries.set(buddy, 0);
    }
    if (unit::grabbed(buddy)) grab(c, buddy, 0);
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 800598DC (unit, what hit it): what that does to its life, its speed and its mind
bool unit_struck(CPU* c) {
    struck(c, c->r[4], c->r[5], c->r[16]);
    return true;
}

// ENG 800620D8 (unit, what hit it): all that a hit does to it; for a shot also what is said of it, and what it lets go
bool unit_hit(CPU* c) {
    const u32 buddy = c->r[4], what = c->r[5];
    struck(c, buddy, what, c->r[16]);
    if (kind_of(c, what) == KIND_SHOT) hit_by_shot(c, buddy, what);
    let_go_when_dizzy(c, buddy);
    return true;
}

// ENG 800625F4 (unit): a dizzy unit lets go of what it carries, and of whom it holds up
bool unit_let_go_when_dizzy(CPU* c) {
    let_go_when_dizzy(c, c->r[4]);
    return true;
}
