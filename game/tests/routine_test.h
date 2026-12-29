// routine_test.h - test harness of the rewrite: each routine of ours against what was kept of an earlier game, called on
// the same memory (routine_test.cpp; run by tools/same_routines.py). A family lists its routines in a file of its own:
//
//   static void any_crate(RoutineCase& test) {
//       const u32 crate = ...;                       // one that is in the battle
//       test.argument(0, crate);
//       test.set16(crate + 12, test.random(4096));   // a field, for this case only
//   }
//   static const RoutineTests tests("crates", {{"crate_fall", ra(0x80123456u), crate_fall, ANSWERS, any_crate}});
#pragma once
#include "game/console/psx.h"
#include <initializer_list>
#include <vector>

// One call to compare: its arguments and what is changed in the battle's memory for it. The same seed makes the same case.
class RoutineCase {
public:
    RoutineCase(CPU* cpu, u64 seed) : cpu_(cpu), state_(seed) {}
    u32 random(u32 below);                        // 0 to below - 1
    s32 random_between(s32 least, s32 most);      // both included
    bool chance(u32 percent) { return random(100) < percent; }
    template <class T> T pick(std::initializer_list<T> values) { return values.begin()[random((u32)values.size())]; }
    template <class T> T pick(const std::vector<T>& values) { return values[random((u32)values.size())]; }
    void argument(u32 number, u32 value);         // 0-3 in registers, 4-9 on the stack
    void set16(u32 address, u32 value);
    void set32(u32 address, u32 value);         // both in RAM or in the scratchpad
    void skip() { skipped_ = true; }              // nothing in this battle to try the routine on

    struct Change { u32 address, bytes, value; };
    void set(const Change& change) { changes_.push_back(change); }
    const std::vector<Change>& changes() const { return changes_; }
    bool skipped() const { return skipped_; }

private:
    CPU* cpu_;
    u64 state_;
    bool skipped_ = false;
    std::vector<Change> changes_;
};

// A routine of ours as the game's own was called: its arguments in the registers and on the stack, its answer in v0
class OurRoutine {
public:
    OurRoutine(u32 (*answers)(CPU*)) : answers_(answers) {}
    OurRoutine(void (*works)(CPU*)) : works_(works) {}
    void run(CPU* c) const;
private:
    u32 (*answers_)(CPU*) = nullptr;
    void (*works_)(CPU*) = nullptr;
};

// What one of our routines does, as a part of the case; what is drawn after it finds that done. Up to four arguments
void happens_first(RoutineCase& test, OurRoutine routine, std::initializer_list<u32> arguments);

// So many of the battle's things, no two of them the same; the case is skipped when there are not enough
std::vector<u32> different_things(RoutineCase& test, u32 how_many);

// Whether what the routine leaves in v0 is its answer, only whether that is 0 (the game says yes with whatever number was at
// hand), or what happened to be there
enum RoutineAnswer { ANSWERS, YES_OR_NO, NO_ANSWER };

// Whether the camera a routine leaves in the geometry unit's control registers is compared too, with what is noted of
// its place's lost fractions (rec.h, "fine screen positions"): without those the 3D world trembles
enum RoutineCamera { CAMERA_DOES_NOT_COUNT, LEAVES_CAMERA };

struct RoutineTest {
    const char* name;                             // of our routine
    u32 routine;                                  // the address of the game's own it stands for: its cases are kept under it
    OurRoutine ours;
    RoutineAnswer answer;
    void (*prepare)(RoutineCase& test);
    RoutineCamera camera = CAMERA_DOES_NOT_COUNT;
};

// A family's list; a static one puts itself among those that TB_ROUTINE_TEST can name
class RoutineTests {
public:
    RoutineTests(const char* family, std::initializer_list<RoutineTest> tests);
};
