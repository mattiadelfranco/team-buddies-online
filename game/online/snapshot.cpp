// snapshot.cpp - taking a battle's snapshot and putting it back (snapshot.h).
#include "snapshot.h"
#include "pack_bytes.h"
#include "game/battle/map/team_palettes.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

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
    battle_voices_snap(s);
    battle_music_snap(s);
    gpu_snap(s);
    cd_snap(s);
    mdec_snap(s);
    pad_tape_snap(s);
    netplay_snap(s);
    online_series_snap(s);
    session_battle_snap(s);
    buddy_pick_snap(s);
}

// No snapshot is longer: the memory is 16 MB, what is seen 1 MB, the sound's memory half of one, and the lists that
// grow (a picture on its way, the disc's sectors read ahead) stay far below the rest of it.
const size_t LONGEST_SNAPSHOT = 24u * 1024 * 1024;

// TB_SNAP_TEST="step,steps": 0 steps when it is not set
struct Test { long step = 0, steps = 0; };
Test test_from_env() {
    Test test;
    const char* text = getenv("TB_SNAP_TEST");
    if (text && sscanf(text, "%ld,%ld", &test.step, &test.steps) != 2) test = Test{};
    return test;
}

// TB_SNAP_SAVE or TB_SNAP_LOAD, "step,file": step -1 when it is not set
struct FileTest { long step = -1; std::string file; };
FileTest file_test_from_env(const char* name) {
    FileTest test;
    const char* text = getenv(name);
    const char* comma = text ? strchr(text, ',') : nullptr;
    if (!comma) return test;
    test.step = atol(text);
    test.file = comma + 1;
    return test;
}

bool write_file(const std::string& path, const std::vector<u8>& bytes) {
    FILE* file = fopen(path.c_str(), "wb");
    if (!file) return false;
    const bool all = fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    return fclose(file) == 0 && all;
}

bool read_file(const std::string& path, std::vector<u8>& bytes) {
    bytes.clear();
    FILE* file = fopen(path.c_str(), "rb");
    if (!file) return false;
    u8 piece[65536];
    size_t got;
    while ((got = fread(piece, 1, sizeof piece, file)) > 0) bytes.insert(bytes.end(), piece, piece + got);
    fclose(file);
    return true;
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
    if (snap.ok) team_palettes::make_again();
    else plog("snapshot: the bytes ended early or are another program's, the battle is no longer whole\n");
    return snap.ok && snap.next == bytes.size();
}

bool snapshot_save_small(std::vector<u8>& packed) {
    std::vector<u8> bytes;
    if (!snapshot_save(bytes)) return false;
    packed = pack_bytes(bytes);
    return true;
}

bool snapshot_load_small(const std::vector<u8>& packed) {
    if (!s_at_fixed_point) return false;
    std::vector<u8> bytes;
    if (!unpack_bytes(packed, bytes, LONGEST_SNAPSHOT)) return false;
    return snapshot_load(bytes);
}

// the test harness: one snapshot taken, and put back some steps later
static void test_same_run(long step) {
    static const Test test = test_from_env();
    if (test.steps <= 0) return;
    static std::vector<u8> kept;
    if (step == test.step) {
        snapshot_save(kept);
        plog("snapshot: taken at step %ld, %.1f MB\n", step, (double)kept.size() / (1024.0 * 1024.0));
    }
    if (step == test.step + test.steps) {
        const bool whole = snapshot_load(kept);
        plog("snapshot: put back at step %ld, %s\n", step, whole ? "whole" : "NOT whole");
    }
}

// the test harness: a snapshot written to a file, or one read from a file that another run wrote
static void test_file(long step) {
    static const FileTest save = file_test_from_env("TB_SNAP_SAVE");
    static const FileTest load = file_test_from_env("TB_SNAP_LOAD");
    if (step == save.step) {
        std::vector<u8> packed;
        const bool written = snapshot_save_small(packed) && write_file(save.file, packed);
        plog("snapshot: step %ld to %s, %.2f MB, %s\n", step, save.file.c_str(), (double)packed.size() / (1024.0 * 1024.0),
             written ? "written" : "NOT written");
    }
    if (step == load.step) {
        std::vector<u8> packed;
        const bool whole = read_file(load.file, packed) && snapshot_load_small(packed);
        plog("snapshot: %s put back at step %ld, %s\n", load.file.c_str(), step, whole ? "whole" : "NOT whole");
    }
}

static void test_step() {
    static long step = 0;   // the fixed points so far; a snapshot put back does not turn it back
    test_same_run(step);
    test_file(step);
    step++;
}

SnapshotFixedPoint::SnapshotFixedPoint() {
    s_at_fixed_point = true;
    test_step();
}

SnapshotFixedPoint::~SnapshotFixedPoint() { s_at_fixed_point = false; }
