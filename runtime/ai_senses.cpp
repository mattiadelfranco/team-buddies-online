// ai_senses.cpp - the votes: how a mind's question about the world becomes points (ai.h).
//
// A sense is a row of 28 bytes made from the disc's PERCEPT table; the game has 807. Most ask one question
// (ai_questions.cpp), whose answer is a number, and turn it into points on a line drawn through a few places: with
// (0, 100) and (4000, 0) an enemy close by is worth 100, one 2000 away 50, one past 4000 nothing. The others put senses
// together: the least of them ("armed AND near"), the most ("hurt OR alone"), their mean.
#include "ai.h"

namespace ai {
namespace {

constexpr u32 SENSES = ra(0x8010E65Cu);       // -> the senses
constexpr u32 SENSE_COUNT = ra(0x8010E660u);

const s32 FULL_POINTS = 100;
const u32 DIVIDED_BY_ZERO = ~0u;          // what the PlayStation's processor gives for it

u32 sense_row(u32 number) { return mem_read32(SENSES) + sense::SIZE * number; }

u32 part_row(u32 of_sense, u32 i) {
    const u32 PART_SIZE = 4;
    return sense_row(mem_read16(sense::parts(of_sense) + PART_SIZE * i));
}

u32 team_of_mind(u32 of_mind) { return unit::team(mind::unit(of_mind)); }

// ------------------------------------------------------------------ senses put together
// Those that go through a list, of parts or of a team, do that with the register TooNear is about (ai.h).
// GAME 800CC398: the least of its parts, from 100 down. The first that gives nothing settles it.
u32 least_of_parts(CPU* c, u32 of_sense, u32 of_mind, TooNear) {
    s32 least = FULL_POINTS;
    for (u32 i = 0; i < sense::part_count(of_sense) && least != 0; i++) {
        const s32 points = (s32)sense_ask(c, part_row(of_sense, i), of_mind, TooNear::IGNORED);
        if (points < least) least = points;
    }
    return (u32)least;
}

// GAME 800CC460: the most of its parts. One that gives all this sense can ever give settles it.
u32 most_of_parts(CPU* c, u32 of_sense, u32 of_mind, TooNear) {
    s32 most = 0;
    for (u32 i = 0; i < sense::part_count(of_sense); i++) {
        const s32 points = (s32)sense_ask(c, part_row(of_sense, i), of_mind, TooNear::IGNORED);
        if (points <= most) continue;
        most = points;
        if ((u32)most == sense::most(of_sense)) break;
    }
    return (u32)most;
}

// GAME 800CC52C: the mean of its parts.
u32 mean_of_parts(CPU* c, u32 of_sense, u32 of_mind, TooNear) {
    const u32 count = sense::part_count(of_sense);
    if (count == 0) return DIVIDED_BY_ZERO;
    u32 sum = 0;
    for (u32 i = 0; i < count; i++) sum += sense_ask(c, part_row(of_sense, i), of_mind, TooNear::IGNORED);
    return (u32)((s32)sum / (s32)count);
}

// How many points one of a sense's two parts has more than the other, 0 when it has fewer. Only for two parts.
u32 lead_of_part(CPU* c, u32 of_sense, u32 of_mind, TooNear too_near, bool of_first) {
    if (sense::part_count(of_sense) != 2) return 0;
    const s32 first = (s32)sense_ask(c, part_row(of_sense, 0), of_mind, too_near);
    const s32 second = (s32)sense_ask(c, part_row(of_sense, 1), of_mind, too_near);
    const s32 ahead = of_first ? first : second;
    const s32 behind = of_first ? second : first;
    return ahead > behind ? (u32)(ahead - behind) : 0;
}

// GAME 800CC5EC and 800CC6AC: the first part over the second, and the second over the first.
u32 lead_of_first(CPU* c, u32 of_sense, u32 of_mind, TooNear too_near) { return lead_of_part(c, of_sense, of_mind, too_near, true); }
u32 lead_of_second(CPU* c, u32 of_sense, u32 of_mind, TooNear too_near) { return lead_of_part(c, of_sense, of_mind, too_near, false); }

// GAME 800CC76C: its one part asked of everyone in the team, the least of the answers.
u32 least_of_team(CPU* c, u32 of_sense, u32 of_mind, TooNear) {
    const u32 part = part_row(of_sense, 0);
    s32 least = FULL_POINTS;
    each_member(team_of_mind(of_mind), [&](u32 member) {
        const s32 points = (s32)sense_ask(c, part, member + unit::MIND, TooNear::IGNORED);
        if (points < least) least = points;
        return least != 0;
    });
    return (u32)least;
}

// GAME 800CC850: the same, the most of the answers.
u32 most_of_team(CPU* c, u32 of_sense, u32 of_mind, TooNear) {
    const u32 part = part_row(of_sense, 0);
    s32 most = 0;
    each_member(team_of_mind(of_mind), [&](u32 member) {
        const s32 points = (s32)sense_ask(c, part, member + unit::MIND, TooNear::IGNORED);
        if (points <= most) return true;
        most = points;
        return (u32)most != sense::most(of_sense);
    });
    return (u32)most;
}

// GAME 800CC944: meant as the mean of the team's answers. The game does not add them up: it keeps the last member's
// alone, puts this mind's own on top when that one is not 0, and divides by the number of members. Kept as it is, for a
// battle has to go the same way with the game's code and with ours.
u32 mean_of_team(CPU* c, u32 of_sense, u32 of_mind, TooNear) {
    const u32 part = part_row(of_sense, 0);
    const u32 of_team = team_of_mind(of_mind);
    u32 last = 0;
    each_member(of_team, [&](u32 member) {
        last = sense_ask(c, part, member + unit::MIND, TooNear::IGNORED);
        if ((s32)last > 0) last += sense_ask(c, part, of_mind, TooNear::IGNORED);
        return true;
    });
    const u32 count = game_list::used(team::members.at(of_team));
    return count ? last / count : DIVIDED_BY_ZERO;
}

// A sense that always gives the same: GAME 800C9AD8 and 800C9AE0 (0), 800C9EC8, 800C9ED0, 800C9ED8, 800C9CF4.
template <u32 POINTS> u32 always(CPU*, u32, u32, TooNear) { return POINTS; }

struct Combination {
    u32 routine; // the game's
    u32 (*ask)(CPU* c, u32 of_sense, u32 of_mind, TooNear too_near);
};
constexpr Combination k_combinations[] = {
    {ra(0x800CC398u), least_of_parts},
    {ra(0x800CC460u), most_of_parts},
    {ra(0x800CC52Cu), mean_of_parts},
    {ra(0x800CC5ECu), lead_of_first},
    {ra(0x800CC6ACu), lead_of_second},
    {ra(0x800CC76Cu), least_of_team},
    {ra(0x800CC850u), most_of_team},
    {ra(0x800CC944u), mean_of_team},
    {ra(0x800C9AD8u), always<0>},
    {ra(0x800C9AE0u), always<0>},
    {ra(0x800C9EC8u), always<25>},
    {ra(0x800C9ED0u), always<50>},
    {ra(0x800C9ED8u), always<75>},
    {ra(0x800C9CF4u), always<100>},
};

} // namespace

// ------------------------------------------------------------------ from an answer to points
// GAME 800C9B2C: the height of a sense's line at `answer`: level before its first place and after its last, straight
// between two. An answer below 0 counts as 0; a sense without a line gives nothing.
u32 points_for(u32 of_sense, u32 answer) {
    const u32 count = sense::point_count(of_sense);
    const u32 answers = sense::answers(of_sense);
    const u32 points = sense::points(of_sense);
    if (count == 0) return 0;
    if ((s32)answer < 0) answer = 0;
    if (answer <= word_at(answers, 0)) return word_at(points, 0);
    if (answer >= word_at(answers, count - 1)) return word_at(points, count - 1);

    u32 after = 1;
    while (after < count && word_at(answers, after) < answer) after++;
    if (after == count) return 0;
    const u32 before = after - 1;
    s32 width = (s32)(word_at(answers, after) - word_at(answers, before));
    s32 way_in = (s32)(answer - word_at(answers, before));
    const u32 height = word_at(points, after) - word_at(points, before);
    // squared distances are large: without their low halves the product below fits in 32 bits
    const s32 LOW_HALF = 0xFFFF;
    if (width > LOW_HALF && way_in > LOW_HALF) {
        width >>= 16;
        way_in >>= 16;
    }
    const s32 rise = (s32)(height * (u32)way_in);
    return word_at(points, before) + (u32)(rise / width);
}

// GAME 800C9C7C: how far two places are from one another on the ground, squared: the lines of the senses that ask it are
// drawn for that, which spares the game a root. map_sub16: on a large map a difference may not fit in 16 bits.
u32 distance_squared(u32 from, u32 to) {
    const s32 across = (s16)map_sub16(position::x(from), position::x(to));
    const s32 along = (s16)map_sub16(position::z(from), position::z(to));
    return (u32)(across * across) + (u32)(along * along);
}

// ------------------------------------------------------------------ asking
// Asks a sense for a mind and gives the points. One whose routine is none of ours is asked the game's way.
u32 sense_ask(CPU* c, u32 of_sense, u32 of_mind, TooNear too_near) {
    const u32 routine = sense::routine(of_sense);
    u32 points;
    if (question_ask(c, routine, of_sense, of_mind, too_near, points)) return points;
    for (const Combination& combination : k_combinations)
        if (combination.routine == routine) return combination.ask(c, of_sense, of_mind, too_near);
    return call(c, routine, of_sense + (u32)(s32)sense::adjust(of_sense), of_mind);
}

// GAME 800C8C50: a sense's points for a mind, in a vote where another way out already has `to_beat`. If the most it
// can give is not more than that it is not even asked, and gives 0. A sense that can give nothing is asked all the same.
u32 sense_vote(CPU* c, u32 sense_number, u32 of_mind, u32 to_beat, TooNear too_near) {
    const u32 row = sense_row(sense_number & 0xFFFF);
    if (row == 0) return 0;
    const u32 most = sense::most(row);
    if (most != 0 && most <= to_beat) return 0;
    return sense_ask(c, row, of_mind, too_near);
}

// GAME 800C9950: the most points a sense can ever give, written into its row the first time: the highest of its parts,
// or the highest place of its line, or, with neither, what it always says.
u32 sense_most(CPU* c, u32 of_sense) {
    if (sense::most(of_sense) != sense::NOT_KNOWN) return sense::most(of_sense);
    const u32 parts = sense::part_count(of_sense);
    const u32 places = sense::point_count(of_sense);
    u32 most = 0;
    if (parts != 0) {
        for (u32 i = 0; i < parts; i++) {
            const u32 of_part = sense_most(c, part_row(of_sense, i));
            if (of_part > most) most = of_part;
        }
    } else if (places != 0) {
        for (u32 i = 0; i < places; i++) {
            const u32 height = word_at(sense::points(of_sense), i);
            if (height > most) most = height;
        }
    } else {
        const u32 NO_MIND = 0;
        most = sense_ask(c, of_sense, NO_MIND, TooNear::IGNORED);
    }
    sense::most.set(of_sense, most);
    return most;
}

// GAME 800C9A7C: finds that for every sense, when a level's tables have been read. (The game does the first one even if
// there were none; there always are.)
void senses_ready(CPU* c) {
    const u32 first = sense_row(0);
    u32 number = 0;
    do {
        sense_most(c, first + sense::SIZE * number);
        number++;
    } while (number < mem_read32(SENSE_COUNT));
}

} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
bool ai_sense_vote(CPU* c) {
    const u32 sense_number = c->r[4];
    const u32 of_mind = c->r[5];
    const u32 to_beat = c->r[6];
    const u32 best_way = c->r[19];
    c->r[2] = ai::sense_vote(c, sense_number, of_mind, to_beat, best_way == 0 ? ai::TooNear::ASKED : ai::TooNear::IGNORED);
    return true;
}

bool ai_sense_most(CPU* c) {
    const u32 of_sense = c->r[4];
    c->r[2] = ai::sense_most(c, of_sense);
    return true;
}

bool ai_senses_ready(CPU* c) {
    ai::senses_ready(c);
    return true;
}
