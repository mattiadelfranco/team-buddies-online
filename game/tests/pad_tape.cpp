// pad_tape.cpp - test harness: the pads of a run kept in a file, and a run played from such a file. A battle a person
// played is then one any build can play again, unseen, for tools/same_run.py to compare. Nothing here runs unless
// TB_REC or TB_PLAY is set.
//   TB_REC=file   every change of a pad goes to the file, from the first step of the battle's rules on
//   TB_PLAY=file  from that step on the pads are the file's, and what the real devices say is left out
// The file is text: "TBPADS1", "battle" and the words --battle-now had, then a line per change of a pad:
//   step frames pad connected buttons lx ly rx ry    (buttons and sticks in hex)
// step is how many steps the rules had run, frames how many frames had passed since the last of them. A change is
// told by the step and not by the frame: two builds that run a different number of instructions reach the same step
// at different frames. The file holds what was pressed and nothing of the game.
#include "game/console/psx.h"
#include "game/online/snapshot.h"
#include <string>
#include <vector>

namespace {
const int PADS = 8;
const char HEAD[] = "TBPADS1";

// one line of the file: from this moment on, this pad says this
struct Change {
    u32 step;     // the steps the rules had run
    u32 frames;   // the frames since the last of them
    int pad;
    PadState state;
};

u32 s_step = 0;         // the rules' steps so far
u32 s_frames = 0;       // the frames since the last one
std::string s_battle;   // the words --battle-now had, each after a space
// where a played file is:
u32 s_next = 0;              // its first change not yet due
PadState s_now[PADS];        // what it says each pad is now
bool s_taken[PADS];          // it has spoken of this pad: the real one is left out from then on

// what a person can press: the motors are the game's to turn, not the file's
bool same_input(const PadState& a, const PadState& b) {
    return a.connected == b.connected && a.buttons == b.buttons && a.lx == b.lx && a.ly == b.ly && a.rx == b.rx && a.ry == b.ry;
}

// a "battle" line: a file played in another battle than its own tells nothing, so the log says it
void check_battle(const char* words) {
    std::string recorded = words;
    while (!recorded.empty() && strchr(" \r\n", recorded.back())) recorded.pop_back();
    if (recorded == s_battle) return;
    plog("pad tape: recorded in another battle (--battle-now%s), this one is --battle-now%s\n", recorded.c_str(), s_battle.c_str());
}

// a line of a change into `change`; false when it is not one
bool read_change(const char* line, Change& change) {
    unsigned step, frames, buttons, lx, ly, rx, ry;
    int pad, connected;
    if (sscanf(line, "%u %u %d %d %x %x %x %x %x", &step, &frames, &pad, &connected, &buttons, &lx, &ly, &rx, &ry) != 9) return false;
    if (pad < 0 || pad >= PADS) return false;
    change.step = step;
    change.frames = frames;
    change.pad = pad;
    change.state = PadState{};
    change.state.connected = connected != 0;
    change.state.buttons = (u16)buttons;
    change.state.lx = (u8)lx;
    change.state.ly = (u8)ly;
    change.state.rx = (u8)rx;
    change.state.ry = (u8)ry;
    return true;
}

std::vector<Change> read_tape(const char* path) {
    std::vector<Change> tape;
    FILE* file = fopen(path, "r");
    char line[256];
    if (!file || !fgets(line, sizeof line, file) || strncmp(line, HEAD, strlen(HEAD)) != 0) {
        plog("pad tape: can't play %s\n", path);
        if (file) fclose(file);
        return tape;
    }
    while (fgets(line, sizeof line, file)) {
        Change change;
        if (!strncmp(line, "battle", 6)) check_battle(line + 6);
        else if (read_change(line, change)) tape.push_back(change);
    }
    fclose(file);
    plog("pad tape: playing %s, %d changes\n", path, (int)tape.size());
    return tape;
}

// The pads the file has spoken of are as it said last. The motors are the battle's to run
void put_pads() {
    for (int pad = 0; pad < PADS; pad++) {
        if (!s_taken[pad]) continue;
        const u8 motor_small = g_pads[pad].motor_small;
        const u8 motor_big = g_pads[pad].motor_big;
        g_pads[pad] = s_now[pad];
        g_pads[pad].motor_small = motor_small;
        g_pads[pad].motor_big = motor_big;
    }
}

// TB_PLAY: the pads become what the file says they were at this step
void play(const char* path) {
    static const std::vector<Change> tape = read_tape(path);
    for (; s_next < tape.size(); s_next++) {
        const Change& change = tape[s_next];
        const bool due = change.step < s_step || (change.step == s_step && change.frames <= s_frames);
        if (!due) break;
        s_now[change.pad] = change.state;
        s_taken[change.pad] = true;
    }
    put_pads();
}

// TB_REC: every pad that is not what it was a frame ago gets a line
void record(const char* path) {
    static FILE* file = nullptr;
    static bool failed = false;
    static bool first = true;      // the first frame writes every pad, so that the file says what each began as
    static PadState last[PADS];
    if (failed) return;
    if (!file) {
        file = fopen(path, "w");
        if (!file) {
            failed = true;
            plog("pad tape: can't write %s\n", path);
            return;
        }
        fprintf(file, "%s\nbattle%s\n", HEAD, s_battle.c_str());
        plog("pad tape: recording to %s\n", path);
    }
    for (int pad = 0; pad < PADS; pad++) {
        const PadState& state = g_pads[pad];
        if (!first && same_input(state, last[pad])) continue;
        fprintf(file, "%u %u %d %d %04X %02X %02X %02X %02X\n", s_step, s_frames, pad, state.connected ? 1 : 0,
                state.buttons, state.lx, state.ly, state.rx, state.ry);
        last[pad] = state;
    }
    first = false;
    fflush(file);   // a run that is closed from outside keeps what it had
}
}

// main.cpp: the battle the command line asks for goes into the file's head, so that it is played in the same one
void pad_tape_args(int argc, char** argv) {
    int word = 1;
    while (word < argc && strcmp(argv[word], "--battle-now") != 0) word++;
    // its words are the "key=value" ones that follow it (offline_battle.cpp, quick_battle_args)
    for (word++; word < argc && strchr(argv[word], '=') && argv[word][0] != '-'; word++) {
        s_battle += " ";
        s_battle += argv[word];
    }
}

// online_view.cpp, view_match_step: the match is about to run its next step
void pad_tape_step() {
    s_step++;
    s_frames = 0;
}

// platform_common.cpp, once a frame: this machine's input is in g_pads, an online session has not read it yet.
// Playing comes first, so that a run that plays one file and records another writes what the game was given.
void pad_tape() {
    static const char* const play_path = getenv("TB_PLAY");
    static const char* const record_path = getenv("TB_REC");
    // Before the first step of the rules there is no battle yet: the way to it (the intro, the menus --battle-now
    // goes through) is the port's own to press, and takes another number of frames in another build.
    if (s_step == 0) return;
    if (play_path && *play_path) play(play_path);
    if (record_path && *record_path) record(record_path);
    s_frames++;
}

// snapshot.h: a battle put back to an earlier step is played from that step of the file again. Its
// next turn reads the pads before the file is asked for them once more
void pad_tape_snap(Snap& s) {
    s.section("TAPE");
    s.value(s_step);
    s.value(s_frames);
    s.value(s_next);
    s.value(s_now);
    s.value(s_taken);
    put_pads();
}
