// hd_buddies.mjs <buddy.js> <out.inc>: the HD buddies' pictures and the things they wear, for game/hd/buddies/hd_buddy.cpp,
// from the drawings' own code. Its canvas calls are run against a recorder: every fill and stroke becomes triangles on
// the picture (2048 x 1024, the body unrolled), in the order they are painted; equal ones are kept once, so kinds and
// teams share their faces. Colours that depend on the team stay names.
import fs from 'node:fs';
const [, , SRC, OUT] = process.argv;

// ------------------------------------------------------------ convex pieces
const area = p => { let a = 0; for (let i = 0; i < p.length; i++) { const q = p[(i + 1) % p.length]; a += p[i][0] * q[1] - q[0] * p[i][1]; } return a / 2; };
const ccw = p => area(p) < 0 ? [...p].reverse() : p;
const half = (p, a, b, keep = 1) => { // the part of a convex p left of a -> b (keep 1) or right of it
  const f = q => keep * ((b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0])), o = [];
  for (let i = 0; i < p.length; i++) { const s = p[i], e = p[(i + 1) % p.length], ds = f(s), de = f(e); if (ds >= 0) o.push(s); if (ds * de < 0) { const t = ds / (ds - de); o.push([s[0] + (e[0] - s[0]) * t, s[1] + (e[1] - s[1]) * t]); } }
  return o.length > 2 && Math.abs(area(o)) > .02 ? o : null; };
const meet = (p, c) => { for (let i = 0; i < c.length && p; i++) p = half(p, c[i], c[(i + 1) % c.length]); return p; }; // c counter-clockwise
const without = (p, c) => { const o = []; for (let i = 0; i < c.length && p; i++) { const q = half(p, c[i], c[(i + 1) % c.length], -1); if (q) o.push(q); p = half(p, c[i], c[(i + 1) % c.length]); } return o; };
const triangles = poly => { // of a simple polygon, by ears
  let p = ccw(poly.filter((q, i) => { const n = poly[(i + 1) % poly.length]; return Math.hypot(q[0] - n[0], q[1] - n[1]) > .01; })); const o = [];
  const X = (a, b, c) => (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
  while (p.length > 3) { let done = false;
    for (let i = 0; i < p.length; i++) { const a = p[(i + p.length - 1) % p.length], b = p[i], c = p[(i + 1) % p.length], x = X(a, b, c);
      if (Math.abs(x) < 1e-6) { p.splice(i, 1); done = true; break; }
      if (x < 0 || p.some(q => q !== a && q !== b && q !== c && X(a, b, q) >= 0 && X(b, c, q) >= 0 && X(c, a, q) >= 0)) continue;
      o.push([a, b, c]); p.splice(i, 1); done = true; break; }
    if (!done) { console.error('no ear', p.length); break; } }
  if (p.length === 3) o.push(p);
  return o.filter(t => Math.abs(area(t)) > .02); };

// ------------------------------------------------------------ the recorder
class Canvas2D {
  constructor() { this.m = [1, 0, 0, 1, 0, 0]; this.stack = []; this.clips = []; this.ops = []; this.path = []; this.fillStyle = '#000'; this.strokeStyle = '#000'; this.lineWidth = 1; this.lineCap = 'butt'; this.lineJoin = 'miter'; }
  save() { this.stack.push([this.m, this.clips, this.fillStyle, this.strokeStyle, this.lineWidth, this.lineCap, this.lineJoin]); }
  restore() { [this.m, this.clips, this.fillStyle, this.strokeStyle, this.lineWidth, this.lineCap, this.lineJoin] = this.stack.pop(); }
  mul(b) { const a = this.m; this.m = [a[0] * b[0] + a[2] * b[1], a[1] * b[0] + a[3] * b[1], a[0] * b[2] + a[2] * b[3], a[1] * b[2] + a[3] * b[3], a[0] * b[4] + a[2] * b[5] + a[4], a[1] * b[4] + a[3] * b[5] + a[5]]; }
  translate(x, y) { this.mul([1, 0, 0, 1, x, y]); } scale(x, y) { this.mul([x, 0, 0, y, 0, 0]); } rotate(a) { this.mul([Math.cos(a), Math.sin(a), -Math.sin(a), Math.cos(a), 0, 0]); }
  at(x, y) { const m = this.m; return [m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]]; }
  get k() { return Math.sqrt(Math.abs(this.m[0] * this.m[3] - this.m[1] * this.m[2])); }
  beginPath() { this.path = []; } get sub() { return this.path[this.path.length - 1]; }
  moveTo(x, y) { this.path.push({ p: [this.at(x, y)], closed: false, c: [x, y] }); }
  lineTo(x, y) { if (!this.sub) return this.moveTo(x, y); this.sub.p.push(this.at(x, y)); this.sub.c = [x, y]; }
  closePath() { if (this.sub) this.sub.closed = true; }
  curve(f, n) { for (let i = 1; i <= n; i++) this.lineTo(...f(i / n)); }
  quadraticCurveTo(a, b, x, y) { const [u, v] = this.sub.c, l = (Math.hypot(a - u, b - v) + Math.hypot(x - a, y - b)) * this.k; this.curve(t => [(1 - t) ** 2 * u + 2 * t * (1 - t) * a + t * t * x, (1 - t) ** 2 * v + 2 * t * (1 - t) * b + t * t * y], Math.max(3, Math.min(14, Math.ceil(Math.sqrt(l) * .7)))); }
  ellipse(x, y, rx, ry, r, a0, a1) { const n = Math.max(6, Math.min(40, Math.ceil(Math.sqrt(Math.max(rx, ry) * this.k) * 2.6 * Math.abs(a1 - a0) / 6.2832))), f = t => { const a = a0 + (a1 - a0) * t, c = rx * Math.cos(a), s = ry * Math.sin(a); return [x + c * Math.cos(r) - s * Math.sin(r), y + c * Math.sin(r) + s * Math.cos(r)]; };
    const full = Math.abs(a1 - a0) > 6.28; if (full) { this.moveTo(...f(0)); this.curve(f, n); this.sub.p.pop(); this.sub.closed = true; } else { this.lineTo(...f(0)); this.curve(f, n); } }
  arc(x, y, r, a0, a1) { this.ellipse(x, y, r, r, 0, a0, a1); }
  rect(x, y, w, h) { this.moveTo(x, y); this.lineTo(x + w, y); this.lineTo(x + w, y + h); this.lineTo(x, y + h); this.closePath(); }
  roundRect(x, y, w, h, r) { r = Math.min(r, w / 2, h / 2); const P = Math.PI; this.moveTo(x + r, y); this.arc(x + w - r, y + r, r, -P / 2, 0); this.arc(x + w - r, y + h - r, r, 0, P / 2); this.arc(x + r, y + h - r, r, P / 2, P); this.arc(x + r, y + r, r, P, 1.5 * P); this.closePath(); }
  put(pieces, style) { let o = pieces.map(ccw); for (const c of this.clips) o = o.flatMap(p => c.map(q => meet(p, q)).filter(Boolean));
    const E = [[0, 0], [2048, 0], [2048, 1024], [0, 1024]]; o = o.map(p => meet(p, E)).filter(Boolean);
    if (style.stops) for (const y of style.stops) o = o.flatMap(p => [half(p, [0, y], [1, y]), half(p, [0, y], [1, y], -1)].filter(Boolean));
    if (o.length) this.ops.push({ c: style.name || style, p: o }); }
  fill() { this.put(this.path.flatMap(s => triangles(s.p)), this.fillStyle); }
  clip(rule) { if (rule === 'evenodd') { const [a, b] = this.path.map(s => ccw(s.p)); this.clips = [...this.clips, without(a, b)]; } else this.clips = [...this.clips, this.path.flatMap(s => triangles(s.p)).map(ccw)]; }
  fillRect(x, y, w, h) { const k = this.path; this.path = []; this.rect(x, y, w, h); this.fill(); this.path = k; }
  strokeRect(x, y, w, h) { const k = this.path; this.path = []; this.rect(x, y, w, h); this.stroke(); this.path = k; }
  stroke() { const r = this.lineWidth * this.k / 2, o = [], disc = (c, n = 14) => o.push([...Array(n)].map((_, i) => [c[0] + r * Math.cos(i * 2 * Math.PI / n), c[1] + r * Math.sin(i * 2 * Math.PI / n)]));
    for (const s of this.path) { let p = s.p.filter((q, i) => !i || Math.hypot(q[0] - s.p[i - 1][0], q[1] - s.p[i - 1][1]) > .05); if (s.closed && p.length > 1 && Math.hypot(p[0][0] - p.at(-1)[0], p[0][1] - p.at(-1)[1]) < .05) p.pop();
      const n = p.length, m = s.closed ? n : n - 1; if (n < 2) continue;
      const dir = i => { const a = p[i], b = p[(i + 1) % n], l = Math.hypot(b[0] - a[0], b[1] - a[1]); return [(b[0] - a[0]) / l, (b[1] - a[1]) / l]; };
      const joint = i => { // both sides at corner i, or null where it turns sharply
        if (!s.closed && (i === 0 || i === n - 1)) return null; const a = dir((i + n - 1) % n), b = dir(i), c = a[0] * b[0] + a[1] * b[1]; if (c < .8) return null; const q = [-(a[1] + b[1]), a[0] + b[0]], k = r / (1 + c); return [q[0] * k, q[1] * k]; };
      for (let i = 0; i < m; i++) { const a = p[i], b = p[(i + 1) % n], d = dir(i), e = [-d[1] * r, d[0] * r], ja = joint(i) || e, jb = joint((i + 1) % n) || e; o.push([[a[0] + ja[0], a[1] + ja[1]], [a[0] - ja[0], a[1] - ja[1]], [b[0] - jb[0], b[1] - jb[1]], [b[0] + jb[0], b[1] + jb[1]]]); }
      for (let i = s.closed ? 0 : 1; i < (s.closed ? n : n - 1); i++) { if (joint(i)) continue; if (this.lineJoin === 'round') { disc(p[i]); continue; }
        const a = dir((i + n - 1) % n), b = dir(i), c = a[0] * b[0] + a[1] * b[1], x = a[0] * b[1] - a[1] * b[0], g = x > 0 ? -1 : 1, u = [-a[1] * r * g, a[0] * r * g], v = [-b[1] * r * g, b[0] * r * g], t = [p[i][0] + u[0], p[i][1] + u[1]], w = [p[i][0] + v[0], p[i][1] + v[1]];
        if (1 + c < .02) { o.push([p[i], t, w]); continue; } o.push([p[i], t, [p[i][0] + (u[0] + v[0]) / (1 + c), p[i][1] + (u[1] + v[1]) / (1 + c)], w]); }
      if (!s.closed && this.lineCap === 'round') { disc(p[0]); disc(p[n - 1]); } }
    this.put(o.filter(q => Math.abs(area(q)) > .02), this.strokeStyle); }
  createLinearGradient(x0, y0, x1, y1) { const s = []; return { get stops() { return s.slice(1, -1).map(q => y0 + (y1 - y0) * q[0]); }, get name() { return s[0][1] === '#8fb4c8' ? '@COLD' : '@FACE'; }, addColorStop: (a, c) => s.push([a, c]) }; }
}

// ------------------------------------------------------------ just enough of three.js for the things worn
class V3 { constructor(x = 0, y = 0, z = 0) { this.set(x, y, z); } set(x, y, z) { this.x = x; this.y = y; this.z = z; return this; } copy(o) { return this.set(o.x, o.y, o.z); } setScalar(s) { return this.set(s, s, s); } }
class Group { constructor() { this.children = []; this.position = new V3; this.rotation = new V3; this.scale = new V3(1, 1, 1); } add(o) { this.children.push(o); } }
class Geo { setAttribute(n, a) { this.v = a.a; } setIndex(i) { this.i = [...i]; } computeVertexNormals() {} }
const T = { Vector3: V3, Group, BufferGeometry: Geo, Float32BufferAttribute: class { constructor(a) { this.a = [...a]; } } };
let src = fs.readFileSync(SRC, 'utf8').replace(/^import .*$/gm, '').replace(/export const/g, 'const').replace(/export \{.*$/gm, '');
const cutout = (a, b) => { const i = src.indexOf(a), j = src.indexOf(b, i); if (i < 0 || j < 0) throw Error('not found: ' + a); src = src.slice(0, i) + src.slice(j); };
cutout('const hullM=', 'const flatten='); cutout('const flatten=', 'const loft='); cutout('const geo=(()', 'const SHOE='); cutout('const crateT=', 'const surf=' in {} ? '' : '// things worn'); cutout('// o: kind, team', 'const FX=');
src = src.slice(0, src.indexOf('const FX=')).replace("c===TEAM.yellow[0]?'#f4f4f0':undefined", "'@VEE'").replaceAll("c===TEAM.yellow[0]?'#f4f4f0':undefined", "'@VEE'");
src = src.replace(/const surf=[^\n]*\n/, m => m); if (!/const surf=/.test(src)) throw Error('surf');
const { PIC, FACE, WEAR, slit, palmG, thumbG, bootG, soleG, glintG, TEAM, loft, ring, surf, INK } = new Function('T', 'part', 'lit', src + '\nreturn {PIC,FACE,WEAR,slit,palmG,thumbG,bootG,soleG,glintG,TEAM,loft,ring,surf,INK};')(T, (geo, mat) => ({ geo, mat, position: new V3, rotation: new V3, scale: new V3(1, 1, 1), children: [] }), o => o);

// ------------------------------------------------------------ all pictures
const KINDS = ['trooper', 'hurt', 'commando', 'ninja', 'medic', 'stealth', 'superb', 'cyborg', // and the characters of the maps and missions
  'eskimo', 'legion', 'farmer', 'shepherd', 'yeti', 'baywatch', 'tarzan', 'hiker', 'hostage', 'scientist', 'alien'];
const FACES = ['calm', 'smirk', 'happy', 'focus', 'angry', 'scream', 'pain', 'sad', 'worry', 'laugh', 'cold', 'effort', 'sleep', 'ko'];
const BLINKS = ['calm', 'smirk', 'happy', 'focus']; // the faces at rest, with the eyes shut for a moment
const names = [...FACES, ...BLINKS.map(b => b + '_blink')];
const face = n => { const b = n.endsWith('_blink'), f = FACE[n.replace('_blink', '')]; return b ? { ...f, e: { k: 'down', ry: 60, v: (f.e.v || .585) - .012, x: f.e.x } } : f; };
const opTable = new Map, ops = [], pics = [];
let npts = 0;
const picture = draw => {
  const g = new Canvas2D; draw(g);
  pics.push(g.ops.map(o => { // points in eighths, each kept once
    const id = new Map, pts = [], idx = [];
    for (const p of o.p) { const q = p.map(v => { const x = Math.round(v[0] * 8), y = Math.round(v[1] * 8), s = x + ',' + y; if (!id.has(s)) { id.set(s, pts.length); pts.push([x, y]); } return id.get(s); }).filter((v, i, a) => v !== a[(i + 1) % a.length]);
      for (let i = 2; i < q.length; i++) if (q[0] !== q[i - 1] && q[i] !== q[0]) idx.push(q[0], q[i - 1], q[i]); }
    const key = o.c + '|' + pts + '|' + idx; if (!opTable.has(key)) { opTable.set(key, ops.length); ops.push({ c: o.c, pts, idx }); npts += pts.length; } return opTable.get(key); })); };
for (const k of KINDS) for (const n of names) picture(g => PIC[k](g, face(n), '@TEAM', '@DARK'));
// two signs over a buddy, 256 to a side: asleep and healed (the drawings' own, the letter's corners by hand)
const sign = (q, line, fill) => g => { g.lineJoin = 'round'; g.beginPath(); q.forEach(p => g.lineTo(...p)); g.closePath(); g.lineWidth = line; g.strokeStyle = INK; g.stroke(); g.fillStyle = fill; g.fill(); };
picture(sign([[58, 59], [198, 59], [198, 97], [112, 178], [201, 178], [201, 217], [53, 217], [53, 178], [139, 98], [58, 98]], 36, '#fff'));
picture(sign([[96, 28], [160, 28], [160, 96], [228, 96], [228, 160], [160, 160], [160, 228], [96, 228], [96, 160], [28, 160], [28, 96], [96, 96]], 20, '#e23a26'));
// ------------------------------------------------------------ things worn, in the body's own frame
const euler = r => { const [a, b, c, d, e, f] = [Math.cos(r.x), Math.sin(r.x), Math.cos(r.y), Math.sin(r.y), Math.cos(r.z), Math.sin(r.z)]; return [[c * e, -c * f, d], [a * f + b * e * d, a * e - b * f * d, -b * c], [b * f - a * e * d, b * e + a * f * d, a * c]]; };
const walk = (o, f, out) => { const R = euler(o.rotation), g = p => { const q = [p[0] * o.scale.x, p[1] * o.scale.y, p[2] * o.scale.z]; return f([0, 1, 2].map(i => R[i][0] * q[0] + R[i][1] * q[1] + R[i][2] * q[2] + [o.position.x, o.position.y, o.position.z][i])); };
  if (o.geo) { const v = []; for (let i = 0; i < o.geo.v.length; i += 3) v.push(g(o.geo.v.slice(i, i + 3))); out.push({ c: o.mat.color, a: o.mat.a ?? .8, v, i: o.geo.i }); } for (const c of o.children) walk(c, g, out); return out; };
const worn = KINDS.map(k => { const b = new Group; if (WEAR[k]) WEAR[k](b, '@TEAM', '@DARK'); return walk(b, p => p, []); });
// ice on a frozen one: spikes hanging from the hat's rim, at the sides and behind, and from below
worn.push([[-76, .70, .46], [-104, .72, .62], [-140, .70, .44], [178, .72, .6], [142, .70, .5], [106, .72, .42], [78, .70, .6], [-58, .22, .36], [-20, .19, .5], [22, .2, .34], [60, .22, .48], [118, .22, .4], [-118, .22, .46], [176, .2, .42]].map(([d, v, l], i) => {
  const g = loft([ring(5, .012, -l), ring(5, .075, -l * .45), ring(5, .13, 0), ring(5, .09, .07)]), p = surf(d, v, .07), q = []; for (let k = 0; k < g.v.length; k += 3) q.push([g.v[k] + p.x, g.v[k + 1] + p.y, g.v[k + 2] + p.z]);
  return { c: i % 3 ? '#bfe6fa' : '#dff3fc', a: .74, v: q, i: g.i }; }));
// what is inside the body comes out to its side: all of it is drawn before the body or after it
const wide = y => { const a = 1.28 - .72, b = -1.28 + .72 * .72, t = y > a ? (y - a) / .72 : y < b ? (b - y) / (.72 * .72) : 0; return .72 * Math.sqrt(Math.max(0, 1 - t * t)); };
for (const w of worn) for (const o of w) o.v = o.v.map(([x, y, z]) => { const r = Math.hypot(x, z), k = Math.max(1, (wide(y) + .004) / Math.max(r, .001)); return [x * k, y, z * k]; });
const plain = [palmG, thumbG, bootG, soleG, glintG].map(g => { const v = []; for (let i = 0; i < g.v.length; i += 3) v.push(g.v.slice(i, i + 3)); return { v, i: g.i, ...(g === glintG && { c: '#e8ecf4', a: .9 }) }; });

// ------------------------------------------------------------ out
const token = { '@TEAM': 1, '@DARK': 2, '@VEE': 3, '@FACE': 4, '@COLD': 5 };
const colour = c => { if (token[c]) return '0x' + (token[c] * 0x1000000).toString(16); const h = c.replace('#', ''), x = h.length === 3 ? [...h].map(d => d + d).join('') : h; if (!/^[0-9a-f]{6}$/i.test(x)) throw Error('colour ' + c); return '0x' + x; };
const rows = (a, n = 40) => { const o = []; for (let i = 0; i < a.length; i += n) o.push(a.slice(i, i + n).join(',')); return o.join(',\n'); };
let P = [], I = [], O = [], L = [], F = [];
for (const o of ops) { O.push(`{${colour(o.c)},${P.length / 2},${o.pts.length},${I.length},${o.idx.length}}`); P.push(...o.pts.flat()); I.push(...o.idx); }
for (const p of pics) { F.push(`{${L.length},${p.length}}`); L.push(...p); }
let WV = [], WI = [], WP = [], WK = [];
const solid = q => { const r = `{${colour(q.c || '#fff')},${(q.a || 0).toFixed(3)}f,${WV.length / 3},${q.v.length},${WI.length},${q.i.length}}`; WV.push(...q.v.flat().map(x => +x.toFixed(4) + (Number.isInteger(+x.toFixed(4)) ? '.f' : 'f'))); WI.push(...q.i); return r; };
for (const w of worn) { WK.push(`{${WP.length},${w.length}}`); WP.push(...w.map(solid)); }
const own = plain.map(solid);
fs.writeFileSync(OUT, `// made by tools/hd_buddies.mjs from the drawings (buddy.js): do not edit
enum { ${KINDS.map(k => 'K_' + k.toUpperCase()).join(', ')}, KIND_PICS, ICE = KIND_PICS }; // ICE: worn when frozen
enum { ASLEEP = KIND_PICS * ${names.length}, HEALED };
enum Mood : u8 { ${names.map(n => 'F_' + n.toUpperCase()).join(', ')}, MOODS };
static const u8 TEAMS[10][2][3] = {${['blue', 'brown', 'green', 'grey', 'orange', 'pink', 'purple', 'red', 'yellow', 'white'].map(t => '{' + TEAM[t].map(c => '{' + [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16)) + '}') + '}')}};
// what is painted: colour (a name above 0xFFFFFF), first point and count, first index and count
struct PaintOp { u32 colour; u32 p, np, i, ni; };
static const u16 OP_P[] = {\n${rows(P)}};
static const u16 OP_I[] = {\n${rows(I)}};
static const PaintOp OPS[] = {\n${rows(O, 6)}};
static const u16 PIC_OPS[] = {\n${rows(L)}};
static const u16 PICS[KIND_PICS * MOODS + 2][2] = {\n${rows(F, 12)}};
// things worn: colour, how dark away from the light, first corner and count, first index and count
struct Solid { u32 colour; float low; u32 v, nv, i, ni; };
static const float SOLID_V[] = {\n${rows(WV, 24)}};
static const u16 SOLID_I[] = {\n${rows(WI)}};
static const Solid WORN[] = {\n${rows(WP, 4)}};
static const u16 WORN_OF[KIND_PICS + 1][2] = {${WK}};
static const Solid PALM = ${own[0]}, THUMB = ${own[1]}, BOOT = ${own[2]}, SOLE = ${own[3]}, GLINT = ${own[4]};
`);
console.log(`${ops.length} paint ops for ${pics.length} pictures, ${P.length / 2} points, ${I.length / 3} triangles, ${WP.length} solids, ${(fs.statSync(OUT).size / 1024) | 0} KB of text`);
