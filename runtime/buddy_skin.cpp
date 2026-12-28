// buddy_skin.cpp - reads a Buddy pack's looks (buddy_skin.h)
#include "buddy_skin.h"
#include <algorithm>
#include <cstdlib>
#include <map>
#include "hd_buddy.h"
#include "tbmap.h"

namespace {

using tbmap::Json;
const size_t PIECES = 6000;      // a picture's, of 4 points: with an expression's and the port's own drawing a body is to stay within 65536 (hd_buddy.cpp)
const size_t PIXELS = 16u << 20; // of all a pack's pictures: they are read while a room online waits
const u32 CLEAR = ~0u;           // no colour: what is under the picture shows

// a colour with only `bits` bits of each of its three channels (0 to 255) left, as 0xRRGGBB
u32 rounded_colour(const int* channels, int bits) {
    const int most = (1 << bits) - 1;
    u32 colour = 0;
    for (int i = 0; i < 3; i++) {
        const int step = (channels[i] * most + 127) / 255;
        colour = colour << 8 | (u32)(step * 255 / most);
    }
    return colour;
}

// what a pixel of the picture stands for: magenta is the team's colour, dark magenta its dark one (the docs say how near)
u32 colour_of(u32 pixel, int bits) {
    const int red = (int)(pixel & 255), green = (int)(pixel >> 8 & 255), blue = (int)(pixel >> 16 & 255), alpha = (int)(pixel >> 24);
    if (alpha < 128) return CLEAR;
    const bool magenta = green < 48 && std::abs(red - blue) < 48;
    if (magenta && red > 207 && blue > 207) return BUDDY_CLOTH;
    if (magenta && std::abs(red - 128) < 32 && std::abs(blue - 128) < 32) return BUDDY_CLOTH_DARK;
    const int channels[3] = {red, green, blue};
    return rounded_colour(channels, bits);
}

bool plain(u32 colour) { return colour < BUDDY_CLOTH; } // not the team's, nor CLEAR

u32 mean_of_plain(const std::vector<u32>& colours, int bits) {
    int sums[3] = {}, count = 0;
    for (u32 colour : colours) {
        if (!plain(colour)) continue;
        count++;
        for (int i = 0; i < 3; i++) sums[i] += (int)(colour >> (16 - 8 * i) & 255);
    }
    for (int& sum : sums) sum /= count;
    return rounded_colour(sums, bits);
}

// the one colour for a square of the picture: what most of it has, or the mean when none has half of it
u32 square_colour(const tbmap::Image& image, int left, int top, int size, int bits, std::vector<u32>& colours) {
    size_t count = 0;
    for (int y = top; y < top + size; y++)
        for (int x = left; x < left + size; x++)
            colours[count++] = colour_of(image.rgba[(size_t)y * (size_t)image.w + (size_t)x], bits);
    std::sort(colours.begin(), colours.end());
    size_t most = 0;
    u32 colour = CLEAR;
    for (size_t from = 0, to; from < count; from = to) {
        for (to = from; to < count && colours[to] == colours[from]; to++) {}
        if (to - from <= most) continue;
        most = to - from;
        colour = colours[from];
    }
    return most * 2 < count && plain(colour) ? mean_of_plain(colours, bits) : colour;
}

// The picture as `wide` squares across, each in one colour, and those of one colour together: a run of them in a row is
// a tile, which grows down while the rows below have the same run. false: it takes more than PIECES
bool tiles_of(const tbmap::Image& image, int wide, int bits, BuddyPicture& out) {
    const int NO_TILE = -1;
    const int size = image.w / wide, high = wide / 2, unit = BUDDY_PIC_W / wide;
    out = BuddyPicture();
    std::vector<int> above((size_t)wide, NO_TILE), here((size_t)wide); // the tile that begins at each column, in the row above and in this one
    std::vector<u32> row((size_t)wide), square((size_t)(size * size));
    for (int y = 0; y < high; y++) {
        for (int x = 0; x < wide; x++) row[(size_t)x] = square_colour(image, x * size, y * size, size, bits, square);
        std::fill(here.begin(), here.end(), NO_TILE);
        for (int x = 0, end; x < wide; x = end) {
            const u32 colour = row[(size_t)x];
            for (end = x; end < wide && row[(size_t)end] == colour; end++) {}
            if (colour == CLEAR) continue;
            const int up = above[(size_t)x];
            const u16 bottom = (u16)((y + 1) * unit);
            if (up != NO_TILE && out.tiles[(size_t)up].colour == colour && out.tiles[(size_t)up].x1 == end * unit) {
                out.tiles[(size_t)up].y1 = bottom;
                here[(size_t)x] = up;
                continue;
            }
            if (out.tiles.size() == PIECES) return false;
            here[(size_t)x] = (int)out.tiles.size();
            out.tiles.push_back({(u16)(x * unit), (u16)(y * unit), (u16)(end * unit), bottom, colour});
        }
        above.swap(here);
    }
    size_t pieces = 0;
    for (const BuddyTile& tile : out.tiles) pieces += (size_t)hd_buddy_pieces(tile);
    return pieces <= PIECES;
}

bool picture_of(const std::vector<u8>& bytes, BuddyPicture& out) {
    u32 w = 0, h = 0;
    tbmap::Image image;
    if (!tbmap::png_size(bytes.data(), bytes.size(), w, h) || (w != 256 && w != 512 && w != 1024 && w != 2048) || h != w / 2) return false;
    if (!tbmap::png_read(bytes.data(), bytes.size(), image, BUDDY_PIC_W)) return false;
    // as fine as it can be: one with many small colours loses some of them first, then its small shapes
    struct Fineness { int wide, bits; };
    static const Fineness TRIES[] = {{512, 8}, {512, 5}, {256, 5}, {256, 4}, {256, 3}, {128, 3}, {128, 2}, {64, 3}};
    for (const Fineness& fine : TRIES)
        if (fine.wide <= image.w && tiles_of(image, fine.wide, fine.bits, out)) return true;
    return false; // 64 across are always few enough
}

// reads skins.json. Whatever it finds wrong is in `err`, which begins with the skin it is about
class SkinReader {
public:
    SkinReader(const std::vector<BuddyFile>& files, BuddySkins& skins, std::string& err) : files_(files), skins_(skins), err_(err) {}

    bool skin(const Json& json, const std::string& name) {
        name_ = name;
        if (json.kind != Json::OBJ) { err_ = name_ + " is not an object"; return false; }
        for (const auto& [field, value] : json.obj)
            if (field != "buddies" && field != "picture" && field != "expressions" && field != "worn") return wrong("no field \"" + field + "\"");
        const Json *buddies = json.get("buddies"), *picture = json.get("picture"), *expressions = json.get("expressions"), *worn = json.get("worn");
        u32 looks = 0;
        BuddySkin skin;
        skin.on = true;
        std::fill(std::begin(skin.moods), std::end(skin.moods), -1);
        if (!looks_of(buddies, looks)) return false;
        if (!picture && !expressions && !worn) { err_ = name_ + " changes nothing"; return false; }
        if (picture && (skin.picture = picture_number(*picture)) < 0) return false;
        if (expressions && !moods_of(*expressions, skin)) return false;
        if (worn && !worn_of(*worn, skin)) return false;
        return give(looks, skin);
    }

private:
    bool wrong(const std::string& what) {
        err_ = name_ + ": " + what;
        return false;
    }

    // the kinds of Buddy it is for, a bit each
    bool looks_of(const Json* buddies, u32& looks) {
        if (buddies) for (const Json& kind : buddies->arr) {
            const u32 look = kind.kind == Json::STR ? hd_buddy_look(kind.str) : 0;
            if (!look) return wrong("no kind of Buddy \"" + kind.str + "\"");
            looks |= look;
        }
        return looks || wrong("\"buddies\" must be a list of kinds of Buddy");
    }

    // the number in BuddySkins::pictures of a picture of the pack, read the first time it is named; -1: it cannot be used
    int picture_number(const Json& file_name) {
        const std::string& wanted = file_name.str;
        if (const auto it = read_.find(wanted); file_name.kind == Json::STR && it != read_.end()) return it->second;
        const BuddyFile* file = nullptr;
        for (const BuddyFile& one : files_) if (!file && file_name.kind == Json::STR && one.name == wanted) file = &one;
        if (!file) { wrong("no picture \"" + wanted + "\" in the pack"); return -1; }
        u32 w = 0, h = 0;
        tbmap::png_size(file->bytes.data(), file->bytes.size(), w, h);
        const bool right_size = w <= (u32)BUDDY_PIC_W && h <= (u32)BUDDY_PIC_W; // one that is not is refused below
        if (right_size) pixels_ += (size_t)w * h;
        if (right_size && pixels_ > PIXELS) { err_ = "the pictures are more than 16 million pixels together"; return -1; }
        BuddyPicture picture;
        if (!picture_of(file->bytes, picture)) {
            wrong(wanted + " must be a PNG of 256x128, 512x256, 1024x512 or 2048x1024, not interlaced");
            return -1;
        }
        const int number = (int)skins_.pictures.size();
        skins_.pictures.push_back(std::move(picture));
        read_[wanted] = number;
        return number;
    }

    bool moods_of(const Json& expressions, BuddySkin& skin) {
        if (expressions.kind != Json::OBJ || expressions.obj.empty()) return wrong("\"expressions\" must be an object of pictures");
        for (const auto& [expression, picture] : expressions.obj) {
            const int mood = hd_buddy_mood(expression);
            if (mood < 0) return wrong("no expression \"" + expression + "\"");
            if ((skin.moods[mood] = picture_number(picture)) < 0) return false;
        }
        return true;
    }

    // true: its own things, false: none, or the kind of Buddy whose things it wears
    bool worn_of(const Json& worn, BuddySkin& skin) {
        if (worn.kind == Json::BOOL) {
            skin.worn = worn.b ? BuddySkin::OWN : BuddySkin::NOTHING;
            return true;
        }
        const u32 look = worn.kind == Json::STR ? hd_buddy_look(worn.str) : 0;
        if (!look) return wrong("\"worn\" must be true, false or a kind of Buddy");
        skin.worn = 0;
        while (!(look >> skin.worn & 1)) skin.worn++;
        return true;
    }

    bool give(u32 looks, const BuddySkin& skin) {
        for (int look = 0; look < BUDDY_LOOKS; look++) {
            if (!(looks >> look & 1)) continue;
            if (skins_.looks[look].on) return wrong("a kind of Buddy has two skins");
            skins_.looks[look] = skin;
        }
        skins_.count++;
        return true;
    }

    const std::vector<BuddyFile>& files_;
    BuddySkins& skins_;
    std::string& err_;
    std::string name_;                // "skin 3", for the messages
    std::map<std::string, int> read_; // the pictures so far, by file
    size_t pixels_ = 0;               // of them all
};

} // namespace

bool buddy_skins_read(const std::string& json, const std::vector<BuddyFile>& files, BuddySkins& out, std::string& err) {
    out = BuddySkins();
    Json list;
    if (!tbmap::json_read(json, list) || list.kind != Json::ARR || list.arr.empty() || list.arr.size() > BUDDY_LOOKS) {
        err = "skins.json is not a list of 1 to 32 skins";
        return false;
    }
    SkinReader reader(files, out, err);
    for (size_t i = 0; i < list.arr.size(); i++)
        if (!reader.skin(list.arr[i], "skin " + std::to_string(i + 1))) return false;
    return true;
}
