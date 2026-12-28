// snapshot.cpp - taking a battle's snapshot and putting it back (snapshot.h).
#include "snapshot.h"
#include <cstdlib>
#include <cstring>

namespace {
const char HEAD[8] = {'T', 'B', 'S', 'N', 'A', 'P', '0', '1'};
bool s_at_fixed_point = false;

// every module, in a fixed order
void all_modules(Snap& s) {
    cpu_snap(s);
    mem_snap(s);
    sched_snap(s);
    gte_snap(s);
    sio_snap(s);
    bios_snap(s);
    spu_snap(s);
    gpu_snap(s);
    cd_snap(s);
    mdec_snap(s);
    pad_tape_snap(s);
    netplay_snap(s);
}

// TB_SNAP_TEST="step,steps": 0 steps when it is not set
struct Test { long step = 0, steps = 0; };
Test test_from_env() {
    Test test;
    const char* text = getenv("TB_SNAP_TEST");
    if (text && sscanf(text, "%ld,%ld", &test.step, &test.steps) != 2) test = Test{};
    return test;
}
}

void Snap::raw(void* data, size_t size) {
    if (!loading) {
        const u8* from = (const u8*)data;
        bytes.insert(bytes.end(), from, from + size);
        return;
    }
    if (!ok || size > bytes.size() - next) {
        ok = false;
        return;
    }
    memcpy(data, bytes.data() + next, size);
    next += size;
}

void Snap::section(const char* four_letters) {
    char letters[4];
    memcpy(letters, four_letters, 4);
    raw(letters, 4);
    if (loading && ok && memcmp(letters, four_letters, 4) != 0) ok = false;
}

bool snapshot_possible() { return s_at_fixed_point; }

bool snapshot_save(std::vector<u8>& bytes) {
    if (!s_at_fixed_point) return false;
    bytes.clear();
    bytes.insert(bytes.end(), HEAD, HEAD + sizeof HEAD);
    Snap snap(bytes, false);
    all_modules(snap);
    return true;
}

bool snapshot_load(std::vector<u8>& bytes) {
    if (!s_at_fixed_point) return false;
    if (bytes.size() < sizeof HEAD || memcmp(bytes.data(), HEAD, sizeof HEAD) != 0) return false;
    Snap snap(bytes, true);
    snap.next = sizeof HEAD;
    all_modules(snap);
    if (!snap.ok) plog("snapshot: the bytes ended early or are another program's, the battle is no longer whole\n");
    return snap.ok && snap.next == bytes.size();
}

// the test harness: one snapshot taken, and put back some steps later
static void test_step() {
    static const Test test = test_from_env();
    if (test.steps <= 0) return;
    static long step = 0;               // the fixed points so far; a snapshot put back does not turn it back
    static std::vector<u8> kept;
    if (step == test.step) {
        snapshot_save(kept);
        plog("snapshot: taken at step %ld, %.1f MB\n", step, (double)kept.size() / (1024.0 * 1024.0));
    }
    if (step == test.step + test.steps) {
        const bool whole = snapshot_load(kept);
        plog("snapshot: put back at step %ld, %s\n", step, whole ? "whole" : "NOT whole");
    }
    step++;
}

SnapshotFixedPoint::SnapshotFixedPoint() {
    s_at_fixed_point = true;
    test_step();
}

SnapshotFixedPoint::~SnapshotFixedPoint() { s_at_fixed_point = false; }
