"""The HD HUD's font as outlines (writes game/hud/hd_font.inc): each letter an SVG path vector_art.cpp draws at any size.

Usage: python -I tools/outline_font.py <LilitaOne-Regular.ttf or .woff> > game/hud/hd_font.inc
Lilita One (Juan Montoreano, SIL OFL 1.1, licenses/LilitaOne-OFL.txt), the characters 0x21 to 0xFF it has. Units: 1000
an em, y down, the baseline at 0; {code, advance, path}. Standard library only.
"""
import struct
import sys
import zlib


def sfnt(d):
    """a .woff (version 1) unpacked to the TrueType file it holds"""
    if d[:4] != b"wOFF":
        return d
    n = struct.unpack(">H", d[12:14])[0]
    head, body = d[4:8] + struct.pack(">HHHH", n, 0, 0, 0), b""
    for i in range(n):
        tag, off, comp, orig, summ = struct.unpack(">4sIIII", d[44 + 20 * i:64 + 20 * i])
        t = d[off:off + comp]
        if comp != orig:
            t = zlib.decompress(t)
        head += tag + struct.pack(">III", summ, 12 + 16 * n + len(body), orig)
        body += t + b"\0" * (-len(t) % 4)
    return head + body


class Font:
    """a TrueType file: cmap (format 4), loca, glyf and hmtx"""

    def __init__(self, data):
        self.d = data
        n = struct.unpack(">H", data[4:6])[0]
        self.t = {}
        for i in range(n):
            tag, _, off, ln = struct.unpack(">4sIII", data[12 + 16 * i:28 + 16 * i])
            self.t[tag.decode("latin-1")] = (off, ln)
        head = self.t["head"][0]
        self.long_loca = struct.unpack(">h", data[head + 50:head + 52])[0] == 1
        self.glyphs = struct.unpack(">H", data[self.t["maxp"][0] + 4:self.t["maxp"][0] + 6])[0]
        self.hmetrics = struct.unpack(">H", data[self.t["hhea"][0] + 34:self.t["hhea"][0] + 36])[0]
        self.cmap = self._cmap()

    def _cmap(self):
        base = self.t["cmap"][0]
        n = struct.unpack(">H", self.d[base + 2:base + 4])[0]
        for i in range(n):
            pid, eid, off = struct.unpack(">HHI", self.d[base + 4 + 8 * i:base + 12 + 8 * i])
            sub = base + off
            if struct.unpack(">H", self.d[sub:sub + 2])[0] == 4 and (pid, eid) in ((3, 1), (0, 3), (0, 4)):
                return self._format4(sub)
        raise SystemExit("no Unicode cmap (format 4)")

    def _format4(self, sub):
        segs = struct.unpack(">H", self.d[sub + 6:sub + 8])[0] // 2
        arr = lambda k: struct.unpack(">%dH" % segs, self.d[sub + 14 + k * 2 * segs + (2 if k else 0):][:2 * segs])
        ends, starts, deltas, ro = arr(0), arr(1), arr(2), arr(3)
        ro_base = sub + 16 + 6 * segs
        out = {}
        for s in range(segs):
            for c in range(starts[s], ends[s] + 1):
                if c == 0xFFFF:
                    continue
                if ro[s] == 0:
                    g = (c + deltas[s]) & 0xFFFF
                else:
                    a = ro_base + 2 * s + ro[s] + 2 * (c - starts[s])
                    g = struct.unpack(">H", self.d[a:a + 2])[0]
                    g = (g + deltas[s]) & 0xFFFF if g else 0
                if g:
                    out[c] = g
        return out

    def advance(self, g):
        i = min(g, self.hmetrics - 1)
        return struct.unpack(">H", self.d[self.t["hmtx"][0] + 4 * i:self.t["hmtx"][0] + 4 * i + 2])[0]

    def _range(self, g):
        loca = self.t["loca"][0]
        if self.long_loca:
            a, b = struct.unpack(">II", self.d[loca + 4 * g:loca + 4 * g + 8])
        else:
            a, b = (2 * v for v in struct.unpack(">HH", self.d[loca + 2 * g:loca + 2 * g + 4]))
        return self.t["glyf"][0] + a, b - a

    def contours(self, g, dx=0, dy=0):
        """closed outlines as lists of (x, y, on the curve)"""
        off, ln = self._range(g)
        if ln == 0:
            return []
        nc = struct.unpack(">h", self.d[off:off + 2])[0]
        p = off + 10
        if nc < 0:
            out = []
            while True:
                flags, gi = struct.unpack(">HH", self.d[p:p + 4])
                fmt = ">hh" if flags & 1 else ">bb"
                a, b = struct.unpack(fmt, self.d[p + 4:p + 4 + struct.calcsize(fmt)])
                p += 4 + struct.calcsize(fmt)
                if not flags & 2 or flags & 0xC8:
                    raise SystemExit("glyph %d: a component placed or scaled in a way not read here" % g)
                out += self.contours(gi, dx + a, dy + b)
                if not flags & 0x20:
                    return out
        ends = struct.unpack(">%dH" % nc, self.d[p:p + 2 * nc])
        p += 2 * nc
        p += 2 + struct.unpack(">H", self.d[p:p + 2])[0]
        flags = []
        while len(flags) < ends[-1] + 1:
            f = self.d[p]
            p += 1
            flags.append(f)
            if f & 8:
                flags += [f] * self.d[p]
                p += 1
        xy = []
        for short, same in ((2, 16), (4, 32)):
            v, vals = 0, []
            for f in flags:
                if f & short:
                    v += self.d[p] if f & same else -self.d[p]
                    p += 1
                elif not f & same:
                    v += struct.unpack(">h", self.d[p:p + 2])[0]
                    p += 2
                vals.append(v)
            xy.append(vals)
        out, s = [], 0
        for e in ends:
            out.append([(xy[0][i] + dx, xy[1][i] + dy, flags[i] & 1) for i in range(s, e + 1)])
            s = e + 1
        return out


def path(contours, k):
    def at(x, y):
        return "%d %d" % (round(x * k), round(-y * k))
    s = ""
    for c in contours:
        pts = []  # with the points between two control points put in
        for i, a in enumerate(c):
            b = c[(i + 1) % len(c)]
            pts.append(a)
            if not a[2] and not b[2]:
                pts.append(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 1))
        first = next(i for i, q in enumerate(pts) if q[2])
        pts = pts[first:] + pts[:first + 1]
        s += "M" + at(*pts[0][:2])
        i = 1
        while i < len(pts):
            if pts[i][2]:
                s += "L" + at(*pts[i][:2])
                i += 1
            else:
                s += "Q" + at(*pts[i][:2]) + " " + at(*pts[i + 1][:2])
                i += 2
        s += "Z"
    return s


def main():
    f = Font(sfnt(open(sys.argv[1], "rb").read()))
    head = f.t["head"][0]
    k = 1000 / struct.unpack(">H", f.d[head + 18:head + 20])[0]
    print("// generated by tools/outline_font.py from Lilita One (SIL OFL 1.1, licenses/LilitaOne-OFL.txt): {code, advance, path}")
    print("{0x20, %d, \"\"}," % round(f.advance(f.cmap[0x20]) * k))
    for c in range(0x21, 0x100):
        if c in f.cmap and c != 0xAD and c != 0xA0:
            print("{0x%02X, %d, \"%s\"}," % (c, round(f.advance(f.cmap[c]) * k), path(f.contours(f.cmap[c]), k)))


main()
