// calculations_test.cpp - test harness: the calculations of calculations.h and random_numbers.h against those of the console's
// library that they stand for. What takes one number is tried on every number, the rest on millions drawn at random.
//
//   TB_CALCULATIONS_TEST=file      at the first step of the battle all are compared, a line each goes to the file, and the program ends
//   TB_CALCULATIONS_PART=2/4       only the second quarter of the cases, to share the work among four programs: all of it takes minutes
//
// It needs a game built whole from the disc (build.sh all).
#include "game/battle/maths/calculations.h"
#include "game/console/psx.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/memory/stack_room.h"
#include <cstdlib>

namespace {

using maths::Vector;

// ---------------------------------------------------------------- the console's
constexpr u32 SQUARE_ROOT = ra(0x80023180u);         // (a number)
constexpr u32 SQUARE_ROOT_OF_SHARE = ra(0x80023488u);   // (a share)
constexpr u32 INVERSE_ROOT = ra(0x80022BACu);        // (a number, -> its factor, -> its shift)
constexpr u32 ANGLE_OF = ra(0x80022E5Cu);            // (x, z)
constexpr u32 WITH_LENGTH_ONE = ra(0x80022C7Cu);     // (-> three s16, -> where to)
constexpr u32 SQUARED_UP = ra(0x80022D6Cu);          // (-> nine s16, -> where to)
constexpr u32 LIT = ra(0x8001AC8Cu);                 // (-> three s16, -> a colour, -> where to), in the geometry unit's lights
constexpr u32 SINE_AND_COSINE = ra(0x80014E9Cu);     // its table: for each angle two s16
constexpr u32 RANDOM_NUMBER = ra(0x800209DCu);       // ()

// One of its routines, found once: some of these are called thousands of millions of times
class Original {
public:
    Original(CPU* c, u32 routine) : cpu_(c), run_(rec_lookup(routine)) {}
    u32 operator()(u32 first = 0, u32 second = 0, u32 third = 0) const {
        cpu_->r[4] = first;
        cpu_->r[5] = second;
        cpu_->r[6] = third;
        run_(cpu_);
        return cpu_->r[2];
    }

private:
    CPU* cpu_;
    void (*run_)(CPU*);
};

// ---------------------------------------------------------------- the cases
struct Part { u64 number = 1, of = 1; };
Part part_to_test() {
    Part part;
    unsigned number = 1, of = 1;
    const char* const text = getenv("TB_CALCULATIONS_PART");
    if (text && sscanf(text, "%u/%u", &number, &of) == 2 && number >= 1 && number <= of) part = {number, of};
    return part;
}

// Compares over this program's part of so many cases. same(i): whether both give the same for case i
template <class Same> void compare(FILE* report, const char* name, u64 cases, Same same) {
    static const Part part = part_to_test();
    const u64 from = cases * (part.number - 1) / part.of, to = cases * part.number / part.of;
    u64 different = 0, first = 0;
    for (u64 i = from; i < to; i++)
        if (!same(i) && different++ == 0) first = i;
    fprintf(report, "%s %s: %llu cases from %llu, %llu different", different ? "DIFFERENT" : "SAME", name, (unsigned long long)(to - from),
            (unsigned long long)from, (unsigned long long)different);
    if (different) fprintf(report, ", the first is %llu", (unsigned long long)first);
    fprintf(report, "\n");
    fflush(report);
}

// Numbers for one case, the same each time: small ones as often as big ones
class Drawn {
public:
    explicit Drawn(u64 number) : random_(number) {}
    s32 number(u32 most_digits) {          // binary ones; above or below 0
        const u32 digits = random_() % (most_digits + 1);
        const s32 size = digits ? (s32)(random_() >> (32 - digits)) : 0;
        return random_() % 2 ? size : -size;
    }
    Vector vector(u32 most_digits) {
        const s32 x = number(most_digits), y = number(most_digits), z = number(most_digits);
        return {x, y, z};
    }

private:
    struct Mixed {                         // splitmix64, the upper half of each number
        explicit Mixed(u64 number) : state(number * 0xD1342543DE82EF95ull) {}
        u32 operator()() {
            state += 0x9E3779B97F4A7C15ull;
            u64 mixed = (state ^ state >> 30) * 0xBF58476D1CE4E5B9ull;
            mixed = (mixed ^ mixed >> 27) * 0x94D049BB133111EBull;
            return (u32)(mixed >> 32);
        }
        u64 state;
    } random_;
};

void write(u32 address, const Vector& v) {
    mem_write16(address, (u16)v.x);
    mem_write16(address + 2, (u16)v.y);
    mem_write16(address + 4, (u16)v.z);
}
// The console keeps 16 bits of each side
bool is_at(u32 address, const Vector& v) {
    return mem_read16(address) == (u16)v.x && mem_read16(address + 2) == (u16)v.y && mem_read16(address + 4) == (u16)v.z;
}

// ---------------------------------------------------------------- the comparisons
constexpr u64 MILLION = 1000000, ALL_NUMBERS = 1ull << 32;
constexpr u64 ALL_POSITIVE = 1ull << 31;   // a number below 0 has no root (calculations.h)

void compare_roots(CPU* c, FILE* report) {
    const Original root(c, SQUARE_ROOT), root_of_share(c, SQUARE_ROOT_OF_SHARE), inverse(c, INVERSE_ROOT);
    compare(report, "square_root", ALL_POSITIVE, [&](u64 i) { return root((u32)i) == (u32)maths::square_root((s32)i); });
    compare(report, "square_root_of_share", ALL_POSITIVE, [&](u64 i) { return root_of_share((u32)i) == (u32)maths::square_root_of_share((s32)i); });
    const StackRoom room(c, 8);
    const u32 factor_at = room.address(), shift_at = factor_at + 4;
    compare(report, "inverse_root", ALL_POSITIVE, [&](u64 i) {
        const bool found = (s32)inverse((u32)i, factor_at, shift_at) > 0;
        const maths::InverseRoot ours = maths::inverse_root((s32)i);
        return found ? ours.factor == (s32)mem_read32(factor_at) && ours.shift == mem_read32(shift_at) : i == 0 && !ours.factor && !ours.shift;
    });
}

void compare_angles(CPU* c, FILE* report) {
    const Original angle(c, ANGLE_OF);
    const auto same = [&](s32 x, s32 z) { return (s32)angle((u32)x, (u32)z) == maths::angle_of(x, z); };
    constexpr s32 SIDE = 8192, MIDDLE = SIDE / 2;
    compare(report, "angle_of, all short directions", (u64)SIDE * SIDE, [&](u64 i) { return same((s32)(i % SIDE) - MIDDLE, (s32)(i / SIDE) - MIDDLE); });
    compare(report, "angle_of", 200 * MILLION, [&](u64 i) {
        Drawn drawn(i);
        const s32 x = drawn.number(31), z = drawn.number(31);
        return same(x, z);
    });
}

void compare_directions(CPU* c, FILE* report) {
    const Original length_one(c, WITH_LENGTH_ONE), squared(c, SQUARED_UP);
    const StackRoom room(c, 48);
    const u32 given = room.address(), answer = given + 24;
    constexpr u32 ROW = 6;
    compare(report, "with_length_one", 100 * MILLION, [&](u64 i) {
        const Vector direction = Drawn(i).vector(14);
        write(given, direction);
        length_one(given, answer);
        return is_at(answer, maths::with_length_one(direction));
    });
    compare(report, "squared_up", 100 * MILLION, [&](u64 i) {
        Drawn drawn(i);
        const maths::Matrix matrix = {{drawn.vector(12), drawn.vector(12), drawn.vector(12)}};
        for (u32 row = 0; row < 3; row++) write(given + ROW * row, matrix.rows[row]);
        squared(given, answer);
        const maths::Matrix ours = maths::squared_up(matrix);
        return is_at(answer, ours.rows[0]) && is_at(answer + ROW, ours.rows[1]) && is_at(answer + 2 * ROW, ours.rows[2]);
    });
}

// The geometry unit keeps two numbers of 16 bits in a register
void set_lights(const maths::Lights& lights) {
    constexpr u32 TOWARDS = 8, SHADE = 13, COLOURS = 16;
    const auto set_matrix = [](u32 first, const Vector (&rows)[3]) {
        const s32 numbers[10] = {rows[0].x, rows[0].y, rows[0].z, rows[1].x, rows[1].y, rows[1].z, rows[2].x, rows[2].y, rows[2].z, 0};
        for (u32 i = 0; i < 5; i++) gte_write_ctrl(first + i, (u16)numbers[2 * i] | (u32)numbers[2 * i + 1] << 16);
    };
    set_matrix(TOWARDS, lights.towards);
    set_matrix(COLOURS, lights.colours);
    gte_write_ctrl(SHADE, (u32)lights.shade.x);
    gte_write_ctrl(SHADE + 1, (u32)lights.shade.y);
    gte_write_ctrl(SHADE + 2, (u32)lights.shade.z);
}

void compare_light(CPU* c, FILE* report) {
    const Original light_up(c, LIT);
    const StackRoom room(c, 16);
    const u32 facing_at = room.address(), colour_at = facing_at + 8, answer = colour_at + 4;
    compare(report, "lit", 100 * MILLION, [&](u64 i) {
        Drawn drawn(i);
        maths::Lights lights;
        for (Vector& towards : lights.towards) towards = drawn.vector(13);
        for (Vector& colour : lights.colours) colour = drawn.vector(13);
        lights.shade = drawn.vector(13);
        const Vector facing = drawn.vector(13);
        const u32 colour = (u32)drawn.number(24) & 0xFFFFFF;
        set_lights(lights);
        write(facing_at, facing);
        mem_write32(colour_at, colour);
        light_up(facing_at, colour_at, answer);
        return mem_read32(answer) == maths::lit(colour, facing, lights);
    });
}

// With angles of more than a turn, and below 0
void compare_sines(FILE* report) {
    constexpr u32 ONE_TURN = 4096;
    compare(report, "sine and cosine", 16 * ONE_TURN, [](u64 i) {
        const s32 angle = (s32)i - 8 * (s32)ONE_TURN;
        const u32 theirs = SINE_AND_COSINE + (u32)angle % ONE_TURN * 4;
        return maths::sine(angle) == (s16)mem_read16(theirs) && maths::cosine(angle) == (s16)mem_read16(theirs + 2);
    });
}

void compare_random_numbers(CPU* c, FILE* report) {
    const Original next(c, RANDOM_NUMBER);
    compare(report, "random_number", ALL_NUMBERS, [&](u64 i) {
        mem_write32(maths::RANDOM_SEED, (u32)i);
        const u32 theirs = next(), their_seed = mem_read32(maths::RANDOM_SEED);
        mem_write32(maths::RANDOM_SEED, (u32)i);
        return maths::random_number() == theirs && mem_read32(maths::RANDOM_SEED) == their_seed;
    });
}

}  // namespace

// online_view.cpp, view_match_step: the match is about to run its next step
void calculations_test_step() {
    const char* const path = getenv("TB_CALCULATIONS_TEST");
    if (!path || !*path) return;
    FILE* const report = fopen(path, "w");
    if (!report) {
        plog("calculations test: can't write %s\n", path);
        _Exit(2);
    }
    g_next_event = ~0ull;                  // no interrupt comes in the middle
    compare_roots(&g_cpu, report);
    compare_angles(&g_cpu, report);
    compare_sines(report);
    compare_directions(&g_cpu, report);
    compare_light(&g_cpu, report);
    compare_random_numbers(&g_cpu, report);
    fprintf(report, "END\n");
    fclose(report);
    _Exit(0);
}
