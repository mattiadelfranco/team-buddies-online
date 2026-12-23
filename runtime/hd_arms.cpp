// hd_arms.cpp - trial of the HD look (TB_HD): weapons, packs, shots and the like as the port's own drawings, in place of the
// game's few textured faces.
//
// TB_HD_ARMS names the file of the drawings (tools/hd_arms.py packs it); without it the game's own stay. Each one stands for a mesh
// of the game's, known by the hash of its data, and lies in that mesh's own axes: whatever the game does with the mesh, in a hand, on
// a back or turning on the ground, the drawing does too. The renderers have no depth buffer, so a drawing is a tree of planes: walked
// from where the camera is it gives the faces from far to near.
#include "hd_world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

namespace {

struct Look { u8 r, g, b, low, ink, team; }; // low: how light it is where it is turned away, of 255; team: 1 its cloth, 2 the darker one
struct Corner { float p[3], n[3], out[3]; }; // out: its way for the ink around the thing
struct Face { u8 look; bool turned; u16 n; u32 first; }; // turned: against its node's plane
struct Node { float n[3], d; int front, back; u32 first, faces; };
struct Arm {
    u32 hash = 0, at = 0; char tag[4] = {}; // of two things with one mesh: four letters of the name the loaded model keeps, `at` - 2 before it
    bool halo = false;                      // a white line around the black one
    HdArm when = HdArm::AMID;
    std::vector<Look> looks; std::vector<Corner> corners; std::vector<Face> faces; std::vector<Node> nodes; std::vector<u16> index;
};
std::vector<Arm> s_arms;
std::unordered_multimap<u32, int> s_by_hash;

struct Reader {
    const std::vector<u8>& d; size_t at = 0; bool ok = true;
    template <class T> T get() { T v{}; if (at + sizeof(T) > d.size()) ok = false; else { memcpy(&v, &d[at], sizeof(T)); at += sizeof(T); } return v; }
};

bool read(Reader& r, Arm& a) {
    a.hash = r.get<u32>(); a.at = r.get<u16>();
    for (char& c : a.tag) c = r.get<char>();
    const u16 flags = r.get<u16>();
    a.halo = flags & 1; a.when = flags & 2 ? HdArm::BELT : flags & 4 ? HdArm::LAST : HdArm::AMID;
    const int looks = r.get<u16>(), corners = r.get<u16>(), nodes = r.get<u16>();
    for (int i = 0; i < looks; i++) { Look l; l.r = r.get<u8>(); l.g = r.get<u8>(); l.b = r.get<u8>(); l.low = r.get<u8>(); l.ink = r.get<u8>(); l.team = l.ink >> 1 & 3; l.ink &= 1; a.looks.push_back(l); }
    for (int i = 0; i < corners; i++) {
        Corner c;
        for (float& v : c.p) v = r.get<s16>() / 16.f;
        for (float& v : c.n) v = r.get<s8>() / 127.f;
        for (float& v : c.out) v = r.get<s8>() / 64.f;
        a.corners.push_back(c);
    }
    for (int i = 0; i < nodes && r.ok; i++) {
        Node n;
        for (float& v : n.n) v = r.get<float>();
        n.d = r.get<float>();
        n.front = r.get<s16>(); n.back = r.get<s16>();
        n.faces = r.get<u16>(); r.get<u16>();
        n.first = (u32)a.faces.size();
        if (n.front >= nodes || n.back >= nodes || (n.front >= 0 && n.front <= i) || (n.back >= 0 && n.back <= i)) return false;
        for (u32 k = 0; k < n.faces && r.ok; k++) {
            const u8 look = r.get<u8>(), count = r.get<u8>();
            if ((look & 127) >= looks) return false;
            a.faces.push_back({(u8)(look & 127), (look & 128) != 0, count, (u32)a.index.size()});
            for (int j = 0; j < count; j++) { const u16 c = r.get<u16>(); if (c >= corners) return false; a.index.push_back(c); }
        }
        a.nodes.push_back(n);
    }
    return r.ok;
}

void load() {
    const char* name = getenv("TB_HD_ARMS");
    if (!name || !*name) return;
    std::vector<u8> d;
    if (FILE* f = fopen(name, "rb")) {
        u8 b[65536];
        for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) d.insert(d.end(), b, b + n);
        fclose(f);
    }
    Reader r{d};
    const u32 magic = r.get<u32>(), count = r.get<u32>();
    bool ok = r.ok && magic == 0x41484254u; // TBHA
    for (u32 i = 0; i < count && ok; i++) { s_arms.emplace_back(); ok = read(r, s_arms.back()); }
    if (!ok) { plog("hd arms: %s is not a file of drawings\n", name); s_arms.clear(); return; }
    for (size_t i = 0; i < s_arms.size(); i++) s_by_hash.insert({s_arms[i].hash, (int)i});
    plog("hd arms: %d drawings\n", (int)s_arms.size());
}

} // namespace

int hd_arm_of(u32 hash, u32 mesh) {
    static const bool once = (load(), true);
    (void)once;
    const auto r = s_by_hash.equal_range(hash);
    int first = -1;
    for (auto i = r.first; i != r.second; ++i) {
        const Arm& a = s_arms[(size_t)i->second];
        if (!a.at) return i->second;
        bool same = true;
        for (u32 k = 0; k < 4; k++) same = same && (char)mem_read8(mesh - a.at + 2 + k) == a.tag[k];
        if (same) return i->second;
        first = i->second;
    }
    return first;
}

HdArm hd_arm_when(int which) { return s_arms[(size_t)which].when; }

bool hd_arm_draw(int which, const HdArmView& v, std::vector<HdVertex>& out) {
    const Arm& a = s_arms[(size_t)which];
    double len[3];
    for (int r = 0; r < 3; r++) len[r] = std::sqrt(v.m[r][0] * v.m[r][0] + v.m[r][1] * v.m[r][1] + v.m[r][2] * v.m[r][2]);
    if (len[0] <= 0 || len[1] <= 0 || len[2] <= 0) return false;
    auto place = [&](const Corner& q, float grown, HdVertex& o) {
        double c[3];
        for (int r = 0; r < 3; r++) c[r] = v.m[r][0] * (q.p[0] + q.out[0] * grown) + v.m[r][1] * (q.p[1] + q.out[1] * grown) + v.m[r][2] * (q.p[2] + q.out[2] * grown) + v.at[r];
        if (c[2] < 16) return false;
        o.x = (float)(v.ox + c[0] * v.h / c[2] * v.wide); o.y = (float)(v.oy + c[1] * v.h / c[2]); o.w = (float)(c[2] / 4096);
        return true;
    };
    static std::vector<HdVertex> at, black, white; // the corners, and those of the lines around it
    static std::vector<float> light;               // how much a corner faces the light, 0..1
    const float black_w = v.ink / (float)len[2], white_w = black_w * 2.3f;
    const bool halo = a.halo && v.ink > 0;
    at.resize(a.corners.size()); light.resize(at.size());
    black.resize(at.size()); white.resize(at.size());
    for (size_t i = 0; i < at.size(); i++) {
        const Corner& q = a.corners[i];
        if (!place(q, 0, at[i]) || (v.ink > 0 && !place(q, black_w, black[i])) || (halo && !place(q, white_w, white[i]))) return false;
        black[i].r = 14; black[i].g = black[i].b = 13;
        white[i].r = white[i].g = white[i].b = 250;
        double n[3], l = 0, d = 0;
        for (int r = 0; r < 3; r++) { n[r] = (v.m[r][0] * q.n[0] + v.m[r][1] * q.n[1] + v.m[r][2] * q.n[2]) / len[r]; l += n[r] * n[r]; d += n[r] * v.light[r]; }
        const float t = std::clamp(((float)(d / std::sqrt(std::max(l, 1e-9))) + 0.35f) / 1.2f, 0.f, 1.f);
        light[i] = t * t * (3 - 2 * t);
    }
    auto fan = [&](const Face& f, const std::vector<HdVertex>& from) {
        for (u32 k = 2; k < f.n; k++) for (u32 j : {0u, k - 1, k}) out.push_back(from[a.index[f.first + j]]);
    };
    auto left_out = [&](const Face& f) { // of a belt, drawn in two halves: the other half
        if (v.turn == HdPacket::WHOLE) return false;
        double near_ = 0; // cut upright through the body, which stands along the mesh's x
        for (u32 k = 0; k < f.n; k++) { const float* p = a.corners[a.index[f.first + k]].p; near_ += p[1] * v.eye[1] + p[2] * v.eye[2]; }
        return (near_ < 0) != (v.turn == HdPacket::FAR_SIDE);
    };
    auto before = [&](const Node& n) { return n.n[0] * v.eye[0] + n.n[1] * v.eye[1] + n.n[2] * v.eye[2] > n.d; }; // the camera is on the side the plane looks to
    if (halo) for (const Node& n : a.nodes) {
        const bool front = before(n);
        for (u32 k = 0; k < n.faces; k++) { const Face& f = a.faces[n.first + k]; if (a.looks[f.look].ink && front == f.turned && !left_out(f)) fan(f, white); }
    }
    static std::vector<std::pair<int, bool>> todo; // node, its far side is done
    todo.assign(1, {0, false});
    while (!todo.empty()) {
        const auto [i, own] = todo.back();
        todo.pop_back();
        const Node& n = a.nodes[(size_t)i];
        const bool front = before(n);
        if (!own) {
            const int near_ = front ? n.front : n.back, far_ = front ? n.back : n.front;
            if (near_ >= 0) todo.push_back({near_, false});
            todo.push_back({i, true});
            if (far_ >= 0) todo.push_back({far_, false});
            continue;
        }
        for (int pass = 0; pass < 2; pass++) for (u32 k = 0; k < n.faces; k++) { // turned away: the line around it, by its far side grown
            const Face& f = a.faces[n.first + k];
            const Look& l = a.looks[f.look];
            const bool seen = front != f.turned;
            if (seen != (pass == 1) || left_out(f)) continue;
            if (!seen) { if (l.ink && v.ink > 0) fan(f, black); continue; }
            const size_t first = out.size();
            fan(f, at);
            size_t o = first;
            for (u32 t = 2; t < f.n; t++) for (u32 j : {0u, t - 1, t}) {
                const float low = l.low / 255.f, b = low + (1.03f - low) * light[a.index[f.first + j]];
                HdVertex& q = out[o++];
                auto u = [&](u8 c, int k) { return (u8)std::min(255.f, (v.flash ? 255 : l.team ? v.team[l.team - 1][k] : c) * b + 0.5f); };
                q.r = u(l.r, 0); q.g = u(l.g, 1); q.b = u(l.b, 2);
            }
        }
    }
    return true;
}
