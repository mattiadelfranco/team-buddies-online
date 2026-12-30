#!/usr/bin/env python3
# launcher_sounds.py - the three sounds of the launcher's selection, made from nothing: launcher/art/sound_move.wav
# (the selection moves), sound_choose.wav (a thing is chosen) and sound_back.wav (back, or a dialog closed).
# Sine notes with a soft start and a fading end, 44100 Hz, 16 bit, one channel. Nothing of them comes from the
# game's disc, and nothing put in their place may.
#   python3 tools/launcher_sounds.py
import math
import os
import struct
import wave

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "launcher", "art")
RATE = 44100


def note(hz, seconds, loud, fade=18.0, glide=1.0):
    """A sine that fades as it goes, with a second harmonic for body; glide: the pitch at its end, times hz."""
    out, phase = [], 0.0
    count = int(RATE * seconds)
    for i in range(count):
        t = i / RATE
        phase += 2 * math.pi * hz * (1 + (glide - 1) * i / count) / RATE
        rise = min(1.0, t / 0.004)                      # no click at the start
        fall = min(1.0, (seconds - t) / 0.006)          # nor at the end
        out.append(loud * rise * fall * math.exp(-fade * t) * (math.sin(phase) + 0.25 * math.sin(2 * phase)))
    return out


SOUNDS = {
    "move": note(660, 0.055, 0.22, fade=45),                                       # a light tick
    "choose": note(660, 0.05, 0.3, fade=20) + note(990, 0.11, 0.3, fade=22),       # two notes going up
    "back": note(520, 0.12, 0.3, fade=20, glide=0.62),                             # one sliding down
}


def main():
    for name, samples in SOUNDS.items():
        with wave.open(os.path.join(OUT, "sound_%s.wav" % name), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767)) for s in samples))


if __name__ == "__main__":
    main()
