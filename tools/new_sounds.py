#!/usr/bin/env python3
"""Sounds of our own for the battles: gives the ones the game has now as files with a name each, takes the new ones back.

  new_sounds.py give  GAME_DATA FOLDER          every sound of the table as FOLDER/<name>.wav, and the list elenco.csv
  new_sounds.py check FOLDER NEW                what is in NEW, against the list in FOLDER: missing, unknown, out of measure
  new_sounds.py try   GAME_DATA FOLDER NEW OUT  a copy of GAME_DATA in OUT with the new sounds in it, to play with

GAME_DATA is the folder that convert_disc made from the player's disc. What `give` writes is the disc's: it never goes in
the repository. The names are ours: tools/new_sounds.txt says for each which sounds of the game it stands for. The disc has
some of them several times, and all those get the new one.
"""
import csv
import os
import shutil
import struct
import sys
from pathlib import Path

TABLE = Path(__file__).with_name("new_sounds.txt")
LIST = "elenco.csv"
COLUMNS = ["nome", "dove si sente", "durata (s)", "durata massima (s)", "frequenza (Hz)", "canali", "si ripete",
           "la ripetizione parte da (s)", "volume medio (dB)", "copie nel gioco", "posti nel gioco"]
RATE = 44100                  # at which the game mixes, the best for a new sound
HIGHEST_RATE = 48000
README = """COME RIFARE I SUONI

Ogni file ha un nome suo. Rifallo e rimandalo con lo stesso nome: è così che ritrova il suo posto nel gioco.
Se più armi hanno lo stesso suono qui c'è un file solo, e quello nuovo va da solo in tutti i posti.
elenco.csv (si apre con Excel o Numeri) dice dove si sente ogni suono, quanto dura e se si ripete.

DA RISPETTARE
- Il nome del file. Le cartelle possono cambiare, il nome no.
- Formato WAV, 16 o 24 bit, fino a 48000 Hz (meglio 44100). Mono: il gioco sposta il suono a destra e a sinistra da solo.
- La durata massima scritta nell'elenco. Più corto va sempre bene. In battaglia suonano al massimo 24 suoni insieme, e uno
  troppo lungo toglie il posto agli altri.
- Se nell'elenco "si ripete" è sì, la fine deve attaccarsi all'inizio senza scatti: il gioco ripete tutto il file.
  Se vuoi un attacco che si sente una volta sola, metti nel WAV un punto di ripetizione (loop) e il gioco riparte da lì.
- I motori devono avere un'altezza costante: è il gioco che li alza e li abbassa con la velocità.

LIBERO
- Il suono in sé: timbro, stile, strumenti, voce.
- Il volume, ma resta vicino a quello di prima (è nell'elenco), o quel suono copre gli altri.

Puoi mandare i file un po' alla volta. Quelli scritti [solo livelli custom] non si sentono nelle 22 mappe del gioco:
lasciali per ultimi. Gli originali vengono dal disco: tienili per te, nel gioco vanno solo i tuoi.
"""
LONGER, LONGER_SECONDS = 1.5, 0.3   # how much longer than the old one a new one may be: whichever gives more
LOUDER_DB = 6                 # from here on a difference in loudness is told
END_MARGIN = 0.005            # seconds that an editor may add or cut
ONE = 32768


class Problem(Exception):
    """Something the person has to put right, in their words."""


class Sound:
    """The values of a WAV file for one ear, and from which of them it goes on after the last (None: it ends)."""

    def __init__(self, values, rate, repeats_from=None, ears=1):
        self.values, self.rate, self.repeats_from, self.ears = values, rate, repeats_from, ears

    @property
    def seconds(self):
        return len(self.values) / self.rate

    @property
    def decibels(self):
        import math
        power = sum(v * v for v in self.values) / max(len(self.values), 1)
        return 10 * math.log10(power / ONE ** 2) if power else -120.0


# ---------------------------------------------------------------- WAV files

def chunks(data):
    at = 12
    while at + 8 <= len(data):
        size = struct.unpack_from("<I", data, at + 4)[0]
        yield data[at:at + 4], data[at + 8:at + 8 + size]
        at += 8 + size + size % 2


def whole_values(data, bits, kind):
    """The values as 16 bits, whatever an editor saved them as."""
    if kind == 1 and bits == 16:
        return list(struct.unpack(f"<{len(data) // 2}h", data[:len(data) // 2 * 2]))
    if kind == 1 and bits == 24:
        return [int.from_bytes(data[i + 1:i + 3], "little", signed=True) for i in range(0, len(data) - 2, 3)]
    if kind == 1 and bits == 32:
        return [v >> 16 for v in struct.unpack(f"<{len(data) // 4}i", data[:len(data) // 4 * 4])]
    if kind == 3 and bits == 32:
        return [max(-ONE, min(ONE - 1, round(v * ONE))) for v in struct.unpack(f"<{len(data) // 4}f", data[:len(data) // 4 * 4])]
    raise Problem(f"è a {bits} bit in un formato che non leggo: salvalo come WAV PCM a 16 o 24 bit")


def read_wav(path):
    data = path.read_bytes()
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise Problem("non è un file WAV")
    form = values = repeats_from = None
    for name, body in chunks(data):
        if name == b"fmt ":
            kind, ears, rate, _, _, bits = struct.unpack_from("<HHIIHH", body)
            form = (struct.unpack_from("<H", body, 24)[0] if kind == 0xFFFE else kind, ears, rate, bits)
        elif name == b"data" and form:
            values = whole_values(body, form[3], form[0])
        elif name == b"smpl" and len(body) >= 60 and struct.unpack_from("<I", body, 28)[0]:
            repeats_from = struct.unpack_from("<I", body, 44)[0]
    if not values or not form:
        raise Problem("è vuoto")
    ears = form[1]
    if ears > 1:
        values = [sum(values[i:i + ears]) // ears for i in range(0, len(values) - ears + 1, ears)]
    return Sound(values, form[2], repeats_from, ears)


def wav_bytes(sound):
    """As converter/wav.cpp writes it: the game reads no other kind."""
    data = struct.pack(f"<{len(sound.values)}h", *sound.values)
    loop = b""
    if sound.repeats_from is not None:
        loop = b"smpl" + struct.pack("<I9I6I", 60, 0, 0, 10 ** 9 // sound.rate, 60, 0, 0, 0, 1, 0,
                                     0, 0, sound.repeats_from, len(sound.values) - 1, 0, 0)
    body = b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 1, sound.rate, sound.rate * 2, 2, 16) + b"data" + struct.pack("<I", len(data)) + data + loop
    return b"RIFF" + struct.pack("<I", len(body)) + body


# ---------------------------------------------------------------- the table

def read_table():
    """name -> (where it is heard, the sounds of the game it stands for)."""
    table = {}
    taken = {}
    for number, line in enumerate(TABLE.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        name, places, where = (part.strip() for part in line.split("|"))
        places = places.split()
        if name in table:
            raise SystemExit(f"{TABLE.name}:{number}: the name {name} is there twice")
        for place in places:
            if place in taken:
                raise SystemExit(f"{TABLE.name}:{number}: {place} has a name already, {taken[place]}")
            taken[place] = name
        table[name] = (where, places)
    return table


def file_of(place):
    entry, number = place.split("/")
    return f"sounds/{int(entry):04}/{int(number):03}.wav"


# ---------------------------------------------------------------- the three commands

def longest(seconds):
    return max(seconds * LONGER, seconds + LONGER_SECONDS)


def number(value, digits=2):
    return f"{value:.{digits}f}".replace(".", ",")      # as an Italian spreadsheet reads it


def give(game_data, folder):
    rows = []
    for name, (where, places) in read_table().items():
        files = [(game_data / file_of(place)).read_bytes() for place in places]
        sound = read_wav(game_data / file_of(places[0]))
        for place in places[1:]:
            other = read_wav(game_data / file_of(place))
            if other.values != sound.values:
                raise SystemExit(f"{name}: {places[0]} and {place} are not the same sound")
            if (other.rate, other.repeats_from) != (sound.rate, sound.repeats_from):
                print(f"{name}: {place} is played another way than {places[0]}")
        out = folder / f"{name}.wav"
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(files[0])
        repeats = sound.repeats_from is not None
        rows.append([f"{name}.wav", where, number(sound.seconds), number(longest(sound.seconds)), sound.rate, "mono",
                     "sì" if repeats else "no", number(sound.repeats_from / sound.rate, 3) if repeats else "",
                     number(sound.decibels, 1), len(places), " ".join(places)])
    with open(folder / LIST, "w", encoding="utf-8-sig", newline="") as file:
        writer = csv.writer(file, delimiter=";")
        writer.writerow(COLUMNS)
        writer.writerows(rows)
    (folder / "LEGGIMI.txt").write_text(README, encoding="utf-8-sig")
    print(f"{len(rows)} suoni in {folder}, elenco in {LIST}")


def names_in(folder):
    return {path.relative_to(folder).with_suffix("").as_posix(): path
            for path in sorted(folder.rglob("*")) if path.suffix.lower() == ".wav" and not path.name.startswith("._")}


def compare(old, new):
    """What to say about a new sound -> (what has to be put right, what is only worth knowing)."""
    wrong, notes = [], []
    if new.rate > HIGHEST_RATE:
        wrong.append(f"frequenza {new.rate} Hz: al massimo {HIGHEST_RATE}")
    if new.seconds > longest(old.seconds) + END_MARGIN:
        wrong.append(f"dura {new.seconds:.2f} s: al massimo {longest(old.seconds):.2f}")
    if not any(new.values):
        wrong.append("è muto")
    if new.values == old.values:
        notes.append("è ancora quello di prima")
    if new.ears > 1:
        notes.append("è stereo: nel gioco diventa mono")
    if max(map(abs, new.values)) >= ONE - 1:
        notes.append("tocca il volume massimo: può gracchiare")
    louder = new.decibels - old.decibels
    if abs(louder) >= LOUDER_DB:
        notes.append(f"è più {'forte' if louder > 0 else 'debole'} di prima di {abs(louder):.0f} dB")
    if old.repeats_from is not None and new.repeats_from is None:
        notes.append("si ripete tutto, dall'inizio alla fine")
    return wrong, notes


def check(folder, new):
    """-> the new sounds that can be used, by name."""
    table, files, good, wrong_ones = read_table(), names_in(new), {}, 0
    by_last = {}                                     # a file put outside its folder is still known by its own name
    for name in table:
        by_last.setdefault(name.rsplit("/", 1)[-1], []).append(name)
    for found, path in files.items():
        candidates = [found] if found in table else by_last.get(found.rsplit("/", 1)[-1], [])
        if len(candidates) != 1:
            print(f"NOME SCONOSCIUTO  {found}")
            wrong_ones += 1
            continue
        name = candidates[0]
        try:
            if name in good:
                raise Problem("c'è due volte")
            sound = read_wav(path)
            wrong, notes = compare(read_wav(folder / f"{name}.wav"), sound)
        except (Problem, struct.error) as problem:
            wrong, notes = [str(problem) if isinstance(problem, Problem) else "è rovinato"], []
        for text in wrong:
            print(f"DA CORREGGERE     {name}: {text}")
        for text in notes:
            print(f"nota              {name}: {text}")
        if wrong:
            wrong_ones += 1
        else:
            good[name] = sound
    missing = [name for name in table if name not in good]
    print(f"\n{len(good)} suoni a posto, {wrong_ones} da correggere, {len(missing)} mancanti su {len(table)}")
    for name in missing:
        print(f"manca             {name}")
    return good


def fnv(data):
    value = 14695981039346656037
    for byte in data:
        value = (value ^ byte) * 1099511628211 & 0xFFFFFFFFFFFFFFFF
    return value


def try_in_game(game_data, folder, new, out):
    good, table = check(folder, new), read_table()
    if out.exists():
        raise SystemExit(f"{out} is there already")
    shutil.copytree(game_data, out, copy_function=os.link)   # what stays the same takes no room twice
    changed = {}
    for name, sound in good.items():
        old = read_wav(folder / f"{name}.wav")
        if old.repeats_from is None:
            sound.repeats_from = None
        elif sound.repeats_from is None:
            sound.repeats_from = 0
        data = wav_bytes(sound)
        for place in table[name][1]:
            path = out / file_of(place)
            path.unlink()                            # the other folder has the same file: it stays as it is
            path.write_bytes(data)
            changed[file_of(place)] = f"{fnv(data):016x} {len(data)} {file_of(place)}"
    files = out / "files.txt"
    lines = files.read_text(encoding="utf-8").splitlines()
    lines = [changed.get(line.split(" ", 2)[-1], line) for line in lines]
    files.unlink()
    files.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"\n{len(good)} suoni nuovi in {out}, in {len(changed)} posti del gioco")


COMMANDS = {"give": (give, 2), "check": (check, 2), "try": (try_in_game, 4)}


def main(words):
    if not words or words[0] not in COMMANDS or len(words) - 1 != COMMANDS[words[0]][1]:
        raise SystemExit(__doc__)
    COMMANDS[words[0]][0](*map(Path, words[1:]))


if __name__ == "__main__":
    main(sys.argv[1:])
