"""new_sounds.py on made-up sounds: what is given can come back, changed or not, and lands in every place of its name."""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import new_sounds as tool  # noqa: E402

RATE = 11025


def quiet(call, *words):
    text = io.StringIO()
    with contextlib.redirect_stdout(text):
        result = call(*words)
    return result, text.getvalue()


class NewSounds(unittest.TestCase):
    def setUp(self):
        self.room = tempfile.TemporaryDirectory()
        self.addCleanup(self.room.cleanup)
        root = Path(self.room.name)
        self.game, self.given, self.new, self.out = root / "game", root / "given", root / "new", root / "out"
        self.table = {name: (where, places) for name, where, places in tool.effects(None)}
        lines = ["TBDATA 7"]
        for at, (name, (_, places)) in enumerate(self.table.items()):
            data = tool.wav_bytes(tool.Sound([at + 1, -at - 1] * 500, RATE, 10 if "motore" in name else None))
            for place in places:
                path = self.game / tool.file_of(place)
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
                lines.append(f"{tool.fnv(data):016x} {len(data)} {tool.file_of(place)}")
        (self.game / "files.txt").write_text("\n".join(lines) + "\n")
        quiet(tool.give, self.game, self.given, "effetti")
        self.new.mkdir()

    def put(self, name, sound):
        (self.new / f"{name}.wav").write_bytes(tool.wav_bytes(sound))

    def test_what_is_given_is_all_right(self):
        good, _ = quiet(tool.check, self.given, self.given)
        self.assertEqual(set(good), set(self.table))

    def test_a_new_sound_is_in_all_its_places(self):
        name = next(name for name, (_, places) in self.table.items() if len(places) > 1)
        self.put(name.rsplit("/", 1)[-1], tool.Sound([500, -500] * 900, 44100))
        quiet(tool.try_in_game, self.game, self.given, self.new, self.out)
        listed = dict(line.split(" ", 2)[::-2] for line in (self.out / "files.txt").read_text().splitlines()[1:])
        for place in self.table[name][1]:
            file = tool.file_of(place)
            data = (self.out / file).read_bytes()
            self.assertEqual(tool.read_wav(self.out / file).rate, 44100)
            self.assertEqual(listed[file], f"{tool.fnv(data):016x}")
            self.assertEqual(tool.read_wav(self.game / file).rate, RATE)

    def test_what_is_put_in_the_game_repeats_only_where_it_has_to(self):
        self.put("034-scudo", tool.Sound([500, -500] * 900, 44100))
        self.put("032-power-up", tool.Sound([500, -500] * 900, 44100, 7))
        self.out.mkdir()
        quiet(tool.put, self.new, self.out)
        self.assertEqual(tool.read_wav(self.out / "034-scudo.wav").repeats_from, 0)
        self.assertIsNone(tool.read_wav(self.out / "032-power-up.wav").repeats_from)

    def test_the_game_has_a_sound_for_each_name(self):
        files = {path.stem for path in tool.TABLE.parent.glob("*.wav")}
        self.assertEqual(files, {name.rsplit("/", 1)[-1] for name in self.table})

    def test_an_engine_repeats_from_its_beginning(self):
        name = next(name for name in self.table if "motore" in name)
        self.put(name.rsplit("/", 1)[-1], tool.Sound([500, -500] * 900, 44100))
        quiet(tool.try_in_game, self.game, self.given, self.new, self.out)
        self.assertEqual(tool.read_wav(self.out / tool.file_of(self.table[name][1][0])).repeats_from, 0)

    def test_what_is_wrong_is_told(self):
        first, second = [name.rsplit("/", 1)[-1] for name in list(self.table)[:2]]
        self.put(first, tool.Sound([500, -500] * RATE, RATE))
        self.put("nobody", tool.Sound([500], RATE))
        (self.new / f"{second}.wav").write_bytes(b"not a sound")
        good, told = quiet(tool.check, self.given, self.new)
        self.assertFalse(good)
        for text in ("dura 2.00 s", "NOME SCONOSCIUTO  nobody", "non è un file WAV"):
            self.assertIn(text, told)

    def test_voices_go_on_in_the_next_file(self):
        first = tool.LANGUAGES[0]
        listed = bytearray(2 * tool.SPEAKERS + tool.SPEAKERS * tool.VOICES)
        listed[2 * tool.SPEAKERS + tool.FIRST_PEOPLE * tool.VOICES] = 3       # the first people has three phrases of voice 0
        (self.game / "entries").mkdir()
        for language in tool.LANGUAGES:
            silent = listed if language is first else bytes(len(listed))
            (self.game / f"entries/{language.list_file:04}.bin").write_bytes(silent)
        for place in ("23/0", "23/1", "24/0"):
            path = self.game / tool.file_of(place)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"")
        self.assertEqual([places for _, _, places in tool.voices(self.game)], [["23/0"], ["23/1"], ["24/0"]])


if __name__ == "__main__":
    unittest.main()
