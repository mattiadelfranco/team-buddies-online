// routine_saved.h - test harness of the rewrite: the cases of routine_test.cpp with what a routine did in them, kept in files.
// A later game can then be tested against them: the first were kept from the game's own routines, now no longer compiled.
//
// The files hold what comes from the disc: they stay on the PC that made them, never in the repository, a package or a
// folder that is shared.
#pragma once
#include "routine_test.h"
#include <string>

constexpr u32 GTE_NUMBERS = 32, CAMERA_NUMBERS = 9;

// The machine as every case of a step finds it
struct SavedStart {
    std::vector<u8> ram;
    u8 scratchpad[sizeof g_scratch];
    CPU cpu;
    u32 gte_data[GTE_NUMBERS], gte_control[GTE_NUMBERS];
};

// One call of a routine: with what, and what it left
struct SavedCase {
    struct Word { u32 address, value; };
    u32 number;
    CPU called_with, left_cpu;
    std::vector<RoutineCase::Change> changes;  // what the case itself changed in the memory of the start
    std::vector<Word> left_words;              // of RAM and of the scratchpad, those the routine changed
    u32 left_gte_control[GTE_NUMBERS];
    float left_lost[CAMERA_NUMBERS];           // the notes of the camera's lost fractions (routine_test.cpp, CAMERA_PLACES)
};

// <folder>/step-<number>/: a file with the start and one for each routine. A file that can't be written or read, or is not
// whole, ends the program: a test that went on would prove nothing
class SavedStep {
public:
    SavedStep(const std::string& folder, u32 step);
    void save(const SavedStart& start) const;
    void save(const RoutineTest& test, const std::vector<SavedCase>& cases) const;
    SavedStart load_start() const;
    bool has(const RoutineTest& test) const;
    std::vector<SavedCase> load_cases(const RoutineTest& test) const;
private:
    std::string path_of(const RoutineTest& test) const;
    std::string folder_;
};
