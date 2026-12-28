// buddy_skin.cpp - reads a Buddy pack's looks (buddy_skin.h)
#include "buddy_skin.h"
#include <algorithm>
#include <cstdlib>
#include <map>
#include "hd_buddy.h"
#include "tbmap.h"

namespace {

using tbmap::Json;
const size_t PIECES = 6000; // a picture's, of 4 points: with an expression's and the port's own drawing a body is to stay within 65536 (hd_buddy.cpp)
const size_t PIXELS = 16u << 20; // of all a pack's pictures: they are read while a room online waits
const u32 CLEAR = ~0u;

u32 plain_of(const int* p, int keep) { // keep: bits of each channel
    u32 c = 0;
    for (int i = 0; i < 3; i++) { const int most = (1 << keep) - 1; c = c << 8 | (u32)(((p[i] * most + 127) / 255) * 255 / most); }
    return c;
}

u32 colour_of(u32 pixel, int keep) {
    const int p[4] = {(int)(pixel & 255), (int)(pixel >> 8 & 255), (int)(pixel >> 16 & 255), (int)(pixel >> 24)};
    if (p[3] < 128) return CLEAR;
    if (p[1] < 48 && std::abs(p[0] - p[2]) < 48) {
        if (p[0] > 207 && p[2] > 207) return BUDDY_CLOTH;
        if (std::abs(p[0] - 128) < 32 && std::abs(p[2] - 128) < 32) return BUDDY_CLOTH_DARK;
    }
    return plain_of(p, keep);
}

u32 mean_of(const std::vector<u32>& in, int keep) { // of its plain colours
    int p[3] = {}, n = 0;
    for (u32 c : in) if (c < BUDDY_CLOTH) { n++; for (int i = 0; i < 3; i++) p[i] += (int)(c >> (16 - 8 * i) & 255); }
    for (int& v : p) v /= n;
    return plain_of(p, keep);
}

// the picture as `wide` squares across, each in the colour most of it has (or the mean of many), and those of one colour together
bool tiles_of(const tbmap::Image& img, int wide, int keep, BuddyPicture& out) {
    const int size = img.w / wide, high = wide / 2, unit = BUDDY_PIC_W / wide;
    out = BuddyPicture();
    std::vector<int> above((size_t)wide, -1), now((size_t)wide); // the tile that begins at each column, in the row above and in this one
    std::vector<u32> row((size_t)wide), in((size_t)(size * size));
    for (int y = 0; y < high; y++) {
        for (int x = 0; x < wide; x++) {
            size_t n = 0, best = 0;
            for (int j = 0; j < size; j++) for (int i = 0; i < size; i++) in[n++] = colour_of(img.rgba[(size_t)(y * size + j) * (size_t)img.w + (size_t)(x * size + i)], keep);
            std::sort(in.begin(), in.end());
            for (size_t from = 0, to; from < n; from = to) {
                for (to = from; to < n && in[to] == in[from]; to++) {}
                if (to - from > best) { best = to - from; row[(size_t)x] = in[from]; }
            }
            if (best * 2 < n && row[(size_t)x] < BUDDY_CLOTH) row[(size_t)x] = mean_of(in, keep);
        }
        std::fill(now.begin(), now.end(), -1);
        for (int x = 0, to; x < wide; x = to) {
            const u32 c = row[(size_t)x];
            for (to = x; to < wide && row[(size_t)to] == c; to++) {}
            if (c == CLEAR) continue;
            const int up = above[(size_t)x];
            if (up >= 0 && out.tiles[(size_t)up].colour == c && out.tiles[(size_t)up].x1 == to * unit) {
                out.tiles[(size_t)up].y1 = (u16)((y + 1) * unit);
                now[(size_t)x] = up;
                continue;
            }
            if (out.tiles.size() == PIECES) return false;
            now[(size_t)x] = (int)out.tiles.size();
            out.tiles.push_back({(u16)(x * unit), (u16)(y * unit), (u16)(to * unit), (u16)((y + 1) * unit), c});
        }
        above.swap(now);
    }
    size_t pieces = 0;
    for (const BuddyTile& t : out.tiles) pieces += (size_t)hd_buddy_pieces(t);
    return pieces <= PIECES;
}

bool picture_of(const std::vector<u8>& bytes, BuddyPicture& out) {
    u32 w = 0, h = 0;
    tbmap::Image img;
    if (!tbmap::png_size(bytes.data(), bytes.size(), w, h) || (w != 256 && w != 512 && w != 1024 && w != 2048) || h != w / 2) return false;
    if (!tbmap::png_read(bytes.data(), bytes.size(), img, 2048)) return false;
    // as fine as it can be: one with many small colours loses some of them first, then its small shapes
    static const int TRIES[][2] = {{512, 8}, {512, 5}, {256, 5}, {256, 4}, {256, 3}, {128, 3}, {128, 2}, {64, 3}};
    for (const auto& t : TRIES) if (t[0] <= img.w && tiles_of(img, t[0], t[1], out)) return true;
    return false; // 64 across are always few enough
}

} // namespace

bool buddy_skins_read(const std::string& json, const std::vector<BuddyFile>& files, BuddySkins& out, std::string& err) {
    out = BuddySkins();
    Json list;
    if (!tbmap::json_read(json, list) || list.kind != Json::ARR || list.arr.empty() || list.arr.size() > BUDDY_LOOKS) { err = "skins.json is not a list of 1 to 32 skins"; return false; }
    std::map<std::string, int> have;
    size_t pixels = 0;
    auto picture = [&](const Json& name, const std::string& of) { // -1: err is set
        if (name.kind == Json::STR) {
            if (const auto it = have.find(name.str); it != have.end()) return it->second;
            for (const BuddyFile& f : files) if (f.name == name.str) {
                BuddyPicture p;
                u32 w = 0, h = 0;
                tbmap::png_size(f.bytes.data(), f.bytes.size(), w, h);
                if (w <= 2048 && h <= 2048 && (pixels += (size_t)w * h) > PIXELS) { err = "the pictures are more than 16 million pixels together"; return -1; }
                if (!picture_of(f.bytes, p)) { err = of + ": " + f.name + " must be a PNG of 256x128, 512x256, 1024x512 or 2048x1024, not interlaced"; return -1; }
                out.pictures.push_back(std::move(p));
                return have[name.str] = (int)out.pictures.size() - 1;
            }
        }
        err = of + ": no picture \"" + name.str + "\" in the pack";
        return -1;
    };
    for (size_t i = 0; i < list.arr.size(); i++) {
        const Json& s = list.arr[i];
        const std::string of = "skin " + std::to_string(i + 1);
        if (s.kind != Json::OBJ) { err = of + " is not an object"; return false; }
        for (const auto& [name, v] : s.obj) if (name != "buddies" && name != "picture" && name != "expressions" && name != "worn") { err = of + ": no field \"" + name + "\""; return false; }
        BuddySkin skin;
        skin.on = true;
        std::fill(std::begin(skin.moods), std::end(skin.moods), -1);
        const Json *who = s.get("buddies"), *pic = s.get("picture"), *moods = s.get("expressions"), *worn = s.get("worn");
        u32 looks = 0;
        if (who) for (const Json& w : who->arr) {
            const u32 look = w.kind == Json::STR ? hd_buddy_look(w.str) : 0;
            if (!look) { err = of + ": no kind of Buddy \"" + w.str + "\""; return false; }
            looks |= look;
        }
        if (!looks) { err = of + ": \"buddies\" must be a list of kinds of Buddy"; return false; }
        if (!pic && !moods && !worn) { err = of + " changes nothing"; return false; }
        if (pic && (skin.picture = picture(*pic, of)) < 0) return false;
        if (moods) {
            if (moods->kind != Json::OBJ || moods->obj.empty()) { err = of + ": \"expressions\" must be an object of pictures"; return false; }
            for (const auto& [name, v] : moods->obj) {
                const int mood = hd_buddy_mood(name);
                if (mood < 0) { err = of + ": no expression \"" + name + "\""; return false; }
                if ((skin.moods[mood] = picture(v, of)) < 0) return false;
            }
        }
        if (worn) {
            const u32 look = worn->kind == Json::STR ? hd_buddy_look(worn->str) : 0;
            if (worn->kind == Json::BOOL) skin.worn = worn->b ? BuddySkin::OWN : BuddySkin::NOTHING;
            else if (look) for (skin.worn = 0; !(look >> skin.worn & 1);) skin.worn++;
            else { err = of + ": \"worn\" must be true, false or a kind of Buddy"; return false; }
        }
        for (int k = 0; k < BUDDY_LOOKS; k++) if (looks >> k & 1) {
            if (out.looks[k].on) { err = of + ": a kind of Buddy has two skins"; return false; }
            out.looks[k] = skin;
        }
        out.count++;
    }
    return true;
}
