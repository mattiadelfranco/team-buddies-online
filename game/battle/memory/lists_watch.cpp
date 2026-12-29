// lists_watch.cpp - the rewrite, family OURS_LISTS: who watches whom. Things of a battle keep each other's address: a shot its
// owner, a unit its target, a mind what it goes for. Before a thing's record is used for something else all of those must
// forget it. So whoever keeps an address says that it watches that thing, and when a thing leaves the battle it tells
// those that watch it (their routine FORGET).
//
// Whoever watches or is watched has a number (watcher::number), a place of the list NUMBERS. For each number there are two chains
// of links: who it watches and who watches it. When A watches B there is a link for B in A's first chain and one for A in
// B's second. Asked twice, it is one link that counts to 2 and goes when it was asked as often to watch no more.
//
// The lists, the tables and the links are longer in some battles (model_places.cpp, battle_lists.cpp).
//
// Each routine here stands for one of the game's (recomp/lists.inc) and leaves the same memory, the game's mistakes included.
#include "lists.h"
#include "game/battle/ai/ai_routines.h"
#include "game/recompiled/region.h"

namespace lists {
namespace {

const u32 NUMBERS = ra(0x800B7C8Cu);               // game_list of the numbers,
const u32 LINKS = ra(0x800B7CA4u);                 // of the links
const u32 ENDS = ra(0x800B7CBCu);                  // and of the chains' ends
constexpr u32 NUMBER_COUNT = 480, LINK_COUNT = 480, ENDS_COUNT = 960;   // how many the game has of each
constexpr u32 ENDS_SIZE = 8;                       // of a chain's list_ends

const u32 WATCHERS = ra(0x800BE834u);              // three tables, a u32 for each number: -> whose number it is, 0 no one's
const u32 WHAT_IT_WATCHES = ra(0x800BEFB4u);       // -> the chain (list_ends) of those that this one watches, 0 none
const u32 WHO_WATCHES_IT = ra(0x800BF734u);        // -> the chain of those that watch it, 0 none

const u32 BARE_ROUTINES = ra(0x800535B8u);         // the table of routines (watcher::routines) of one that is nothing more yet
const u32 LINK_ROUTINES = ra(0x800535D8u);         // watch_link::routines
const u32 ROUTINE_FREE_MEMORY = ra(0x80022FDCu);   // (what was taken): it can be used again
constexpr shots::Method FORGET = (shots::Method)2; // (a thing): it is no more
constexpr u32 FREE_MEMORY_TOO = 1;                 // the bit of the flags an end is given

// Where a table has its word for a number. NO_NUMBER gives the word before the table: the game does not look
u32 row_of(u32 table, u32 number) { return watched_table(table) + number * 4; }
u32 chain_of(u32 table, u32 one) { return mem_read32(row_of(table, watcher::number(one))); }

bool is_known(u32 one) { return watcher::number(one) != watcher::NO_NUMBER; }

// ---------------------------------------------------------------- chains
void make_empty(u32 ends) {
    list_ends::first.set(ends, 0);
    list_ends::last.set(ends, 0);
}

u32 find_link(u32 ends, u32 other) {
    u32 link = list_ends::first(ends);
    while (link && watch_link::other(link) != other) link = watch_link::next(link);
    return link;
}

// The chain of a number in one of the two tables, made when it has none
u32 chain_made(u32 table, u32 one) {
    const u32 row = row_of(table, watcher::number(one));
    if (const u32 ends = mem_read32(row)) return ends;
    const u32 ends = link_heads_at() + take(ENDS) * ENDS_SIZE;
    mem_write32(row, ends);
    return ends;
}

void give_back_chain(u32 table, u32 one, u32 ends) {
    make_empty(ends);
    give_back(ENDS, (ends - link_heads_at()) / ENDS_SIZE);
    mem_write32(row_of(table, watcher::number(one)), 0);
}

void count_once_more(u32 link) { watch_link::times.set(link, watch_link::times(link) + 1); }

void add_link(u32 ends, u32 other) {
    const u32 link = links_at() + take(LINKS) * watch_link::SIZE;
    const u32 before = watch_link::other(link);    // 0: a link that was given back is empty
    if (!before) {
        watch_link::other.set(link, other);
        watch_link::times.set(link, 1);
    } else if (before == other) {
        count_once_more(link);
    }
    put_first(ends, link);
}

void give_back_link(u32 ends, u32 link) {
    watch_link::other.set(link, 0);
    watch_link::times.set(link, 0);
    take_out(ends, link);
    give_back(LINKS, (link - links_at()) / watch_link::SIZE);
}

void drop(u32 ends, u32 other) {
    if (const u32 link = find_link(ends, other)) give_back_link(ends, link);
}

void drop_one(u32 ends, u32 other) {
    const u32 link = find_link(ends, other);
    if (!link) return;
    const u32 times = watch_link::times(link) - 1;
    watch_link::times.set(link, times);
    if (!times) give_back_link(ends, link);
}

// ---------------------------------------------------------------- watching
void join(u32 one) {
    if (is_known(one)) return;
    const u32 number = take(NUMBERS);
    watcher::number.set(one, number);
    mem_write32(row_of(WATCHERS, number), one);
}

void give_back_number(u32 number) {
    if (number == watcher::NO_NUMBER) return;
    give_back(NUMBERS, number);
    mem_write32(row_of(WATCHERS, number), 0);
}

void link_both(u32 who, u32 what, u32 who_watches_what, u32 what_who_watches) {
    const u32 link = find_link(what_who_watches, what);
    if (!link) {
        add_link(who_watches_what, who);
        add_link(what_who_watches, what);
        return;
    }
    count_once_more(link);
    if (const u32 way_back = find_link(who_watches_what, who)) count_once_more(way_back);
}

// Takes the links between two out of both chains with one of the two routines above
void unlink_both(u32 who, u32 what, void (*take_from_chain)(u32 ends, u32 other)) {
    if (!what || !is_known(what)) return;
    const u32 who_watches_what = chain_of(WHO_WATCHES_IT, what);
    const u32 what_who_watches = chain_of(WHAT_IT_WATCHES, who);
    take_from_chain(who_watches_what, who);
    take_from_chain(what_who_watches, what);
}

// Goes on with a link after it was given back: what it says of the next one stays
void stop_watching(u32 who) {
    const u32 ends = chain_of(WHAT_IT_WATCHES, who);
    if (!ends) return;
    for (u32 link = list_ends::first(ends); link; link = watch_link::next(link)) unlink_both(who, watch_link::other(link), drop);
    give_back_chain(WHAT_IT_WATCHES, who, ends);
}

void stop_being_watched(u32 what) {
    const u32 ends = chain_of(WHO_WATCHES_IT, what);
    if (!ends) return;
    for (u32 link = list_ends::first(ends); link; link = watch_link::next(link)) unlink_both(watch_link::other(link), what, drop);
    give_back_chain(WHO_WATCHES_IT, what, ends);
}

// One that is told may itself watch the thing no more, which takes its link out: again the link's `next` stays
void tell_all(CPU* c, u32 what) {
    const u32 ends = chain_of(WHO_WATCHES_IT, what);
    if (!ends) return;
    for (u32 link = list_ends::first(ends); link; link = watch_link::next(link)) {
        const u32 who = watch_link::other(link);
        shots::call_method(c, watcher::routines(who), FORGET, who, what);
    }
}

} // namespace

void put_first(u32 ends, u32 link) {
    if (!list_ends::last(ends)) list_ends::last.set(ends, link);
    if (const u32 old_first = list_ends::first(ends)) watch_link::previous.set(old_first, link);
    watch_link::previous.set(link, 0);
    watch_link::next.set(link, list_ends::first(ends));
    list_ends::first.set(ends, link);
}

void take_out(u32 ends, u32 link) {
    const u32 next = watch_link::next(link), previous = watch_link::previous(link);
    if (next) watch_link::previous.set(next, previous);
    else list_ends::last.set(ends, previous);
    if (previous) watch_link::next.set(previous, next);
    else list_ends::first.set(ends, next);
}

void make_bare(u32 one) {
    watcher::routines.set(one, BARE_ROUTINES);
    if (one) watcher::number.set(one, watcher::NO_NUMBER);
}

void end_bare(CPU* c, u32 one, u32 flags) {
    watcher::routines.set(one, BARE_ROUTINES);
    watcher::number.set(one, watcher::NO_NUMBER);
    if (flags & FREE_MEMORY_TOO) call_game(c, ROUTINE_FREE_MEMORY, one);
}

void join_anew(u32 one) {
    watcher::number.set(one, watcher::NO_NUMBER);
    join(one);
}

void leave(CPU* c, u32 one) {
    if (!is_known(one)) return;
    give_back_number(watcher::number(one));
    tell_all(c, one);
    stop_watching(one);
    stop_being_watched(one);
    watcher::number.set(one, watcher::NO_NUMBER);
}

void start_to_watch(u32 who, u32 what) {
    const u32 who_watches_what = chain_made(WHO_WATCHES_IT, what);
    const u32 what_who_watches = chain_made(WHAT_IT_WATCHES, who);
    link_both(who, what, who_watches_what, what_who_watches);
}

void watch_once_less(u32 who, u32 what) { unlink_both(who, what, drop_one); }

// ---------------------------------------------------------------- the game's routines: chains
// ENG 80074650 (a chain): it is empty
void chain_begin(CPU* c) { make_empty(c->r[4]); }

// ENG 80074690 (a chain, a link)
void chain_put_first(CPU* c) { put_first(c->r[4], c->r[5]); }

// ENG 80074710 (a chain, a link of it)
void chain_take_out(CPU* c) { take_out(c->r[4], c->r[5]); }

// ENG 80075430 (a chain, whom): one time less; the link goes when none is left
void chain_drop_one(CPU* c) { drop_one(c->r[4], c->r[5]); }

// ENG 800754F4 (a chain, whom): the link goes, however many times it counts
void chain_drop(CPU* c) { drop(c->r[4], c->r[5]); }

// ---------------------------------------------------------------- the game's routines: one that watches or is watched
// ENG 80074AB0 (one, or 0 by mistake) -> the same: it has no number and is of no type yet
u32 watcher_begin(CPU* c) {
    const u32 one = c->r[4];
    make_bare(one);
    return one;
}

// ENG 80074AD0 (one, flags)
void watcher_end(CPU* c) { end_bare(c, c->r[4], c->r[5]); }

// ENG 80074CC0 (one): gives it a number unless it has one
void watcher_join(CPU* c) { join(c->r[4]); }

// ENG 80074B0C (one)
void watcher_join_anew(CPU* c) { join_anew(c->r[4]); }

// ENG 80074B70 (one) -> 1 with a number, which it gets when it has none
u32 watcher_has_number(CPU* c) {
    const u32 one = c->r[4];
    join(one);
    return is_known(one);
}

// ENG 80074D70 (a number, or NO_NUMBER): someone else can have it
void watcher_give_back_number(CPU* c) { give_back_number(c->r[4]); }

// ENG 80074D14 and 80074DBC (one), which are the same twice
void watcher_leave(CPU* c) { leave(c, c->r[4]); }

// ENG 80074FA0 (a thing)
void tell_watchers(CPU* c) { tell_all(c, c->r[4]); }

// ENG 80074E18 (one): it watches no one any more
void unwatch_all(CPU* c) { stop_watching(c->r[4]); }

// ENG 80074EDC (a thing): no one watches it any more
void unwatched_by_all(CPU* c) { stop_being_watched(c->r[4]); }

// ENG 80074B30 and 80075084 (who, what): it watches that from now on, or once more
void watch(CPU* c) { start_to_watch(c->r[4], c->r[5]); }

// ENG 80075174 (who, what, the chain of those that watch `what`, the chain of those that `who` watches)
void watch_in_chains(CPU* c) { link_both(c->r[4], c->r[5], c->r[6], c->r[7]); }

// ENG 80074B50 and 80075338 (who, what or 0): it watches that one time less
void unwatch(CPU* c) { watch_once_less(c->r[4], c->r[5]); }

// ENG 800753B4 (who, what or 0): it does not watch that any more
void unwatch_wholly(CPU* c) { unlink_both(c->r[4], c->r[5], drop); }

// ---------------------------------------------------------------- the game's routines: all of them
// ENG 80075740 (), as the game's program starts
void watch_begin_program(CPU*) {
    for (const u32 list : {NUMBERS, LINKS, ENDS}) clear_words(game_list::next_row.at(list), 3 * 4);   // no rows yet
    const u32 links = ra(0x800B7CD4u), all_ends = ra(0x800BA254u);
    clear_words(links, LINK_COUNT * watch_link::SIZE);
    for (u32 i = 0; i < LINK_COUNT; i++) watch_link::routines.set(links + i * watch_link::SIZE, LINK_ROUTINES);
    clear_words(all_ends, ENDS_COUNT * ENDS_SIZE);
}

// ENG 80074BC4 () -> 1: before a battle no one watches anyone. The game empties only half of the chains' ends; the others
// were emptied as they were given back, or as its program started. Then the lists that this battle has longer
u32 watch_make_ready(CPU*) {
    lay_out_list(NUMBERS, NUMBER_COUNT);
    lay_out_list(LINKS, LINK_COUNT);
    lay_out_list(ENDS, ENDS_COUNT);
    for (const u32 table : {WATCHERS, WHAT_IT_WATCHES, WHO_WATCHES_IT}) clear_words(table, NUMBER_COUNT * 4);
    const u32 links = ra(0x800B7CD4u), all_ends = ra(0x800BA254u);
    for (u32 i = 0; i < LINK_COUNT; i++) {
        watch_link::times.set(links + i * watch_link::SIZE, 0);
        watch_link::other.set(links + i * watch_link::SIZE, 0);
    }
    clear_words(all_ends, ENDS_COUNT / 2 * ENDS_SIZE);
    watched_places();
    link_places();
    ai_detour_reset();
    powerup_battle();
    return 1;
}

} // namespace lists
