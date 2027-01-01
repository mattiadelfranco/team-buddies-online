// rollback_check.cpp - game/online/rollback.h with a made-up game on machines that are far from their server.
// Run by test_rollback.py.
#include "game/online/rollback.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

static int s_bad;
static void is(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok   " : "WRONG", what.c_str()); s_bad += !ok; }

// A battle in which every step depends on all that came before: one wrong pad, and it never comes right again.
struct MadeUpGame : RollbackGame {
    uint64_t world = 1;
    std::map<uint32_t, uint64_t> kept;          // no more than the rollback may ask for
    std::vector<uint64_t> after;                // [n]: the world after step n, as it was last played
    bool asked_for_what_is_not_kept = false;

    void rules(uint32_t step, const StepPads& pads) {
        world = (world ^ pads.gone) * 1099511628211ull;
        for (const RollbackPad& pad : pads.pad)
            world = (world ^ (pad.buttons | (uint64_t)pad.left_x << 16)) * 1099511628211ull;
        if (after.size() <= step) after.resize(step + 1);
        after[step] = world;
    }
    void keep(uint32_t step) override {
        kept[step] = world;
        while (kept.size() > ROLLBACK_MOST_STEPS + 1) kept.erase(kept.begin());
    }
    void put_back(uint32_t step) override {
        asked_for_what_is_not_kept |= !kept.count(step);
        world = kept[step];
    }
    void play_again(uint32_t step, const StepPads& pads) override { rules(step, pads); }
};

struct Line {                                   // how one machine's packets travel
    int delay = 0, jitter = 0, loss_percent = 0;    // in steps, one way
};

struct Machine {
    MadeUpGame game;
    Rollback rollback;
    std::map<uint32_t, RollbackPad> sent;       // its own inputs, by step
    std::multimap<int, std::map<uint32_t, StepPads>> coming;   // the server's packets, by when they arrive
    int waited = 0;
};

struct Result {
    bool same = true;               // every machine's settled steps left the world the decided pads make
    bool kept_enough = true;
    uint32_t settled = ~0u;         // the fewest steps settled on any machine
    std::vector<Rollback::Counts> counts;
    std::vector<int> waited;
};

const uint32_t AGAIN = 24;          // a packet repeats what the last ones said, this many steps back

// What a player does: a new pad now and then, as somebody who plays.
static RollbackPad next_pad(RollbackPad pad, std::mt19937& random, int changes_percent) {
    if ((int)(random() % 100) < changes_percent) {
        pad.buttons = (uint16_t)(1u << (random() % 16));
        pad.left_x = (uint8_t)random();
    }
    return pad;
}

static Result battle(const std::vector<Line>& lines, int ticks, int lead, int changes_percent, int leaves_at = -1) {
    std::mt19937 random(11);
    const int players = (int)lines.size();
    std::vector<std::unique_ptr<Machine>> machines;
    for (int k = 0; k < players; k++) {
        machines.push_back(std::make_unique<Machine>());
        machines.back()->rollback.start(0, players, k);
    }
    std::vector<StepPads> decided;                                      // the server's
    std::vector<std::map<uint32_t, RollbackPad>> here(players);         // the inputs it has, by player and step
    std::multimap<int, std::pair<int, std::map<uint32_t, RollbackPad>>> to_server;
    std::vector<RollbackPad> held(players);                             // what each player's hands do
    const auto travels = [&](const Line& line) { return line.delay + (line.jitter ? (int)(random() % (line.jitter + 1)) : 0); };
    const auto lost = [&](const Line& line) { return (int)(random() % 100) < line.loss_percent; };

    for (int now = 0; now < ticks; now++) {
        for (int k = 0; k < players; k++) {                             // each machine: one step
            Machine& m = *machines[k];
            for (auto it = m.coming.begin(); it != m.coming.end() && it->first <= now; it = m.coming.erase(it))
                for (const auto& word : it->second) m.rollback.decided(word.first, word.second);
            m.rollback.settle(m.game);
            const bool early = (int)m.rollback.next() >= now + lead;    // it keeps `lead` steps ahead of the server's clock
            if (!early && m.rollback.must_wait()) m.waited++;
            else if (!early) {
                held[k] = next_pad(held[k], random, changes_percent);
                const uint32_t step = m.rollback.next();
                m.sent[step] = held[k];
                m.game.rules(step, m.rollback.play(m.game, held[k]));
            }
            std::map<uint32_t, RollbackPad> packet(m.sent.lower_bound(m.rollback.next() < AGAIN ? 0 : m.rollback.next() - AGAIN), m.sent.end());
            if (!lost(lines[k])) to_server.emplace(now + travels(lines[k]), std::make_pair(k, packet));
        }
        for (auto it = to_server.begin(); it != to_server.end() && it->first <= now; it = to_server.erase(it))
            for (const auto& input : it->second.second) here[it->second.first].insert(input);
        StepPads word;                                                  // the server decides the step whose time has come
        for (int k = 0; k < players; k++) {
            if (k == 1 && leaves_at >= 0 && now >= leaves_at) {
                word.gone |= (uint8_t)(1 << k);
                continue;
            }
            const auto newest = here[k].upper_bound((uint32_t)now);     // its input for this step, or the last before it
            word.pad[k] = newest == here[k].begin() ? RollbackPad() : std::prev(newest)->second;
        }
        decided.push_back(word);
        for (int k = 0; k < players; k++) {
            std::map<uint32_t, StepPads> packet;
            for (uint32_t s = decided.size() > AGAIN ? (uint32_t)decided.size() - AGAIN : 0; s < decided.size(); s++) packet[s] = decided[s];
            if (!lost(lines[k])) machines[k]->coming.emplace(now + travels(lines[k]), packet);
        }
    }

    MadeUpGame right;                                                   // the battle as the decided pads make it
    for (uint32_t s = 0; s < decided.size(); s++) right.rules(s, decided[s]);
    Result result;
    for (auto& m : machines) {
        const uint32_t settled = m->rollback.settled();
        result.settled = std::min(result.settled, settled);
        for (uint32_t s = 0; s < settled; s++) result.same &= m->game.after[s] == right.after[s];
        result.kept_enough &= !m->game.asked_for_what_is_not_kept;
        result.counts.push_back(m->rollback.counts());
        result.waited.push_back(m->waited);
    }
    return result;
}

// Without a server: each machine sends its pads to every other, and each player's pads are certain as soon as they come. A machine
// that is `slow` plays no step in that many of a hundred ticks. The steps every player's pads were in for are the settled ones.
static Result direct_battle(const std::vector<Line>& lines, int ticks, int changes_percent, int slow = 0) {
    std::mt19937 random(7);
    const int players = (int)lines.size();
    std::vector<std::unique_ptr<Machine>> machines;
    std::vector<std::multimap<int, std::pair<int, std::map<uint32_t, RollbackPad>>>> mail(players);
    std::vector<RollbackPad> held(players);
    for (int k = 0; k < players; k++) {
        machines.push_back(std::make_unique<Machine>());
        machines.back()->rollback.start(0, players, k);
    }
    const uint32_t reach = 2 * ROLLBACK_MOST_STEPS + 4;
    for (int now = 0; now < ticks; now++)
        for (int k = 0; k < players; k++) {
            Machine& m = *machines[k];
            for (auto it = mail[k].begin(); it != mail[k].end() && it->first <= now; it = mail[k].erase(it))
                for (const auto& input : it->second.second) {
                    StepPads pads;
                    pads.pad[it->second.first] = input.second;
                    m.rollback.known(input.first, (uint8_t)(1 << it->second.first), pads);
                }
            m.rollback.settle(m.game);
            const uint32_t next = m.rollback.next();
            if (k == 1 && (int)(random() % 100) < slow) {}
            else if (m.rollback.must_wait()) m.waited++;
            else {
                held[k] = next_pad(held[k], random, changes_percent);
                m.sent[next] = held[k];
                StepPads own;
                own.pad[k] = held[k];
                m.rollback.known(next, (uint8_t)(1 << k), own);
                m.game.rules(next, m.rollback.play(m.game, held[k]));
            }
            const std::map<uint32_t, RollbackPad> packet(m.sent.lower_bound(next < reach ? 0 : next - reach), m.sent.end());
            for (int to = 0; to < players; to++) {
                const int way = std::max(lines[k].delay, lines[to].delay) + (lines[k].jitter ? (int)(random() % (lines[k].jitter + 1)) : 0);
                if (to != k && (int)(random() % 100) >= lines[k].loss_percent) mail[to].emplace(now + way, std::make_pair(k, packet));
            }
        }
    Result result;
    for (auto& m : machines) result.settled = std::min(result.settled, m->rollback.settled());
    MadeUpGame right;
    for (uint32_t s = 0; s < result.settled; s++) {
        StepPads pads;
        for (int k = 0; k < players; k++) pads.pad[k] = machines[k]->sent[s];
        right.rules(s, pads);
    }
    for (auto& m : machines) {
        for (uint32_t s = 0; s < result.settled; s++) result.same &= m->game.after[s] == right.after[s];
        result.kept_enough &= !m->game.asked_for_what_is_not_kept;
        result.counts.push_back(m->rollback.counts());
        result.waited.push_back(m->waited);
    }
    return result;
}

static void check(const std::string& name, const Result& result, uint32_t settled) {
    is(result.same, name + ": every settled step is the same on every machine");
    is(result.kept_enough, name + ": it puts back only what is still kept");
    is(result.settled >= settled, name + ": " + std::to_string(result.settled) + " steps settled");
    for (size_t k = 0; k < result.counts.size(); k++) {
        const Rollback::Counts& c = result.counts[k];
        printf("      player %d: %u steps, put back %u times, %u played again, %u at once, waited %d\n", (int)k + 1, c.steps,
               c.corrections, c.replayed, c.deepest, result.waited[k]);
        is(c.deepest <= ROLLBACK_MOST_STEPS, name + ": never more steps at once than the limit");
    }
}

static void test_nothing_to_guess() {           // the pads are known before their step
    MadeUpGame game;
    Rollback rollback;
    rollback.start(100, 2, 0);
    bool as_decided = true;
    for (uint32_t step = 100; step < 400; step++) {
        StepPads word;
        word.pad[1].buttons = (uint16_t)step;
        rollback.decided(step, word);
        rollback.settle(game);
        as_decided &= rollback.play(game, RollbackPad()) == word;
    }
    is(as_decided, "pads that are known before their step are the ones played");
    is(rollback.counts().corrections == 0, "nothing is played again when nothing was guessed");
}

static void test_the_limit() {                  // the server says nothing: the machine stops at the limit, then goes on
    MadeUpGame game;
    Rollback rollback;
    rollback.start(0, 2, 0);
    while (!rollback.must_wait()) game.rules(rollback.next(), rollback.play(game, RollbackPad()));
    is(rollback.next() == ROLLBACK_MOST_STEPS, "it waits after " + std::to_string(rollback.next()) + " steps on a guess");
    StepPads word;
    word.pad[1].buttons = 1;
    rollback.decided(0, word);
    rollback.settle(game);
    is(!rollback.must_wait() && rollback.settled() == 1, "one step decided: it plays one more");
    is(rollback.counts().deepest == ROLLBACK_MOST_STEPS && !game.asked_for_what_is_not_kept, "as deep as the limit goes, and no deeper");
    word.pad[1].buttons = 7;
    rollback.decided(0, word);
    is((rollback.settle(game), rollback.counts().corrections) == 1, "a word on a settled step changes nothing");
}

// The pads of the near player are used though the far one's are not here yet
static void test_each_on_its_own() {
    MadeUpGame game;
    Rollback rollback;
    rollback.start(0, 3, 0);
    for (int step = 0; step < 4; step++) game.rules(rollback.next(), rollback.play(game, RollbackPad()));
    StepPads near;
    near.pad[1].buttons = 5;
    rollback.known(2, 1 << 1, near);
    rollback.settle(game);
    is(rollback.counts().replayed == 2 && rollback.settled() == 0, "one player's pad is put right though the step is not settled");
    const StepPads next = rollback.play(game, RollbackPad());
    is(next.pad[1].buttons == 5 && next.pad[2].buttons == 0, "and the guess goes on from it, for that player alone");
}

int main() {
    test_each_on_its_own();
    test_nothing_to_guess();
    test_the_limit();
    check("no distance", battle({{0, 0, 0}, {0, 0, 0}}, 2000, 1, 20), 1990);
    check("60 ms each way", battle({{2, 0, 0}, {2, 0, 0}}, 2000, 3, 20), 1990);
    check("near and far", battle({{0, 1, 0}, {3, 1, 0}, {1, 1, 0}}, 2000, 4, 20), 1980);
    check("lost packets", battle({{1, 2, 15}, {2, 2, 15}, {1, 0, 5}, {2, 1, 5}, {1, 1, 0}, {2, 2, 10}}, 4000, 4, 20), 3950);
    check("inputs that come too late", battle({{3, 2, 5}, {3, 0, 0}}, 2000, 1, 30), 1950);
    check("a player leaves", battle({{1, 1, 5}, {2, 1, 5}, {1, 0, 0}}, 2000, 3, 20, 700), 1950);
    check("direct, near", direct_battle({{1, 0, 0}, {1, 0, 0}}, 2000, 20), 1990);
    check("direct, 200 ms each way", direct_battle({{5, 0, 0}, {5, 0, 0}}, 2000, 20), 1980);
    check("direct, six players, lost packets", direct_battle({{1, 2, 15}, {4, 2, 15}, {1, 0, 5}, {2, 1, 5}, {1, 1, 0}, {6, 2, 10}}, 4000, 20), 3900);
    check("direct, a slow machine", direct_battle({{2, 1, 5}, {2, 1, 5}, {2, 0, 0}}, 3000, 20, 20), 2300);
    printf("%d wrong\n", s_bad);
    return s_bad != 0;
}
