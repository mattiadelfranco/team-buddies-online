#!/usr/bin/env python3
"""Compares each routine of a battle with what it did in an earlier game, on the same memory: a change's second proof.

  same_routines.py GAME DISC FAMILY[,FAMILY ...] --save FOLDER [--battle "players=1 cpus=3 map=6"] [--steps 600,1500,3000]
                   [--cases 500] [--only ROUTINE[,ROUTINE...]] [--no-drawing]
                   [--env NAME=VALUE ...] [--set KEY=VALUE ...]
  same_routines.py GAME DISC --against FOLDER [--only ROUTINE[,ROUTINE...]]

FAMILY names a list of routines (units, crates ...; game/tests/*_test.cpp). With --save the battle runs unseen; at each of the
steps every routine of the families is called many times, the fields it reads drawn at random, and what it did is kept in the
folder (game/tests/routine_test.cpp). --against calls the same routines of another game on the cases kept there, with the
families, the battle and the steps they were made with. What must be the same: the memory, the scratchpad, the registers a
caller counts on and the answer. tools/same_run.py is the first proof, a whole battle.
--no-drawing leaves out what only the game's drawing uses, as in tools/same_run.py: the port does not draw what it draws
by itself already, the words of a battle's end for one.
--set adds lines to the run's teambuddies.ini.
The folder holds memory of the game: it stays on the PC that made it, never in the repository or in a folder that is shared.
Prints a line for each routine at each step. "changed memory" and "answers" tell whether the cases tried anything: a
routine whose every case did nothing is not proved by them.
Ends with 0 when all are the same, 1 when one is not, 2 when the run failed.
"""
import argparse, json, os, shutil, sys, tempfile

import same_run

VBLANKS_BEFORE_BATTLE = 3000  # more than any battle takes to begin
VBLANKS_IN_A_STEP = 4         # more than the two of a step at full speed
KEPT = ("families", "battle", "steps", "cases", "no_drawing", "env", "set")  # what a folder of cases was made with


def read_report(text):
    """(routines kept or compared, those that differ), or None when the run did not reach its end."""
    lines = text.splitlines()
    if not lines or lines[-1] != "END":
        return None
    results = [line for line in lines if line.startswith(("KEPT ", "SAME ", "DIFFERENT "))]
    return len(results), sum(line.startswith("DIFFERENT ") for line in results)


def main(argv):
    p = argparse.ArgumentParser(description="Compares each routine of a battle with what it did in an earlier game.")
    p.add_argument("game")
    p.add_argument("disc")
    p.add_argument("families", nargs="?")
    p.add_argument("--battle", default="players=1 cpus=3 map=6")
    p.add_argument("--steps", default="600,1500,3000")
    p.add_argument("--cases", type=int, default=500)
    p.add_argument("--only")
    p.add_argument("--no-drawing", action="store_true")
    p.add_argument("--env", action="append", default=[])
    p.add_argument("--set", action="append", default=[])
    p.add_argument("--save")
    p.add_argument("--against")
    o = p.parse_args(argv)
    if bool(o.save) == bool(o.against) or bool(o.families) != bool(o.save):
        p.error("name the families whose cases to --save, or a folder of cases to run --against")
    made_with = os.path.join(os.path.abspath(o.save or o.against or ""), "made_with.json")
    if o.against:
        with open(made_with) as f:
            vars(o).update(json.load(f))
    folder = tempfile.mkdtemp(prefix="same_routines_")
    report = os.path.join(folder, "report.txt")
    env = ["TB_ROUTINE_TEST=" + o.families, "TB_ROUTINE_STEPS=" + o.steps, "TB_ROUTINE_CASES=%d" % o.cases,
           "TB_ROUTINE_REPORT=" + report] + o.env
    if o.only:
        env.append("TB_ROUTINE_ONLY=" + o.only)
    if o.save:
        os.makedirs(o.save, exist_ok=True)
        with open(made_with, "w") as f:
            json.dump({name: getattr(o, name) for name in KEPT}, f, indent=1)
        env.append("TB_ROUTINE_SAVE=" + os.path.abspath(o.save))
    if o.against:
        env.append("TB_ROUTINE_AGAINST=" + os.path.abspath(o.against))
    skip = same_run.SKIP + (same_run.DRAWING if o.no_drawing else [])
    failed = True                                   # then the folder stays, with the game's log and the routines compared so far
    try:
        last = max(int(s) for s in o.steps.split(","))
        same_run.run(o.game, o.disc, folder, o.battle, VBLANKS_BEFORE_BATTLE + VBLANKS_IN_A_STEP * last, o.set, env, skip)
        if not os.path.exists(report):
            raise RuntimeError("the battle never reached the first step")
        with open(report) as f:
            text = f.read()
        print(text, end="")
        result = read_report(text)
        if result is None:
            raise RuntimeError("the battle ended before the last step")
        compared, different = result
        if not compared:
            raise RuntimeError("no routine of that name: is the family's right?")
        print("%d routines kept" % compared if o.save else "%d comparisons, %d different" % (compared, different))
        failed = False
        return 1 if different else 0
    except (RuntimeError, ValueError, OSError) as e:
        print("same_routines: %s (what there is of it: %s)" % (e, folder), file=sys.stderr)
        return 2
    finally:
        if not failed:
            shutil.rmtree(folder, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
