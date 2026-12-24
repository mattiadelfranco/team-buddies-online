#!/usr/bin/env python3
"""
bigmap.py - a test level bigger than 64 x 64 tiles, made from a 64 x 64 one (built on tblevel.py, standard library).

    python3 bigmap.py <in.tbmap> <out.tbmap> --w 128 --h 128 --mode tile|center --id test.big128 --name "Big 128"
                      [--data /home/user/run/eddata] [--clamp]
    python3 bigmap.py --check <map.tbmap>         # the reader's own checks: round trip, counts, everything on the map

  --mode center   the original in the middle of a W x H map; around it flat ground at the height most common on the
                  original's edge, with its most common tile picture, walkable (PTH 0), no collision lines. Every
                  object, pad, crate zone, unit, outline, CL2 line and mission-script place moves with its ground.
  --mode tile     the original repeated (W / 64) x (H / 64) times: ground, objects, static extras, collision lines,
                  outlines and teleport zones in every copy; pads, base houses and flags, units, crate zones, finale
                  spots, items at the start, power-up points, computer posts and routes only in the first copy (the
                  one at tile 0, 0), so the level still has the original's teams.
  --data DIR      the level editor's data folder (estratto/BUDDIES.DAT.orig, SYS.BIN): the base map's mission
                  scripts are taken from the disc, moved, and put in the package as rules/<type>.bin (format 2).
                  A package that has rules/ of its own: those are moved. Neither: the scripts stay the base map's,
                  with places that are no longer right (a warning says so).
  --clamp         a world coordinate of an obstacle outline (PLD s7) or of a CL2 vertex that does not fit its s16 is
                  set to the nearest value that does (each one is reported). Without it: an error.

NOBODY KNOWS YET how the game will address a bigger map. Everything here goes through three functions, to be
changed when that is known:

    world_origin(W, H)      world coordinates of the map's low corner (tile 0, 0). Default: the map centred on
                            world 0: (-(W * 256), -(H * 256)); the game's 64 x 64 has (-0x4000, -0x4000).
    tile_index(x, z, W)     index of a tile in the tile table and in animation entries. Default z * W + x.
    half_index(hx, hz, W)   index of a half-tile in PLD s3 / s13. Default hz * 2W + hx.

The files are the 64 x 64 layouts scaled (tblevel.py): heights (W+1)(H+1), tiles W*H, surface map 2W*2H, PTH
2W*2H; CL2 sectors stay 8 tiles a side, (W/8) x (H/8) of them, numbered row * (W/8) + column (sector_index()).
Where a field cannot hold the bigger value the tool stops with an error that names the field.
The game refuses such a level today (runtime/tbmap_level.cpp): this is test data for a game that is not patched yet.
"""
import argparse
import copy
import json
import os
import re
import struct
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tblevel  # noqa: E402

TILE = 512              # world units a tile
SECTOR_TILES = 8        # a CL2 sector's side


# ---- the three addressing assumptions --------------------------------------------------------------------------
def world_origin(W, H):
    """world (x, z) of the map's low corner. ASSUMPTION: the map stays centred on world 0."""
    return -(W * TILE // 2), -(H * TILE // 2)


def tile_index(x, z, W):
    """ASSUMPTION: rows of W tiles"""
    return z * W + x


def half_index(hx, hz, W):
    """ASSUMPTION: rows of 2W half-tiles (PLD s3, s13)"""
    return hz * 2 * W + hx


def sector_index(col, row, W):
    """ASSUMPTION: CL2 sectors of 8 tiles, rows of W / 8 (8 x 8 of them, row * 8 + col, on a 64 x 64 map)"""
    return row * sector_cols(W) + col


def sector_cols(W):
    return -(-W // SECTOR_TILES)


# ---- every conversion, from those -------------------------------------------------------------------------------
class Move:
    """Takes coordinates of a src map (Ws x Hs) to a dst map (W x H) where src's tile (0, 0) lies on dst's tile
    (ox, oz). T = the tile grid: column x, row z, as the heightmap's."""

    def __init__(self, Ws, Hs, W, H, ox, oz):
        self.Ws, self.Hs, self.W, self.H, self.ox, self.oz = Ws, Hs, W, H, ox, oz
        so, do = world_origin(Ws, Hs), world_origin(W, H)
        self.dwx = do[0] - so[0] + ox * TILE        # world units from the middle of the map (PLD, CL2)
        self.dwz = do[1] - so[1] + oz * TILE

    def world(self, x, z):
        return x + self.dwx, z + self.dwz

    def inst(self, x, z):
        """PND instance / extra: 1/8 tile, T = (x / 8, H - z / 8)"""
        return x + 8 * self.ox, z + 8 * (self.H - self.Hs - self.oz)

    def half(self, hx, hz):
        """half-tiles from the low corner, not mirrored (PLD s10, the PTH's cells)"""
        return hx + 2 * self.ox, hz + 2 * self.oz

    def half_cell(self, idx):
        """a PLD s3 / s13 half-tile index"""
        hx, hz = self.half(idx % (2 * self.Ws), idx // (2 * self.Ws))
        return half_index(hx, hz, self.W)

    def tile(self, idx):
        """a tile index (animation entries)"""
        return tile_index(idx % self.Ws + self.ox, idx // self.Ws + self.oz, self.W)

    def script(self, unit, x, z):
        """a mission script's place: half-tiles (or tiles) from the low corner, z mirrored (2H - z, 2H - 1 - z...)"""
        k = 2 if unit == "half" else 1
        return x + k * self.ox, z + k * (self.H - self.Hs - self.oz)


def size_limits(W, H):
    """the fields that cannot address a W x H map at all, whatever is on it: [text]"""
    bad = []
    ox, oz = world_origin(W, H)
    for axis, lo, n in (("x", ox, W), ("z", oz, H)):
        if lo < -32768 or lo + n * TILE > 32768:
            bad.append(f"world {axis} (s16, 512 a tile: PLD s0 s1 s2 s4 s6 s7 s12 s14 s15 s16, CL2 vertices): the map "
                       f"spans {lo} to {lo + n * TILE}")
    if 4 * W * H > 65536:
        bad.append(f"PLD s3 / s13 half-tile index (u16): {4 * W * H} half-tiles")
    if W * H > 65536:
        bad.append(f"PND animation entry 'tile' (u16): {W * H} tiles")
    if sector_cols(W) * sector_cols(H) > 256:
        bad.append(f"CL2 sector (u8): {sector_cols(W) * sector_cols(H)} sectors of {SECTOR_TILES} tiles")
    if 8 * max(W, H) > 32767:
        bad.append("PND instance x / z (s16, 8 a tile)")
    if max(W, H) + 1 > 65535:
        bad.append("PND header width+1 / height+1 (u16)")
    return bad


# ---- building ---------------------------------------------------------------------------------------------------
BASE_MODEL = re.compile(r"(BSE|base_flag)", re.I)    # a team's house and flag pole (the editor's own test)


def pad_tiles(lvl):
    """the tiles (x, z) under the pads' pictures: 2 x 2 from the tile that holds an s0 record's corner, 3 x 3 when
    the pads stand as those of 3 x 3 crates do (the editor's tb_padart.pad_tiles)"""
    recs = lvl.pld["s0"].get("records", [])
    ox, oz = world_origin(lvl.W, lvl.H)
    size = 3 if recs and all(v % TILE == 384 for r in recs for v in (r["x"], r["z"])) else 2
    out = set()
    for r in recs:
        if r["x"] % TILE == r["z"] % TILE == (384 if size == 3 else 256):
            tx, tz = (r["x"] - ox) // TILE, (r["z"] - oz) // TILE
            out |= {(tx + a, tz + b) for a in range(size) for b in range(size)}
    return out


def plain_tile(lvl):
    """the most common tile record that is neither animated nor under a pad: the level's grass"""
    busy = {a["tile"] for a in lvl.pnd["anim"]} | {tile_index(x, z, lvl.W) for x, z in pad_tiles(lvl)}
    count = Counter()
    for i, t in enumerate(lvl.pnd["tiles"]):
        if i not in busy:
            count[(t["u"], t["v"], t["d"], t["clut"], t["colors"])] += 1
    u, v, d, clut, colors = count.most_common(1)[0][0]
    return {"u": u, "v": v, "d": d, "clut": clut, "colors": colors, "flag": 0}


def edge_height(lvl):
    """the most common height on the map's edge"""
    W, H, hm = lvl.W, lvl.H, lvl.pnd["heights"]
    edge = [hm[z * (W + 1) + x] for z in range(H + 1) for x in range(W + 1) if x in (0, W) or z in (0, H)]
    return Counter(edge).most_common(1)[0][0]


def blank(src, W, H, height, tile):
    """a W x H level with src's files, models and settings and nothing on it: flat, one tile, walkable"""
    dst = copy.copy(src)
    dst.files, dst.others, dst.manifest = dict(src.files), dict(src.others), copy.deepcopy(src.manifest)
    dst.unparsed, dst.zip_infos = [], list(src.zip_infos)
    p = src.pnd
    dst.pnd = {"W": W, "H": H, "models": list(p["models"]), "instances": [], "extras": [],
               "heights": [height] * ((W + 1) * (H + 1)), "intermediate": b"",
               "tiles": [dict(tile) for _ in range(W * H)], "surface": bytearray(4 * W * H),
               "anim_frames": [], "anim_frames_n": 0, "anim": [], "tail": p["tail"]}
    q = src.pld
    dst.pld = {"h0": q["h0"], "h1": q["h1"]}
    for i in range(17):
        s = q[f"s{i}"]
        if "raw" in s:
            if s["raw"] != b"\0\0\0\0":
                raise ValueError(f"PLD s{i} of the source is not read (kept raw): it cannot be moved")
            dst.pld[f"s{i}"] = {"raw": s["raw"]}
        else:
            dst.pld[f"s{i}"] = {k: ([] if isinstance(v, list) else v) for k, v in s.items()}
    for key, what in (("cl2", "CL2"), ("pth", "PTH")):
        if "raw" in getattr(src, key):
            raise ValueError(f"the source's {what} is not read (kept raw): it cannot be moved")
    dst.cl2 = {"shapes": [], "tail": src.cl2["tail"]}
    dst.pth = {"cells": bytearray(4 * W * H), "teleports": [{"id": l["id"], "entries": []} for l in src.pth["teleports"]],
               "tail": src.pth["tail"]}
    return dst


class Stretch(Move):
    """The src map cut along two columns and two rows of tiles (c1, c2) and pulled apart by g tiles at each cut: its
    corners go to the dst map's corners, its middle stays in the middle, the strips between repeat the tiles at
    the cut. A place moves with its piece; a line between two pieces gets longer."""

    def __init__(self, Ws, Hs, W, H, c1, c2):
        Move.__init__(self, Ws, Hs, W, H, 0, 0)
        self.c1, self.c2, self.gx, self.gz = c1, c2, (W - Ws) // 2, (H - Hs) // 2
        self.so, self.do = world_origin(Ws, Hs), world_origin(W, H)

    def sh(self, t, g):
        """tiles added to a place at tile t (a float)"""
        return g * ((t >= self.c1) + (t >= self.c2))

    def back(self, t, g, vert=False):
        """the src tile (or corner) of dst's tile (or corner) t"""
        for c, k in ((self.c1, 0), (self.c2, 1)):
            lo = c + k * g
            if t < lo + (1 if vert else 0):
                return t - k * g
            if t < lo + g:
                return c if vert else c - 1
        return t - 2 * g

    def world(self, x, z):
        tx, tz = (x - self.so[0]) / TILE, (z - self.so[1]) / TILE
        return x - self.so[0] + self.do[0] + TILE * self.sh(tx, self.gx), z - self.so[1] + self.do[1] + TILE * self.sh(tz, self.gz)

    def inst(self, x, z):
        tz = self.Hs - z / 8
        return x + 8 * self.sh(x / 8, self.gx), 8 * self.H - (8 * self.Hs - z) - 8 * self.sh(tz, self.gz)

    def half(self, hx, hz):
        return hx + 2 * self.sh(hx / 2, self.gx), hz + 2 * self.sh(hz / 2, self.gz)

    def tile(self, idx):
        x, z = idx % self.Ws, idx // self.Ws
        return tile_index(x + self.sh(x, self.gx), z + self.sh(z, self.gz), self.W)

    def script(self, unit, x, z):
        k = 2 if unit == "half" else 1
        tz = (k * self.Hs - 1 - z) / k
        return x + k * self.sh(x / k, self.gx), z + k * (self.H - self.Hs) - k * self.sh(tz, self.gz)


def stretch_ground(dst, src, mv):
    Ws, Hs, W, H = src.W, src.H, dst.W, dst.H
    sp, dp = src.pnd, dst.pnd
    for z in range(H + 1):
        sz = mv.back(z, mv.gz, True)
        for x in range(W + 1):
            dp["heights"][z * (W + 1) + x] = sp["heights"][sz * (Ws + 1) + mv.back(x, mv.gx, True)]
    for z in range(H):
        sz = mv.back(z, mv.gz)
        for x in range(W):
            dp["tiles"][tile_index(x, z, W)] = dict(sp["tiles"][tile_index(mv.back(x, mv.gx), sz, Ws)])
    for hz in range(2 * H):
        shz = 2 * mv.back(hz // 2, mv.gz) + hz % 2
        for hx in range(2 * W):
            shx = 2 * mv.back(hx // 2, mv.gx) + hx % 2
            dp["surface"][(2 * H - 1 - hz) * 2 * W + hx] = sp["surface"][(2 * Hs - 1 - shz) * 2 * Ws + shx]
            dst.pth["cells"][hz * 2 * W + hx] = src.pth["cells"][shz * 2 * Ws + shx]


def along_the_way(dst, notes):
    """things to meet between far bases: a crate zone (the game's default drops, red and blue) half way between each
    two neighbouring bases, and by each base a tank (the one the battle's crates build, else a baby tank)"""
    W, H, hm, pth = dst.W, dst.H, dst.pnd["heights"], dst.pth["cells"]

    def free(tx, tz):
        hs = {hm[(tz + b) * (W + 1) + tx + a] for a in range(-1, 3) for b in range(-1, 3)}
        return len(hs) == 1 and not any(pth[(2 * tz + b) * 2 * W + 2 * tx + a] for a in range(-2, 4) for b in range(-2, 4))

    def near(tx, tz):
        for r in range(12):
            for dz in range(-r, r + 1):
                for dx in range(-r, r + 1):
                    if max(abs(dx), abs(dz)) == r and 2 <= tx + dx < W - 3 and 2 <= tz + dz < H - 3 and free(tx + dx, tz + dz):
                        return tx + dx, tz + dz
        return None
    pads = sorted(((r["x"] + W * 256) // TILE, (r["z"] + H * 256) // TILE) for r in dst.pld["s0"]["records"])
    xs, zs = sorted({p[0] for p in pads}), sorted({p[1] for p in pads})
    mid = [((xs[0] + xs[-1]) // 2, z) for z in (zs[0], zs[-1])] + [(x, (zs[0] + zs[-1]) // 2) for x in (xs[0], xs[-1])]
    for t in mid:
        at = near(*t)
        if at:
            dst.pld["s3"]["zones"].append({"cells": [half_index(2 * at[0] + a, 2 * at[1] + b, W) for b in (0, 1) for a in (0, 1)], "pad": b""})
            notes.add("along the way: a crate zone at tile %d, %d" % at)
    for px, pz in pads:
        at = near(px + (3 if px < W // 2 else -3), pz + (3 if pz < H // 2 else -3))
        if at:
            dst.pnd["extras"].append({"u0": 0, "u1": 0, "x": 8 * at[0] + 4, "alt": 16, "z": 8 * (H - at[1]) - 4, "type": 6, "u6": 0,
                                      "rot": 0, "team": 0, "flags": 1})
            notes.add("along the way: a tank at tile %d, %d" % at)


def stamp(dst, src, ox, oz, full, notes, mv=None):
    """src onto dst with its tile (0, 0) at (ox, oz). full: with its teams (pads, base houses, units, crate zones
    and the other things a level has once); else only ground, objects, extras, collision and teleports."""
    Ws, Hs, W, H = src.W, src.H, dst.W, dst.H
    stretched = mv is not None
    mv = mv or Move(Ws, Hs, W, H, ox, oz)
    sp, dp = src.pnd, dst.pnd
    pads = set()
    if stretched:
        stretch_ground(dst, src, mv)
    else:
        # ground
        for z in range(Hs + 1):
            row = sp["heights"][z * (Ws + 1):(z + 1) * (Ws + 1)]
            at = (z + oz) * (W + 1) + ox
            dp["heights"][at:at + Ws + 1] = row
        pads = pad_tiles(src) if not full else set()
        grass = plain_tile(src) if pads else None
        for z in range(Hs):
            for x in range(Ws):
                t = sp["tiles"][tile_index(x, z, Ws)]
                dp["tiles"][tile_index(x + ox, z + oz, W)] = dict(grass if (x, z) in pads else t)
        for r in range(2 * Hs):                         # surface map: rows from the south
            hz = 2 * Hs - 1 - r
            hx2, hz2 = mv.half(0, hz)
            at = (2 * H - 1 - hz2) * 2 * W + hx2
            dp["surface"][at:at + 2 * Ws] = sp["surface"][r * 2 * Ws:(r + 1) * 2 * Ws]
        for hz in range(2 * Hs):                        # PTH: rows from the north
            hx2, hz2 = mv.half(0, hz)
            at = hz2 * 2 * W + hx2
            dst.pth["cells"][at:at + 2 * Ws] = src.pth["cells"][hz * 2 * Ws:(hz + 1) * 2 * Ws]
    # animated tiles: the copy gets frames of its own (the game recolours a pad's frames, not its tiles)
    f0 = len(dp["anim_frames"])
    dp["anim_frames"] += [dict(f) for f in sp["anim_frames"]]
    for a in sp["anim"]:
        if (a["tile"] % Ws, a["tile"] // Ws) in pads:
            continue                                # a pad's arrows where this copy has no pad
        dp["anim"].append(dict(a, tile=mv.tile(a["tile"]), first_frame=a["first_frame"] + f0))
    # objects
    for r in sp["instances"]:
        if not full and BASE_MODEL.match(tblevel.model_name(sp["models"][r["model"]])):
            continue
        x, z = mv.inst(r["x"], r["z"])
        dp["instances"].append(dict(r, x=x, z=z))
    for r in sp["extras"]:
        x, z = mv.inst(r["x"], r["z"])
        dp["extras"].append(dict(r, x=x, z=z))
    # placements
    sq, dq = src.pld, dst.pld

    def moved_points(pts, what):
        out = []
        for k, w in enumerate(pts):
            x, z = mv.world(w["x"], w["z"])
            n = dict(w, x=x, z=z)
            if (w["dir_x"], w["dir_z"]) == (w["x"] >> 8, w["z"] >> 8):      # an open line's "direction" is its place
                n["dir_x"], n["dir_z"] = x >> 8, z >> 8
            out.append(n)
        return out

    n7, n10 = len(dq["s7"]["outlines"]), len(dq["s10"]["records"])
    dq["s7"]["outlines"] += [moved_points(o, "s7") for o in sq["s7"]["outlines"]]
    for r in sq["s10"]["records"]:
        x0, z0 = mv.half(r["x0"], r["z0"])
        x1, z1 = mv.half(r["x1"], r["z1"])
        dq["s10"]["records"].append(dict(r, dest=r["dest"] + n10, x0=x0, z0=z0, x1=x1, z1=z1))
    if full:
        for i in (0, 1, 2, 4, 12, 14, 15):
            for r in sq[f"s{i}"]["records"]:
                x, z = mv.world(r["x"], r["z"])
                dq[f"s{i}"]["records"].append(dict(r, x=x, z=z))
        dq["s3"]["zones"] += [{"cells": [mv.half_cell(c) for c in zn["cells"]], "pad": zn["pad"]} for zn in sq["s3"]["zones"]]
        dq["s13"]["cells"] += [mv.half_cell(c) for c in sq["s13"]["cells"]]
        dq["s6"]["extra"] = sq["s6"]["extra"]
        for u in sq["s6"]["units"]:
            x, z = mv.world(u["x"], u["z"])
            dq["s6"]["units"].append(dict(u, x=x, z=z))
        dq["s16"]["routes"] += [{"open": r["open"], "points": moved_points(r["points"], "s16")} for r in sq["s16"]["routes"]]
        for l, sl in zip(dst.pth["teleports"], src.pth["teleports"]):
            l["entries"] += [dict(e) for e in sl["entries"]]
    elif any(v >> 5 for v in src.pth["cells"]):
        raise ValueError("PTH cell bits 5-7 (teleport zone, 3 bits: 7 zones, 8 lists): the copies' zones cannot have "
                         "numbers of their own")
    # collision lines
    aligned = not stretched and ox % SECTOR_TILES == 0 and oz % SECTOR_TILES == 0
    if not aligned and src.cl2["shapes"]:
        notes.add("CL2: the copy is not on a multiple of 8 tiles, so each edge is listed in every sector its box "
                  "touches within 256 units (the editor's rule; the game's own files list fewer)")
    for s in src.cl2["shapes"]:
        verts = []
        for v in s["verts"]:
            x, z = mv.world(v["x"], v["z"])
            verts.append(dict(v, x=x, z=z))
        if aligned:
            lists = []
            for l in s["lists"]:
                c, r = l["sector"] % sector_cols(Ws), l["sector"] // sector_cols(Ws)
                lists.append({"u0": l["u0"], "outline": l["outline"] + n7, "edges": [dict(e) for e in l["edges"]],
                              "sector": sector_index(c + ox // SECTOR_TILES, r + oz // SECTOR_TILES, W)})
        else:
            lists = resector(verts, s, n7, W, H)
        dst.cl2["shapes"].append({"outline": s["outline"] + n7, "verts": verts, "normals": [dict(n) for n in s["normals"]],
                                  "lists": sorted(lists, key=lambda l: l["sector"])})


def resector(verts, shape, n7, W, H):
    """a shape's sector lists made again for its new place: every edge in each sector its box is within 256 units of"""
    wo, side, margin = world_origin(W, H), SECTOR_TILES * TILE, 256
    w_of = {}
    for l in shape["lists"]:
        for e in l["edges"]:
            w_of[(e["a"], e["b"])] = e["w"]
    lists = {}
    for (a, b), w in sorted(w_of.items()):
        x0, x1 = sorted((verts[a]["x"], verts[b]["x"]))
        z0, z1 = sorted((verts[a]["z"], verts[b]["z"]))
        for r in range(sector_cols(H)):
            for c in range(sector_cols(W)):
                sx, sz = c * side + wo[0], r * side + wo[1]
                if x1 >= sx - margin and x0 < sx + side + margin and z1 >= sz - margin and z0 < sz + side + margin:
                    lists.setdefault(sector_index(c, r, W), []).append({"a": a, "b": b, "w": w})
    return [{"u0": 0, "sector": k, "outline": shape["outline"] + n7, "edges": v} for k, v in lists.items()]


def set_flags(lvl, tiles):
    """the diagonal flag of these tiles (x, z) from the heights: 3 when |h(NW) - h(SE)| > |h(NE) - h(SW)|, else 0
    (docs/FORMATS.md; true of 99% of the game's tiles)"""
    W, hm = lvl.W, lvl.pnd["heights"]
    for x, z in tiles:
        nw, ne, sw, se = (hm[(z + b) * (W + 1) + x + a] for b in (0, 1) for a in (0, 1))
        lvl.pnd["tiles"][tile_index(x, z, W)]["flag"] = 3 if abs(nw - se) > abs(ne - sw) else 0


def clamp_world(lvl, notes):
    """--clamp: outline points and CL2 vertices outside an s16 put on its edge"""
    n = 0
    for rows in [o for o in lvl.pld["s7"]["outlines"]] + [s["verts"] for s in lvl.cl2["shapes"]]:
        for w in rows:
            for k in ("x", "z"):
                if not -32768 <= w[k] <= 32767:
                    w[k] = max(-32768, min(32767, w[k]))
                    n += 1
    if n:
        notes.add(f"--clamp: {n} world coordinates of PLD s7 outline points / CL2 vertices were past an s16 and are "
                  "now -32768 or 32767 (their dir / dist fields were not made again)")


# ---- mission scripts --------------------------------------------------------------------------------------------
# which script slot a BATTLE SELECT map uses per battle type (the editor's tb_mission.MISSION_SLOTS, battle types
# only: 1 deathmatch, 2 capture, 3 domination, 4 bombball); the script is DAT entry 558 + slot
BATTLES = {1: "deathmatch", 2: "capture", 3: "domination", 4: "bombball"}
MAP_SLOTS = {0: [(1, 1)], 6: [(1, 8)], 8: [(1, 11)], 11: [(1, 15)], 17: [(1, 22)], 21: [(1, 27)], 25: [(1, 32)],
             31: [(1, 39)], 34: [(4, 42)], 35: [(3, 43)], 36: [(3, 44)], 37: [(3, 45)], 38: [(2, 46)], 39: [(2, 47)],
             40: [(2, 48)], 41: [(2, 49)], 42: [(4, 50)], 43: [(4, 51)], 44: [(4, 52)], 45: [(3, 53)]}


def disc_script(data, slot):
    """a slot's mission script from the disc: its sector and size are in SYS.BIN's resource table (0x800450E4,
    id 0x22F + slot), as the editor's tb_mission.disc_bytes reads it"""
    with open(os.path.join(data, "estratto", "SYS.BIN"), "rb") as f:
        sysb = f.read()
    sec, size = struct.unpack_from("<II", sysb, 0x800450E4 - 0x80038F80 + (0x22F + slot) * 8)
    with open(os.path.join(data, "estratto", "BUDDIES.DAT.orig"), "rb") as f:
        f.seek(sec * 2048)
        return f.read(size)


def move_script(raw, mv):
    m = tblevel.parse_mission(raw)
    n = 0
    for r in m["records"]:
        for unit, ix, iz in tblevel.mission_places(r):
            r["words"][ix], r["words"][iz] = mv.script(unit, r["words"][ix], r["words"][iz])
            n += 1
    return tblevel.write_mission(m), n


def scripts(dst, base, mv, data, notes):
    """the package's rules/<type>.bin moved; without any, the base map's own from the disc"""
    own = [n for n in dst.others if re.fullmatch(r"rules/(deathmatch|bombball|domination|capture)\.bin", n)]
    todo = {n: dst.others[n] for n in own}
    if not own and data and os.path.exists(os.path.join(data, "estratto", "SYS.BIN")):
        for kind, slot in MAP_SLOTS.get(base, []):
            todo[f"rules/{BATTLES[kind]}.bin"] = disc_script(data, slot)
    if not todo:
        notes.add("mission scripts: none in the package and no --data to take the base map's from: their places "
                  "(crate zones a rule starts, objects, zones) are NOT moved")
        return
    for n, raw in todo.items():
        dst.others[n], k = move_script(raw, mv)
        notes.add(f"{n}: {k} places moved" + ("" if n in own else " (the base map's script, from the disc)"))
    dst.manifest["format"] = 2
    notes.add("battle types the base map has no script of its own for take another map's script: not moved")


# ---- the two modes ----------------------------------------------------------------------------------------------
def make(src, W, H, mode, notes):
    Ws, Hs = src.W, src.H
    if W < Ws or H < Hs:
        raise ValueError(f"the map is {Ws} x {Hs}: no smaller one is made")
    bad = size_limits(W, H)
    if bad:
        raise ValueError("a %d x %d map cannot be written:\n  " % (W, H) + "\n  ".join(bad))
    if mode == "center":
        if (W - Ws) % 2 or (H - Hs) % 2:
            raise ValueError("--mode center: W - 64 and H - 64 even, so that the original is on whole tiles")
        ox, oz = (W - Ws) // 2, (H - Hs) // 2
        if os.environ.get("BIGMAP_AT"): ox, oz = [int(v) for v in os.environ["BIGMAP_AT"].split(",")]   # test: the copy at this tile
        dst = blank(src, W, H, edge_height(src), plain_tile(src))
        stamp(dst, src, ox, oz, True, notes)
        ring = {(x, z) for x in range(W) for z in range(H) if not (ox <= x < ox + Ws and oz <= z < oz + Hs)
                and ox - 1 <= x <= ox + Ws and oz - 1 <= z <= oz + Hs}
        set_flags(dst, ring)                        # the new tiles that touch the original's edge may slope
        first = Move(Ws, Hs, W, H, ox, oz)
    elif mode == "tile":
        if W % Ws or H % Hs:
            raise ValueError(f"--mode tile: W and H multiples of {Ws} and {Hs}")
        dst = blank(src, W, H, 0, plain_tile(src))
        for j in range(H // Hs):
            for i in range(W // Ws):
                stamp(dst, src, i * Ws, j * Hs, i == j == 0, notes)
        if W > Ws or H > Hs:
            notes.add("tile: where two copies meet the shared row of heights is the later copy's (its first row), so "
                      "the earlier copy's last tiles slope to it; lines that ended at the map's edge now end inside")
        first = Move(Ws, Hs, W, H, 0, 0)
    elif mode == "stretch":
        if (W - Ws) % 2 or (H - Hs) % 2:
            raise ValueError("--mode stretch: W - 64 and H - 64 even")
        first = Stretch(Ws, Hs, W, H, 24, 40)
        dst = blank(src, W, H, 0, plain_tile(src))
        stamp(dst, src, 0, 0, True, notes, first)
        along_the_way(dst, notes)
    else:
        raise ValueError("--mode tile, center or stretch")
    return dst, first


# ---- checks -----------------------------------------------------------------------------------------------------
def check(lvl, scripts_too=True):
    """everything the level places is on the map and names something that is there: ([error], [remark])"""
    W, H, p, q = lvl.W, lvl.H, lvl.pnd, lvl.pld
    wo = world_origin(W, H)
    x0, z0, x1, z1 = wo[0], wo[1], wo[0] + W * TILE, wo[1] + H * TILE
    bad, info = [], []

    def world(what, x, z, slack=0):
        if not (x0 - slack <= x <= x1 + slack and z0 - slack <= z <= z1 + slack):
            bad.append(f"{what}: world ({x}, {z}) is off the map ({x0}..{x1}, {z0}..{z1})")

    for k, r in enumerate(p["instances"]):
        if not (-16 <= r["x"] <= 8 * W + 16 and -16 <= r["z"] <= 8 * H + 16):
            bad.append(f"PND instance {k}: ({r['x']}, {r['z']}) is off the map")
        if r["model"] >= len(p["models"]):
            bad.append(f"PND instance {k}: no model {r['model']}")
    for k, r in enumerate(p["extras"]):
        if not (-16 <= r["x"] <= 8 * W + 16 and -16 <= r["z"] <= 8 * H + 16):
            bad.append(f"PND extra {k}: ({r['x']}, {r['z']}) is off the map")
    for k, a in enumerate(p["anim"]):
        if a["tile"] >= W * H or a["first_frame"] + a["n_frames"] > len(p["anim_frames"]):
            bad.append(f"PND animation entry {k}: tile {a['tile']} or its frames are not there")
    for i in (0, 1, 2, 4, 12, 14, 15):
        for k, r in enumerate(q[f"s{i}"].get("records", [])):
            world(f"PLD s{i} record {k}", r["x"], r["z"])
    for k, r in enumerate(q["s0"].get("records", [])):
        world(f"PLD s0 pad {k} far corner", r["x"] + r["w"], r["z"] + r["h"])
    for k, zn in enumerate(q["s3"].get("zones", [])):
        if any(c >= 4 * W * H for c in zn["cells"]):
            bad.append(f"PLD s3 zone {k}: a half-tile past the map")
    if any(c >= 4 * W * H for c in q["s13"].get("cells", [])):
        bad.append("PLD s13: a half-tile past the map")
    routes = len(q["s16"].get("routes", []))
    for k, u in enumerate(q["s6"].get("units", [])):
        world(f"PLD s6 unit {k}", u["x"], u["z"])
        if u["route"] > routes:
            bad.append(f"PLD s6 unit {k}: no route {u['route']}")
    outside = 0
    outl = q["s7"].get("outlines", [])
    for k, o in enumerate(outl):
        if not 0 < len(o) <= 255:
            bad.append(f"PLD s7 outline {k}: {len(o)} points (a CL2 edge names them with a byte)")
        outside += sum(not (x0 <= w["x"] <= x1 and z0 <= w["z"] <= z1) for w in o)
    if outside:
        info.append(f"{outside} outline points (PLD s7) lie outside the map, as some of the game's own do")
    for k, r in enumerate(q["s16"].get("routes", [])):
        for w in r["points"]:
            world(f"PLD s16 route {k}", w["x"], w["z"])
    n10 = len(q["s10"].get("records", []))
    for k, r in enumerate(q["s10"].get("records", [])):
        if r["dest"] >= n10 or not (0 <= r["x0"] <= r["x1"] <= 2 * W and 0 <= r["z0"] <= r["z1"] <= 2 * H):
            bad.append(f"PLD s10 teleport {k}: off the map or to a zone that is not there")
    cols, rows = sector_cols(W), sector_cols(H)
    for k, s in enumerate(lvl.cl2.get("shapes", [])):
        if s["outline"] >= len(outl):
            bad.append(f"CL2 shape {k}: no outline {s['outline']}")
            continue
        n = len(outl[s["outline"]])
        for v in s["verts"]:
            world(f"CL2 shape {k} vertex", v["x"], v["z"], 256)
        for l in s["lists"]:
            if l["sector"] >= cols * rows or l["outline"] != s["outline"]:
                bad.append(f"CL2 shape {k}: sector {l['sector']} of {cols * rows}, or another outline")
                continue
            c, r = l["sector"] % cols, l["sector"] // cols
            sx, sz = c * SECTOR_TILES * TILE + x0, r * SECTOR_TILES * TILE + z0
            for e in l["edges"]:
                if e["a"] >= len(s["verts"]) or e["b"] >= len(s["verts"]) or (e["w"] & 255) >= n or (e["w"] >> 8) >= n:
                    bad.append(f"CL2 shape {k}: an edge on a missing vertex or outline point")
                    continue
                a, b = s["verts"][e["a"]], s["verts"][e["b"]]
                ex0, ex1 = sorted((a["x"], b["x"]))
                ez0, ez1 = sorted((a["z"], b["z"]))
                if not (ex1 >= sx - 256 and ex0 < sx + 4096 + 256 and ez1 >= sz - 256 and ez0 < sz + 4096 + 256):
                    bad.append(f"CL2 shape {k}: edge {e['a']}-{e['b']} is not near its sector {l['sector']}")
    for l in lvl.pth.get("teleports", []):
        for e in l["entries"]:
            if e["zone"] > 7:
                bad.append("PTH teleport list: zone past 7")
    # two things the game's own levels have, that only hold when the mirrored and the unmirrored coordinates agree:
    # an object's altitude is the ground's height under it, and a pad lies on flat ground
    hm = p["heights"]

    def ground(tx, tz):
        i, j = max(0, min(int(tx), W - 1)), max(0, min(int(tz), H - 1))
        u, v = min(max(tx - i, 0), 1), min(max(tz - j, 0), 1)
        return ((hm[j * (W + 1) + i] * (1 - u) + hm[j * (W + 1) + i + 1] * u) * (1 - v)
                + (hm[(j + 1) * (W + 1) + i] * (1 - u) + hm[(j + 1) * (W + 1) + i + 1] * u) * v)
    if p["instances"]:
        off = [abs(r["alt"] - ground(r["x"] / 8, H - r["z"] / 8)) for r in p["instances"]]
        info.append(f"objects: |altitude - ground under it| is {sum(off) / len(off):.2f} on average, {max(off):.1f} at "
                    "most (8 = one tile)")
    pads = q["s0"].get("records", [])
    if pads:
        flat = 0
        for r in pads:
            c = [ground((r["x"] + a - x0) / TILE, (r["z"] + b - z0) / TILE) for a in (0, r["w"]) for b in (0, r["h"])]
            flat += max(c) - min(c) < 0.01
        info.append(f"pads: {flat} of {len(pads)} lie on flat ground")
    cells, surf = lvl.pth.get("cells"), p["surface"]
    if cells:       # the surface map (rows from the south) says what the PTH's low half byte says (rows from the north)
        special = [(hz, hx) for hz in range(2 * H) for hx in range(2 * W) if cells[hz * 2 * W + hx] & 15 and not cells[hz * 2 * W + hx] & 0x10]
        same = sum(surf[(2 * H - 1 - hz) * 2 * W + hx] & 15 == cells[hz * 2 * W + hx] & 15 for hz, hx in special)
        if special:
            info.append(f"ground types: the surface map agrees with the PTH on {same} of {len(special)} half-tiles of "
                        "water, lava, snow...")
    if scripts_too:
        for n, raw in sorted(lvl.others.items()):
            if n.startswith("rules/"):
                for r in tblevel.parse_mission(raw)["records"]:
                    for unit, ix, iz in tblevel.mission_places(r):
                        k = 2 if unit == "half" else 1
                        if not (0 <= r["words"][ix] <= k * W and 0 <= r["words"][iz] <= k * H):
                            bad.append(f"{n}: a type {r['type']} record's place ({r['words'][ix]}, {r['words'][iz]}) is off the map")
    return bad, info


def report(path):
    """--check: round trip, counts, everything on the map. Returns True when all is well."""
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        ok, text = tblevel.roundtrip(path, tmp)
    print(("ok   " if ok else "FAIL ") + "round trip: " + text)
    lvl = tblevel.read_level(path)
    s = tblevel.summary(lvl)
    print("     " + ", ".join(f"{k} {v}" for k, v in s.items() if k not in ("name", "unparsed")))
    sizes = {n: len(b) for n, b in lvl.level_files()}
    print("     files: " + ", ".join(f"{n} {v}" for n, v in sizes.items()) + f"; BIND {len(tblevel.make_bind(lvl.level_files()))} bytes")
    bad, info = check(lvl)
    for t in info:
        print("     note: " + t)
    for t in bad[:20]:
        print("FAIL " + t)
    if len(bad) > 20:
        print(f"FAIL ... and {len(bad) - 20} more")
    if not bad:
        print(f"ok   every coordinate is on the {lvl.W} x {lvl.H} map (world {world_origin(lvl.W, lvl.H)} to "
              f"{tuple(-v for v in world_origin(lvl.W, lvl.H))})")
    return ok and not bad


def main(argv):
    if len(argv) == 3 and argv[1] == "--check":
        sys.exit(0 if report(argv[2]) else 1)
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src")
    ap.add_argument("out")
    ap.add_argument("--w", type=int, required=True)
    ap.add_argument("--h", type=int, required=True)
    ap.add_argument("--mode", choices=("tile", "center", "stretch"), required=True)
    ap.add_argument("--id", required=True)
    ap.add_argument("--name", default="")
    ap.add_argument("--data", default="/home/user/run/eddata" if os.path.isdir("/home/user/run/eddata") else "")
    ap.add_argument("--clamp", action="store_true")
    a = ap.parse_args(argv[1:])
    if not re.fullmatch(r"[a-z0-9._-]{1,64}", a.id):
        sys.exit("--id: a-z 0-9 . - _ only, at most 64")
    if not a.out.lower().endswith(".tbmap"):
        sys.exit("the output is a .tbmap")
    src = tblevel.read_level(a.src)
    if src.manifest is None:
        sys.exit("the input is a .tbmap (its manifest names the base map)")
    if src.unparsed:
        sys.exit("not read as documented, so it cannot be moved: " + ", ".join(src.unparsed))
    notes = set()
    try:
        dst, first = make(src, a.w, a.h, a.mode, notes)
        scripts(dst, src.manifest.get("base"), first, a.data, notes)
        if a.clamp:
            clamp_world(dst, notes)
        dst.manifest.update(id=a.id, name=a.name or f"{src.manifest.get('name', src.name)} {a.w}x{a.h}",
                            description=f"{a.w} x {a.h} tiles ({a.mode}) made from {src.manifest.get('id', src.name)} by "
                                        "bigmap.py: test data, no released game reads it")
        tblevel.write_level(dst, a.out)
    except ValueError as e:
        hint = "" if a.clamp or "(s16)" not in str(e) or not re.search(r"s7|CL2", str(e)) else \
            "\n(--clamp puts outline points and CL2 vertices that are past an s16 on its edge)"
        sys.exit(f"bigmap: {e}{hint}")
    print(f"wrote {a.out}: {a.w} x {a.h}, {a.mode}, id {a.id}, {os.path.getsize(a.out)} bytes")
    for t in sorted(notes):
        print("note: " + t)
    if not report(a.out):
        sys.exit(1)


if __name__ == "__main__":
    main(sys.argv)
