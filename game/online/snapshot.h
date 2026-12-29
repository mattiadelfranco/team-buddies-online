// snapshot.h - a battle as bytes: everything the emulated console holds, kept so that it can be put back.
//
// Each module of the console has a function that goes through its state value by value (cpu_snap, mem_snap...). The
// same function saves and loads: it hands every value to a Snap, which copies it out of the module when saving and
// back into it when loading. One list of values for both directions, so the two can never disagree.
//
// A snapshot is taken and put back at one moment only, the fixed point: the match is about to run a step of its rules
// (online_view.cpp, view_match_step). The game's own code is then always in the same place, so nothing of the host's
// stack has to be kept: putting a snapshot back there is the battle going on from the step the snapshot was taken at.
// It can be put back only in the battle it was taken in (same program, same level loaded, same teams), in the run it
// was taken in or in another one that has reached a step of that battle.
//
// Not kept: the memory cards (a battle does not use them), a custom level's own song (it plays on from where it is),
// what the sound device still has to play, the notes for fine screen positions (they are checked against the value
// before use). What is seen comes back with the picture memory.
#pragma once
#include "game/console/psx.h"
#include <deque>
#include <type_traits>
#include <vector>

// How much of a module's state goes in: all of it, or what the rules of a battle read and change (battle_replay.h, which
// keeps a battle before every step and cannot copy 17 MB each time).
enum SnapWhat { SNAP_ALL, SNAP_RULES };

struct Snap {
    std::vector<u8>& bytes;
    const bool loading;
    const SnapWhat what;
    size_t next = 0;    // loading: where the next value is read
    bool ok = true;     // loading: false once the bytes ran out or a section was not the one expected

    Snap(std::vector<u8>& the_bytes, bool is_loading, SnapWhat how_much = SNAP_ALL)
        : bytes(the_bytes), loading(is_loading), what(how_much) {}

    // size bytes at data: written to the snapshot, or read back from it
    void raw(void* data, size_t size);

    // one value, or an array of them, that is plain bytes (no pointer, no container)
    template <class T> void value(T& v) {
        static_assert(std::is_trivially_copyable<T>::value && !std::is_pointer<T>::value, "plain bytes only");
        raw(&v, sizeof v);
    }

    // a row of plain values whose length changes
    template <class T> void list(std::vector<T>& v) {
        static_assert(std::is_trivially_copyable<T>::value && !std::is_pointer<T>::value, "plain bytes only");
        u32 count = (u32)v.size();
        value(count);
        if (loading) {
            if (!ok || (size_t)count * sizeof(T) > bytes.size() - next) { ok = false; return; }
            v.resize(count);
        }
        if (count) raw(v.data(), (size_t)count * sizeof(T));
    }

    template <class T> void queue(std::deque<T>& d) {
        std::vector<T> row(d.begin(), d.end());
        list(row);
        if (loading && ok) d.assign(row.begin(), row.end());
    }

    // four letters before a module's values: loading stops at the first module whose letters are not there
    void section(const char* four_letters);
};

// each module's values, in the order they are kept
void cpu_snap(Snap& s);
void mem_snap(Snap& s);
void sched_snap(Snap& s);   // the events, interrupts, timers and DMA
void gte_snap(Snap& s);
void sio_snap(Snap& s);
void bios_snap(Snap& s);
void spu_snap(Snap& s);
void battle_voices_snap(Snap& s);   // after the memory: the voices' sounds are known by it
void battle_music_snap(Snap& s);
void gpu_snap(Snap& s);
void cd_snap(Snap& s);
void mdec_snap(Snap& s);
void pad_tape_snap(Snap& s); // test harness: where a played file of pads is
void platform_loading_snap(Snap& s); // whether a load is under way
void netplay_snap(Snap& s); // the session's frame, and who is out of it
void online_series_snap(Snap& s); // who won the session's battles so far
void session_battle_snap(Snap& s); // the session's battle, and whose its teams are
void buddy_pick_snap(Snap& s); // the Buddy each player asked to go on to, and the test harness's weapon given

// True while the match is at its fixed point: only then do the two below work.
bool snapshot_possible();
// The battle as it is now, into bytes (what they held before is dropped). False: not at the fixed point.
bool snapshot_save(std::vector<u8>& bytes);
// The battle as the bytes have it. False: not at the fixed point, or the bytes are not a snapshot of this program;
// the battle is then left as it was only if the bytes were refused before the first value (their head).
bool snapshot_load(std::vector<u8>& bytes);
// The same two with the bytes made small (pack_bytes.h), for a file or the network: a battle takes about 17 MB as it
// is and about a tenth of that small. The small bytes may come from another machine: bytes that are damaged, cut short
// or longer than a snapshot can be are refused before the battle is touched.
bool snapshot_save_small(std::vector<u8>& packed);
bool snapshot_load_small(const std::vector<u8>& packed);
// online_view.cpp, first thing in view_match_step: the fixed point lasts until that function returns.
// The test harness, read by tools/same_run.py:
// TB_SNAP_TEST="step,steps" takes a snapshot at that step and puts it back so many steps later: the battle then plays
// those steps a second time (--snapshot tells whether it played them the same).
// TB_SNAP_SAVE="step,file" writes the small snapshot of that step to a file; TB_SNAP_LOAD="step,file" puts a file's
// snapshot back at that step, in another run of the same battle (--snapshot-file: one run goes on from the other's).
struct SnapshotFixedPoint {
    SnapshotFixedPoint();
    ~SnapshotFixedPoint();
};
