// recipe.cpp - custom levels as recipes: see recipe.h and docs/RECIPE_FORMAT.md.
#include "recipe.h"

#include <algorithm>
#include <cstring>

namespace recipe {

namespace {

const u16 OWN = 0xFFFF;            // an operation's source: the author's own bytes
const u32 MIN_COPY = 16;           // a shorter match costs more than its bytes
const u32 MAX_OPS = 100000;        // in one file
const size_t HEAD = 4 + 4 + 4 + 32;

struct File { std::string name; std::vector<u8> data; };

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
        const std::vector<u8> packed = deflate(f.data);
        const u32 at = (u32)out.size();
        std::vector<u8> h;
        put(h, 20, 2);                    // the version it takes to unpack it
        put(h, 0, 2);
        put(h, 8, 2);                     // deflate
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

// the files a recipe carries, in the only order it may: manifest.json, level.bind, then the battles' scripts
const char* const k_files[] = {"manifest.json", "level.bind", "rules/deathmatch.bin", "rules/bombball.bin",
                               "rules/domination.bin", "rules/capture.bin"};
const u32 k_modes[] = {0, 0, tbmap::DEATHMATCH, tbmap::BOMBBALL, tbmap::DOMINATION, tbmap::CAPTURE};
const size_t FILES = sizeof k_files / sizeof *k_files;
u32 most_bytes(size_t file) { return file == 1 ? tbmap::MAX_LEVEL_BYTES : file ? 256u << 10 : 64u << 10; }

// ---------------------------------------------------------------- finding a file's bytes on the disc
struct Finder {
    std::vector<std::vector<u8>> src = std::vector<std::vector<u8>>(SOURCES);
    struct Place { u32 source, at, next; };
    std::vector<Place> places;
    std::vector<u32> head = std::vector<u32>(1u << 21, ~0u);

    static u32 hash(const u8* p) {
        u64 a, b;
        memcpy(&a, p, 8);
        memcpy(&b, p + 8, 8);
        return (u32)((a * 0x9E3779B97F4A7C15ull ^ b) * 0xC2B2AE3D27D4EB4Full >> 43);
    }
    // the places looked at first are the last ones added: the level the map is made from
    Finder(const Source& disc, u32 base) {
        for (u32 k = 0; k < SOURCES; k++) {
            const u32 s = (k + 7 * (base + 1)) % SOURCES;
            if (!disc(s, src[s])) { src[s].clear(); continue; }
            for (u32 at = 0; at + MIN_COPY <= src[s].size(); at += 4) {
                u32& h = head[hash(&src[s][at])];
                places.push_back({s, at, h});
                h = (u32)places.size() - 1;
            }
        }
    }
    struct Op { u32 len; u16 source; u32 at; };
    std::vector<Op> ops(const std::vector<u8>& d, std::vector<u8>& own) const {
        std::vector<Op> out;
        size_t kept = 0;      // bytes before it are in out
        auto flush = [&](size_t to) {
            if (to > kept) out.push_back({(u32)(to - kept), OWN, 0});
            own.insert(own.end(), d.begin() + (long)kept, d.begin() + (long)to);
            kept = to;
        };
        for (size_t i = 0; i + MIN_COPY <= d.size();) {
            u32 best = 0, back = 0;
            const Place* hit = nullptr;
            int tries = 256;
            for (u32 c = head[hash(&d[i])]; c != ~0u && tries; c = places[c].next, tries--) {
                const Place& p = places[c];
                const std::vector<u8>& s = src[p.source];
                u32 l = 0, b = 0;
                while (i + l < d.size() && p.at + l < s.size() && d[i + l] == s[p.at + l]) l++;
                if (l < MIN_COPY) continue;
                while (i - b > kept && p.at > b && d[i - b - 1] == s[p.at - b - 1]) b++;
                if (l + b > best) { best = l + b; back = b; hit = &p; }
            }
            if (!hit) { i++; continue; }
            flush(i - back);
            out.push_back({best, (u16)hit->source, hit->at - back});
            kept += best;
            i = kept;
        }
        flush(d.size());
        return out;
    }
};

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
            // the levels' first entry, by edition (runtime/cdrom.cpp dat_layout)
            else if (name.compare(0, 11, "SLUS_008.69") == 0) m_levels = 213;
            else if (name.compare(0, 11, "SCES_029.86") == 0) m_levels = 513;
            else if (name.compare(0, 11, "SCES_019.23") == 0) m_levels = 473;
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

// ---------------------------------------------------------------- recipes
bool make(const std::vector<u8>& package, const Source& disc, std::vector<u8>& out, Sha& sha,
          std::vector<std::string>& left_out, std::string& err) {
    out.clear();
    left_out.clear();
    tbmap::Map m;
    std::vector<std::pair<std::string, std::vector<u8>>> all;
    if (!tbmap::parse(package, "", m, err) || !tbmap::unzip(package, all, err)) return false;
    std::vector<File> files(2);
    files[0].name = k_files[0];
    files[1] = {k_files[1], m.level};
    for (auto& f : all)
        if (f.first.substr(f.first.find_last_of('/') + 1) == k_files[0]) { files[0].data = std::move(f.second); break; }
    for (size_t i = 2; i < FILES; i++)
        for (const auto& r : m.rules)
            if (r.first == k_modes[i]) { files.push_back({k_files[i], r.second}); break; }
    if (!m.textures.empty()) left_out.push_back("textures/");
    if (!m.song.empty()) left_out.push_back("music.mp3");
    if (!m.loading.empty()) left_out.push_back("loading.png");
    if (!m.units.empty()) left_out.push_back("units/");

    const Finder finder(disc, (u32)m.base);
    std::vector<u8> own, body, list;
    std::vector<u32> used;
    for (const File& f : files) {
        const size_t i = (size_t)(std::find_if(k_files, k_files + FILES, [&](const char* n) { return f.name == n; }) - k_files);
        if (f.data.size() > most_bytes(i)) { err = f.name + " is too big"; return false; }
        std::vector<Finder::Op> ops;
        if (i) ops = finder.ops(f.data, own);
        else if (!f.data.empty()) {   // the manifest is the author's, and the server reads it: never a copy
            ops.push_back({(u32)f.data.size(), OWN, 0});
            own.insert(own.end(), f.data.begin(), f.data.end());
        }
        if (ops.size() > MAX_OPS) { err = f.name + " is in too many pieces"; return false; }
        put(list, (u32)i, 1);
        put(list, (u32)f.data.size(), 4);
        put(list, (u32)ops.size(), 4);
        for (const Finder::Op& op : ops) {
            u16 s = op.source;
            if (s != OWN) {
                const auto at = std::find(used.begin(), used.end(), s);
                s = (u16)(at - used.begin());
                if (at == used.end()) used.push_back(op.source);
            }
            put(list, s, 2);
            put(list, op.len, 4);
            if (s != OWN) put(list, op.at, 4);
        }
    }
    if (own.size() > MAX_OWN_BYTES) {
        err = "the level has " + std::to_string(own.size() >> 10) + " KB that are not on the disc: at most " + std::to_string(MAX_OWN_BYTES >> 10);
        return false;
    }
    put(body, (u32)used.size(), 2);
    for (u32 s : used) {
        put(body, s, 2);
        const Sha h = sha256(finder.src[s].data(), finder.src[s].size());
        body.insert(body.end(), h.begin(), h.end());
    }
    put(body, (u32)files.size(), 1);
    body.insert(body.end(), list.begin(), list.end());
    put(body, (u32)own.size(), 4);
    body.insert(body.end(), own.begin(), own.end());

    const std::vector<u8> made = zip(files);
    sha = sha256(made.data(), made.size());
    const std::vector<u8> packed = deflate(body);
    out = {'T', 'B', 'R', 'C'};
    put(out, VERSION, 4);
    put(out, (u32)body.size(), 4);
    out.insert(out.end(), sha.begin(), sha.end());
    out.insert(out.end(), packed.begin(), packed.end());
    if (out.size() > MAX_RECIPE_BYTES || body.size() > MAX_BODY_BYTES) { err = "the level's recipe is too big"; return false; }
    std::vector<u8> again;
    if (!build(out, disc, again, err)) return false;
    if (again != made) { err = "the level could not be put together again"; return false; }
    return true;
}

bool build(const std::vector<u8>& recipe, const Source& disc, std::vector<u8>& package, std::string& err) {
    package.clear();
    err = "the recipe is damaged";
    if (recipe.size() < HEAD || recipe.size() > MAX_RECIPE_BYTES || memcmp(recipe.data(), "TBRC", 4)) return false;
    Reader h{recipe.data(), HEAD};
    h.get(4);
    if (h.get(4) != VERSION) { err = "the recipe is for another version of the launcher"; return false; }
    const u32 size = h.get(4);
    std::vector<u8> body;
    if (size > MAX_BODY_BYTES || !tbmap::inflate(&recipe[HEAD], recipe.size() - HEAD, body, size) || body.size() != size) return false;
    Reader r{body.data(), body.size()};
    std::vector<std::vector<u8>> src(r.get(2));
    if (src.size() > SOURCES) return false;
    for (std::vector<u8>& s : src) {
        const u32 id = r.get(2);
        const u8* want = r.take(32);
        if (!want || id >= SOURCES) return false;
        if (!disc(id, s) || memcmp(sha256(s.data(), s.size()).data(), want, 32)) {
            err = "the level needs a file that this disc does not have";
            return false;
        }
    }
    // the operations come first and the author's bytes last: where those start is known once all are read
    struct Op { u32 source, len, at; };
    std::vector<std::vector<Op>> ops;
    std::vector<File> files(r.get(1));
    if (files.size() < 2 || files.size() > FILES) return false;
    u64 own = 0;
    for (size_t k = 0, last = 0; k < files.size(); k++) {
        const u32 i = r.get(1), bytes = r.get(4), n = r.get(4);
        if (r.bad || i >= FILES || (k < 2 ? i != k : i <= last) || bytes > most_bytes(i) || n > MAX_OPS) return false;
        last = i;
        files[k].name = k_files[i];
        u64 total = 0;
        std::vector<Op> list;
        for (u32 o = 0; o < n; o++) {
            Op op{r.get(2), r.get(4), 0};
            if (op.source != OWN) op.at = r.get(4);
            if (r.bad || !op.len || (total += op.len) > bytes) return false;
            if (op.source == OWN) own += op.len;
            else if (!i || op.source >= src.size() || (u64)op.at + op.len > src[op.source].size()) return false;
            list.push_back(op);
        }
        if (total != bytes) return false;
        ops.push_back(std::move(list));
    }
    const u32 rest = r.get(4);
    const u8* p = r.take(rest);
    if (!p || rest != own || rest > MAX_OWN_BYTES || r.at != r.n) return false;
    for (size_t k = 0; k < files.size(); k++)
        for (const Op& op : ops[k]) {
            const u8* from = op.source == OWN ? p : &src[op.source][op.at];
            files[k].data.insert(files[k].data.end(), from, from + op.len);
            if (op.source == OWN) p += op.len;
        }
    std::vector<u8> made = zip(files);
    if (memcmp(sha256(made.data(), made.size()).data(), &recipe[12], 32)) return false;
    tbmap::Map m;
    if (!tbmap::parse(made, "", m, err)) return false;
    package = std::move(made);
    err.clear();
    return true;
}

bool is_clean(const std::vector<u8>& recipe, const Source& disc, std::string& err) {
    std::vector<u8> package, again;
    std::vector<std::string> left_out;
    Sha sha;
    if (!build(recipe, disc, package, err) || !make(package, disc, again, sha, left_out, err)) return false;
    if (again != recipe) { err = "the recipe is not the one the launcher makes for this level"; return false; }
    return true;
}

}  // namespace recipe
