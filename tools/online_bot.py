#!/usr/bin/env python3
"""A player that nobody plays joins your online room, so that you can try an online battle by yourself.

  online_bot.py CODE --game FOLDER/TeamBuddiesEU --disc DISC.cue [--server HOST:PORT] [--lag MS] [--loss PERCENT] [--log FILE]

CODE is the room's. The game has to be a build made with BOT=1 (BOT=1 ./build.sh, BOT=1 ./build_mac.sh) of the very version
you play: the launcher and the game of that same build are the simplest. The bot is that game once more, without a window or
sound, with settings and saves of its own in a temporary folder that goes away with it. In the room it is called BOT. It stays
for all the battles of the room and leaves with it, or with Ctrl+C.
How it plays: runtime/online_bot.cpp.

Its packets go through the match server and not straight to your game, though both run on one machine. --lag sends each of
them so many milliseconds later and --loss drops some, as a bad connection would; yours are left as they are.
Ends with the game's own exit code, 2 when it cannot start.
"""
import argparse, os, subprocess, sys, tempfile

SETTINGS = """disc = {disc}
nickname = BOT
renderer = software
hd_graphics = false
skip_intro = true
check_updates = false
discord = false
log_level = 2
"""


def environment(folder, log, lag, loss):
    """The variables the bot's game runs with: none of the test ones of whoever starts it."""
    e = {name: value for name, value in os.environ.items() if not name.startswith("TB_")}
    run = os.path.join(folder, "run")        # where a game notes that it is open: yours may be open too
    maps = os.path.join(folder, "maps")
    os.makedirs(run)
    os.makedirs(maps)
    e.update({"TB_BOT": "log", "TB_HIDDEN": "1", "TB_NET_RELAY": "1", "TB_NET_LAG": str(lag), "TB_NET_LOSS": str(loss),
              "TB_INI": os.path.join(folder, "teambuddies.ini"), "TB_LOG": log, "TB_CARD_DIR": folder, "TB_MAPS": maps,
              "TB_SHOT_DIR": folder, "XDG_RUNTIME_DIR": run, "SDL_AUDIODRIVER": "dummy", "SDL_VIDEODRIVER": "offscreen"})
    return e


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("code", help="the room's code, as the launcher shows it")
    p.add_argument("--game", required=True, help="the game's program, of a build made with BOT=1")
    p.add_argument("--disc", required=True, help="the disc image")
    p.add_argument("--server", help="the match server, when it is not the usual one")
    p.add_argument("--lag", type=int, default=0, metavar="MS", help="what it sends leaves so much later")
    p.add_argument("--loss", type=int, default=0, metavar="PERCENT", help="how much of what it sends gets lost")
    p.add_argument("--log", metavar="FILE", help="keep the bot's log there")
    o = p.parse_args()
    game, disc = os.path.abspath(o.game), os.path.abspath(o.disc)
    for path in (game, disc):
        if not os.path.isfile(path):
            print("not found: " + path, file=sys.stderr)
            return 2

    with tempfile.TemporaryDirectory(prefix="tb-bot-") as folder:
        with open(os.path.join(folder, "teambuddies.ini"), "w", encoding="utf-8") as ini:
            ini.write(SETTINGS.format(disc=disc))
        log = os.path.abspath(o.log) if o.log else os.path.join(folder, "log.txt")
        command = [game, disc, "--code", o.code.strip().upper(), "--background", "--exit-after-session"]
        if o.server:
            command += ["--server", o.server]
        bot = subprocess.Popen(command, cwd=folder, env=environment(folder, log, o.lag, o.loss),
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        print("BOT is joining room %s. Ctrl+C sends it away." % o.code.strip().upper(), flush=True)
        try:
            return bot.wait()
        except KeyboardInterrupt:
            bot.terminate()
            bot.wait()
            return 0


if __name__ == "__main__":
    sys.exit(main())
