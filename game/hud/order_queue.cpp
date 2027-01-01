// order_queue.cpp - what each Buddy was told with the pointer by this machine's player and has still to do.
//
// The battle knows orders only: who is told one drops what he was at. So that a Buddy does one thing after another, what he is
// told to do later is kept here, on the machine of the player who said it, and goes to the battle as an order like any other
// when he has ended what he was at. That is seen by the attitude he was given (values/minds.txt): an order puts him in a state
// that keeps it. The mind drops it only some time after the job, so what the mind has the job about tells too: a job is over
// when that is gone, a base destroyed, an enemy dead, a crate on the pad or in another's hands.
//
// Orders are of two sorts. A job ends by itself, and others can wait for it. A standing order does not: it comes after all the
// jobs, and a new one takes the place of the one that waited. A Buddy that the player steers is told nothing by the battle, and
// forgets what he was at (unit_command.cpp): what he had waits here, and he takes it up again when the player goes on to another.
//
// The orders go out one at a time, each when the player's Buddy has given the one before on (pointer_orders.cpp). Online that
// is some frames later, and what is read of the battle may be a guess that is put right afterwards: nothing here is taken as
// done on one frame's word.
#include "order_queue.h"
#include "game/battle/ai/ai.h"
#include "game/battle/buddies/units.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/team_table.h"
#include "game/battle/weapons/shots.h"
#include <algorithm>
#include <deque>
#include <optional>
#include <string>

namespace order_hud {
maths::Vector place_of(const Target& t) { return t.about_thing ? shots::vector_at(t.thing + thing::POSITION) : t.place; }
}  // namespace order_hud

namespace order_queue {
namespace {

using namespace order_hud;

// An order is given on by the player's Buddy and taken by the other within a second of reaching the battle: only then does
// what he is at say whether he does it. Away from it for a few frames in a row, it is over
const int FRAMES_TO_BEGIN = 60, FRAMES_AWAY = 10;
const int FRAMES_TO_REACH = 30; // an order the battle never showed as waiting is not waited for longer than this

// What the attitude a Buddy was given says he is at: the states that the orders of values/orders.txt put a mind in, and that
// keep that attitude (values/minds.txt). It has them too when it took the job by itself. W_NONE: nothing that has a word here
Word job_by_attitude(u32 unit) {
    switch (mind::attitude_given(unit + unit::MIND)) {
    case 8: case 17: case 18: return W_ATTACK;   // an enemy or what can be broken; with all the others; an animal
    case 10: return W_ATTACK_BASE;
    case 13: return W_DEFEND_BASE;
    case 21: return W_FETCH;
    case 157: return W_STAY;                     // it went to a place, and keeps it
    default: return W_NONE;
    }
}

// A mind keeps that attitude for some time after the job, until the Buddy is back at rest: seconds, or as long as he fights on
// whoever is near. What tells that the job is over is the thing the mind has it about: the battle takes a thing out of every
// mind the moment it leaves, a base that is destroyed or an enemy that dies, and a mind lets go of a crate that is on the pad
bool has_in_mind(u32 unit, Word job) {
    const u32 its_mind = unit + unit::MIND;
    switch (job) {
    case W_ATTACK: return mind::enemy(its_mind) != 0;
    case W_ATTACK_BASE: case W_DEFEND_BASE: return mind::thing_248(its_mind) != 0;   // the base, an enemy's or his team's
    // after a crate, or on his way to the pad with it
    case W_FETCH: return mind::crate(its_mind) || unit::carries(unit) || load_of(unit).crates;
    default: return true;
    }
}

// What a Buddy is at. W_NONE: nothing that has a word here
Word job_of(u32 unit) {
    const Word job = job_by_attitude(unit);
    return has_in_mind(unit, job) ? job : W_NONE;
}

// The word a Buddy is seen at when he does what an order says
Word seen_at(Word order) { return order == W_DESTROY ? W_ATTACK : order == W_GO ? W_STAY : order; }

struct Doing {
    Target order;        // what he was told. With no word: a job that he took up by himself, of which only the end is waited for
    Word seen = W_NONE;  // what he is seen at while he does it
    u32 going = 0;       // the number of the order that carries it, until that has reached the battle
    int frames = 0;      // since it did
    int away = 0;        // frames in a row that he has not been at it
    bool no_room = false; // of a crate: the vehicle he drives was full of others, which he took to the pad in its place
};

struct Queue {
    Member who;
    std::optional<Doing> now;
    std::vector<Target> jobs;         // after that, in their order
    std::optional<Target> standing;   // after them
};

struct Out {
    pointer_orders::Order order;
    u32 number;
};

std::vector<Queue> s_queues;
std::deque<Out> s_out;        // to go with the next frames of the pad, one at a time
std::optional<Out> s_sent;    // the one that went, until the player's Buddy has given it on
bool s_seen_waiting;
// How far the battle has come, in frames: online the session's, where a frame that is shown may be none of the battle's or several
u32 s_clock;
u32 s_sent_at;                // when it went, by that clock
u32 s_numbers;
u32 s_me;                     // whom the player steered when last looked

bool own_order_waits() { return pointer_orders::is_waiting((u32)netplay_local_slot()); }

Queue* queue_of(u32 unit) {
    for (Queue& q : s_queues) if (q.who.unit == unit) return &q;
    return nullptr;
}

Queue& queue_for(const Member& m) {
    if (Queue* q = queue_of(m.unit)) return *q;
    s_queues.push_back({m, std::nullopt, {}, std::nullopt});
    return s_queues.back();
}

void forget_queue(u32 unit) {
    s_queues.erase(std::remove_if(s_queues.begin(), s_queues.end(), [&](const Queue& q) { return q.who.unit == unit; }), s_queues.end());
}

// What an order was about is still in the battle. A unit that dies lies there for some seconds more
bool still_there(const Target& t) {
    if (!t.about_thing) return true;
    if (t.kind == KIND_UNIT && unit::state_flags(t.thing) & unit::GONE) return false;
    return pointer_orders::thing_at(t.kind, shots::vector_at(t.thing + thing::POSITION)) == t.thing;
}

// The standing order a Buddy is at without having been told it here: his team's base, or the place his mind keeps
std::optional<Target> standing_of(const Member& m, Word at) {
    if (at == W_DEFEND_BASE) {
        const u32 its_pad = team::pad(unit::team(m.unit)), base = its_pad ? pad::base_thing(its_pad) : 0;
        return base ? std::optional<Target>(Target{W_DEFEND_BASE, true, KIND_SCENERY, base, {}}) : std::nullopt;
    }
    const u32 its_mind = m.unit + unit::MIND;
    return Target{W_STAY, false, KIND_UNIT, 0, shots::vector_at(ai::has_point(its_mind) ? its_mind + mind::POINT : m.unit + unit::POSITION)};
}

// ---------------------------------------------------------------- the orders that go out
bool is_to(const Out& out, int place) { return out.order.whom == pointer_order::MEMBER && (int)out.order.member == place; }

// One more is to go, to one of the team or to all (place -1): what was to go before it to the same is not any more
u32 put_out(int place, const Target& t) {
    const bool all = place < 0;
    s_out.erase(std::remove_if(s_out.begin(), s_out.end(), [&](const Out& out) { return all || is_to(out, place); }), s_out.end());
    Out out;
    out.order.whom = all ? pointer_order::ALL : pointer_order::MEMBER;
    out.order.member = (u32)std::max(place, 0);
    out.order.about_thing = t.about_thing;
    out.order.kind = t.kind;
    out.order.place = place_of(t);
    out.number = ++s_numbers;
    s_out.push_back(out);
    plog("order with the mouse: %s, to %s\n", WORD[t.word], all ? "all" : ("buddy " + std::to_string(place + 1)).c_str());
    return out.number;
}

void go(Queue& q, const Target& t) { q.now = Doing{t, seen_at(t.word), put_out(q.who.place, t)}; }

void reached(u32 number) {
    for (Queue& q : s_queues)
        if (q.now && q.now->going == number) q.now->going = 0;
}

// ---------------------------------------------------------------- crates in a vehicle
// A vehicle holds more crates than one (values/vehicles.txt), and its driver takes them to the pad when he has the one he was
// told, or no room for it. So that he loads the next one he was told on the same way, he is told it as soon as the first is in:
// the pad comes after the last, or when the vehicle is full
bool loads_the_next(const Queue& q) {
    if (!q.now || q.now->going || q.now->order.word != W_FETCH || q.jobs.empty() || q.jobs.front().word != W_FETCH) return false;
    const Load its = load_of(q.who.unit);
    return its.crates < its.holds && crate::vehicle(q.now->order.thing) == unit::vehicle(q.who.unit);
}

// The vehicle he drives is full, and of other crates than this one
bool has_no_room_for(u32 unit, u32 its_crate) {
    const Load its = load_of(unit);
    return its.holds && its.crates >= its.holds && crate::vehicle(its_crate) != unit::vehicle(unit);
}

// A crate lies where anyone can take it
bool lies_free(const Target& t) {
    return still_there(t) && !crate::holder(t.thing) && !crate::vehicle(t.thing) && crate::on_pad(t.thing) == crate::NO_PAD;
}

// What he was told can still be done by him: the thing is in the battle, and a crate is nobody else's by now. One in a
// vehicle is not found where it was (still_there): it is his as long as the vehicle is
bool can_be_done(u32 unit, const Target& t) {
    if (!t.about_thing || t.word != W_FETCH) return still_there(t);
    const u32 holder = crate::holder(t.thing), carrier = crate::vehicle(t.thing);
    if (holder || carrier) return holder == unit || (carrier && carrier == unit::vehicle(unit));
    return still_there(t);
}

// ---------------------------------------------------------------- each Buddy, every frame
// He is no longer at what he was told. At another job, which he took up by himself or was told with the game's own button: that
// one is waited for. At a standing order: it comes after the jobs he has left, and with none left it is what he does now
void left_it(Queue& q) {
    const Word busy = job_of(q.who.unit);
    // what he was told is about a thing that is gone: whatever he goes on with is the end of that, and nothing waits for it
    const bool gone = !can_be_done(q.who.unit, q.now->order);
    // the crate his full vehicle had no room for is still his to fetch, before the rest
    const bool again = q.now->no_room && lies_free(q.now->order);
    const Target crate = q.now->order;
    q.now.reset();
    if (is_job(busy) && !gone) q.now = Doing{{}, busy};
    else if (never_ends(busy)) q.standing = q.jobs.empty() && !again ? std::nullopt : standing_of(q.who, busy);
    if (again) q.jobs.insert(q.jobs.begin(), crate);
}

void follow(Queue& q) {
    // what was about a thing that is gone is not to be done
    q.jobs.erase(std::remove_if(q.jobs.begin(), q.jobs.end(), [](const Target& t) { return !still_there(t); }), q.jobs.end());
    if (q.standing && !still_there(*q.standing)) q.standing.reset();
    if (loads_the_next(q)) q.now.reset();
    if (q.now && !q.now->going) {
        Doing& now = *q.now;
        now.frames++;
        now.away = job_of(q.who.unit) == now.seen && can_be_done(q.who.unit, now.order) ? 0 : now.away + 1;
        if (now.order.word == W_FETCH && !now.away && has_no_room_for(q.who.unit, now.order.thing)) now.no_room = true;
        if (now.frames >= FRAMES_TO_BEGIN && now.away >= FRAMES_AWAY) left_it(q);
    }
    if (q.now) return;
    if (!q.jobs.empty()) {
        const Target next = q.jobs.front();
        q.jobs.erase(q.jobs.begin());
        go(q, next);
    } else if (q.standing) {
        const Target next = *q.standing;
        q.standing.reset();
        go(q, next);
    }
}

// The player steers him: what he was at comes first of what he has to do, for when the player goes on to another
void pause(Queue& q) {
    if (!q.now) return;
    const Target was = q.now->order;
    q.now.reset();
    s_out.erase(std::remove_if(s_out.begin(), s_out.end(), [&](const Out& out) { return is_to(out, q.who.place); }), s_out.end());
    if (was.word == W_NONE || !still_there(was)) return;
    if (is_job(was.word)) q.jobs.insert(q.jobs.begin(), was);
    else if (!q.standing) q.standing = was;
}

}  // namespace

bool is_job(int word) { return word == W_ATTACK || word == W_ATTACK_BASE || word == W_DESTROY || word == W_FETCH; }

void forget() {
    s_queues.clear();
    s_out.clear();
    s_sent.reset();
    s_me = 0;
}

void step(u32 me, const std::vector<Member>& members) {
    // the order on its way was the other Buddy's to give on: it goes again
    if (me != s_me && s_sent) {
        s_out.push_front(*s_sent);
        s_sent.reset();
    }
    s_me = me;
    s_clock = netplay_active() ? netplay_frame() : s_clock + 1;
    if (s_sent) {
        if (own_order_waits()) s_seen_waiting = true;
        else if (s_seen_waiting || s_clock - s_sent_at >= (u32)FRAMES_TO_REACH) {
            reached(s_sent->number);
            s_sent.reset();
        }
    }
    for (auto it = s_queues.begin(); it != s_queues.end();) {
        Queue& q = *it;
        const bool steered = q.who.unit == me, hears = std::find(members.begin(), members.end(), q.who) != members.end();
        if (steered) pause(q);
        else if (hears) follow(q);
        const bool over = !(steered || hears) || (!q.now && q.jobs.empty() && !q.standing);
        it = over ? s_queues.erase(it) : it + 1;
    }
}

void send(PadState& pad) {
    const u16 DPAD = PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT;
    // a pick of a Buddy or of the build boxes goes first, and so does the order before it, until the Buddy has given it on
    if (s_out.empty() || s_sent || (pad.buttons & DPAD) == DPAD || own_order_waits()) return;
    pointer_orders::put_in_frame(pad, s_out.front().order);
    s_sent = s_out.front();
    s_out.pop_front();
    s_seen_waiting = false;
    s_sent_at = s_clock;
}

Word at(const Member& m) {
    const Queue* q = queue_of(m.unit);
    return q && q->now ? q->now->seen : job_of(m.unit);
}

Load load_of(u32 unit) {
    const u32 its_vehicle = unit::vehicle(unit);
    if (!its_vehicle || !(unit::state_flags(unit) & unit::DRIVES)) return {};
    return {(int)vehicle::crates(its_vehicle), (int)vehicle_type::most_crates(vehicle::type(its_vehicle))};
}

bool is_free(const Member& m) {
    const bool at_something = mind::attitude_given(m.unit + unit::MIND) && has_in_mind(m.unit, job_by_attitude(m.unit));
    return !queue_of(m.unit) && !at_something;
}

std::vector<Target> then(u32 unit) {
    const Queue* q = queue_of(unit);
    if (!q) return {};
    std::vector<Target> all = q->jobs;
    if (q->standing) all.push_back(*q->standing);
    return all;
}

bool waits(u32 unit) { return unit == s_me && queue_of(unit); }

bool has_room(const Member& m, const Target& t, bool queued) {
    if (!queued || !is_job(t.word) || !is_job(at(m))) return true;
    const Queue* q = queue_of(m.unit);
    return 1 + (q ? (int)q->jobs.size() : 0) < MOST_JOBS;
}

void tell(const Member& m, const Target& t, bool queued) {
    if (t.word == W_FOLLOW) {
        forget_queue(m.unit);
        put_out(m.place, t);
        return;
    }
    const Word busy = at(m);
    Queue& q = queue_for(m);
    if (!queued) {
        q.jobs.clear();
        q.standing.reset();
        go(q, t);
        return;
    }
    const bool at_a_job = is_job(busy);
    if (at_a_job && !q.now) q.now = Doing{{}, busy};
    if (!at_a_job) {
        // a job goes before the standing order he is at, which he takes up again after it
        if (is_job(t.word) && never_ends(busy)) q.standing = q.now && q.now->order.word != W_NONE ? std::optional<Target>(q.now->order) : standing_of(m, busy);
        go(q, t);
    } else if (is_job(t.word)) q.jobs.push_back(t);
    else q.standing = t;
}

void tell_all(const std::vector<Member>& members, const std::vector<Member>& hearing, const Target& t, bool queued) {
    if (queued && t.word != W_FOLLOW) {
        for (const Member& m : members)
            if (has_room(m, t, true)) tell(m, t, true);
        return;
    }
    const u32 number = put_out(-1, t);
    for (const Member& m : hearing) {
        forget_queue(m.unit);
        if (t.word != W_FOLLOW) queue_for(m).now = Doing{t, seen_at(t.word), number};
    }
}

void drop(u32 unit, int which) {
    Queue* q = queue_of(unit);
    if (!q || which < 0) return;
    if (which < (int)q->jobs.size()) q->jobs.erase(q->jobs.begin() + which);
    else q->standing.reset();
}

void drop_all(u32 unit) {
    if (Queue* q = queue_of(unit)) {
        q->jobs.clear();
        q->standing.reset();
    }
}

}  // namespace order_queue
