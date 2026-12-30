#!/usr/bin/env python3
"""A player that nobody plays joins your online room, so that you can try an online battle by yourself.

  online_bot.py CODE --game FOLDER/TeamBuddiesEU --disc DISC.cue [--server HOST:PORT] [--lag MS] [--loss PERCENT] [--log FILE]

CODE is the room's. The game has to be a build made with BOT=1 (BOT=1 ./build.sh, BOT=1 ./build_mac.sh) of the very version
you play: the launcher and the game of that same build are the simplest. The bot is that game once more, without a window or
sound, with settings and saves of its own in a temporary folder that goes away with it. In the room it is called BOT. It stays
for all the battles of the room and leaves with it, or with Ctrl+C.
A room lets in only its own version, so the bot says the one the launcher does, CHANGELOG.md's newest; --version for another.
How it plays: game/online/online_bot.cpp.

Its packets go through the match server and not straight to your game, though both run on one machine. --lag sends each of
them so many milliseconds later and --loss drops some, as a bad connection would; yours are left as they are.
Ends with the game's own exit code, 1 when the room does not let it in (it says why), 2 when it cannot start.
"""
import argparse, os, re, signal, socket, subprocess, sys, tempfile, time

SETTINGS = """disc = {disc}
nickname = BOT
renderer = software
hd_graphics = false
skip_intro = true
check_updates = false
discord_presence = false
log_level = 2
"""


def newest_version():
    """The version the launcher of these sources gives its game: the first one CHANGELOG.md names."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "CHANGELOG.md")
    with open(path, encoding="utf-8") as f:
        return re.search(r"^## (\d\S*)", f.read(), re.M).group(1)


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


def why_not_in(line):
    """What the game says of its room, a line for the launcher (game/app/launcher_link.cpp): why it could not get in, or ""."""
    return line.split(" error=", 1)[1].strip() if line.startswith("TBROOM") and " error=" in line else ""


def stay(bot, news):
    """Waits until the bot's game ends. A game that is not let in would show why and wait for its player: here it ends."""
    ASKS_AGAIN_FOR = 5                       # seconds: what is wrong for longer than that stays wrong
    wrong_since = None
    while bot.poll() is None:
        try:
            line = news.recv(65536).decode("utf-8", "replace")
        except socket.timeout:
            continue
        if not line.startswith("TBROOM"):
            continue
        why = why_not_in(line)
        if not why:
            wrong_since = None
        elif wrong_since is None:
            wrong_since = time.monotonic()
        elif time.monotonic() - wrong_since > ASKS_AGAIN_FOR:
            print("BOT could not join: " + why, file=sys.stderr)
            return 1
    return bot.returncode


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("code", help="the room's code, as the launcher shows it")
    p.add_argument("--game", required=True, help="the game's program, of a build made with BOT=1")
    p.add_argument("--disc", required=True, help="the disc image")
    p.add_argument("--server", help="the match server, when it is not the usual one")
    p.add_argument("--version", default=newest_version(), help="the version of the room (default: %(default)s)")
    p.add_argument("--lag", type=int, default=0, metavar="MS", help="what it sends leaves so much later")
    p.add_argument("--loss", type=int, default=0, metavar="PERCENT", help="how much of what it sends gets lost")
    p.add_argument("--log", metavar="FILE", help="keep the bot's log there")
    o = p.parse_args()
    for name in ("SIGHUP", "SIGTERM"):       # its terminal window is closed, or it is told to end: the same as Ctrl+C
        if hasattr(signal, name):
            signal.signal(getattr(signal, name), signal.default_int_handler)
    game, disc = os.path.abspath(o.game), os.path.abspath(o.disc)
    for path in (game, disc):
        if not os.path.isfile(path):
            print("not found: " + path, file=sys.stderr)
            return 2

    with tempfile.TemporaryDirectory(prefix="tb-bot-") as folder:
        with open(os.path.join(folder, "teambuddies.ini"), "w", encoding="utf-8") as ini:
            ini.write(SETTINGS.format(disc=disc))
        log = os.path.abspath(o.log) if o.log else os.path.join(folder, "log.txt")
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as news:
            news.bind(("127.0.0.1", 0))
            news.settimeout(0.5)
            command = [game, disc, "--code", o.code.strip().upper(), "--version", o.version, "--background", "--exit-after-session",
                       "--control", str(news.getsockname()[1])]
            if o.server:
                command += ["--server", o.server]
            bot = subprocess.Popen(command, cwd=folder, env=environment(folder, log, o.lag, o.loss),
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            print("BOT is joining room %s. Ctrl+C sends it away." % o.code.strip().upper(), flush=True)
            try:
                return stay(bot, news)
            except KeyboardInterrupt:
                return 0
            finally:
                if bot.poll() is None:
                    bot.terminate()
                bot.wait()


if __name__ == "__main__":
    sys.exit(main())
