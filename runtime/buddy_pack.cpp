// buddy_pack.cpp - reads and checks a Buddy pack (buddy_pack.h). Whatever is wrong in one refuses all of it.
#include "buddy_pack.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "buddy_share.h"
#include "hd_buddy.h"
#include "platform_common.h"
#include "settings.h"
#include "tbmap.h"

namespace {

using tbmap::Json;
const size_t MAX_BYTES = 1u << 20, ANIMATIONS = 64, KEYS = 64;
const u32 FILES = 64;
const double LENGTH = 1500, MOVE = 1000, TURN = 720;
const char* const k_parts[BUDDY_PARTS] = {"body", "right_hand", "left_hand", "right_foot", "left_foot"};
const char* const k_moves[BUDDY_MOVES] = {"still", "walk", "idle", "lookout", "jump", "kick", "order", "brake", "celebrate", "victory", "defeat"};
const int SESSION_PLAYERS = 8;                            // room for more than a session has
BuddyPack s_pack;                                         // this machine's own
std::vector<u8> s_file;                                   // its file, to send
u64 s_hash;                                               // of that file, 0: none
BuddyPack* s_all[BUDDY_PACKS] = {&s_pack, new BuddyPack}; // by number: OWN and NONE, then the others' as they come
u64 s_hashes[BUDDY_PACKS];
int s_count = 2;                                          // of s_all
int s_session[SESSION_PLAYERS];                           // each player's pack
int s_players;                                            // in the session, 0: there is none

bool number(const Json* v, double low, double high, float& out) {
    if (!v || v->kind != Json::NUM || !(v->num >= low && v->num <= high)) return false;
    out = (float)v->num;
    return true;
}

bool three(const Json* v, double most, float (&out)[3]) {
    if (!v) return true; // left out: none
    if (v->kind != Json::ARR || v->arr.size() != 3) return false;
    for (size_t i = 0; i < 3; i++) if (!number(&v->arr[i], -most, most, out[i])) return false;
    return true;
}

bool read_part(const Json& list, float length, const std::string& of, std::vector<BuddyKey>& out, std::string& err) {
    if (list.kind != Json::ARR || list.arr.empty() || list.arr.size() > KEYS) { err = of + " must be 1 to " + std::to_string(KEYS) + " keys"; return false; }
    for (const Json& k : list.arr) {
        BuddyKey key;
        for (const auto& [name, v] : k.obj) if (name != "at" && name != "move" && name != "turn") { err = of + ": no field \"" + name + "\""; return false; }
        if (k.kind != Json::OBJ || !number(k.get("at"), 0, length, key.at) || (!out.empty() && key.at <= out.back().at)) { err = of + ": \"at\" must grow from key to key, from 0 to \"length\""; return false; }
        if (!three(k.get("move"), MOVE, key.move)) { err = of + ": \"move\" must be three numbers from -1000 to 1000"; return false; }
        if (!three(k.get("turn"), TURN, key.turn)) { err = of + ": \"turn\" must be three numbers from -720 to 720"; return false; }
        out.push_back(key);
    }
    return true;
}

bool read_animation(const Json& a, const std::string& of, BuddyAnimation& out, std::string& err) {
    if (a.kind != Json::OBJ) { err = of + " is not an object"; return false; }
    for (const auto& [name, v] : a.obj) if (name != "buddies" && name != "for" && name != "length" && name != "loop" && name != "parts") { err = of + ": no field \"" + name + "\""; return false; }
    const Json* move = a.get("for");
    out.move = -1;
    for (int i = 0; move && move->kind == Json::STR && i < BUDDY_MOVES; i++) if (move->str == k_moves[i]) out.move = i;
    if (out.move < 0) { err = of + ": \"for\" must name one of the moves"; return false; }
    out.looks = ~0u;
    if (const Json* who = a.get("buddies")) {
        out.looks = 0;
        for (const Json& w : who->arr) {
            const u32 look = w.kind == Json::STR ? hd_buddy_look(w.str) : 0;
            if (!look) { err = of + ": no kind of Buddy \"" + w.str + "\""; return false; }
            out.looks |= look;
        }
        if (!out.looks) { err = of + ": \"buddies\" must be a list of kinds of Buddy"; return false; }
    }
    if (!number(a.get("length"), 1, LENGTH, out.length)) { err = of + ": \"length\" must be a number from 1 to 1500"; return false; }
    out.loop = out.move == BUDDY_STILL || out.move == BUDDY_WALK;
    if (const Json* loop = a.get("loop")) {
        if (loop->kind != Json::BOOL) { err = of + ": \"loop\" must be true or false"; return false; }
        out.loop = loop->b;
    }
    const Json* parts = a.get("parts");
    if (!parts || parts->kind != Json::OBJ || parts->obj.empty()) { err = of + ": no \"parts\""; return false; }
    for (const auto& [name, keys] : parts->obj) {
        int part = -1;
        for (int i = 0; i < BUDDY_PARTS; i++) if (name == k_parts[i]) part = i;
        if (part < 0) { err = of + ": no part \"" + name + "\""; return false; }
        if (!read_part(keys, out.length, of + " " + name, out.parts[part], err)) return false;
    }
    return true;
}

} // namespace

bool buddy_pack_read(const std::vector<u8>& bytes, BuddyPack& out, std::string& err) {
    out = BuddyPack();
    if (bytes.size() > MAX_BYTES) { err = "larger than 1 MB"; return false; }
    std::string manifest, animations, skins;
    bool moves = false, looks = false;
    std::vector<BuddyFile> pictures;
    if (!tbmap::unzip_each(bytes, FILES, MAX_BYTES, [&](const std::string& name, u32, std::vector<u8>& b) {
            if (name == "manifest.json") manifest.assign(b.begin(), b.end());
            else if (name == "animations.json") { animations.assign(b.begin(), b.end()); moves = true; }
            else if (name == "skins.json") { skins.assign(b.begin(), b.end()); looks = true; }
            else if (name.size() > 4 && !name.compare(name.size() - 4, 4, ".png")) pictures.push_back({name, std::move(b)});
            return true; }, err)) return false;
    Json m, a;
    if (!tbmap::json_read(manifest, m) || m.kind != Json::OBJ) { err = "no manifest.json, or one that cannot be read"; return false; }
    const Json* format = m.get("format");
    if (!format || format->kind != Json::NUM || format->num != 1) { err = "a format this version does not read"; return false; }
    if (const Json* name = m.get("name")) out.name = name->str.substr(0, 64);
    for (char& c : out.name) if ((u8)c < 32) c = ' '; // it goes to the log
    if (!moves && !looks) { err = "no animations.json and no skins.json"; return false; }
    if (looks && !buddy_skins_read(skins, pictures, out.skins, err)) return false;
    if (!moves) return true;
    if (!tbmap::json_read(animations, a) || a.kind != Json::ARR) { err = "animations.json is not a list"; return false; }
    if (a.arr.empty() || a.arr.size() > ANIMATIONS) { err = "animations.json must have 1 to " + std::to_string(ANIMATIONS) + " animations"; return false; }
    for (size_t i = 0; i < a.arr.size(); i++) {
        BuddyAnimation one;
        if (!read_animation(a.arr[i], "animation " + std::to_string(i + 1), one, err)) return false;
        out.animations.push_back(std::move(one));
    }
    return true;
}

void buddy_pack_init() {
    s_pack = BuddyPack();
    s_file.clear();
    s_hash = 0;
    const char* env = getenv("TB_BUDDY");
    const std::string path = env && *env ? env : g_settings.buddy_pack;
    if (path.empty()) return;
    std::vector<u8> bytes;
    if (FILE* f = fopen(path.c_str(), "rb")) {
        u8 buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0 && bytes.size() <= MAX_BYTES) bytes.insert(bytes.end(), buf, buf + n);
        fclose(f);
    }
    std::string err = "cannot be read";
    if (bytes.empty() || !buddy_pack_read(bytes, s_pack, err)) {
        s_pack = BuddyPack();
        plog("buddies: %s not used: %s\n", path.c_str(), err.c_str());
        return;
    }
    plog("buddies: pack \"%s\" (%s): %zu animations, %d skins\n", s_pack.name.c_str(), path.c_str(), s_pack.animations.size(), s_pack.skins.count);
    if (bytes.size() > BUDDY_SHARE_MAX) {
        plog("buddies: the pack is larger than %zu KB: online the other players do not see it\n", BUDDY_SHARE_MAX / 1024);
        return;
    }
    s_file = std::move(bytes);
    s_hash = s_hashes[BUDDY_PACK_OWN] = buddy_pack_hash_of(s_file);
}

const BuddyPack& buddy_pack(int id) { return *s_all[id]; }
u64 buddy_pack_hash() { return s_hash; }
const std::vector<u8>& buddy_pack_file() { return s_file; }

u64 buddy_pack_hash_of(const std::vector<u8>& file) {
    const u64 FNV_START = 1469598103934665603ull, FNV_PRIME = 1099511628211ull;
    u64 hash = FNV_START;
    for (u8 byte : file) hash = (hash ^ byte) * FNV_PRIME;
    return hash ? hash : 1; // 0 is "no pack"
}

int buddy_pack_known(u64 hash) {
    for (int i = 0; i < s_count; i++) if (hash && s_hashes[i] == hash) return i;
    return -1;
}

int buddy_pack_add(u64 hash, BuddyPack&& pack) {
    if (const int id = buddy_pack_known(hash); id >= 0) return id;
    if (s_count == BUDDY_PACKS) return BUDDY_PACK_NONE;
    s_all[s_count] = new BuddyPack(std::move(pack));
    s_hashes[s_count] = hash;
    return s_count++;
}

void buddy_pack_session(const int* packs, int players) {
    s_players = players;
    for (int player = 0; player < players && player < SESSION_PLAYERS; player++) s_session[player] = packs[player];
}

int buddy_pack_session_players() { return s_players; }

int buddy_pack_of(int player) {
    if (!s_players) return BUDDY_PACK_OWN;
    const bool plays = player >= 0 && player < s_players && player < SESSION_PLAYERS;
    return plays ? s_session[player] : (int)BUDDY_PACK_NONE;
}
