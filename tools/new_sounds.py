#!/usr/bin/env python3
"""Sounds of our own for the battles: gives the ones the game has now as files with a name each, takes the new ones back.

  new_sounds.py give  GAME_DATA FOLDER KIND     every sound of a kind as FOLDER/<name>.wav, and the list elenco.csv
                                                (effetti: the effects; voci: what the Buddies say; musiche: the music)
  new_sounds.py check FOLDER NEW                what is in NEW, against the list in FOLDER: missing, unknown, out of measure
  new_sounds.py try   GAME_DATA FOLDER NEW OUT  a copy of GAME_DATA in OUT with the new sounds in it, to play with

  new_sounds.py put   NEW                       the new effects in sounds/, as the game reads them (after a check): from then on it has those

GAME_DATA is the folder that convert_disc made from the player's disc. What `give` writes is the disc's: it never goes in
the repository. The names are ours: those of the effects are in sounds/effects.txt, those of voices and music are made here
of who is heard, when and in which language. The game has some sounds several times: they have one name, and the new sound
goes in all those places.
"""
import csv
import math
import os
import shutil
import struct
import sys
from array import array
from pathlib import Path

TABLE = Path(__file__).resolve().parents[1] / "sounds/effects.txt"
LIST = "elenco.csv"
COLUMNS = ["nome", "dove si sente", "durata (s)", "durata massima (s)", "frequenza (Hz)", "canali", "si ripete",
           "la ripetizione parte da (s)", "volume medio (dB)", "copie nel gioco", "posti nel gioco"]
RATE = 44100                  # at which the game mixes, the best for a new sound
HIGHEST_RATE = 48000
README = """COME RIFARE {what}

Ogni file ha un nome suo. Rifallo e rimandalo con lo stesso nome: è così che ritrova il suo posto nel gioco.
Se il gioco ha lo stesso suono in più posti qui c'è un file solo, e quello nuovo va da solo in tutti.
elenco.csv (si apre con Excel o Numeri) dice dove si sente ognuno, quanto dura e se si ripete.

DA RISPETTARE
- Il nome del file. Le cartelle possono cambiare, il nome no.
- Formato WAV, 16 o 24 bit, fino a 48000 Hz (meglio 44100).
{rules}
LIBERO
- Il suono in sé: timbro, stile, strumenti, voce.
- Il volume, ma resta vicino a quello di prima (è nell'elenco), o quel suono copre gli altri.

Puoi mandare i file un po' alla volta. Quelli scritti [solo livelli custom] non si sentono nelle 22 mappe del gioco:
lasciali per ultimi. Gli originali vengono dal disco: tienili per te, nel gioco vanno solo i tuoi.
"""
RULE_OF_LENGTH = """- La durata massima scritta nell'elenco. Più corto va sempre bene. In battaglia suonano al massimo 24 suoni insieme, e uno
  troppo lungo toglie il posto agli altri.
- Mono: il gioco sposta il suono a destra e a sinistra da solo.
"""
RULES = {
    "effetti": ("GLI EFFETTI", RULE_OF_LENGTH + """- Se nell'elenco "si ripete" è sì, la fine deve attaccarsi all'inizio senza scatti: il gioco ripete tutto il file.
  Se vuoi un attacco che si sente una volta sola, metti nel WAV un punto di ripetizione (loop) e il gioco riparte da lì.
- I motori devono avere un'altezza costante: è il gioco che li alza e li abbassa con la velocità.
"""),
    "voci": ("LE VOCI", RULE_OF_LENGTH + """- Quante frasi ci sono per ogni situazione: il gioco ne sceglie una a caso, quindi devono andare bene tutte.
"""),
    "musiche": ("LE MUSICHE", """- Stereo o mono, come vuoi.
- Le canzoni delle battaglie possono durare quanto vuoi: alla fine ci sono 6 secondi di silenzio e ricominciano.
- I pezzi e i canti hanno la durata massima scritta nell'elenco. Quelli di fine battaglia il gioco li ferma dopo circa 4 o 5 secondi;
  pezzo-ultimi-secondi invece si sente prima della fine, e non viene fermato così presto.
"""),
}
LONGER, LONGER_SECONDS = 1.5, 0.3   # how much longer than the old one a new one may be: whichever gives more
LOUDER_DB = 6                 # from here on a difference in loudness is told
END_MARGIN = 0.005            # seconds that an editor may add or cut
ONE = 32768


class Problem(Exception):
    """Something the person has to put right, in their words."""


class Sound:
    """The values of a WAV file, those of its ears in turn, and from which of them it goes on after the last (None: it ends)."""

    def __init__(self, values, rate, repeats_from=None, ears=1):
        self.values, self.rate, self.repeats_from, self.ears = array("h", values), rate, repeats_from, ears

    def for_one_ear(self):
        if self.ears == 1:
            return self
        values = [sum(self.values[i:i + self.ears]) // self.ears for i in range(0, len(self.values), self.ears)]
        return Sound(values, self.rate, self.repeats_from)

    @property
    def seconds(self):
        return len(self.values) / self.ears / self.rate

    @property
    def decibels(self):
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
        return struct.unpack(f"<{len(data) // 2}h", data[:len(data) // 2 * 2])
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
    return Sound(values[:len(values) // ears * ears], form[2], repeats_from, ears)


def wav_bytes(sound):
    """As converter/wav.cpp writes it: the game reads no other kind."""
    data = struct.pack(f"<{len(sound.values)}h", *sound.values)
    loop = b""
    if sound.repeats_from is not None:
        loop = b"smpl" + struct.pack("<I9I6I", 60, 0, 0, 10 ** 9 // sound.rate, 60, 0, 0, 0, 1, 0,
                                     0, 0, sound.repeats_from, len(sound.values) - 1, 0, 0)
    body = b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, sound.ears, sound.rate, sound.rate * 2 * sound.ears, 2 * sound.ears, 16) + b"data" + struct.pack("<I", len(data)) + data + loop
    return b"RIFF" + struct.pack("<I", len(body)) + body


# ---------------------------------------------------------------- the names, each with where it is heard and its places in the game

def effects(_):
    for line in TABLE.read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            name, places, where = (part.strip() for part in line.split("|")[:3])
            yield name, where, places.split()


def effects_that_repeat():
    return {line.split("|")[0].strip() for line in TABLE.read_text(encoding="utf-8").splitlines() if line.endswith("| si ripete")}


class Language:
    def __init__(self, name, short, list_file, first_file, songs):
        self.name, self.short, self.list_file, self.first_file, self.songs = name, short, list_file, first_file, songs


LANGUAGES = [Language("inglese", "en", 19, 23, "MPW"), Language("italiano", "it", 20, 136, "MPW_L1"), Language("spagnolo", "es", 21, 282, "MPW_L2")]
PEOPLES = ["marrone", "arancione", "rosso", "viola", "blu", "verde", "giallo", "rosa"]   # by their colour, in the game's order
ONLY_CUSTOM = " [solo livelli custom]"

# What a Buddy says a voice for (game/battle/buddies/unit_voice.cpp, and who calls it)
SITUATIONS = {
    0: ("vanto", "si vanta di un avversario eliminato"),
    1: ("provocazione-a", "provoca gli avversari, primo tipo"), 2: ("provocazione-b", "provoca gli avversari, secondo tipo"),
    3: ("provocazione-c", "provoca gli avversari, terzo tipo"), 4: ("provocazione-d", "provoca gli avversari, quarto tipo"),
    **{6 + i: (f"contro-{colour}", f"provoca la squadra di colore {colour}") for i, colour in enumerate(PEOPLES)},
    14: ("elimina-col-fuoco", "ha eliminato qualcuno con il fuoco"), 15: ("elimina-con-bomba", "ha eliminato qualcuno con una bomba a tempo o una granata"),
    16: ("elimina-col-ghiaccio", "ha eliminato qualcuno con il ghiaccio"), 17: ("elimina-con-missile", "ha eliminato qualcuno con un'arma che insegue"),
    18: ("elimina-con-colpo", "ha eliminato qualcuno con un colpo piccolo"), 19: ("elimina-con-esplosione", "ha eliminato qualcuno con una grande esplosione"),
    33: ("arma-costruita", "la squadra ha costruito un'arma"), 34: ("cassa-nera", "apre una cassa nera"),
    35: ("veicolo-costruito", "la squadra ha costruito un veicolo"), 36: ("buddy-costruito", "la squadra ha costruito un Buddy"),
    38: ("ritirata", "un ordine: si torna alla base a difendere"), 39: ("raccolta-casse", "un ordine: si raccolgono casse e si costruisce"),
    49: ("impaziente", "sollecita chi sta fermo"), 51: ("sorpresa", "sorpreso da un power-up brutto o strano"),
    55: ("nemico-in-vista", "ha visto arrivare un nemico"),
}
FIRST_PEOPLE, SPEAKERS, VOICES = 62, 70, 71


def voices(game_data):
    """A language's list has for each speaker the first of its files, then how many phrases each of its voices has."""
    for language in LANGUAGES:
        listed = (game_data / f"entries/{language.list_file:04}.bin").read_bytes()
        for people, colour in enumerate(PEOPLES):
            speaker = FIRST_PEOPLE + people
            entry, number = language.first_file + struct.unpack_from("<H", listed, 2 * speaker)[0], 0
            for voice in range(VOICES):
                for phrase in range(listed[2 * SPEAKERS + speaker * VOICES + voice]):
                    if not (game_data / file_of(f"{entry}/{number}")).exists():
                        entry, number = entry + 1, 0
                    if voice in SITUATIONS:
                        short, where = SITUATIONS[voice]
                        yield (f"voci/{language.name}/{colour}/{language.short}-{colour}-{voice:02}-{short}-{phrase + 1}",
                               f"Buddy {colour}, {language.name}: {where}", [f"{entry}/{number}"])
                    number += 1


SONGS = [
    ("battaglie/musica-0-battle-hill", "TEAMBUDG/0", "canzone di Battle Hill e delle 12 mappe speciali (Footie Loose, Hot Doggie, Moon Goes Boom...)"),
    ("battaglie/musica-1-quarrelsome-quarry", "TEAMBUDG/1", "canzone di Quarrelsome Quarry, Four Fords e The Great Flood"),
    ("battaglie/musica-2-sphinx-jinx", "TEAMBUDG/2", "canzone di Sphinx Jinx"),
    ("battaglie/musica-3-flock-rocking-bleats", "TEAMBUDG/3", "canzone di Flock Rocking Bleats"),
    ("battaglie/musica-4-ice-scream", "TEAMBUDG/4", "canzone di Ice Scream"),
    ("battaglie/musica-5-chocks-wahay", "TEAMBUDG/5", "canzone di Chocks Wahay!"),
    ("battaglie/musica-6-temple-tantrum", "TEAMBUDG/6", "canzone di Temple Tantrum"),
    ("battaglie/musica-7-space-city", "TEAMBUDG/7", "canzone di Space City"),
    ("battaglie/musica-8-finale", "TEAMBUDM/5", "canzone della mappa 32 della storia" + ONLY_CUSTOM),
    ("battaglie/musica-9-boss", "TEAMBUDM/7", "canzone delle mappe 4, 14 e 30 della storia" + ONLY_CUSTOM),
    ("fine/pezzo-ultimi-secondi", "TEAMBUDM/3", "gli ultimi secondi della battaglia"),
    ("fine/pezzo-vince-un-giocatore", "TEAMBUDM/1", "fine della battaglia, vince un giocatore"),
    ("fine/pezzo-nessun-giocatore", "TEAMBUDM/2", "fine della battaglia, non vince nessun giocatore"),
]
SONGS_OF_A_PEOPLE, SUNG = 4, 31


def music(_):
    for name, place, where in SONGS:
        yield f"musiche/{name}", where, [place]
    for language in LANGUAGES:
        for number in range(SUNG):
            colour, one = PEOPLES[number // SONGS_OF_A_PEOPLE], number % SONGS_OF_A_PEOPLE + 1
            yield (f"musiche/canti/{language.name}/canto-{language.short}-{colour}-{one}",
                   f"canto dei Buddy di colore {colour} quando vincono, {language.name}", [f"{language.songs}/{number}"])


KINDS = {"effetti": effects, "voci": voices, "musiche": music}


def file_of(place):
    group, number = place.split("/")
    return f"sounds/{int(group):04}/{int(number):03}.wav" if group.isdigit() else f"music/{group}/{int(number):02}.wav"


def is_music(places):
    return not places[0].split("/")[0].isdigit()


def may_be_long(places):
    """The songs that are heard during a battle."""
    return places[0].startswith("TEAMBUDG/") or places[0] in ("TEAMBUDM/5", "TEAMBUDM/7")


def named_sounds(game_data, kind):
    """name -> (where it is heard, its places). One that is the same as another before it has no name of its own."""
    named, by_bytes = {}, {}
    for name, where, places in KINDS[kind](game_data):
        same = by_bytes.setdefault((game_data / file_of(places[0])).read_bytes(), name)
        if same == name:
            named[name] = (where, list(places))
        else:
            first_where, first_places = named[same]
            named[same] = (f"{first_where}; anche {where}", first_places + places)
    return named


def read_list(folder):
    """The same, from the list that was given with the sounds."""
    with open(folder / LIST, encoding="utf-8-sig", newline="") as file:
        rows = list(csv.DictReader(file, delimiter=";"))
    return {row["nome"].removesuffix(".wav"): (row["dove si sente"], row["posti nel gioco"].split()) for row in rows}


# ---------------------------------------------------------------- the three commands

def longest(seconds):
    return max(seconds * LONGER, seconds + LONGER_SECONDS)


def number(value, digits=2):
    return f"{value:.{digits}f}".replace(".", ",")      # as an Italian spreadsheet reads it


def give(game_data, folder, kind):
    if str(kind) not in KINDS:
        raise SystemExit(__doc__)
    rows = []
    for name, (where, places) in named_sounds(game_data, str(kind)).items():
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
        rows.append([f"{name}.wav", where, number(sound.seconds), "libera" if may_be_long(places) else number(longest(sound.seconds)), sound.rate,
                     "mono" if sound.ears == 1 else "stereo",
                     "sì" if repeats else "no", number(sound.repeats_from / sound.rate, 3) if repeats else "",
                     number(sound.decibels, 1), len(places), " ".join(places)])
    with open(folder / LIST, "w", encoding="utf-8-sig", newline="") as file:
        writer = csv.writer(file, delimiter=";")
        writer.writerow(COLUMNS)
        writer.writerows(rows)
    (folder / "LEGGIMI.txt").write_text(README.format(what=RULES[str(kind)][0], rules=RULES[str(kind)][1]), encoding="utf-8-sig")
    print(f"{len(rows)} suoni in {folder}, elenco in {LIST}")


def names_in(folder):
    return {path.relative_to(folder).with_suffix("").as_posix(): path
            for path in sorted(folder.rglob("*")) if path.suffix.lower() == ".wav" and not path.name.startswith("._")}


def compare(old, new, places):
    """What to say about a new sound -> (what has to be put right, what is only worth knowing)."""
    wrong, notes = [], []
    if new.rate > HIGHEST_RATE:
        wrong.append(f"frequenza {new.rate} Hz: al massimo {HIGHEST_RATE}")
    if not may_be_long(places) and new.seconds > longest(old.seconds) + END_MARGIN:
        wrong.append(f"dura {new.seconds:.2f} s: al massimo {longest(old.seconds):.2f}")
    if not any(new.values):
        wrong.append("è muto")
    if new.values == old.values:
        notes.append("è ancora quello di prima")
    if new.ears > 1 and not is_music(places):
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
    table, files, good, wrong_ones = read_list(folder), names_in(new), {}, 0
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
            if sound.ears > 2:
                raise Problem("ha più di due canali")
            wrong, notes = compare(read_wav(folder / f"{name}.wav"), sound, table[name][1])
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
    good, table = check(folder, new), read_list(folder)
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
        data = wav_bytes(sound if is_music(table[name][1]) else sound.for_one_ear())
        for place in table[name][1]:
            path = out / file_of(place)
            path.unlink()                            # the other folder has the same file: it stays as it is
            path.write_bytes(data)
            changed[file_of(place)] = f"{fnv(data):016x} {len(data)} {file_of(place)}"
    files = out / "files.txt"
    lines = files.read_text(encoding="utf-8").splitlines()
    lines = [changed.get(line.split(" ", 2)[-1], line) for line in lines]
    files.unlink()
    files.write_bytes(("\n".join(lines) + "\n").encode("utf-8"))
    print(f"\n{len(good)} suoni nuovi in {out}, in {len(changed)} posti del gioco")


def put(new, folder=TABLE.parent):
    """One that repeats does so from its beginning, if its file says nothing else."""
    known, repeating = {name.rsplit("/", 1)[-1]: name for name, _, _ in effects(None)}, effects_that_repeat()
    files = {path.stem: path for path in names_in(new).values()}
    for name in files.keys() - known.keys():
        raise SystemExit(f"{name}: non è il nome di un effetto")
    for name, path in files.items():
        sound = read_wav(path)
        if sound.rate != RATE:
            raise SystemExit(f"{name}: {sound.rate} Hz, ma il gioco li vuole a {RATE}")
        sound.repeats_from = (sound.repeats_from or 0) if known[name] in repeating else None
        (folder / f"{name}.wav").write_bytes(wav_bytes(sound.for_one_ear()))
    print(f"{len(files)} suoni in {folder}")


COMMANDS = {"put": (put, 1), "give": (give, 3), "check": (check, 2), "try": (try_in_game, 4)}


def main(words):
    if not words or words[0] not in COMMANDS or len(words) - 1 != COMMANDS[words[0]][1]:
        raise SystemExit(__doc__)
    COMMANDS[words[0]][0](*map(Path, words[1:]))


if __name__ == "__main__":
    main(sys.argv[1:])
