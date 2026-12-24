#!/usr/bin/env python3
"""
tblevel.py - a Team Buddies level (SCES-02986) read into a structure and written back byte for byte.

Standard library only. Reads a level folder (the 7 files of a BUDDIES.DAT level entry, as the level editor's
tb_extract.py unpacks them) or a .tbmap package of the PC port (docs/TBMAP_FORMAT.md), and writes either.

    lvl = tblevel.read_level("maps/test.quarry.tbmap")      # or a folder
    lvl.pnd["instances"][0]["x"] += 8
    tblevel.write_level(lvl, "out.tbmap")                   # or a folder

    python3 tblevel.py --roundtrip <folder or .tbmap> ...   # proves read -> write gives the same bytes
    python3 tblevel.py --show <folder or .tbmap>            # counts

The layouts are the level editor's (teambuddies-level-editor: docs/FORMATS.md, tools/tb_level.py, tb_pld.py,
tb_walls.py, tb_padart.py, tb_mission.py). Nothing here assumes 64 x 64: the map's size is the PND header's
(width + 1, height + 1) and every table is sized from it (heights (W+1)(H+1), tiles W*H, surface map 2W*2H, PTH
2W*2H). THAT SCALING IS AN ASSUMPTION for anything but 64 x 64: the game has only 64 x 64 levels.

A part that does not parse as documented is kept as it is ({"raw": bytes}) and named in Level.unparsed, so a write
is always the same bytes as the read. Fields whose meaning or unit is not sure are marked "UNSURE" below.

Coordinate systems (docs/FORMATS.md; T = tile, the heightmap's own grid: column = x, row = z):
  PND instance / extra   x, z in 1/8 tile, z mirrored:   T = (x / 8, H - z / 8)   [64 - z / 8 in the game's levels]
                         world: wx = 64 * x - 0x4000, wz = 0x4000 - 64 * z
  PND heights            (W+1) x (H+1) s16, row = z, 8 = one tile up
  PND tiles              W x H records, index z * W + x
  PND surface map        2W x 2H bytes, half-tiles, rows from the SOUTH: row r is half-tile z = 2H - 1 - r
  PND animation entry    field 0 = tile index z * W + x
  PTH                    2W x 2H bytes, half-tiles, row = z (not mirrored)
  PLD s0 s1 s2 s4 s6 s7 s12 s14 s15 s16   world units from the MIDDLE of the map, 512 a tile, s16, not mirrored
  PLD s3 s13             half-tile index hz * 2W + hx (u16), not mirrored
  PLD s10                half-tiles (s16), not mirrored
  CL2                    world units from the middle of the map (s16); a sector byte = row * 8 + col of 8-tile
                         squares from the low corner (8 x 8 of them)
  mission script         half-tiles from the low corner, z mirrored (128 - z, 127 - z: see mission_places)
"""
import io
import json
import os
import struct
import sys
import zipfile

ORDER = (".TIM", "TIM.BND", "MDL.BND", ".PLD", ".PND", ".CL2", ".PTH")   # the order the game reads them in


# ------------------------------------------------------------------ PND ----
INSTANCE = struct.Struct("<I4h2i")      # model, x, alt, z, statics, rot1, rot2
EXTRA = struct.Struct("<2H3h5H")        # u0, u1, x, alt, z, type, u6, rot, team, flags
TILE = struct.Struct("<HB4bB16sI")      # u, v, 4 corner deltas, clut, 4 x RGBA, flag
FRAME = struct.Struct("<HB4bB4s")       # u, v, 4 corner deltas, clut, RGBA   (an animated texture's frame)
ANIM = struct.Struct("<HBBHHHHI")       # tile, type, b3, f4, f6, n_frames, f10, first_frame


def parse_pnd(d):
    """PND -> dict. Sizes from the header: W = width1 - 1, H = height1 - 1."""
    if d[:4] != b"PSM0":
        raise ValueError("PND: no PSM0")
    n_models, n_inst, w1, h1 = struct.unpack_from("<4H", d, 4)
    W, H = w1 - 1, h1 - 1
    p = {"W": W, "H": H}
    o = 12
    p["models"] = [bytes(d[o + i * 32:o + i * 32 + 32]) for i in range(n_models)]   # 32 bytes, zero-padded names
    o += n_models * 32
    p["instances"] = []
    for i in range(n_inst):
        m, x, alt, z, st, r1, r2 = INSTANCE.unpack_from(d, o + i * 20)
        # x, z: 1/8 tile, z mirrored. alt: 8 = one tile up (the heightmap's unit). statics: record of STATICS.BIN.
        # rot1, rot2: "rotation field 1 / 2" (UNSURE which axis and unit; base flags have rot1 = n << 24)
        p["instances"].append({"model": m, "x": x, "alt": alt, "z": z, "statics": st, "rot1": r1, "rot2": r2})
    o += n_inst * 20
    n_extra, = struct.unpack_from("<H", d, o)
    o += 2
    p["extras"] = []
    for i in range(n_extra):
        u0, u1, x, alt, z, typ, u6, rot, team, flags = EXTRA.unpack_from(d, o + i * 20)
        # the static "extra list" (turrets, vehicles). u0, u1, u6: 0 in the game's levels (UNSURE). x, alt, z as an
        # instance's. rot: spawn yaw = (-rot) ^ 0x800. team: unused by the game, the ENG patch's team. flags: the
        # PC port's (1 = the tank that follows the toys, 0x100 + n = vehicle n)
        p["extras"].append({"u0": u0, "u1": u1, "x": x, "alt": alt, "z": z, "type": typ, "u6": u6, "rot": rot,
                            "team": team, "flags": flags})
    o += n_extra * 20
    nh = (W + 1) * (H + 1)
    p["heights"] = list(struct.unpack_from(f"<{nh}h", d, o))    # row = z, col = x; 8 = one tile, positive up
    o += nh * 2
    # docs/FORMATS.md lists an "intermediate section" (a multiple of 20 bytes, "secondary instance list") here, but
    # its own exact formula, the editor's code and all 45 levels have the tiles right after the heights: it is
    # always empty, and nothing in the file gives it a length. Kept as a field so that a writer has its place.
    p["intermediate"] = b""
    p["tiles"] = []
    for i in range(W * H):
        u, v, d0, d1, d2, d3, clut, col, flag = TILE.unpack_from(d, o + i * 28)
        # u, v: the atlas cell's base corner (the SOUTH vertex). d: corner deltas in {0, +-63}, 8 orientations.
        # colors: 4 x RGBA vertex colours (80 80 80 00 everywhere). flag: 3 or 0, which diagonal splits the quad
        p["tiles"].append({"u": u, "v": v, "d": (d0, d1, d2, d3), "clut": clut, "colors": col, "flag": flag})
    o += W * H * 28
    p["surface"] = bytearray(d[o:o + 4 * W * H])    # 2W x 2H, rows from the south: 1 ice 2 snow/sand 3 water 4 lava
    o += 4 * W * H                                  # 5 mud 7 poison (the game reads the PTH's low nibble, not this)
    n_frames, = struct.unpack_from("<h", d, o)
    o += 2
    p["anim_frames"] = []
    for i in range(max(n_frames, 0)):
        u, v, d0, d1, d2, d3, clut, col = FRAME.unpack_from(d, o + i * 12)
        p["anim_frames"].append({"u": u, "v": v, "d": (d0, d1, d2, d3), "clut": clut, "color": col})
    p["anim_frames_n"] = n_frames                   # s16 in the file; kept in case it is ever negative
    o += max(n_frames, 0) * 12
    n_desc, = struct.unpack_from("<H", d, o)
    o += 2
    p["anim"] = []
    for i in range(n_desc):
        tile, typ, b3, f4, f6, n, f10, first = ANIM.unpack_from(d, o + i * 16)
        # tile: z * W + x. type: 1, 2, 4, 5 in the game's levels (the editor: 1 a pad's arrows, 2 water; UNSURE
        # for 4 and 5). b3, f4, f10: 0 everywhere; f6: 4 everywhere (UNSURE: probably ticks a frame).
        # n_frames frames from first_frame in anim_frames
        p["anim"].append({"tile": tile, "type": typ, "b3": b3, "f4": f4, "f6": f6, "n_frames": n, "f10": f10,
                          "first_frame": first})
    o += n_desc * 16
    p["tail"] = bytes(d[o:])                        # nothing in the game's levels
    return p


def write_pnd(p):
    W, H = p["W"], p["H"]
    if len(p["heights"]) != (W + 1) * (H + 1) or len(p["tiles"]) != W * H or len(p["surface"]) != 4 * W * H:
        raise ValueError("PND: heights, tiles or surface map not of the header's size")
    for name, v in (("PND header n_models (u16)", len(p["models"])), ("PND header n_instances (u16)", len(p["instances"])),
                    ("PND header width+1 (u16)", W + 1), ("PND header height+1 (u16)", H + 1),
                    ("PND extra list count (u16)", len(p["extras"])), ("PND animation entries count (u16)", len(p["anim"]))):
        if not 0 <= v <= 0xffff:
            raise ValueError(f"{name}: {v} does not fit")
    out = bytearray(b"PSM0" + struct.pack("<4H", len(p["models"]), len(p["instances"]), W + 1, H + 1))
    for m in p["models"]:
        if len(m) != 32:
            raise ValueError("PND: a model name is 32 bytes")
        out += m
    for k, r in enumerate(p["instances"]):
        _fit(f"PND instance {k}", r, (("x", 16, True), ("alt", 16, True), ("z", 16, True), ("statics", 16, True)))
        out += INSTANCE.pack(r["model"], r["x"], r["alt"], r["z"], r["statics"], r["rot1"], r["rot2"])
    out += struct.pack("<H", len(p["extras"]))
    for k, r in enumerate(p["extras"]):
        _fit(f"PND extra {k}", r, (("x", 16, True), ("alt", 16, True), ("z", 16, True)))
        out += EXTRA.pack(r["u0"], r["u1"], r["x"], r["alt"], r["z"], r["type"], r["u6"], r["rot"], r["team"], r["flags"])
    out += struct.pack(f"<{len(p['heights'])}h", *p["heights"])
    out += p["intermediate"]
    for t in p["tiles"]:
        out += TILE.pack(t["u"], t["v"], *t["d"], t["clut"], t["colors"], t["flag"])
    out += p["surface"]
    n = p.get("anim_frames_n", len(p["anim_frames"]))
    if n >= 0:
        n = len(p["anim_frames"])
    if n > 0x7fff:
        raise ValueError(f"PND animation frames count (s16): {n} does not fit")
    out += struct.pack("<h", n)
    for f in p["anim_frames"]:
        out += FRAME.pack(f["u"], f["v"], *f["d"], f["clut"], f["color"])
    out += struct.pack("<H", len(p["anim"]))
    for k, a in enumerate(p["anim"]):
        _fit(f"PND animation entry {k}", a, (("tile", 16, False), ("n_frames", 16, False)))
        out += ANIM.pack(a["tile"], a["type"], a["b3"], a["f4"], a["f6"], a["n_frames"], a["f10"], a["first_frame"])
    return bytes(out + p["tail"])


def model_name(m):
    return m.split(b"\0")[0].decode("latin-1")


def _fit(what, rec, fields):
    """ValueError naming the field when a value does not fit its bits"""
    for key, bits, signed in fields:
        v = rec[key]
        lo, hi = (-(1 << bits - 1), (1 << bits - 1) - 1) if signed else (0, (1 << bits) - 1)
        if not lo <= v <= hi:
            raise ValueError(f"{what}: field '{key}' ({'s' if signed else 'u'}{bits}) cannot hold {v}")


# ------------------------------------------------------------------ PLD ----
# 8 bytes of header, 17 section offsets (from byte 8), the sections in order. Record shapes: docs/FORMATS.md "PLD".
WAYPOINT = struct.Struct("<4hI")        # x, z, dir_x, dir_z, dist


def _waypoints(sec, o, m):
    # x, z: world units from the middle of the map (512 a tile). dir: the mean of the outward normals of the two
    # sides that meet here, 4096 = 1 (in an open line: x >> 8, z >> 8). dist: world units to the next point, 46340
    # after the last point of an open line
    out = []
    for k in range(m):
        x, z, dx, dz, dist = WAYPOINT.unpack_from(sec, o + k * 12)
        out.append({"x": x, "z": z, "dir_x": dx, "dir_z": dz, "dist": dist})
    return out


def _put_waypoints(what, pts):
    out = b""
    for k, w in enumerate(pts):
        _fit(f"{what} waypoint {k}", w, (("x", 16, True), ("z", 16, True), ("dir_x", 16, True), ("dir_z", 16, True),
                                         ("dist", 32, False)))
        out += WAYPOINT.pack(w["x"], w["z"], w["dir_x"], w["dir_z"], w["dist"])
    return out


def _recs(sec, st, keys):
    n, = struct.unpack_from("<I", sec, 0)
    if 4 + n * st.size > len(sec):
        raise ValueError("short")
    return [dict(zip(keys, st.unpack_from(sec, 4 + k * st.size))) for k in range(n)], 4 + n * st.size


def _put_recs(what, recs, st, keys, fits):
    out = struct.pack("<I", len(recs))
    for k, r in enumerate(recs):
        _fit(f"{what} record {k}", r, fits)
        out += st.pack(*(r[key] for key in keys))
    return out


S16 = lambda *keys: tuple((k, 16, True) for k in keys)   # noqa: E731
U16 = lambda *keys: tuple((k, 16, False) for k in keys)  # noqa: E731
# section -> (struct, keys, range checks). All x, z here: world units from the middle of the map, 512 a tile.
PLAIN = {
    # s0 team spawns + capture pads: the pad's LOW corner and its size (512 x 512: 2 x 2 crates... the editor calls
    # the values "8.8 half-tiles"); a 2 x 2 pad's corner is 256 past a multiple of 512. Team n is pad n.
    0: (struct.Struct("<4h"), ("x", "z", "w", "h"), S16("x", "z", "w", "h")),
    # s1 finale spots {x, -, z, -}: u2, u6 are 0 in the levels looked at (UNSURE)
    1: (struct.Struct("<hHhH"), ("x", "u2", "z", "u6"), S16("x", "z")),
    # s2 hidden weapon crates {x, pad (the game writes the ground's height there), z, which (0-9)}
    2: (struct.Struct("<3hH"), ("x", "pad", "z", "which"), S16("x", "z")),
    # s4 litter of "That's Rubbish": 8-byte points, taken to be laid out as s1's (UNSURE: the editor does not read it)
    4: (struct.Struct("<hHhH"), ("x", "u2", "z", "u6"), S16("x", "z")),
    # s10 teleport zones: dest = index of the paired zone, flags bit 8 = entrance (low nibble: effect), the rect in
    # HALF-TILES (tile = v / 2), not mirrored
    10: (struct.Struct("<2H4h"), ("dest", "flags", "x0", "z0", "x1", "z1"), U16("dest") + S16("x0", "z0", "x1", "z1")),
    # s12 timed power-up points
    12: (struct.Struct("<2h"), ("x", "z"), S16("x", "z")),
    # s14 / s15 computer buddies' forward / home posts {x, u2, z, u6}: u2 is 0; u6 has values like 0-4, 257-263,
    # 513-515, 769 (UNSURE: looks like two bytes of flags or indices, not a place)
    14: (struct.Struct("<hHhH"), ("x", "u2", "z", "u6"), S16("x", "z")),
    15: (struct.Struct("<hHhH"), ("x", "u2", "z", "u6"), S16("x", "z")),
}


def _parse_section(i, sec):
    if i in PLAIN:
        st, keys, _ = PLAIN[i]
        recs, o = _recs(sec, st, keys)
        return {"records": recs, "tail": sec[o:]}
    if i == 3:      # crate zones: per zone u32 m, m x u16 half-tile index (hz * 2W + hx), 2 bytes of padding if m odd
        n, = struct.unpack_from("<I", sec, 0)
        o, zones = 4, []
        for _ in range(n):
            m, = struct.unpack_from("<I", sec, o)
            cells = list(struct.unpack_from(f"<{m}H", sec, o + 4))
            o += 4 + m * 2
            pad = sec[o:o + 2] if m & 1 else b""
            o += len(pad)
            zones.append({"cells": cells, "pad": pad})
        return {"zones": zones, "tail": sec[o:]}
    if i == 6:      # placed units: u16 n, u16 extra (highest side + 1, at least 1), n x 8 bytes
        n, extra = struct.unpack_from("<2H", sec, 0)
        units = []
        for k in range(n):
            # type: the unit (0-61). side: its team. route: 1-based index into s16, 0 none
            typ, side, route, x, z = struct.unpack_from("<HBBhh", sec, 4 + k * 8)
            units.append({"type": typ, "side": side, "route": route, "x": x, "z": z})
        return {"extra": extra, "units": units, "tail": sec[4 + n * 8:]}
    if i == 7:      # obstacle outlines: per outline u32 m, m waypoints. A CL2 shape names its outline by its index (u8)
        n, = struct.unpack_from("<I", sec, 0)
        o, lines = 4, []
        for _ in range(n):
            m, = struct.unpack_from("<I", sec, o)
            if o + 4 + m * 12 > len(sec):
                raise ValueError("short")
            lines.append(_waypoints(sec, o + 4, m))
            o += 4 + m * 12
        return {"outlines": lines, "tail": sec[o:]}
    if i == 13:     # where the special parachuted crate can fall: half-tile indices (empty in the game's levels)
        n, = struct.unpack_from("<I", sec, 0)
        return {"cells": list(struct.unpack_from(f"<{n}H", sec, 4)), "tail": sec[4 + n * 2:]}
    if i == 16:     # unit routes: per route u32 open (0 = loop), u32 m, m waypoints. At most 10 in the game
        n, = struct.unpack_from("<I", sec, 0)
        o, routes = 4, []
        for _ in range(n):
            flag, m = struct.unpack_from("<2I", sec, o)
            if o + 8 + m * 12 > len(sec):
                raise ValueError("short")
            routes.append({"open": flag, "points": _waypoints(sec, o + 8, m)})
            o += 8 + m * 12
        return {"routes": routes, "tail": sec[o:]}
    return {"raw": sec}     # s5, s8, s9, s11: unused, 4 zero bytes in every level


def _write_section(i, s):
    if "raw" in s:
        return s["raw"]
    if i in PLAIN:
        st, keys, fits = PLAIN[i]
        return _put_recs(f"PLD s{i}", s["records"], st, keys, fits) + s["tail"]
    if i == 3:
        out = struct.pack("<I", len(s["zones"]))
        for k, z in enumerate(s["zones"]):
            for c in z["cells"]:
                if not 0 <= c <= 0xffff:
                    raise ValueError(f"PLD s3 zone {k}: field 'half-tile index' (u16) cannot hold {c}")
            pad = z.get("pad", b"") if len(z["cells"]) & 1 else b""
            if len(z["cells"]) & 1 and len(pad) != 2:
                pad = b"\0\0"
            out += struct.pack(f"<I{len(z['cells'])}H", len(z["cells"]), *z["cells"]) + pad
        return out + s["tail"]
    if i == 6:
        if len(s["units"]) > 0xffff:
            raise ValueError("PLD s6: field 'count' (u16)")
        out = struct.pack("<2H", len(s["units"]), s["extra"])
        for k, u in enumerate(s["units"]):
            _fit(f"PLD s6 unit {k}", u, U16("type") + (("side", 8, False), ("route", 8, False)) + S16("x", "z"))
            out += struct.pack("<HBBhh", u["type"], u["side"], u["route"], u["x"], u["z"])
        return out + s["tail"]
    if i == 7:
        out = struct.pack("<I", len(s["outlines"]))
        for k, pts in enumerate(s["outlines"]):
            out += struct.pack("<I", len(pts)) + _put_waypoints(f"PLD s7 outline {k}", pts)
        return out + s["tail"]
    if i == 13:
        for c in s["cells"]:
            if not 0 <= c <= 0xffff:
                raise ValueError(f"PLD s13: field 'half-tile index' (u16) cannot hold {c}")
        return struct.pack(f"<I{len(s['cells'])}H", len(s["cells"]), *s["cells"]) + s["tail"]
    if i == 16:
        out = struct.pack("<I", len(s["routes"]))
        for k, r in enumerate(s["routes"]):
            out += struct.pack("<2I", r["open"], len(r["points"])) + _put_waypoints(f"PLD s16 route {k}", r["points"])
        return out + s["tail"]
    raise ValueError(f"PLD s{i}")


def parse_pld(d, unparsed=None):
    """PLD -> {"h0", "h1", "s0" ... "s16"}. h0: u32, six values in the game's levels (744 ... 2040); h1: s32,
    different in every level (UNSURE what either is: no reader known)."""
    h0, h1 = struct.unpack_from("<Ii", d, 0)
    offs = list(struct.unpack_from("<17I", d, 8)) + [len(d) - 8]
    p = {"h0": h0, "h1": h1}
    if offs[0] != 68 or any(offs[i] > offs[i + 1] for i in range(17)):
        raise ValueError("PLD: sections out of order")
    for i in range(17):
        sec = bytes(d[offs[i] + 8:offs[i + 1] + 8])
        try:
            s = _parse_section(i, sec)
            if _write_section(i, s) != sec:
                raise ValueError("not the same bytes back")
        except (ValueError, struct.error):
            s = {"raw": sec}
            if unparsed is not None:
                unparsed.append(f"PLD s{i}")
        p[f"s{i}"] = s
    return p


def write_pld(p):
    secs = [_write_section(i, p[f"s{i}"]) for i in range(17)]
    offs, o = [], 68
    for s in secs:
        offs.append(o)
        o += len(s)
    return struct.pack("<Ii17I", p["h0"], p["h1"], *offs) + b"".join(secs)


# ------------------------------------------------------------------ CL2 ----
# From the editor's tb_walls.py (_lines, _split), which writes them as the PC port's level generator does, and from
# the game's own 45 levels (all read back byte for byte with this layout):
#   u32 n_shapes, then per shape (one collision line, open or closed):
#     u16 n_verts, u8 n_lists, u8 outline (index into PLD s7: in the game's files not the shape's own number)
#     n_verts x {s16 x, y, z, pad}     the line's vertices: world units from the middle of the map (the game's go up to
#                                      64 units past the edge). y: a height (UNSURE of the unit; the editor writes the
#                                      terrain's RAM height / 64, the game's files differ from that in 83% of the
#                                      vertices). pad: 0 from the editor, left-over bytes in the game's files
#     n_verts x {s16 x, y, z, pad}     n_verts - 1 edge normals (4.12, to the free side), then one more record that
#                                      the editor writes as zeros (not zero in 40% of the game's shapes)
#     n_lists x: u32 u0 (0), u8 sector, u8 outline (the shape's again), u16 n_edges, n_edges x {u8 a, u8 b, u16 w}
#                                      the edges (vertex a to vertex b = a + 1) near one sector: sector = row * 8 + col
#                                      of an 8 x 8 grid of 4096-unit (8-tile) squares from the map's low corner,
#                                      lists in rising sector order. The editor lists an edge in every sector its
#                                      box is within 256 units of; the game's files list fewer (never one outside
#                                      that rule). w: two bytes, each an index of a waypoint of the shape's outline
#                                      (low byte for a, high for b; always below the outline's length)
def parse_cl2(d):
    n, = struct.unpack_from("<I", d, 0)
    o, shapes = 4, []
    for _ in range(n):
        nv, nl, outline = struct.unpack_from("<HBB", d, o)
        o += 4
        verts = [dict(zip(("x", "y", "z", "pad"), struct.unpack_from("<4h", d, o + k * 8))) for k in range(nv)]
        o += nv * 8
        normals = [dict(zip(("x", "y", "z", "pad"), struct.unpack_from("<4h", d, o + k * 8))) for k in range(nv)]
        o += nv * 8
        lists = []
        for _ in range(nl):
            u0, sector, ol, ne = struct.unpack_from("<IBBH", d, o)
            o += 8
            edges = [dict(zip(("a", "b", "w"), struct.unpack_from("<BBH", d, o + k * 4))) for k in range(ne)]
            o += ne * 4
            lists.append({"u0": u0, "sector": sector, "outline": ol, "edges": edges})
        shapes.append({"outline": outline, "verts": verts, "normals": normals, "lists": lists})
    if o > len(d):
        raise ValueError("CL2: short")
    return {"shapes": shapes, "tail": bytes(d[o:])}


def write_cl2(c):
    if "raw" in c:
        return c["raw"]
    out = bytearray(struct.pack("<I", len(c["shapes"])))
    for k, s in enumerate(c["shapes"]):
        what = f"CL2 shape {k}"
        if len(s["verts"]) != len(s["normals"]):
            raise ValueError(f"{what}: as many normal records as vertices (the last one zero)")
        if len(s["verts"]) > 0xffff:
            raise ValueError(f"{what}: field 'n_verts' (u16) cannot hold {len(s['verts'])}")
        if len(s["lists"]) > 255:
            raise ValueError(f"{what}: field 'n_lists' (u8) cannot hold {len(s['lists'])} sectors")
        _fit(what, s, (("outline", 8, False),))
        out += struct.pack("<HBB", len(s["verts"]), len(s["lists"]), s["outline"])
        for rows in (s["verts"], s["normals"]):
            for v in rows:
                _fit(what + " vertex", v, S16("x", "y", "z"))
                out += struct.pack("<4h", v["x"], v["y"], v["z"], v["pad"])
        for l in s["lists"]:
            _fit(what + " sector list", l, (("sector", 8, False), ("outline", 8, False)))
            if len(l["edges"]) > 0xffff:
                raise ValueError(f"{what}: field 'n_edges' (u16)")
            out += struct.pack("<IBBH", l["u0"], l["sector"], l["outline"], len(l["edges"]))
            for e in l["edges"]:
                _fit(what + " edge", e, (("a", 8, False), ("b", 8, False), ("w", 16, False)))
                out += struct.pack("<BBH", e["a"], e["b"], e["w"])
    return bytes(out + c["tail"])


# ------------------------------------------------------------------ PTH ----
# 2W x 2H cells (a half-tile each, row = z, no header), then eight teleport lists.
# cell: bits 0-3 ground type (0 plain, 1 ice, 2 snow/sand, 3 water, 4 lava, 5 mud, 7 poison), bit 4 (0x10) no-go for
# the computer, bits 5-7 teleport zone (1-7, 0 none: islands joined only by teleports).
# list k (zone k, counted from 0): u16 count, u16 id (the list's own number where it has entries; 0 in the empty
# lists of the levels without zones), count x {u16 zone it leads to, u16 teleport (UNSURE: taken to be the index of a
# PLD s10 zone)}
def parse_pth(d, W, H):
    n = 4 * W * H
    if len(d) < n + 32:
        raise ValueError("PTH: too short for the map")
    o, lists = n, []
    for _ in range(8):
        count, ident = struct.unpack_from("<2H", d, o)
        o += 4
        if o + count * 4 > len(d):
            raise ValueError("PTH: teleport lists")
        lists.append({"id": ident, "entries": [dict(zip(("zone", "teleport"), struct.unpack_from("<2H", d, o + k * 4)))
                                              for k in range(count)]})
        o += count * 4
    return {"cells": bytearray(d[:n]), "teleports": lists, "tail": bytes(d[o:])}


def write_pth(p):
    if "raw" in p:
        return p["raw"]
    out = bytearray(p["cells"])
    if len(p["teleports"]) != 8:
        raise ValueError("PTH: eight teleport lists (bits 5-7 of a cell name the zone: 3 bits)")
    for l in p["teleports"]:
        out += struct.pack("<2H", len(l["entries"]), l["id"])
        for e in l["entries"]:
            out += struct.pack("<2H", e["zone"], e["teleport"])
    return bytes(out + p["tail"])


# ------------------------------------------------------- mission script ----
# A battle's rules (rules/<type>.bin in a .tbmap; DAT entry 558 + slot). docs/FORMATS.md "Mission script" and the
# editor's tb_mission.py. Here a record is its 32-bit words; mission_places() says which words are places.
def _mission_record_size(d, o):
    def i32(a):
        return struct.unpack_from("<i", d, a)[0]
    t = struct.unpack_from("<I", d, o)[0]
    if t == 1:
        b = o + 4
        words = ((d[b + 4] + d[b + 7] + d[b + 6] * 2 + d[b + 9]) * 2 + d[b + 8] + d[b + 10] * 2 + d[b + 11] * 4
                 + d[b + 12] + d[b + 13] + d[b + 14] * 2 + d[b + 15] + struct.unpack_from("<I", d, b + 0x14)[0] * 4)
        return 0x1c + words * 4
    if t in (2, 9):
        return 0x10
    if t == 3:
        n = 0x30 + i32(o + 0x10) * 8 + i32(o + 0x18) * 16 + i32(o + 0x24) * 8 + i32(o + 0x2c) * 4
        return n + (i32(o + 0x14) * 8 if i32(o + 0x14) != -1 else 0)
    if t in (4, 11):
        return 0x14
    if t in (5, 6, 13, 14, 15):
        b4, b5, b6 = struct.unpack_from("<3b", d, o + 4)
        return 0x10 + b4 * 4 + b6 * 4 + i32(o + 0xc) * 4 + (b5 * 4 if b5 != -1 else 0)
    if t == 7:
        return 8 + struct.unpack_from("<I", d, o + 4)[0] * 16
    if t == 8:
        return 0x1c + struct.unpack_from("<I", d, o + 4)[0] * 4 + struct.unpack_from("<I", d, o + 8)[0] * 4
    if t == 10:
        return 0x24
    if t == 12:
        return 0xc + struct.unpack_from("<h", d, o + 6)[0] * 8 + i32(o + 8) * 4
    raise ValueError(f"mission script: unknown record type {t} at {o:#x}")


def parse_mission(d):
    """-> {"header": 0x38 bytes, "start": [u32], "records": [{"type", "words": [s32]}], "tail"}"""
    n_rec, n_start = struct.unpack_from("<2h", d, 0x28)
    o = 0x38
    start = list(struct.unpack_from(f"<{n_start}I", d, o))
    o += n_start * 4
    recs = []
    for _ in range(max(n_rec, 0)):
        size = _mission_record_size(d, o)
        recs.append({"type": struct.unpack_from("<I", d, o)[0], "words": list(struct.unpack_from(f"<{size // 4}i", d, o))})
        o += size
    return {"header": bytes(d[:0x38]), "start": start, "records": recs, "tail": bytes(d[o:])}


def write_mission(m):
    out = m["header"] + struct.pack(f"<{len(m['start'])}I", *m["start"])
    for r in m["records"]:
        out += struct.pack(f"<{len(r['words'])}i", *r["words"])
    return out + m["tail"]


def mission_places(rec):
    """The places in a record: [(unit, word index of x, word index of z)], unit "half" (half-tiles) or "tile".
    All are counted from the map's low corner with z MIRRORED: an object's place is PLD half-tile (x, 128 - z), a
    cell's (x, 127 - z), a zone's (x, z, w, h) near edge 127 - h - z, a ground animation's rect (tiles) 64 - h - z.
    Whatever the kind, moving the thing by +dz (unmirrored) is z - dz here, and a taller map adds its growth."""
    w, t, out = rec["words"], rec["type"], []
    if t == 1:      # rule: counts are bytes 8-18 of the record (words 2-4), spawnProps' the word at 0x18
        b = struct.pack("<3i", *w[2:5])
        o = 7
        for n, width, at in ((b[0], 2, (0, 1)),      # crate zones (x, z): the zone nearest this cell
                             (b[3], 2, None),         # units anywhere (type, n)
                             (b[2], 4, (2, 3)),       # units at a place (type, n, x, z)
                             (b[4], 1, None),         # conditions
                             (b[5], 2, (0, 1)),       # objects (x, z): the PND object nearest
                             (b[6], 2, (0, 1)),       # props (x, z)
                             (b[7], 4, (0, 1)),       # crates (x, z, 0, kind)
                             (b[8], 1, None), (b[9], 1, None), (b[10], 2, None),   # animations, rules, strengths
                             (w[6], 4, (2, 3))):      # props to bring in (type, n, x, z)
            for k in range(n):
                if at:
                    out.append(("half", o + k * width + at[0], o + k * width + at[1]))
            o += n * width
    elif t == 3:    # sensor: units, teams, props, items, then zones (x, z, w, h)
        o = 12 + max(w[4], 0) * 2 + max(w[5], 0) * 2 + max(w[9], 0) * 2 + max(w[11], 0)
        out += [("half", o + k * 4, o + k * 4 + 1) for k in range(max(w[6], 0))]
    elif t == 7:    # craters (x, z, radius, darkening/depth): UNSURE of the radius' unit; it is not scaled here
        out += [("half", 2 + k * 4, 3 + k * 4) for k in range(w[1])]
    elif t == 9:    # turned prop: angle, x, z
        out.append(("half", 2, 3))
    elif t == 10:   # ground animation: x, z, w, h in TILES
        out.append(("tile", 1, 2))
    elif t == 11:   # object colour and health: team, health, x, z
        out.append(("half", 3, 4))
    elif t == 12:   # smoke along a line: s16 n points at +6, then (x, z) pairs from +0xc
        out += [("half", 3 + k * 2, 4 + k * 2) for k in range(struct.unpack("<2h", struct.pack("<i", w[1]))[1])]
    return out


# ------------------------------------------------------------- the level ----
class Level:
    """name: the level's internal name (QUARRELSOMEQUARRY). files: {file name: bytes} of the 7 files as read (the
    TIM, TIM.BND and MDL.BND are only carried). pnd, pld, cl2, pth: the parsed ones (write_level writes THEM).
    From a .tbmap: manifest (dict; manifest_raw its bytes), others {entry name: bytes} (textures/, rules/, ...),
    as_bind (the level was one level.bind). unparsed: the parts kept as raw bytes."""

    def __init__(self):
        self.name, self.files, self.unparsed = "", {}, []
        self.pnd = self.pld = self.cl2 = self.pth = None
        self.manifest = self.manifest_raw = None
        self.others, self.as_bind, self.zip_infos = {}, False, []

    @property
    def W(self):
        return self.pnd["W"]

    @property
    def H(self):
        return self.pnd["H"]

    def file_name(self, ending):
        return next(n for n in self.files if n.upper().endswith(ending) and (ending[0] != "." or n.upper() not in ("TIM.BND", "MDL.BND")))

    def level_files(self):
        """[(name, bytes)] of the 7 files in the game's order, the four parsed ones written from their structures"""
        out = []
        for e in ORDER:
            n = self.file_name(e)
            b = {".PLD": lambda: write_pld(self.pld), ".PND": lambda: write_pnd(self.pnd),
                 ".CL2": lambda: write_cl2(self.cl2), ".PTH": lambda: write_pth(self.pth)}.get(e, lambda: self.files[n])()
            out.append((n, b))
        return out


def _parse_files(lvl):
    f = lvl.files
    if len(f) != 7:
        raise ValueError(f"a level has 7 files, not {len(f)}")
    lvl.name = lvl.file_name(".PND").rsplit(".", 1)[0]
    lvl.pnd = parse_pnd(f[lvl.file_name(".PND")])
    lvl.pld = parse_pld(f[lvl.file_name(".PLD")], lvl.unparsed)
    for key, ending, parse in (("cl2", ".CL2", parse_cl2), ("pth", ".PTH", lambda d: parse_pth(d, lvl.W, lvl.H))):
        raw = f[lvl.file_name(ending)]
        try:
            v = parse(raw)
            if (write_cl2 if key == "cl2" else write_pth)(v) != raw:
                raise ValueError("not the same bytes back")
        except (ValueError, struct.error):
            v = {"raw": raw}
            lvl.unparsed.append(ending[1:])
        setattr(lvl, key, v)
    return lvl


def make_bind(members):
    """a BIND as the game's own are laid out (the port's tbmap::make_bind, the editor's bind_write)"""
    out = bytearray(b"BIND" + struct.pack("<I", len(members)) + bytes(40 * len(members)))
    for k, (name, data) in enumerate(members):
        nb = name.encode("latin-1")[:31]
        struct.pack_into("<32sII", out, 8 + k * 40, nb, len(out), len(data))
        out += data
        out += bytes(((len(out) + 3) & ~3) - len(out) + 4)
    return bytes(out)


def split_bind(d):
    if d[:4] != b"BIND":
        raise ValueError("no BIND")
    out = []
    for k in range(struct.unpack_from("<I", d, 4)[0]):
        name, off, size = struct.unpack_from("<32sII", d, 8 + k * 40)
        out.append((name.split(b"\0")[0].decode("latin-1"), bytes(d[off:off + size])))
    return out


def read_level(path):
    lvl = Level()
    if os.path.isdir(path):
        for n in sorted(os.listdir(path)):
            if n.upper().endswith(ORDER) and os.path.isfile(os.path.join(path, n)):
                with open(os.path.join(path, n), "rb") as f:
                    lvl.files[n] = f.read()
        return _parse_files(lvl)
    with zipfile.ZipFile(path) as z:
        infos = [i for i in z.infolist() if not i.is_dir()]
        names = [i.filename.replace("\\", "/") for i in infos]
        man = next(n for n in names if n.lower().rsplit("/", 1)[-1] == "manifest.json")
        top = man[:len(man) - len("manifest.json")]
        for i, n in zip(infos, names):
            if not n.startswith(top):
                continue
            rel, data = n[len(top):], z.read(i)
            lvl.zip_infos.append((rel, i.compress_type, i.date_time, i.external_attr))
            if rel.lower() == "manifest.json":
                lvl.manifest_raw, lvl.manifest = data, json.loads(data.decode("utf-8"))
            elif rel.lower() == "level.bind":
                lvl.as_bind, lvl.bind_raw = True, data
                lvl.files = dict(split_bind(data))
            elif rel.lower().startswith("level/"):
                lvl.files[rel[6:]] = data
            else:
                lvl.others[rel] = data
    return _parse_files(lvl)


def write_level(lvl, path):
    """A folder (the 7 files), or a .tbmap when the path ends so. An entry of the package that did not change gets
    the same bytes; the zip itself is written anew (same entries, order, dates and methods as the one read)."""
    files = lvl.level_files()
    if not path.lower().endswith(".tbmap"):
        os.makedirs(path, exist_ok=True)
        for n, b in files:
            with open(os.path.join(path, n), "wb") as f:
                f.write(b)
        return
    man = lvl.manifest_raw
    if man is None or json.loads(man.decode("utf-8")) != lvl.manifest:
        man = json.dumps(lvl.manifest, indent=2, ensure_ascii=False).encode("utf-8")
    entries = {"manifest.json": man}
    if lvl.as_bind:
        entries["level.bind"] = make_bind(files)
    else:
        entries.update({"level/" + n: b for n, b in files})
    entries.update(lvl.others)
    known = {rel: (ct, dt, ea) for rel, ct, dt, ea in lvl.zip_infos}
    order = [rel for rel, *_ in lvl.zip_infos if rel in entries] + [n for n in entries if n not in known]
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for rel in order:
            ct, dt, ea = known.get(rel, (zipfile.ZIP_STORED if rel == "music.mp3" else zipfile.ZIP_DEFLATED,
                                         (1980, 1, 1, 0, 0, 0), 0o644 << 16))
            info = zipfile.ZipInfo(rel, dt)
            info.compress_type, info.external_attr = ct, ea
            z.writestr(info, entries[rel])
    with open(path, "wb") as f:
        f.write(buf.getvalue())


def package_entries(path):
    """{entry name: bytes} of a folder's files or of a .tbmap's entries, to compare two of them"""
    if os.path.isdir(path):
        return {n: open(os.path.join(path, n), "rb").read() for n in sorted(os.listdir(path))
                if n.upper().endswith(ORDER) and os.path.isfile(os.path.join(path, n))}
    with zipfile.ZipFile(path) as z:
        return {i.filename: z.read(i) for i in z.infolist() if not i.is_dir()}


def summary(lvl):
    p, q = lvl.pnd, lvl.pld
    s = {"name": lvl.name, "W": lvl.W, "H": lvl.H, "models": len(p["models"]), "instances": len(p["instances"]),
         "extras": len(p["extras"]), "anim_frames": len(p["anim_frames"]), "anim_entries": len(p["anim"]),
         "pads": len(q["s0"].get("records", ())), "crate_zones": len(q["s3"].get("zones", ())),
         "units": len(q["s6"].get("units", ())), "outlines": len(q["s7"].get("outlines", ())),
         "teleports": len(q["s10"].get("records", ())), "routes": len(q["s16"].get("routes", ())),
         "cl2_shapes": len(lvl.cl2.get("shapes", ())), "unparsed": lvl.unparsed}
    for i in (1, 2, 4, 12, 14, 15):
        s[f"s{i}"] = len(q[f"s{i}"].get("records", ()))
    return s


def roundtrip(path, tmp):
    """read -> write -> compare every file; returns (ok, text)"""
    lvl = read_level(path)
    out = os.path.join(tmp, "rt.tbmap" if not os.path.isdir(path) else "rt")
    write_level(lvl, out)
    a, b = package_entries(path), package_entries(out)
    bad = [n for n in a if a[n] != b.get(n)] + [n for n in b if n not in a]
    whole = "" if os.path.isdir(path) else (", the zip too" if open(path, "rb").read() == open(out, "rb").read()
                                             else ", the zip's own bytes differ (its entries do not)")
    text = f"{len(a)} files identical{whole}" if not bad else f"DIFFERENT: {bad}"
    if lvl.unparsed:
        text += f"; kept raw: {', '.join(lvl.unparsed)}"
    return not bad, f"{lvl.name} {lvl.W}x{lvl.H}: {text}"


def main(argv):
    import tempfile
    if len(argv) >= 3 and argv[1] == "--roundtrip":
        ok = True
        for path in argv[2:]:
            with tempfile.TemporaryDirectory() as tmp:
                good, text = roundtrip(path, tmp)
            ok &= good
            print(("ok   " if good else "FAIL ") + path + ": " + text)
        sys.exit(0 if ok else 1)
    if len(argv) == 3 and argv[1] == "--show":
        print(json.dumps(summary(read_level(argv[2])), indent=1))
        return
    sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
