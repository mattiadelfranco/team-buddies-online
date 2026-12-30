// recipe.cpp - custom levels as recipes: see recipe.h and docs/RECIPE_FORMAT.md.
#include "recipe.h"
#include "shared/level_of_ours.h"

#include <algorithm>
#include <cstring>

namespace recipe {

namespace {

const size_t HEAD = 4 + 4 + 4 + 32;

struct File { std::string name; std::vector<u8> data; bool stored = false; };   // stored: packed already (PNG, MP3)

void put(std::vector<u8>& o, u32 v, int bytes) { for (int i = 0; i < bytes; i++) o.push_back((u8)(v >> 8 * i)); }

// reads that never leave the bytes: past the end they give 0 and set bad
struct Reader {
    const u8* p;
    size_t n, at = 0;
    bool bad = false;
    u32 get(int bytes) {
        if ((size_t)bytes > n - at) { bad = true; at = n; return 0; }
        u32 v = 0;
        for (int i = 0; i < bytes; i++) v |= (u32)p[at++] << 8 * i;
        return v;
    }
    const u8* take(size_t len) {
        if (len > n - at) { bad = true; at = n; return nullptr; }
        at += len;
        return p + at - len;
    }
};

// ---------------------------------------------------------------- deflate (RFC 1951, the fixed codes)
// Its own, not a library's: the package's bytes are its identity, so every machine and every version must pack alike.
std::vector<u8> deflate(const std::vector<u8>& in) {
    std::vector<u8> out;
    u64 acc = 0;
    int have = 0;
    auto bits = [&](u32 v, int n) {
        acc |= (u64)v << have;
        for (have += n; have >= 8; have -= 8, acc >>= 8) out.push_back((u8)acc);
    };
    auto code = [&](u32 v, int n) {   // Huffman codes go high bit first
        u32 r = 0;
        for (int i = 0; i < n; i++) r |= (v >> i & 1) << (n - 1 - i);
        bits(r, n);
    };
    auto symbol = [&](u32 s) {
        if (s < 144) code(0x30 + s, 8);
        else if (s < 256) code(0x190 + s - 144, 9);
        else if (s < 280) code(s - 256, 7);
        else code(0xC0 + s - 280, 8);
    };
    const u32 WINDOW = 32768, NONE = ~0u;
    std::vector<u32> head(1u << 15, NONE), prev(WINDOW, NONE);
    const size_t n = in.size();
    auto hash = [&](size_t i) { return ((u32)in[i] << 16 | (u32)in[i + 1] << 8 | in[i + 2]) * 2654435761u >> 17; };
    auto add = [&](size_t i) { if (i + 3 <= n) { u32& h = head[hash(i)]; prev[i % WINDOW] = h; h = (u32)i; } };
    bits(1, 1);
    bits(1, 2);
    for (size_t i = 0; i < n;) {
        u32 best = 0, from = 0;
        if (i + 3 <= n) {
            const u32 most = (u32)std::min<size_t>(258, n - i);
            u32 c = head[hash(i)];
            for (int tries = 64; tries && c != NONE && i - c < WINDOW && best < most; tries--) {
                u32 l = 0;
                while (l < most && in[c + l] == in[i + l]) l++;
                if (l > best) { best = l; from = c; }
                const u32 next = prev[c % WINDOW];
                if (next != NONE && next >= c) break;   // written over by a newer place
                c = next;
            }
        }
        if (best < 3) { symbol(in[i]); add(i++); continue; }
        // a length's symbol: 257 on, 4 of each number of extra bits after the first 8; 258 has its own
        u32 l = best - 3, e = 0;
        if (best == 258) symbol(285);
        else {
            while (l >> e >= 8) e++;
            symbol(257 + (e ? 4 * e + (l >> e) : l));
            bits(l & ((1u << e) - 1), (int)e);
        }
        u32 d = (u32)(i - from) - 1, x = 0;
        while (d >> x >= 4) x++;
        code(x ? 2 * x + (d >> x) : d, 5);
        bits(d & ((1u << x) - 1), (int)x);
        for (u32 k = 0; k < best; k++) add(i++);
    }
    symbol(256);
    if (have) out.push_back((u8)acc);
    return out;
}

// a .tbmap of these files, in their order: nothing in it depends on the machine or the time
std::vector<u8> zip(const std::vector<File>& files) {
    std::vector<u8> out, dir;
    for (const File& f : files) {
        const std::vector<u8> packed = f.stored ? f.data : deflate(f.data);
        const u32 at = (u32)out.size();
        std::vector<u8> h;
        put(h, 20, 2);                    // the version it takes to unpack it
        put(h, 0, 2);
        put(h, f.stored ? 0 : 8, 2);      // as it is, or deflate
        put(h, 0, 2);
        put(h, 0x21, 2);                  // 1 January 1980
        put(h, tbmap::crc32(f.data.data(), f.data.size()), 4);
        put(h, (u32)packed.size(), 4);
        put(h, (u32)f.data.size(), 4);
        put(h, (u32)f.name.size(), 2);
        put(h, 0, 2);
        put(out, 0x04034B50, 4);
        out.insert(out.end(), h.begin(), h.end());
        out.insert(out.end(), f.name.begin(), f.name.end());
        out.insert(out.end(), packed.begin(), packed.end());
        put(dir, 0x02014B50, 4);
        put(dir, 20, 2);
        dir.insert(dir.end(), h.begin(), h.end());
        dir.insert(dir.end(), 2 + 2 + 2 + 4, 0);   // comment, disk, attributes
        put(dir, at, 4);
        dir.insert(dir.end(), f.name.begin(), f.name.end());
    }
    const u32 at = (u32)out.size();
    out.insert(out.end(), dir.begin(), dir.end());
    put(out, 0x06054B50, 4);
    put(out, 0, 4);
    put(out, (u32)files.size(), 2);
    put(out, (u32)files.size(), 2);
    put(out, (u32)dir.size(), 4);
    put(out, at, 4);
    put(out, 0, 2);
    return out;
}

// ---------------------------------------------------------------- the files a recipe carries
const char* const k_manifest = "manifest.json";
const char* const k_level = "level.bind";
const char* const k_weapons = "weapons.json";
const char* const k_units = "units/";
const char* const k_models = "hd/";

std::string script_name(size_t type) { return std::string("rules/") + tbmap::BATTLE_TYPES[type].key + ".bin"; }

bool starts(const std::string& name, const char* with) { return name.compare(0, strlen(with), with) == 0; }

// A name with no folder in it that every system takes: letters of one case, digits, - and _, one dot
bool is_plain_name(const std::string& name) {
    const size_t dot = name.find('.');
    if (name.empty() || name.size() > 64 || !dot || dot == std::string::npos || dot + 1 == name.size() || dot != name.rfind('.')) return false;
    return std::all_of(name.begin(), name.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_'; });
}

// How large a file with this name can be; 0: no recipe has one
u32 most_bytes(const std::string& name) {
    if (name == k_manifest) return 64u << 10;
    if (name == k_level) return tbmap::MAX_LEVEL_BYTES;
    if (name == k_weapons) return 1u << 20;
    for (size_t type = 0; type < (size_t)tbmap::BATTLE_TYPE_COUNT; type++) if (name == script_name(type)) return 256u << 10;
    if (starts(name, k_units) && is_plain_name(name.substr(strlen(k_units)))) return 64u << 10;
    if (starts(name, k_models) && is_plain_name(name.substr(strlen(k_models)))) return tbmap::MAX_HD_BYTES;
    return 0;
}

// ---------------------------------------------------------------- pictures and music
u32 be32(const u8* p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
void put_be(std::vector<u8>& o, u32 v) { for (int i = 24; i >= 0; i -= 8) o.push_back((u8)(v >> i)); }

// an MP3 frame's bytes from its header; 0: not one. key: what every frame of a song shares (version, rate)
u32 mp3_frame(const u8* p, u32& key) {
    static const u16 rates[2][15] = {{0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320},
                                     {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}};
    static const u32 hz[3] = {44100, 48000, 32000};
    const u32 version = p[1] >> 3 & 3, rate = p[2] >> 4, freq = p[2] >> 2 & 3;   // version 3: MPEG 1, 2: MPEG 2, 0: 2.5
    if (p[0] != 0xFF || (p[1] & 0xE0) != 0xE0 || version == 1 || (p[1] >> 1 & 3) != 1 || !rate || rate == 15 || freq == 3) return 0;
    key = version << 2 | freq;
    const u32 f = hz[freq] >> (version == 3 ? 0 : version == 2 ? 1 : 2);
    return (version == 3 ? 144000u : 72000u) * rates[version != 3][rate] / f + (p[2] >> 1 & 1);
}

const char* const k_loading = "loading.png";
const char* const k_music = "music.mp3";
const u32 MAX_SONG_BYTES = 24u << 20;   // the level editor's own limit

// kind 0 the loading picture, 1 the music, 2 a texture (hash: the texels it stands for)
std::string media_name(u32 kind, u64 hash) {
    if (kind < 2) return kind ? k_music : k_loading;
    char s[40];
    snprintf(s, sizeof s, "textures/%016llx.png", (unsigned long long)hash);
    return s;
}

// a recipe's parts, each count and size checked: what media_of() and build() start from
struct Piece { u32 source, len, at; };             // of a file of the first version; source OWN: the next of the author's bytes
const u16 OWN = 0xFFFF;
struct Parsed {
    struct Src { u32 id; Sha sha; };
    struct Out { std::string name; u32 size; std::vector<Piece> pieces; };
    std::vector<Src> src;
    std::vector<Out> files;
    std::vector<Media> media;
    std::vector<u8> own;
};
bool read_recipe(const std::vector<u8>& recipe, Parsed& out, std::string& err);

}  // namespace

// ---------------------------------------------------------------- SHA-256 (FIPS 180-4)
Sha sha256(const u8* p, size_t n) {
    static const u32 K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
        0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
        0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    u32 h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    auto rot = [](u32 v, int k) { return v >> k | v << (32 - k); };
    auto block = [&](const u8* b) {
        u32 w[64], s[8];
        for (int i = 0; i < 16; i++) w[i] = (u32)b[4 * i] << 24 | (u32)b[4 * i + 1] << 16 | (u32)b[4 * i + 2] << 8 | b[4 * i + 3];
        for (int i = 16; i < 64; i++)
            w[i] = w[i - 16] + (rot(w[i - 15], 7) ^ rot(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] +
                   (rot(w[i - 2], 17) ^ rot(w[i - 2], 19) ^ w[i - 2] >> 10);
        memcpy(s, h, sizeof s);
        for (int i = 0; i < 64; i++) {
            const u32 a = s[7] + (rot(s[4], 6) ^ rot(s[4], 11) ^ rot(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
            const u32 b2 = (rot(s[0], 2) ^ rot(s[0], 13) ^ rot(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            memmove(s + 1, s, 7 * sizeof *s);
            s[4] += a;
            s[0] = a + b2;
        }
        for (int i = 0; i < 8; i++) h[i] += s[i];
    };
    size_t at = 0;
    for (; n - at >= 64; at += 64) block(p + at);
    u8 tail[128] = {};
    if (n > at) memcpy(tail, p + at, n - at);
    tail[n - at] = 0x80;
    const size_t len = n - at < 56 ? 64 : 128;
    for (int i = 0; i < 8; i++) tail[len - 1 - i] = (u8)((u64)n * 8 >> 8 * i);
    block(tail);
    if (len == 128) block(tail + 64);
    Sha out;
    for (int i = 0; i < 32; i++) out[(size_t)i] = (u8)(h[i / 4] >> (24 - 8 * (i % 4)));
    return out;
}

// ---------------------------------------------------------------- the disc
bool Disc::sector(u32 lba, u8* out) {
    u8 raw[2352];
#ifdef _WIN32
    const bool there = _fseeki64(m_f, (long long)lba * 2352, SEEK_SET) == 0;
#else
    const bool there = fseeko(m_f, (off_t)lba * 2352, SEEK_SET) == 0;
#endif
    if (!there || fread(raw, 1, sizeof raw, m_f) != sizeof raw) return false;
    memcpy(out, raw + 24, 2048);
    return true;
}

bool Disc::open(std::string& err) {
    u8 s[2048];
    err = "the disc image cannot be read";
    if (!m_f || !sector(16, s) || memcmp(s + 1, "CD001", 5)) return false;
    auto word = [](const u8* p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; };
    const u32 root = word(s + 156 + 2), size = std::min(word(s + 156 + 10), 64u * 2048);
    m_dat = m_levels = 0;
    for (u32 k = 0; k * 2048 < size; k++) {
        if (!sector(root + k, s)) return false;
        for (u32 at = 0; at + 34 <= 2048 && s[at]; at += s[at]) {
            const u32 len = s[at + 32];
            if (at + 33 + len > 2048) break;
            const std::string name((const char*)s + at + 33, len);
            if (name.compare(0, 11, "BUDDIES.DAT") == 0) { m_dat = word(s + at + 2); m_dat_size = word(s + at + 10); }
            else if (name.compare(0, 11, "SCES_029.86") == 0) m_levels = 513; // the levels' first entry (archive::LEVELS in game/data/archive.h)
        }
    }
    if (!m_dat || !m_levels) { err = "this is not a Team Buddies disc the game knows"; return false; }
    m_index.assign(6 * 2048, 0);
    for (u32 k = 0; k < 6; k++) if (!sector(m_dat + k, &m_index[k * 2048])) return false;
    if (m_index[0] != 'B' || m_index[1] != 'D') return false;
    err.clear();
    return true;
}

bool Disc::entry(u32 n, std::vector<u8>& out) {
    if (m_index.size() < 12 + 8 * ((size_t)n + 1)) return false;
    auto word = [&](size_t at) { u32 v; memcpy(&v, &m_index[at], 4); return v; };
    const u32 start = word(4 + 8 * (size_t)n), size = word(8 + 8 * (size_t)n), next = word(4 + 8 * ((size_t)n + 1));
    if (next <= start || size > (u64)(next - start) * 2048 || (u64)start * 2048 + size > m_dat_size || size > tbmap::MAX_LEVEL_BYTES) return false;
    out.assign(size, 0);
    u8 s[2048];
    for (u32 o = 0; o < size; o += 2048) {
        if (!sector(m_dat + start + o / 2048, s)) return false;
        memcpy(&out[o], s, std::min<u32>(2048, size - o));
    }
    return true;
}

bool Disc::read(u32 source, std::vector<u8>& out) {
    out.clear();
    if (source >= SCRIPTS) return source < SOURCES && entry(m_levels + 46 + source - SCRIPTS, out);
    if (m_have != source / 7) {
        m_have = ~0u;
        if (!entry(m_levels + source / 7, m_level)) return false;
        m_have = source / 7;
    }
    if (m_level.size() < 8 + 7 * 40 || memcmp(m_level.data(), "BIND", 4)) return false;
    u32 at, size;
    memcpy(&at, &m_level[8 + 40 * (source % 7) + 32], 4);
    memcpy(&size, &m_level[8 + 40 * (source % 7) + 36], 4);
    if ((u64)at + size > m_level.size()) return false;
    out.assign(m_level.begin() + at, m_level.begin() + at + size);
    return true;
}

// ---------------------------------------------------------------- pictures and music, written anew
bool clean_png(const std::vector<u8>& in, std::vector<u8>& out) {
    out.clear();
    tbmap::Image img;
    if (in.size() < 33 || !tbmap::png_read(in.data(), in.size(), img)) return false;   // so its chunks are sound
    std::vector<u8> head, palette, clear, packed, raw;
    for (size_t at = 8; at + 12 <= in.size();) {
        const u32 len = be32(&in[at]);
        const u8 *t = &in[at + 4], *c = t + 4;
        if (len > in.size() - at - 12) return false;
        if (!memcmp(t, "IHDR", 4) && len >= 13) head.assign(c, c + 13);
        else if (!memcmp(t, "PLTE", 4)) palette.assign(c, c + std::min(len, 768u));
        else if (!memcmp(t, "tRNS", 4)) clear.assign(c, c + std::min(len, 256u));
        else if (!memcmp(t, "IDAT", 4)) packed.insert(packed.end(), c, c + len);
        else if (!memcmp(t, "IEND", 4)) break;
        at += 12 + (size_t)len;
    }
    if (head.size() != 13 || packed.size() < 6) return false;
    head[10] = head[11] = head[12] = 0;
    if (!tbmap::inflate(&packed[2], packed.size() - 2, raw, ((size_t)img.w * 4 + 1) * (size_t)img.h)) return false;
    std::vector<u8> z = {0x78, 0x01};
    const std::vector<u8> d = deflate(raw);
    z.insert(z.end(), d.begin(), d.end());
    u32 a = 1, b = 0;   // Adler-32
    for (u8 v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    put_be(z, b << 16 | a);
    static const u8 sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    out.assign(sig, sig + 8);
    auto chunk = [&](const char* name, const std::vector<u8>& data) {
        put_be(out, (u32)data.size());
        const size_t at = out.size();
        out.insert(out.end(), name, name + 4);
        out.insert(out.end(), data.begin(), data.end());
        put_be(out, tbmap::crc32(&out[at], out.size() - at));
    };
    chunk("IHDR", head);
    if (head[9] == 3 && !palette.empty()) {
        palette.resize(palette.size() / 3 * 3);
        chunk("PLTE", palette);
    }
    if (head[9] != 4 && head[9] != 6 && !clear.empty()) chunk("tRNS", clear);
    chunk("IDAT", z);
    chunk("IEND", {});
    tbmap::Image again;
    return tbmap::png_read(out.data(), out.size(), again) && again.w == img.w && again.h == img.h && again.rgba == img.rgba;
}

bool clean_mp3(const std::vector<u8>& in, std::vector<u8>& out) {
    out.clear();
    const size_t n = in.size();
    size_t at = 0;
    if (n > 10 && !memcmp(in.data(), "ID3", 3)) {   // its length, 7 bits a byte: a picture in it can look like sound
        const size_t tag = 10 + ((size_t)(in[6] & 127) << 21 | (size_t)(in[7] & 127) << 14 | (size_t)(in[8] & 127) << 7 | (in[9] & 127));
        if (tag < n) at = tag;
    }
    u32 song = ~0u, frames = 0;
    bool in_step = false;   // the last frame ended right here
    while (at + 4 <= n) {
        u32 key = 0, next = 0;
        const u32 len = mp3_frame(&in[at], key);
        bool ok = len && len <= n - at && (song == ~0u || key == song);
        if (ok && !in_step) ok = len + 4 <= n - at && mp3_frame(&in[at + len], next) && next == key;
        if (!ok) { in_step = false; at++; continue; }
        song = key;
        out.insert(out.end(), in.begin() + (long)at, in.begin() + (long)(at + len));
        at += len;
        frames++;
        in_step = true;
    }
    return frames >= 2 && out.size() <= MAX_SONG_BYTES;
}

// ---------------------------------------------------------------- recipes
namespace {

// A level's package, and its files as they are named in it: at its top, or in one folder (tbmap::parse)
class Package {
public:
    tbmap::Map map;

    bool open(const std::vector<u8>& package, std::string& err) {
        if (!tbmap::parse(package, "", map, err) || !tbmap::unzip(package, m_files, err)) return false;
        for (const auto& f : m_files) {
            const size_t name = f.first.find_last_of('/') + 1;
            if (lower(f.first.substr(name)) == k_manifest) { m_top = f.first.substr(0, name); break; }
        }
        return true;
    }
    std::vector<u8> named(const char* name) const {
        std::vector<u8> found;
        for (const auto& f : m_files)
            if (!f.first.compare(0, m_top.size(), m_top) && lower(f.first.substr(m_top.size())) == name) found = f.second;
        return found;
    }
    // the first files of what is shared: the manifest, the level (as it is given) and the battles' scripts
    std::vector<File> first_files(const std::vector<u8>& level) const {
        std::vector<File> files = {{k_manifest, named(k_manifest)}, {k_level, level}};
        for (size_t type = 0; type < (size_t)tbmap::BATTLE_TYPE_COUNT; type++)
            for (const auto& r : map.rules)
                if (r.first == tbmap::BATTLE_TYPES[type].mode) { files.push_back({script_name(type), r.second}); break; }
        return files;
    }
private:
    static std::string lower(std::string s) {
        for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        return s;
    }
    std::vector<std::pair<std::string, std::vector<u8>>> m_files;
    std::string m_top;
};

bool clean_media(u32 kind, const std::string& name, const std::vector<u8>& in, std::vector<u8>& out, std::string& err) {
    if (kind == 1 ? clean_mp3(in, out) : clean_png(in, out)) return true;
    err = name + " is not one that can be shared";
    return false;
}

}  // namespace

bool package_with_disc(const std::vector<u8>& package, std::vector<u8>& out, std::string& err) {
    Package p;
    if (!p.open(package, err)) return false;
    std::vector<File> files = p.first_files(p.map.level);
    const auto add = [&](u32 kind, u64 hash, const std::vector<u8>& data) {
        File f{media_name(kind, hash), {}, true};
        if (!clean_media(kind, f.name, data, f.data, err)) return false;
        files.push_back(std::move(f));
        return true;
    };
    if (p.map.loading && !add(0, 0, p.named(k_loading))) return false;
    if (!p.map.song.empty() && !add(1, 0, p.map.song)) return false;
    std::sort(p.map.textures.begin(), p.map.textures.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    for (size_t i = 0; i < p.map.textures.size(); i++) {
        const auto& [hash, picture] = p.map.textures[i];
        if ((!i || hash != p.map.textures[i - 1].first) && !add(2, hash, picture)) return false;
    }
    out = zip(files);
    return true;
}

bool make(const std::vector<u8>& package, Made& out, std::string& err) {
    out = Made();
    Package p;
    if (!p.open(package, err)) return false;
    const tbmap::Map& m = p.map;
    level_of_ours::Made level;
    if (!level_of_ours::of(m.level, m.textures, level, err)) return false;
    out.left_out = level.left_out;
    std::vector<File> files = p.first_files(level.level);
    if (!m.weapons.empty()) files.push_back({k_weapons, m.weapons});
    const auto add_folder = [&](const char* folder, std::vector<std::pair<std::string, std::vector<u8>>> its) {
        std::sort(its.begin(), its.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
        for (size_t i = 0; i < its.size(); i++) {
            const std::string name = folder + its[i].first;
            if ((i && its[i].first == its[i - 1].first) || !most_bytes(name) || its[i].second.empty()) out.left_out++;
            else files.push_back({name, its[i].second});
        }
    };
    add_folder(k_units, m.units);
    add_folder(k_models, m.hd);

    std::vector<u8> body, own, beside;
    put(body, (u32)files.size(), 2);
    for (const File& f : files) {
        if (f.data.size() > most_bytes(f.name)) { err = f.name + " is too big"; return false; }
        put(body, (u32)f.name.size(), 1);
        body.insert(body.end(), f.name.begin(), f.name.end());
        put(body, (u32)f.data.size(), 4);
        own.insert(own.end(), f.data.begin(), f.data.end());
    }

    // its pictures and its music, clean, in the recipe's order
    auto add = [&](u32 kind, u64 hash, const std::vector<u8>& data) {
        const std::string name = media_name(kind, hash);
        std::vector<u8> d;
        if (!clean_media(kind, name, data, d, err)) return false;
        const Media what{name, (u32)d.size(), sha256(d.data(), d.size())};
        put(beside, kind, 1);
        put(beside, (u32)hash, 4);
        put(beside, (u32)(hash >> 32), 4);
        put(beside, what.size, 4);
        beside.insert(beside.end(), what.sha.begin(), what.sha.end());
        out.media.emplace_back(what, std::move(d));
        return true;
    };
    if (m.loading && !add(0, 0, p.named(k_loading))) return false;
    if (!m.song.empty() && !add(1, 0, m.song)) return false;
    for (const auto& [name, picture] : level.pictures) if (!add(2, name, picture)) return false;
    if (out.media.size() > MAX_MEDIA) { err = "the level has too many pictures"; return false; }
    put(body, (u32)out.media.size(), 2);
    body.insert(body.end(), beside.begin(), beside.end());
    put(body, (u32)own.size(), 4);
    body.insert(body.end(), own.begin(), own.end());

    for (const auto& f : out.media) files.push_back({f.first.name, f.second, true});
    const std::vector<u8> made = zip(files);
    if (made.size() > tbmap::MAX_PACKAGE_BYTES) { err = "the level is bigger than " + std::to_string(tbmap::MAX_PACKAGE_BYTES >> 20) + " MB"; return false; }
    out.sha = sha256(made.data(), made.size());
    const std::vector<u8> packed = deflate(body);
    std::vector<u8>& r = out.recipe;
    r = {'T', 'B', 'R', 'C'};
    put(r, VERSION, 4);
    put(r, (u32)body.size(), 4);
    r.insert(r.end(), out.sha.begin(), out.sha.end());
    r.insert(r.end(), packed.begin(), packed.end());
    if (files.size() > MAX_FILES + out.media.size() || r.size() > MAX_RECIPE_BYTES || body.size() > MAX_BODY_BYTES) {
        err = "without its pictures and its music it is bigger than " + std::to_string(MAX_RECIPE_BYTES >> 20) + " MB";
        return false;
    }
    const Fetch here = [&](const Media& what, std::vector<u8>& d) {
        for (const auto& f : out.media) if (f.first.name == what.name) { d = f.second; return true; }
        return false;
    };
    std::vector<u8> again;
    if (!build(r, nullptr, here, again, err)) return false;
    if (again != made) { err = "the level could not be put together again"; return false; }
    return true;
}

bool needs_disc(const std::vector<u8>& recipe) { return recipe.size() >= HEAD && recipe[4] == VERSION_OF_DISC && !recipe[5] && !recipe[6] && !recipe[7]; }

namespace {

bool read_sha(Reader& r, Sha& to) {
    const u8* p = r.take(to.size());
    if (p) memcpy(to.data(), p, to.size());
    return p != nullptr;
}

// The files of a recipe, in the only order they may be in: manifest.json, level.bind, the battles' scripts in the order of
// tbmap::BATTLE_TYPES, weapons.json, units/ and hd/ by their names
bool read_files(Reader& r, Parsed& out) {
    const auto place = [](const std::string& name) {
        size_t at = 0;
        for (const std::string one : {k_manifest, k_level}) { if (name == one) return at; at++; }
        for (size_t type = 0; type < (size_t)tbmap::BATTLE_TYPE_COUNT; type++, at++) if (name == script_name(type)) return at;
        return at + (name == k_weapons ? 0 : starts(name, k_units) ? 1 : 2);
    };
    const u32 count = r.get(2);
    if (count < 2 || count > MAX_FILES) return false;
    for (u32 k = 0; k < count; k++) {
        const u32 letters = r.get(1);
        const u8* const text = r.take(letters);
        if (!text) return false;
        Parsed::Out f{std::string((const char*)text, letters), r.get(4), {}};
        if (r.bad || !f.size || f.size > most_bytes(f.name) || (k < 2 && place(f.name) != k)) return false;
        if (k && std::pair(place(f.name), f.name) <= std::pair(place(out.files.back().name), out.files.back().name)) return false;
        f.pieces.push_back({OWN, f.size, 0});
        out.files.push_back(std::move(f));
    }
    return true;
}

// Those of the first version: which disc files it copies from, then manifest.json, level.bind and the scripts, by number, in pieces
bool read_files_of_disc(Reader& r, Parsed& out) {
    constexpr u32 MOST_PIECES = 100000, FIRST_SCRIPT = 2, FILES = FIRST_SCRIPT + (u32)tbmap::BATTLE_TYPE_COUNT;
    const u32 sources = r.get(2);
    if (sources > SOURCES) return false;
    out.src.resize(sources);
    for (Parsed::Src& s : out.src) {
        s.id = r.get(2);
        if (!read_sha(r, s.sha) || s.id >= SOURCES) return false;
    }
    const u32 count = r.get(1);
    if (count < 2 || count > FILES) return false;
    for (u32 k = 0, last = 0; k < count; k++) {
        const u32 which = r.get(1), size = r.get(4), pieces = r.get(4);
        if (r.bad || which >= FILES || (k < 2 ? which != k : which <= last)) return false;
        last = which;
        Parsed::Out f{which >= FIRST_SCRIPT ? script_name(which - FIRST_SCRIPT) : which ? k_level : k_manifest, size, {}};
        if (f.size > most_bytes(f.name) || pieces > MOST_PIECES) return false;
        u64 total = 0;
        for (u32 o = 0; o < pieces; o++) {
            Piece p{r.get(2), r.get(4), 0};
            if (p.source != OWN) p.at = r.get(4);
            if (r.bad || !p.len || (total += p.len) > f.size) return false;
            if (p.source != OWN && (!which || p.source >= sources)) return false;
            f.pieces.push_back(p);
        }
        if (total != f.size) return false;
        out.files.push_back(std::move(f));
    }
    return true;
}

bool read_recipe(const std::vector<u8>& recipe, Parsed& out, std::string& err) {
    out = Parsed();
    err = "the recipe is damaged";
    if (recipe.size() < HEAD || recipe.size() > MAX_RECIPE_BYTES || memcmp(recipe.data(), "TBRC", 4)) return false;
    Reader h{recipe.data(), HEAD};
    h.get(4);
    const u32 version = h.get(4);
    if (version != VERSION && version != VERSION_OF_DISC) { err = "the recipe is for another version of the launcher"; return false; }
    const u32 size = h.get(4);
    std::vector<u8> body;
    if (size > MAX_BODY_BYTES || !tbmap::inflate(&recipe[HEAD], recipe.size() - HEAD, body, size) || body.size() != size) return false;
    Reader r{body.data(), body.size()};
    if (!(version == VERSION ? read_files(r, out) : read_files_of_disc(r, out))) return false;
    u64 own = 0;
    for (const Parsed::Out& f : out.files) for (const Piece& p : f.pieces) own += p.source == OWN ? p.len : 0;

    const u32 media = r.get(2);
    if (media > MAX_MEDIA) return false;
    u64 bytes = 0;
    for (u32 k = 0, kind = 0; k < media; k++) {
        const u32 now = r.get(1);
        const u64 low = r.get(4), hash = low | (u64)r.get(4) << 32;
        Media m{media_name(std::min(now, 2u), hash), r.get(4), {}};
        // one loading picture, one song, then the textures by hash: "textures/<hash>" sorts as its number does
        if (!read_sha(r, m.sha) || now > 2 || (now < 2 && hash) || (k && (now < kind || (now == kind && (now < 2 || m.name <= out.media.back().name))))) return false;
        if (!m.size || (bytes += m.size) > tbmap::MAX_PACKAGE_BYTES || (now == 1 && m.size > MAX_SONG_BYTES)) return false;
        kind = now;
        out.media.push_back(m);
    }
    const u32 rest = r.get(4);
    const u8* p = r.take(rest);
    if (!p || rest != own || r.at != r.n) return false;
    out.own.assign(p, p + rest);
    err.clear();
    return true;
}

}  // namespace

bool media_of(const std::vector<u8>& recipe, std::vector<Media>& out, std::string& err) {
    Parsed p;
    out.clear();
    if (!read_recipe(recipe, p, err)) return false;
    out = std::move(p.media);
    return true;
}

bool build(const std::vector<u8>& recipe, const Source& disc, const Fetch& fetch, std::vector<u8>& package, std::string& err) {
    package.clear();
    Parsed r;
    if (!read_recipe(recipe, r, err)) return false;
    std::vector<std::vector<u8>> src(r.src.size());
    for (size_t i = 0; i < src.size(); i++)
        if (!disc || !disc(r.src[i].id, src[i]) || sha256(src[i].data(), src[i].size()) != r.src[i].sha) {
            err = "the level needs a file that this disc does not have";
            return false;
        }
    std::vector<File> files;
    size_t own = 0;
    for (const Parsed::Out& f : r.files) {
        File made{f.name, {}};
        for (const Piece& p : f.pieces) {
            const std::vector<u8>& from = p.source == OWN ? r.own : src[p.source];
            const size_t at = p.source == OWN ? own : p.at;
            if (at > from.size() || p.len > from.size() - at) { err = "the recipe is damaged"; return false; }
            made.data.insert(made.data.end(), from.begin() + (long)at, from.begin() + (long)(at + p.len));
            if (p.source == OWN) own += p.len;
        }
        files.push_back(std::move(made));
    }
    for (const Media& m : r.media) {
        std::vector<u8> d, clean;
        if (!fetch || !fetch(m, d) || d.size() != m.size || sha256(d.data(), d.size()) != m.sha) { err = m.name + " is missing or damaged"; return false; }
        if (!(m.name == k_music ? clean_mp3(d, clean) : clean_png(d, clean)) || clean != d) { err = m.name + " is not one that can be shared"; return false; }
        files.push_back({m.name, std::move(d), true});
    }
    std::vector<u8> made = zip(files);
    if (memcmp(sha256(made.data(), made.size()).data(), &recipe[12], 32)) { err = "the recipe is damaged"; return false; }
    tbmap::Map m;
    if (!tbmap::parse(made, "", m, err)) return false;
    package = std::move(made);
    return true;
}

bool is_clean(const std::vector<u8>& recipe, const Fetch& fetch, std::string& err) {
    std::vector<u8> package;
    Made again;
    if (needs_disc(recipe)) { err = "an older launcher made it"; return false; }
    if (!build(recipe, nullptr, fetch, package, err) || !make(package, again, err)) return false;
    if (again.recipe != recipe) { err = "the recipe is not the one the launcher makes for this level"; return false; }
    return true;
}

}  // namespace recipe
