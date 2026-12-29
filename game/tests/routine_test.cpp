// routine_test.cpp - test harness of the rewrite: calls the game's own routine and ours on the same memory and compares
// what they leave. A battle seen from outside (tools/same_run.py) shows only what happened in it; here the fields a
// routine reads are drawn at random, so the rare cases come too. Nothing here runs unless TB_ROUTINE_TEST is set.
//
//   TB_ROUTINE_TEST=units,crates   the families to test
//   TB_ROUTINE_STEPS=600,1500      the steps of the battle whose memory the cases start from (1000)
//   TB_ROUTINE_CASES=500           how many cases for each routine at each of those steps
//   TB_ROUTINE_ONLY=unit_steer     this routine alone
//   TB_ROUTINE_REPORT=file         a line for each routine and, under it, its first cases that differ
//   TB_ROUTINE_SAVE=folder         keep there each case with what the game's own routine did (routine_saved.h)
//   TB_ROUTINE_AGAINST=folder      compare ours with what was kept there: the game's own does not run, so the players' game,
//                                  which has not got it, can be tested too
//
// After the last step the program ends: a battle that went through this is not one to play on.
#include "game/battle/physics/physics.h"
#include "game/recompiled/region.h"
#include "routine_saved.h"
#include <algorithm>
#include <memory>
#include <set>
#include <string>

namespace {

struct Family { u32 family; std::vector<RoutineTest> tests; };

// Made on first use: the families' own static lists may be built before anything else of this file
std::vector<Family>& families() {
    static std::vector<Family> list;
    return list;
}

constexpr u32 SCRATCHPAD = 0x1F800000u;
constexpr u32 CONTROL_REGISTERS = 32, FIRST_OF_CAMERA_ON_SCREEN = 24, LAST_OF_CAMERA_ON_SCREEN = 26, LAST_OF_CAMERA_IN_WORLD = 7;
// Where a camera's place is kept: in the two matrices of the scratchpad and in the geometry unit
constexpr u32 CAMERA_PLACES[] = {0x1F800398, 0x1F80039C, 0x1F8003A0, 0x1F8003B8, 0x1F8003BC, 0x1F8003C0,
                                 FINE_GTE + 128 + 4 * 5, FINE_GTE + 128 + 4 * 6, FINE_GTE + 128 + 4 * 7};
static_assert(sizeof CAMERA_PLACES / sizeof *CAMERA_PLACES == CAMERA_NUMBERS, "");
constexpr u32 PAGE = 4096, PAGES = RAM_BYTES / PAGE, SCRATCH_BYTES = sizeof g_scratch;
constexpr u32 DEAD_STACK = 0x10000;       // as bench.cpp: so much under the stack pointer is no one's
constexpr u32 ARGUMENT_HOME = 16;         // the caller's four words above it are the called routine's to use
constexpr u32 STACK_GAP = 64;             // keeps that home clear of what the interrupted game has there
constexpr u32 INTERRUPT_STACK_END = 0xFF00, INTERRUPT_STACK_BYTES = 0x1000;   // bios.cpp, EXC_STACK
// Some of the game's routines move their stack to the scratchpad, which is faster, and note here where it was: what they
// leave in the scratchpad is then as dead as what is under the stack pointer. Set to 0 before each case, to see it.
const u32 STACK_KEPT_AT = ra(0x80043D04u);
constexpr u32 SHOWN_CASES = 3, SHOWN_PLACES = 12;
constexpr u32 V0 = 2, A0 = 4, S3 = 19, S0 = 16, S7 = 23, SP = 29, FP = 30, RA = 31;
constexpr u32 NO_CALLER = 0;              // rt_call knows some callers by their return address: a tested call comes from none

struct Page { u32 number; u8 bytes[PAGE]; };

// What one of the two routines left behind
struct Outcome {
    std::vector<Page> pages;              // of RAM, those it changed
    u8 scratch[SCRATCH_BYTES];
    CPU cpu;
    u32 gte_control[CONTROL_REGISTERS];
    float lost[CAMERA_NUMBERS];           // of each number of CAMERA_PLACES, what is noted; NOT_NOTED without a note
};

constexpr float NOT_NOTED = -1000;

struct Totals { u32 cases = 0, wrote = 0, different = 0; std::set<u32> answers; };

// Where the cases are kept or taken from; null when they are not
const char* const SAVE_IN = getenv("TB_ROUTINE_SAVE");
const char* const AGAINST = getenv("TB_ROUTINE_AGAINST");

class Comparison {
public:
    Comparison(FILE* report, u32 step) : report_(report), step_(step), saved_(AGAINST ? AGAINST : SAVE_IN ? SAVE_IN : "", step), start_(new u8[RAM_BYTES]) {
        if (AGAINST) begin_from(saved_.load_start());
        memcpy(start_.get(), g_ram, RAM_BYTES);
        memcpy(start_scratch_, g_scratch, SCRATCH_BYTES);
        start_cpu_ = g_cpu;
        for (u32 i = 0; i < 32; i++) {
            gte_data_[i] = gte_read_data(i);
            gte_control_[i] = gte_read_ctrl(i);
        }
        if (SAVE_IN) save_start();
    }

    void run(u32 family, const RoutineTest& test, u32 cases) {
        Totals totals;
        if (AGAINST) {
            if (!saved_.has(test)) return;   // a routine whose cases were not kept
            for (const SavedCase& saved : saved_.load_cases(test)) saved_case(family, test, saved, totals);
        } else {
            for (u32 number = 0; number < cases; number++) one_case(family, test, number, totals);
        }
        if (SAVE_IN) saved_.save(test, to_save_);
        to_save_.clear();
        fprintf(report_, "%s %s step %u: %u cases, %u changed memory, %u answers, %u different\n", totals.different ? "DIFFERENT" : "SAME",
                test.name, step_, totals.cases, totals.wrote, (u32)totals.answers.size(), totals.different);
        fflush(report_);
    }

private:
    void one_case(u32 family, const RoutineTest& test, u32 number, Totals& totals) {
        g_cpu = start_cpu_;
        g_cpu.r[SP] -= STACK_GAP;
        g_cpu.r[RA] = NO_CALLER;
        RoutineCase prepared(&g_cpu, ((u64)test.routine << 32) + ((u64)step_ << 20) + number);
        test.prepare(prepared);
        if (!prepared.skipped()) {
            const CPU called_with = g_cpu;
            prepared.set32(STACK_KEPT_AT, 0);
            change_start(prepared);
            // the families of everyone are on in both: they keep the teams where the game's own does not look (team_table.h)
            const Outcome theirs = call(test.routine, g_ours & ~family, called_with);
            if (SAVE_IN) to_save_.push_back(as_saved(number, called_with, prepared, theirs));
            compare_with_ours(family, test, number, called_with, prepared, theirs, totals);
        }
        undo_changes();
    }

    void saved_case(u32 family, const RoutineTest& test, const SavedCase& saved, Totals& totals) {
        RoutineCase prepared(&g_cpu, 0);
        for (const RoutineCase::Change& change : saved.changes) prepared.set(change);
        change_start(prepared);
        compare_with_ours(family, test, saved.number, saved.called_with, prepared, as_outcome(saved), totals);
        undo_changes();
    }

    void compare_with_ours(u32 family, const RoutineTest& test, u32 number, const CPU& called_with, const RoutineCase& prepared, const Outcome& theirs, Totals& totals) {
        const Outcome ours = call(test.routine, g_ours | family, called_with);
        totals.cases++;
        if (wrote_beyond_stack(called_with, theirs)) totals.wrote++;
        if (test.answer != NO_ANSWER) totals.answers.insert(answer_of(test, theirs));
        const std::vector<std::string> places = differences(test, called_with, theirs, ours);
        if (!places.empty() && totals.different++ < SHOWN_CASES) show(test, number, called_with, prepared, places);
    }

    // ---- to and from what is kept in files
    void begin_from(const SavedStart& kept) {
        memcpy(g_ram, kept.ram.data(), RAM_BYTES);
        memcpy(g_scratch, kept.scratchpad, SCRATCH_BYTES);
        g_cpu = kept.cpu;
        std::copy(std::begin(kept.gte_data), std::end(kept.gte_data), gte_data_);
        std::copy(std::begin(kept.gte_control), std::end(kept.gte_control), gte_control_);
        restore_gte();
    }

    void save_start() const {
        SavedStart start;
        start.ram.assign(start_.get(), start_.get() + RAM_BYTES);
        memcpy(start.scratchpad, start_scratch_, SCRATCH_BYTES);
        start.cpu = start_cpu_;
        std::copy(std::begin(gte_data_), std::end(gte_data_), start.gte_data);
        std::copy(std::begin(gte_control_), std::end(gte_control_), start.gte_control);
        saved_.save(start);
    }

    static void note_words(std::vector<SavedCase::Word>& words, u32 address, const u8* before, const u8* after, u32 bytes) {
        for (u32 at = 0; at < bytes; at += 4) {
            u32 value;
            memcpy(&value, after + at, 4);
            if (memcmp(before + at, after + at, 4) != 0) words.push_back({address + at, value});
        }
    }

    SavedCase as_saved(u32 number, const CPU& called_with, const RoutineCase& prepared, const Outcome& theirs) const {
        SavedCase saved;
        saved.number = number;
        saved.called_with = called_with;
        saved.left_cpu = theirs.cpu;
        saved.changes = prepared.changes();
        for (const Page& page : theirs.pages) note_words(saved.left_words, page.number * PAGE, start_.get() + page.number * PAGE, page.bytes, PAGE);
        note_words(saved.left_words, SCRATCHPAD, start_scratch_, theirs.scratch, SCRATCH_BYTES);
        std::copy(std::begin(theirs.gte_control), std::end(theirs.gte_control), saved.left_gte_control);
        std::copy(std::begin(theirs.lost), std::end(theirs.lost), saved.left_lost);
        return saved;
    }

    // The words of a page stand one after the other, as as_saved noted them
    Outcome as_outcome(const SavedCase& saved) const {
        Outcome left;
        left.cpu = saved.left_cpu;
        std::copy(std::begin(saved.left_gte_control), std::end(saved.left_gte_control), left.gte_control);
        std::copy(std::begin(saved.left_lost), std::end(saved.left_lost), left.lost);
        memcpy(left.scratch, start_scratch_, SCRATCH_BYTES);
        for (const SavedCase::Word& word : saved.left_words) {
            if (is_in_scratchpad(word.address)) {
                memcpy(left.scratch + (word.address - SCRATCHPAD), &word.value, 4);
                continue;
            }
            const u32 number = word.address / PAGE;
            if (left.pages.empty() || left.pages.back().number != number) {
                left.pages.push_back({number, {}});
                memcpy(left.pages.back().bytes, start_.get() + number * PAGE, PAGE);
            }
            memcpy(left.pages.back().bytes + word.address % PAGE, &word.value, 4);
        }
        return left;
    }

    // The case's own changes become part of what both routines start from; undo_changes() takes them back
    void change_start(const RoutineCase& prepared) {
        for (const RoutineCase::Change& change : prepared.changes()) {
            u32 before = 0;
            memcpy(&before, at_start(change.address), change.bytes);
            undo_.push_back({change.address, change.bytes, before});
            put_everywhere(change);
        }
    }

    void undo_changes() {
        for (; !undo_.empty(); undo_.pop_back()) put_everywhere(undo_.back());   // the last first: a place may have been changed twice
        g_cpu = start_cpu_;
    }

    static bool is_in_scratchpad(u32 address) { return address >= SCRATCHPAD && address < SCRATCHPAD + SCRATCH_BYTES; }
    u8* at_start(u32 address) {
        return is_in_scratchpad(address) ? start_scratch_ + (address - SCRATCHPAD) : start_.get() + (address & RAM_MASK);
    }
    void put_everywhere(const RoutineCase::Change& change) {
        u8* const now = is_in_scratchpad(change.address) ? g_scratch + (change.address - SCRATCHPAD) : g_ram + (change.address & RAM_MASK);
        memcpy(at_start(change.address), &change.value, change.bytes);
        memcpy(now, &change.value, change.bytes);
    }

    static u32 number_at(u32 place) {
        return place > FINE_GTE ? gte_read_ctrl((place - FINE_GTE) / 4 - CONTROL_REGISTERS) : mem_read32(place);
    }
    static void forget_notes_of_camera() {
        const u32 NOWHERE = 0xFFFFFFFFu;
        for (const u32 place : CAMERA_PLACES) fine_copy(place, NOWHERE, 0);
    }

    // Calls the routine with these families on, notes what it left and puts everything back as it was
    Outcome call(u32 routine, u32 families_on, const CPU& called_with) {
        const u32 families_before = g_ours;
        const u64 cycles = g_cycles, next_event = g_next_event;
        g_ours = families_on;
        g_next_event = ~0ull;                        // no interrupt comes in the middle
        g_cpu = called_with;
        forget_notes_of_camera();
        rt_call(&g_cpu, routine);
        g_ours = families_before;
        g_cycles = cycles;
        g_next_event = next_event;

        Outcome left;
        left.cpu = g_cpu;
        for (u32 i = 0; i < CAMERA_NUMBERS; i++) {
            const PgxpFine* const noted = fine_at(CAMERA_PLACES[i], number_at(CAMERA_PLACES[i]));
            left.lost[i] = noted ? noted->dx : NOT_NOTED;
        }
        memcpy(left.scratch, g_scratch, SCRATCH_BYTES);
        memcpy(g_scratch, start_scratch_, SCRATCH_BYTES);
        for (u32 number = 0; number < PAGES; number++) {
            u8* const now = g_ram + number * PAGE;
            const u8* const before = start_.get() + number * PAGE;
            if (memcmp(now, before, PAGE) == 0) continue;
            left.pages.push_back({number, {}});
            memcpy(left.pages.back().bytes, now, PAGE);
            memcpy(now, before, PAGE);
        }
        for (u32 i = 0; i < CONTROL_REGISTERS; i++) left.gte_control[i] = gte_read_ctrl(i);
        restore_gte();
        return left;
    }

    void restore_gte() {
        constexpr u32 SCREEN_PLACE_QUEUE = 15, PACKED_COLOUR = 28;   // writing these two changes other registers
        for (u32 i = 0; i < 32; i++) {
            if (i != SCREEN_PLACE_QUEUE && i != PACKED_COLOUR) gte_write_data(i, gte_data_[i]);
            gte_write_ctrl(i, gte_control_[i]);
        }
    }

    const u8* page_after(const Outcome& left, u32 number) const {
        for (const Page& page : left.pages)
            if (page.number == number) return page.bytes;
        return start_.get() + number * PAGE;
    }

    static u32 answer_of(const RoutineTest& test, const Outcome& left) {
        const u32 answer = left.cpu.r[V0];
        return test.answer == YES_OR_NO ? answer != 0 : answer;
    }

    u32 word_after(const Outcome& left, u32 address) const {
        const u32 at = address & RAM_MASK;
        u32 word;
        memcpy(&word, page_after(left, at / PAGE) + at % PAGE, 4);
        return word;
    }

    // What holds when something happened, not what the routine worked out: what the interrupts left on their stack, and the
    // libraries' counters, which tools/same_run.py leaves out too. A routine that waits for the picture lets them move, and
    // how far depends on how long it takes.
    static bool is_time(u32 where) {
        const bool interrupts = where < INTERRUPT_STACK_END && where + INTERRUPT_STACK_BYTES >= INTERRUPT_STACK_END;
        return interrupts || bench_leaves_out(where);
    }

    static bool is_dead_stack(u32 where, u32 stack) { return where + DEAD_STACK >= stack && where < stack + ARGUMENT_HOME; }

    bool wrote_beyond_stack(const CPU& called_with, const Outcome& left) const {
        const bool scratchpad_was_stack = word_after(left, STACK_KEPT_AT) != 0;
        if (!scratchpad_was_stack && memcmp(left.scratch, start_scratch_, SCRATCH_BYTES) != 0) return true;
        const u32 stack = called_with.r[SP] & RAM_MASK;
        for (const Page& page : left.pages) {
            const u8* const before = start_.get() + page.number * PAGE;
            for (u32 at = 0; at < PAGE; at += 4)
                if (!is_dead_stack(page.number * PAGE + at, stack) && memcmp(page.bytes + at, before + at, 4) != 0) return true;
        }
        return false;
    }

    std::vector<std::string> differences(const RoutineTest& test, const CPU& called_with, const Outcome& theirs, const Outcome& ours) const {
        std::vector<std::string> places;
        char line[96];
        const auto note = [&](const char* kind, u32 where, u32 game, u32 port) {
            snprintf(line, sizeof line, "%s %08X: %08X, ours %08X", kind, where, game, port);
            places.push_back(line);
        };
        if (test.answer != NO_ANSWER && answer_of(test, theirs) != answer_of(test, ours)) {
            note("answer in register", V0, theirs.cpu.r[V0], ours.cpu.r[V0]);
        }
        for (u32 i = S0; i <= FP; i++) {
            const bool kept = i <= S7 || i == SP || i == FP;   // what a routine gives back to its caller as it found it
            if (kept && theirs.cpu.r[i] != ours.cpu.r[i]) note("register", i, theirs.cpu.r[i], ours.cpu.r[i]);
        }
        for (u32 i = 0; i <= LAST_OF_CAMERA_ON_SCREEN && test.camera == LEAVES_CAMERA; i++) {
            const bool is_of_camera = i <= LAST_OF_CAMERA_IN_WORLD || i >= FIRST_OF_CAMERA_ON_SCREEN;
            if (is_of_camera && theirs.gte_control[i] != ours.gte_control[i]) note("camera register", i, theirs.gte_control[i], ours.gte_control[i]);
        }
        for (u32 i = 0; i < CAMERA_NUMBERS && test.camera == LEAVES_CAMERA; i++) {
            if (theirs.lost[i] != ours.lost[i]) note("millionths lost at", CAMERA_PLACES[i], (u32)(s32)(theirs.lost[i] * 1e6f), (u32)(s32)(ours.lost[i] * 1e6f));
        }
        const bool scratchpad_was_stack = word_after(theirs, STACK_KEPT_AT) != 0;
        for (u32 at = 0; at < SCRATCH_BYTES && !scratchpad_was_stack; at += 4) {
            u32 game, port;
            memcpy(&game, theirs.scratch + at, 4);
            memcpy(&port, ours.scratch + at, 4);
            if (game != port) note("scratchpad", 0x1F800000u + at, game, port);
        }
        std::set<u32> pages;
        for (const Page& page : theirs.pages) pages.insert(page.number);
        for (const Page& page : ours.pages) pages.insert(page.number);
        const u32 stack = called_with.r[SP] & RAM_MASK;
        for (const u32 number : pages) {
            const u8 *game_page = page_after(theirs, number), *port_page = page_after(ours, number);
            for (u32 at = 0; at < PAGE; at += 4) {
                const u32 where = number * PAGE + at;
                if (is_dead_stack(where, stack) || is_time(where) || where == (STACK_KEPT_AT & RAM_MASK)) continue;
                u32 game, port;
                memcpy(&game, game_page + at, 4);
                memcpy(&port, port_page + at, 4);
                // the address of something a routine had on its stack: a voice of the sound keeps where its sound comes from
                const bool both_dead_addresses = is_dead_stack(game & RAM_MASK, stack) && is_dead_stack(port & RAM_MASK, stack);
                if (both_dead_addresses) continue;
                const bool half_counts = bench_is_beside_effect(where + 2);
                if (half_counts ? (u16)game != (u16)port : game != port) note("memory", 0x80000000u + where, game, port);
            }
        }
        return places;
    }

    void show(const RoutineTest& test, u32 number, const CPU& called_with, const RoutineCase& prepared, const std::vector<std::string>& places) {
        fprintf(report_, "  %s case %u: arguments %08X %08X %08X %08X\n", test.name, number, called_with.r[A0], called_with.r[A0 + 1],
                called_with.r[A0 + 2], called_with.r[A0 + 3]);
        for (const RoutineCase::Change& change : prepared.changes())
            fprintf(report_, "    set %08X = %0*X\n", change.address, (int)change.bytes * 2, change.value);
        for (size_t i = 0; i < places.size() && i < SHOWN_PLACES; i++) fprintf(report_, "    %s\n", places[i].c_str());
        if (places.size() > SHOWN_PLACES) fprintf(report_, "    and %u more places\n", (u32)places.size() - SHOWN_PLACES);
    }

    FILE* report_;
    u32 step_;
    SavedStep saved_;                    // of no use when no cases are kept or taken
    std::vector<SavedCase> to_save_;
    std::unique_ptr<u8[]> start_;        // RAM as every call finds it
    u8 start_scratch_[SCRATCH_BYTES];
    CPU start_cpu_;
    u32 gte_data_[GTE_NUMBERS], gte_control_[GTE_NUMBERS];
    std::vector<RoutineCase::Change> undo_;
};

std::vector<u32> steps_to_test() {
    const char* const text = getenv("TB_ROUTINE_STEPS");
    std::vector<u32> steps;
    for (const char* p = text; p && *p;) {
        steps.push_back((u32)strtoul(p, nullptr, 10));
        p = strchr(p, ',');
        if (p) p++;
    }
    if (steps.empty()) steps.push_back(1000);
    return steps;
}

// Whether a list of names with commas between them has this one
bool names_one(const char* list, const char* name) { return strstr(("," + std::string(list) + ",").c_str(), ("," + std::string(name) + ",").c_str()); }

void test_families(u32 chosen, u32 step, FILE* report) {
    static const char* const cases_text = getenv("TB_ROUTINE_CASES");
    static const char* const only = getenv("TB_ROUTINE_ONLY");
    const u32 cases = cases_text ? (u32)strtoul(cases_text, nullptr, 10) : 500;
    Comparison comparison(report, step);
    for (const Family& family : families()) {
        if (!(family.family & chosen)) continue;
        for (const RoutineTest& test : family.tests)
            if (!only || names_one(only, test.name)) comparison.run(family.family, test, cases);
    }
}

}  // namespace

RoutineTests::RoutineTests(u32 family, std::initializer_list<RoutineTest> tests) { families().push_back({family, tests}); }

u32 RoutineCase::random(u32 below) {   // splitmix64
    state_ += 0x9E3779B97F4A7C15ull;
    u64 mixed = state_;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9ull;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBull;
    mixed ^= mixed >> 31;
    return below ? (u32)((mixed >> 32) % below) : 0;
}

s32 RoutineCase::random_between(s32 least, s32 most) { return least + (s32)random((u32)(most - least) + 1); }

void RoutineCase::argument(u32 number, u32 value) {
    const u32 IN_REGISTERS = 4;
    if (number < IN_REGISTERS) cpu_->r[A0 + number] = value;
    else set32(cpu_->r[SP] + 4 * number, value);
}

void RoutineCase::left_by_caller(Kept register_number, u32 value) { cpu_->r[register_number] = value; }

void RoutineCase::set16(u32 address, u32 value) { changes_.push_back({address, 2, value & 0xFFFF}); }

void RoutineCase::set32(u32 address, u32 value) { changes_.push_back({address, 4, value}); }

void happens_first(RoutineCase& test, u32 routine, std::initializer_list<u32> arguments) {
    const CPU cpu = g_cpu;
    const u64 cycles = g_cycles, next_event = g_next_event;
    const std::vector<u8> before(g_ram, g_ram + RAM_BYTES);
    g_next_event = ~0ull;                            // no interrupt comes in the middle
    std::copy(arguments.begin(), arguments.end(), &g_cpu.r[A0]);
    g_cpu.r[SP] -= STACK_GAP;
    rt_call(&g_cpu, routine);
    g_cpu = cpu;
    g_cycles = cycles;
    g_next_event = next_event;
    for (u32 at = 0; at < RAM_BYTES; at += 4)
        if (memcmp(g_ram + at, &before[at], 4) != 0) test.set32(0x80000000u + at, mem_read32(0x80000000u + at));
}

namespace {
std::vector<u32> things_in_battle() {
    std::vector<u32> things;
    for (u32 i = 0; i < MAP_NS; i++)
        for (u32 kind = 0; kind < sector::KINDS; kind++)
            for (u32 one = sector::first(physics::sector_numbered(i), kind); one; one = thing::next_in_sector(one)) things.push_back(one);
    return things;
}
}

std::vector<u32> different_things(RoutineCase& test, u32 how_many) {
    const std::vector<u32> all = things_in_battle();
    std::vector<u32> chosen;
    const u32 first = test.random((u32)all.size());
    for (u32 i = 0; i < how_many && i < all.size(); i++) chosen.push_back(all[(first + i) % all.size()]);
    if (chosen.size() < how_many) test.skip();
    return chosen;
}

// online_view.cpp, view_match_step: the match is about to run its next step
void routine_test_step() {
    static const u32 chosen = ours_families(getenv("TB_ROUTINE_TEST"));
    if (!chosen) return;
    static const std::vector<u32> steps = steps_to_test();
    static u32 step = 0, tested = 0;
    const u32 now = step++;
    if (std::find(steps.begin(), steps.end(), now) == steps.end()) return;
    const char* const path = getenv("TB_ROUTINE_REPORT");
    static FILE* const report = path ? fopen(path, "w") : stdout;
    if (!report) {
        plog("routine test: can't write %s\n", path);
        return;
    }
    test_families(chosen, now, report);
    if (++tested < steps.size()) return;
    fprintf(report, "END\n");
    fflush(report);
    _Exit(0);
}
