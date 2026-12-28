// buddy_pack.cpp - reads and checks a Buddy pack (buddy_pack.h). Whatever is wrong in one refuses all of it.
#include "buddy_pack.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "buddy_rules.h"
#include "buddy_share.h"
#include "hd_buddy.h"
#include "platform_common.h"
#include "settings.h"
#include "tbmap.h"

namespace {

using tbmap::Json;
const size_t MAX_BYTES = 1u << 20;     // of a pack
const u32 MAX_FILES = 64;              // in it
const size_t MAX_ANIMATIONS = 64;
const size_t MAX_KEYS = 64;            // of a part in an animation
const size_t MAX_NAME = 64;            // letters of the pack's name
const double LONGEST = 1500;           // an animation, in ticks: a minute
const double FARTHEST = 1000;          // a part from where it is standing
const double MOST_TURN = 720;          // degrees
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

bool read_number(const Json* json, double low, double high, float& out) {
    if (!json || json->kind != Json::NUM || !(json->num >= low && json->num <= high)) return false;
    out = (float)json->num;
    return true;
}

bool read_three(const Json* json, double most, float (&out)[3]) {
    if (!json) return true; // left out: none
    if (json->kind != Json::ARR || json->arr.size() != 3) return false;
    for (size_t i = 0; i < 3; i++) if (!read_number(&json->arr[i], -most, most, out[i])) return false;
    return true;
}

// reads one animation. Whatever it finds wrong is in `err`, which begins with the animation it is about
class AnimationReader {
public:
    AnimationReader(const std::string& name, BuddyAnimation& out, std::string& err) : name_(name), out_(out), err_(err) {}

    bool read(const Json& json) {
        if (json.kind != Json::OBJ) { err_ = name_ + " is not an object"; return false; }
        for (const auto& [field, value] : json.obj)
            if (field != "buddies" && field != "for" && field != "length" && field != "loop" && field != "rules" && field != "parts")
                return wrong("no field \"" + field + "\"");
        if (!read_move(json.get("for")) || !read_looks(json.get("buddies"))) return false;
        if (!read_number(json.get("length"), 1, LONGEST, out_.length)) return wrong("\"length\" must be a number from 1 to 1500");
        out_.loop = out_.move == BUDDY_STILL || out_.move == BUDDY_WALK; // what goes on for as long as it takes
        if (const Json* loop = json.get("loop")) {
            if (loop->kind != Json::BOOL) return wrong("\"loop\" must be true or false");
            out_.loop = loop->b;
        }
        return read_rules(json.get("rules")) && read_parts(json.get("parts"));
    }

private:
    bool wrong(const std::string& what) {
        err_ = name_ + ": " + what;
        return false;
    }

    bool read_move(const Json* move) {
        out_.move = -1;
        if (move && move->kind == Json::STR)
            for (int i = 0; i < BUDDY_MOVES; i++) if (move->str == k_moves[i]) out_.move = i;
        return out_.move >= 0 || wrong("\"for\" must name one of the moves");
    }

    bool read_rules(const Json* rules) {
        if (!rules) return true;
        if (rules->kind != Json::BOOL) return wrong("\"rules\" must be true or false");
        out_.counts = rules->b;
        if (out_.counts && !buddy_rules_move(out_.move)) return wrong("\"rules\" is for jump, kick, idle, order, brake, celebrate and victory");
        return !(out_.counts && out_.loop) || wrong("one with \"rules\" has no \"loop\": the move ends with it");
    }

    bool read_looks(const Json* buddies) {
        out_.looks = ~0u; // left out: every kind of Buddy
        if (!buddies) return true;
        out_.looks = 0;
        for (const Json& kind : buddies->arr) {
            const u32 look = kind.kind == Json::STR ? hd_buddy_look(kind.str) : 0;
            if (!look) return wrong("no kind of Buddy \"" + kind.str + "\"");
            out_.looks |= look;
        }
        return out_.looks || wrong("\"buddies\" must be a list of kinds of Buddy");
    }

    bool read_parts(const Json* parts) {
        if (!parts || parts->kind != Json::OBJ || parts->obj.empty()) return wrong("no \"parts\"");
        for (const auto& [part_name, keys] : parts->obj) {
            int part = -1;
            for (int i = 0; i < BUDDY_PARTS; i++) if (part_name == k_parts[i]) part = i;
            if (part < 0) return wrong("no part \"" + part_name + "\"");
            if (!read_keys(keys, name_ + " " + part_name, out_.parts[part])) return false;
        }
        return true;
    }

    bool read_keys(const Json& list, const std::string& of, std::vector<BuddyKey>& keys) {
        if (list.kind != Json::ARR || list.arr.empty() || list.arr.size() > MAX_KEYS) {
            err_ = of + " must be 1 to " + std::to_string(MAX_KEYS) + " keys";
            return false;
        }
        for (const Json& json : list.arr) if (!read_key(json, of, keys)) return false;
        return true;
    }

    bool read_key(const Json& json, const std::string& of, std::vector<BuddyKey>& keys) {
        BuddyKey key;
        const char* problem = nullptr;
        for (const auto& [field, value] : json.obj)
            if (field != "at" && field != "move" && field != "turn") { err_ = of + ": no field \"" + field + "\""; return false; }
        const bool has_time = json.kind == Json::OBJ && read_number(json.get("at"), 0, out_.length, key.at);
        if (!has_time || (!keys.empty() && key.at <= keys.back().at)) problem = "\"at\" must grow from key to key, from 0 to \"length\"";
        else if (!read_three(json.get("move"), FARTHEST, key.move)) problem = "\"move\" must be three numbers from -1000 to 1000";
        else if (!read_three(json.get("turn"), MOST_TURN, key.turn)) problem = "\"turn\" must be three numbers from -720 to 720";
        if (problem) { err_ = of + ": " + problem; return false; }
        keys.push_back(key);
        return true;
    }

    std::string name_; // "animation 3", for the messages
    BuddyAnimation& out_;
    std::string& err_;
};

// what is in a pack's file, before any of it is understood
struct Contents {
    std::string manifest, animations, skins;
    bool has_animations = false, has_skins = false;
    std::vector<BuddyFile> pictures;
};

bool ends_in(const std::string& name, const std::string& end) {
    return name.size() > end.size() && !name.compare(name.size() - end.size(), end.size(), end);
}

bool unpack(const std::vector<u8>& bytes, Contents& out, std::string& err) {
    const auto take = [&](const std::string& name, u32, std::vector<u8>& file) {
        if (name == "manifest.json") out.manifest.assign(file.begin(), file.end());
        else if (name == "animations.json") {
            out.animations.assign(file.begin(), file.end());
            out.has_animations = true;
        } else if (name == "skins.json") {
            out.skins.assign(file.begin(), file.end());
            out.has_skins = true;
        } else if (ends_in(name, ".png")) out.pictures.push_back({name, std::move(file)});
        return true; // go on
    };
    return tbmap::unzip_each(bytes, MAX_FILES, MAX_BYTES, take, err);
}

bool read_manifest(const std::string& text, BuddyPack& out, std::string& err) {
    Json manifest;
    if (!tbmap::json_read(text, manifest) || manifest.kind != Json::OBJ) { err = "no manifest.json, or one that cannot be read"; return false; }
    const Json* format = manifest.get("format");
    if (!format || format->kind != Json::NUM || format->num != 1) { err = "a format this version does not read"; return false; }
    if (const Json* name = manifest.get("name")) out.name = name->str.substr(0, MAX_NAME);
    for (char& letter : out.name) if ((u8)letter < ' ') letter = ' '; // it goes to the log
    return true;
}

bool read_animations(const std::string& text, std::vector<BuddyAnimation>& out, std::string& err) {
    Json list;
    if (!tbmap::json_read(text, list) || list.kind != Json::ARR) { err = "animations.json is not a list"; return false; }
    if (list.arr.empty() || list.arr.size() > MAX_ANIMATIONS) {
        err = "animations.json must have 1 to " + std::to_string(MAX_ANIMATIONS) + " animations";
        return false;
    }
    int counting = 0; // ticks of those that count in the rules
    for (size_t i = 0; i < list.arr.size(); i++) {
        BuddyAnimation animation;
        if (!AnimationReader("animation " + std::to_string(i + 1), animation, err).read(list.arr[i])) return false;
        if (animation.counts) counting += buddy_rules_frames(animation);
        out.push_back(std::move(animation));
    }
    if (counting > BUDDY_RULES_FRAMES) {
        err = "the animations with \"rules\" are longer than " + std::to_string(BUDDY_RULES_FRAMES) + " ticks together";
        return false;
    }
    return true;
}

// the first bytes of a file, one more than a pack may have at least when it is larger; none: it cannot be read
std::vector<u8> read_file(const std::string& path) {
    std::vector<u8> bytes;
    FILE* file = fopen(path.c_str(), "rb");
    if (!file) return bytes;
    u8 buffer[65536];
    size_t count;
    while ((count = fread(buffer, 1, sizeof buffer, file)) > 0 && bytes.size() <= MAX_BYTES) bytes.insert(bytes.end(), buffer, buffer + count);
    fclose(file);
    return bytes;
}

} // namespace

bool buddy_pack_read(const std::vector<u8>& bytes, BuddyPack& out, std::string& err) {
    out = BuddyPack();
    if (bytes.size() > MAX_BYTES) { err = "larger than 1 MB"; return false; }
    Contents contents;
    if (!unpack(bytes, contents, err) || !read_manifest(contents.manifest, out, err)) return false;
    if (!contents.has_animations && !contents.has_skins) { err = "no animations.json and no skins.json"; return false; }
    if (contents.has_skins && !buddy_skins_read(contents.skins, contents.pictures, out.skins, err)) return false;
    return !contents.has_animations || read_animations(contents.animations, out.animations, err);
}

void buddy_pack_init() {
    s_pack = BuddyPack();
    s_file.clear();
    s_hash = 0;
    buddy_rules_own(s_pack);
    const char* env = getenv("TB_BUDDY");
    const std::string path = env && *env ? env : g_settings.buddy_pack;
    if (path.empty()) return;
    std::vector<u8> bytes = read_file(path);
    std::string err = "cannot be read";
    if (bytes.empty() || !buddy_pack_read(bytes, s_pack, err)) {
        s_pack = BuddyPack();
        plog("buddies: %s not used: %s\n", path.c_str(), err.c_str());
        return;
    }
    plog("buddies: pack \"%s\" (%s): %zu animations, %d skins\n", s_pack.name.c_str(), path.c_str(), s_pack.animations.size(), s_pack.skins.count);
    buddy_rules_own(s_pack);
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
