#!/usr/bin/env python3
"""Tells whether two builds of the game play the same battle: the rewrite's proof that a change kept the rules as they were.

  same_run.py GAME_A GAME_B DISC [--battle "players=1 cpus=3 map=6"] [--frames 7000]
              [--set-a KEY=VALUE ...] [--set-b KEY=VALUE ...] [--env-a NAME=VALUE ...] [--env-b NAME=VALUE ...]
              [--no-drawing] [--skip FROM-TO ...] [--lasting 50] [--keep FOLDER] [--tape FILE | --monkey SEED]
              [--snapshot STEP,STEPS | --snapshot-file STEP,AT | --rollback STEPS]

GAME_A and GAME_B are two game programs (the same one twice with --set-b is fine), DISC the disc image. Each runs the
battle unseen, with no one at the pads, and writes a fingerprint of every 64 KB of its RAM at every step of the rules
(game/tests/bench.cpp, TB_BENCH). The two are compared step by step: a vblank comes at another moment of the game's work as
soon as a build runs another number of instructions, a step does not.
--set-a and --set-b add lines to that side's teambuddies.ini, --env-a and --env-b variables to its environment.
--tape plays in both a battle someone played: the pads the game kept in that file when it ran with TB_REC=FILE
(game/tests/pad_tape.cpp), in the battle the file names unless --battle says another. --monkey puts player 1's pad in
random hands instead, the same hands for the same SEED, so that what only a player's Buddy does is run as well.
--snapshot tries the snapshot of a battle (game/online/snapshot.h): side b takes one at STEP and puts it back STEPS later,
so that it plays those steps a second time; they are compared with side a's, which played them once.
--snapshot-file tries it between two runs: side a writes its snapshot of STEP to a file and plays on, side b, another
run of the same battle, puts that file back at its own step AT; b's steps from there are compared with a's from STEP.
--rollback tries what an online battle does when the others' pads come late (game/online/battle_replay.h): before every step,
side b goes back STEPS steps (16 at most) and plays their rules again unseen; side a never does.
A few places hold when something happened, not what the rules worked out (the libraries' counters and drawing lists in
the main program, a few words of SYS, what old calls left under the stack pointer): they are left out, and --skip leaves out more (hex addresses, the end excluded).
--no-drawing leaves out what only the game's drawing uses. The port's own code (game/recompiled/ours.cpp) does not draw what the
port draws by itself, the panels over the scene and the big words, so against a build where the game drew them the
lists of what to draw differ and the rules must not.
A difference gone again within --lasting steps is counted and not held against the build (a picture that moves with the
vblank count); one that stays is. Then both battles run once more to that step and the addresses that differ are
printed.
Ends with 0 when the battles are the same, 1 when they are not, 2 when a run failed or the game refused to begin the
battle or began it on another map (its log says "not started" or "no custom level"). The folder of the runs is kept
with --keep, in a temporary place otherwise.
"""
import argparse, filecmp, os, random, shutil, struct, subprocess, sys, tempfile

MAGIC = b"TBBENCH1"
# SCES-02986. The main program (libraries: vblank and line counters, the CD's and the sound's state, the lists of what
# to draw) and a few words of SYS: all that differed, over 3000 steps of a battle, between a console's CPU at half, at its
# own and at twice its speed, while every other byte of the 16 MB stayed the same. 80049190 is how many vblanks the picture
# before took, which only four views on a map of 120 x 120 showed.
# 80000000-80000A00, 80001F34 and 8004CCD8-8004CF98 are what the console's start and its driver of the pads left, up to version 153
# of the online protocol: the names PLAYER 1 to 4 and the buttons of a layout of one's own too, and 8004D944, a word of the battle's
# setup, none of which anyone reads any more. Among them are the pads' rows, which said on a battle's first step only that the
# sticks are at rest: what the players hold is compared by what the battle does with it.
# 8000001C is what the game writes, without a place for it, when an effect is shown while the list of the effects is full: nothing
# reads it, and the port's own code (game/battle/effects/effects_kinds.cpp) does not write it.
# The seed of the random numbers lies among the libraries' words and is the rules': it is compared.
# 80043D04 is where a routine of SYS keeps a stack pointer: a routine of ours has no frame on the game's stack, so the
# ones it calls stand higher on it than under the game's own.
# 8000D000-80010000 is the stack of the interrupts (game/battle/memory/machine_memory.cpp): what they left there, no one reads.
# 800BD8D4 is the vblank at which the music of a battle began again.
# 80F75200 is BATTLE_LIST (game/recompiled/rec.h), what the game's routines of a battle's types use when their stack is too short for
# a list of kinds: no one reads it afterwards, and the port's own code (game/battle/models/types_needed.cpp) does not need it.
RANDOM_SEED = 0x80013EE0
SKIP = [(0x8000D000, RANDOM_SEED), (RANDOM_SEED + 4, 0x80038F80), (0x80043D04, 0x80043D08), (0x80043D0C, 0x80043D10),
        (0x80048A4C, 0x80048A54), (0x80048A80, 0x80048A84), (0x80049050, 0x80049084), (0x80049190, 0x80049194),
        (0x8004D950, 0x8004D954), (0x800BD8D4, 0x800BD8D8), (0x80F75200, 0x80F75400),
        (0x80000000, 0x80000A00), (0x80001F34, 0x80001F40), (0x8004CCD8, 0x8004CD2C), (0x8004CE44, 0x8004CED8),
        (0x8004CEFC, 0x8004CF00), (0x8004CF24, 0x8004CF44), (0x8004CF64, 0x8004CF98),
        (0x8004D944, 0x8004D946)]
# --no-drawing: the lists of what to draw and the packets in them (the second place is theirs with the extended limits),
# where the next packet goes, and in the record of each view the game's own panels, but for the three values the port keeps
# there (view::shown_unit, shown_goal and shown_sensor, game/battle/memory/game_records.h): the game's four views, and the
# six of a battle of more teams, elsewhere (game/battle/teams/teams.h, view_at)
VIEWS, VIEWS_OF_SIX, VIEW_SIZE = 0x800BCC58, 0x8000A400, 316
PANELS = [(28, 92), (96, 170), (176, 304)]
DRAWING = [(0x80049050, 0x80049200), (0x8004D900, 0x8004FA00), (0x800514B4, 0x800514BC), (0x80051940, 0x80051960),
           (0x8011A7E4, 0x80161964), (0x8021A7E4, 0x80261964)]
for first, count in ((VIEWS, 4), (VIEWS_OF_SIX, 6)):
    DRAWING += [(view + begin, view + end) for view in range(first, first + count * VIEW_SIZE, VIEW_SIZE) for begin, end in PANELS]
DEAD_STACK = 0x10000  # game/tests/bench.cpp: so much under the stack pointer is no one's
INI = ["resolution_scale = 1", "anti_aliasing = off", "aspect = 4:3",
       "renderer = software", "hd_graphics = false",  # read by older builds; newer ones take TB_RENDERER (run)
       "language = english", "window_width = 640", "window_height = 480", "frame_rate = original"]


BATTLE = "players=1 cpus=3 map=6"
# the pad's buttons as game/console/psx.h has them; START and SELECT are left to no one: a pause is not a battle
PAD_UP, PAD_RIGHT, PAD_DOWN, PAD_LEFT = 0x0010, 0x0020, 0x0040, 0x0080
ACTIONS = [0x4000, 0x8000, 0x2000, 0x1000, 0x0400, 0x0800, 0x0100, 0x0200]  # cross square circle triangle L1 R1 L2 R2


def monkey_tape(seed, steps):
    """A file of pads (game/tests/pad_tape.cpp) with player 1 in random hands for so many steps of the rules."""
    r = random.Random(seed)
    lines, step = ["TBPADS1", "1 1 0 1 0000 80 80 80 80"], 40
    while step < steps:
        buttons = sum(b for b in ACTIONS if r.random() < 0.15)
        buttons |= r.choice([0, 0, 0, PAD_UP, PAD_DOWN]) | r.choice([0, 0, 0, PAD_LEFT, PAD_RIGHT])
        lx, ly = (r.choice([0x00, 0x80, 0x80, 0xFF]) for _ in range(2))
        # a frame after the step, not on it: in a heavy scene a change written on the step's own frame reaches one
        # build a frame before the other, and the two battles part for no fault of the code compared
        lines.append("%d 1 0 1 %04X %02X %02X 80 80" % (step, buttons, lx, ly))
        step += r.randint(1, 30)
    return "\n".join(lines) + "\n"


def tape_battle(path):
    """The battle a file of pads was recorded in (the words --battle-now had), or None when it does not say."""
    with open(path) as f:
        for line in f:
            if line.startswith("battle"):
                return " ".join(line.split()[1:]) or None
    return None


def replayed(a, b, step, steps):
    """The steps to compare when side b took a snapshot at `step` and put it back `steps` later: (a's, b's, where each
    begins in its own run). After the snapshot is back, b's records are the battle from `step` on a second time."""
    back = step + steps
    if len(b) <= back or len(a) <= step:
        raise RuntimeError("the battle ended before the snapshot was put back (%d and %d steps)" % (len(a), len(b)))
    return a[step:], b[back:], step, back


def carried_on(a, b, step, at):
    """The steps to compare when side a wrote a snapshot at `step` and side b put it back at its own step `at`: (a's,
    b's, where each begins in its own run). From `at` on, b's records are a's battle going on from `step`."""
    if len(a) <= step or len(b) <= at:
        raise RuntimeError("the battle ended before the snapshot (%d and %d steps)" % (len(a), len(b)))
    return a[step:], b[at:], step, at


def read_bench(path):
    """A run's steps: (block size, [(step, vblank, (a fingerprint per block), stack pointer)])."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != MAGIC:
        raise ValueError("%s: not a file of fingerprints" % path)
    block, blocks = struct.unpack_from("<II", data, 8)
    size, steps = 16 + 8 * blocks, []
    for at in range(16, len(data) - size + 1, size):
        step, vblank, sp = struct.unpack_from("<III", data, at)
        steps.append((step, vblank, struct.unpack_from("<%dQ" % blocks, data, at + 16), sp))
    return block, steps


def compare(a, b, lasting):
    """Where two runs differ: (steps in both, first step of a difference that stays or None, its blocks, passing ones).

    A block that differs at a step and is the same again within `lasting` steps is a passing difference; one that still
    differs then, or at the last step both runs have, stays."""
    n = min(len(a), len(b))
    passing, since = 0, {}  # since: block -> the step it began to differ at
    for k in range(n):
        pa, pb = a[k][2], b[k][2]
        if pa == pb:
            passing += len(since)
            since = {}
            continue
        now = {i for i in range(len(pa)) if pa[i] != pb[i]}
        for i in [i for i in since if i not in now]:
            del since[i]
            passing += 1
        for i in now:
            since.setdefault(i, k)
        old = [i for i in since if k - since[i] >= lasting]
        if old:
            first = min(since[i] for i in old)
            return n, first, sorted(i for i in since if since[i] <= first + lasting), passing
    if since:
        first = min(since.values())
        return n, first, sorted(since), passing
    return n, None, [], passing


def ranges(a, b, skip, gap=16):
    """The address ranges where two RAM dumps differ, the skipped places left out, close ones joined."""
    out = []
    for at in range(0, min(len(a), len(b)), 4):
        if a[at:at + 4] == b[at:at + 4]:
            continue
        addr = 0x80000000 + at
        if any(lo <= addr < hi for lo, hi in skip):
            continue
        if out and addr - out[-1][1] <= gap:
            out[-1][1] = addr + 4
        else:
            out.append([addr, addr + 4])
    return [(lo, hi) for lo, hi in out]


def parse_skip(words):
    out = []
    for w in words:
        lo, hi = w.split("-")
        out.append((int(lo, 16), int(hi, 16)))
    return out


def not_started(log):
    """The line of a run's log that says the game refused to begin the battle (a weapon set with the HD graphics off, for
    one), or that it did not find the custom level asked for and took its first map, or None. Such a run
    still ends well and leaves its steps behind, the same on both sides."""
    try:
        with open(log, errors="replace") as f:
            for line in f:
                if line.rstrip().endswith(": not started") or ": no custom level " in line:
                    return line.strip()
    except OSError:
        pass
    return None


def run(game, disc, folder, battle, frames, ini, env, skip, dump=None):
    """One unseen battle; the path of its file of fingerprints."""
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "teambuddies.ini"), "w") as f:
        f.write("\n".join(INI + ini) + "\n")
    e = dict(os.environ)
    if sys.platform.startswith("linux"):
        e.setdefault("SDL_VIDEODRIVER", "offscreen")
        e.setdefault("SDL_AUDIODRIVER", "dummy")
    bench = os.path.join(folder, "bench.bin")
    e.setdefault("TB_RENDERER", "software")
    e.update({"TB_HIDDEN": "1", "TB_TURBO": "1", "TB_FRAMES": str(frames), "TB_BENCH": bench,
              "TB_BENCH_SKIP": ",".join("%08X-%08X" % s for s in skip),
              "TB_INI": os.path.join(folder, "teambuddies.ini"), "TB_CARD_DIR": folder,
              "TB_LOG": os.path.join(folder, "log.txt"), "TB_SHOT_DIR": folder})
    if dump is not None:
        e["TB_BENCH_DUMP"] = str(dump)
    for pair in env:
        name, _, value = pair.partition("=")
        e[name] = value
    with open(os.path.join(folder, "out.txt"), "w") as out:
        code = subprocess.call([os.path.abspath(game), os.path.abspath(disc), "--battle-now"] + battle.split(),
                               cwd=folder, env=e, stdout=out, stderr=subprocess.STDOUT)
    if code != 0 or not os.path.exists(bench):
        raise RuntimeError("%s ended with %d: see %s" % (game, code, folder))
    refusal = not_started(os.path.join(folder, "log.txt"))
    if refusal:
        raise RuntimeError("the battle did not begin, so there is nothing to compare: %s" % refusal)
    return bench


def main(argv):
    p = argparse.ArgumentParser(description="Tells whether two builds of the game play the same battle.")
    p.add_argument("game_a")
    p.add_argument("game_b")
    p.add_argument("disc")
    p.add_argument("--battle")
    p.add_argument("--frames", type=int, default=7000)
    p.add_argument("--set-a", action="append", default=[])
    p.add_argument("--set-b", action="append", default=[])
    p.add_argument("--env-a", action="append", default=[])
    p.add_argument("--env-b", action="append", default=[])
    p.add_argument("--no-drawing", action="store_true")
    p.add_argument("--skip", action="append", default=[])
    p.add_argument("--lasting", type=int, default=50)
    p.add_argument("--keep")
    tape = p.add_mutually_exclusive_group()
    tape.add_argument("--tape")
    tape.add_argument("--monkey", type=int)
    snap = p.add_mutually_exclusive_group()
    snap.add_argument("--snapshot")
    snap.add_argument("--snapshot-file")
    snap.add_argument("--rollback", type=int, choices=range(1, 9))
    o = p.parse_args(argv)
    skip = SKIP + (DRAWING if o.no_drawing else []) + parse_skip(o.skip)
    sides = [(o.game_a, [s.replace("=", " = ", 1) for s in o.set_a], o.env_a),
             (o.game_b, [s.replace("=", " = ", 1) for s in o.set_b], o.env_b)]
    one_way = not (o.snapshot or o.snapshot_file or o.rollback)      # with these side b plays another way
    if one_way and sides[0][1:] == sides[1][1:] and filecmp.cmp(o.game_a, o.game_b, shallow=False):
        p.error("the two games are one and the same, and so are their settings: nothing to compare. Was the second one compiled again?")
    folder = os.path.abspath(o.keep) if o.keep else tempfile.mkdtemp(prefix="same_run_")  # each game runs in its own
    try:
        play = os.path.abspath(o.tape) if o.tape else None
        if o.monkey is not None:
            os.makedirs(folder, exist_ok=True)
            play = os.path.join(folder, "monkey.txt")
            with open(play, "w") as f:
                f.write(monkey_tape(o.monkey, o.frames // 2))
        o.battle = o.battle or (tape_battle(play) if o.tape else None) or BATTLE
        if play:
            sides = [(game, ini, ["TB_PLAY=" + play] + env) for game, ini, env in sides]
        snapshot = [int(n) for n in o.snapshot.split(",")] if o.snapshot else None
        if snapshot:
            sides[1] = (sides[1][0], sides[1][1], ["TB_SNAP_TEST=%d,%d" % tuple(snapshot)] + sides[1][2])
        if o.rollback:
            sides[1] = (sides[1][0], sides[1][1], ["TB_ROLLBACK_TEST=%d" % o.rollback] + sides[1][2])
        in_file = [int(n) for n in o.snapshot_file.split(",")] if o.snapshot_file else None
        if in_file:
            os.makedirs(folder, exist_ok=True)
            file = os.path.join(folder, "snapshot.bin")
            sides[0] = (sides[0][0], sides[0][1], ["TB_SNAP_SAVE=%d,%s" % (in_file[0], file)] + sides[0][2])
            sides[1] = (sides[1][0], sides[1][1], ["TB_SNAP_LOAD=%d,%s" % (in_file[1], file)] + sides[1][2])
        runs = []
        for name, (game, ini, env) in zip("ab", sides):
            runs.append(read_bench(run(game, o.disc, os.path.join(folder, name), o.battle, o.frames, ini, env, skip)))
        (block, a), (_, b) = runs
        from_a = from_b = 0   # where the compared steps begin in each run
        if snapshot:
            a, b, from_a, from_b = replayed(a, b, *snapshot)
        if in_file:
            a, b, from_a, from_b = carried_on(a, b, *in_file)
        if not a or not b:
            raise RuntimeError("no step of a battle in %d frames" % o.frames)
        n, first, blocks, passing = compare(a, b, o.lasting)
        print("steps: %d and %d, %d compared; first step at vblank %d and %d" % (len(a), len(b), n, a[0][1], b[0][1]))
        if passing:
            print("differences that went away again: %d" % passing)
        if first is None:
            print("SAME: every step left the same memory")
            return 0
        print("DIFFERENT from step %d (vblank %d and %d), in %d blocks of %d KB: %s" % (
            first, a[first][1], b[first][1], len(blocks), block // 1024,
            " ".join("%08X" % (0x80000000 + i * block) for i in blocks[:16])))
        dumps = []
        # a battle put back counts its vblanks twice, one that goes on from another's is at a vblank of its own
        frames = o.frames if snapshot or in_file else a[first][1] + 400
        for name, start, (game, ini, env) in zip("ab", (from_a, from_b), sides):
            sub = os.path.join(folder, name + "_dump")
            run(game, o.disc, sub, o.battle, frames, ini, env, skip, dump=start + first)
            with open(os.path.join(sub, "step.bin"), "rb") as f:
                dumps.append(f.read())
        dead = [(sp - DEAD_STACK, sp) for sp in (a[first][3], b[first][3])]  # as game/tests/bench.cpp leaves it out
        found = ranges(dumps[0], dumps[1], skip + dead)
        for lo, hi in found[:40]:
            print("  %08X-%08X  %d bytes" % (lo, hi, hi - lo))
        if len(found) > 40:
            print("  and %d more ranges" % (len(found) - 40))
        return 1
    except (RuntimeError, ValueError, OSError) as e:
        print("same_run: %s" % e, file=sys.stderr)
        return 2
    finally:
        if not o.keep:
            shutil.rmtree(folder, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
