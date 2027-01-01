// tbmatch - matchmaking, introducer and relay server for Team Buddies online play (2-6 players).
//
// One UDP port. A game asks for a quick match (fullest open public room with the same build and
// disc, or a new one it hosts), a private room (short code to share) or a room by code. Members
// get everyone's public address as the server sees it plus the LAN address they report, so the
// games can punch holes and play peer to peer. The host's START closes the room to joins; from then
// on the server only relays, per pair, for members that bound to it with their member key. The wire
// format and the client flow are documented in tbmatch_proto.h.
//
// Hardening: stateless address cookies before any state or larger reply (no amplification, no
// spoofed members); keyed MACs on every member message; per-IP token buckets; fixed caps on every
// table; keyed hashing for client-chosen keys; malformed input dropped silently; single-threaded.
// State is memory only, except the 32-byte key in TBMATCH_KEY_FILE (cookies survive a restart).
// Logs carry counts only, never addresses, tickets or keys. The last rooms and who was in them are kept in memory for the
// project's panel (HISTORY), which alone can ask for them; so are the battles they played (BATTLE, BATTLES), and how many
// players each country had in a month (PLACES), which no name, room or address goes with.
//
// Build (Linux): g++ -std=c++17 -O2 -Wall -Wextra -static -o tbmatch tbmatch.cpp
// Run:           TBMATCH_KEY_FILE=/data/tbmatch.key tbmatch [--port 7847]
// Health:        tbmatch --health [--port 7847]      (exit 0 = a local PING got its PONG)
#include "countries.h"
#include "distances.h"
#include "pass.h"
#include "tbmatch_proto.h"

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <map>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

using namespace tbm;

namespace {

// ---------------------------------------------------------------- limits (ms unless noted)
#ifndef TBM_MEMBER_TIMEOUT_MS
#define TBM_MEMBER_TIMEOUT_MS 10000
#endif
#ifndef TBM_RELAY_IDLE_MS
#define TBM_RELAY_IDLE_MS 60000
#endif
#ifndef TBM_LOBBY_MAX_MS
#define TBM_LOBBY_MAX_MS (30 * 60 * 1000)
#endif
const uint64_t MEMBER_TIMEOUT_MS = TBM_MEMBER_TIMEOUT_MS; // lobby: silent member removed
const uint64_t RELAY_IDLE_MS = TBM_RELAY_IDLE_MS;         // started room dropped when idle
const uint64_t LOBBY_MAX_MS = TBM_LOBBY_MAX_MS;           // lobby (and its code) hard lifetime
const uint64_t COOKIE_EPOCH_MS = 30000;                   // cookie valid 1-2 epochs
const size_t HISTORY_BATTLES = 8192;                      // battles remembered, of all rooms
const int ROOM_BATTLES = 500;                             // and at most so many of one room
const size_t HISTORY_ROOMS = 2 * 4096;                    // rooms remembered; those open are 4096 at most
const uint64_t HOUSE_MS = 250, STATS_MS = 60000;
const size_t MAX_ROOMS = 4096;
const size_t PUT_OUT_MOST = 64;    // players a room remembers as put out by its host
const int MAX_MEMBERS_PER_IP = 16; // generous: CGNAT puts many players behind one IP
const double CTRL_RATE = 20, CTRL_BURST = 40;            // control packets/s per IP
const double JOINFAIL_RATE = 0.2, JOINFAIL_BURST = 10;   // wrong room codes per IP
const double LIST_RATE = 4, LIST_BURST = 12;             // room lists per IP (a launcher asks for four things every 2 s)
// relayed packets per sending member. The host (member 0) has more: it sends to every other player, and passes on
// what two players who cannot reach each other send (6 players, all relayed: about 1500 packets/s).
const double RELAY_PPS = 400, RELAY_PPS_BURST = 800, RELAY_HOST_PPS = 1800, RELAY_HOST_PPS_BURST = 3600;
const double RELAY_BPS = 256 * 1024, RELAY_BPS_BURST = 512 * 1024, RELAY_HOST_BPS = 512 * 1024, RELAY_HOST_BPS_BURST = 1024 * 1024;
const size_t LIMIT_SLOTS = 1 << 16; // per-IP buckets, indexed by keyed hash (fixed memory)

volatile sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }

void log_line(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void log_line(const char* fmt, ...) {
    char ts[32];
    time_t t = time(nullptr);
    struct tm tmv;
    gmtime_r(&t, &tmv);
    strftime(ts, sizeof ts, "%Y-%m-%dT%H:%M:%SZ", &tmv);
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    printf("%s %s\n", ts, msg);
    fflush(stdout);
}

uint64_t now_ms() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}

bool random_bytes(void* p, size_t n) {
    uint8_t* b = (uint8_t*)p;
    while (n) {
        ssize_t r = getrandom(b, n, 0);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return false;
        b += r;
        n -= (size_t)r;
    }
    return true;
}

// ---------------------------------------------------------------- keys
uint8_t g_kcookie[16], g_khash[16];

struct KeyedHash { // client-chosen keys must not be able to force hash collisions
    size_t operator()(uint64_t x) const { return (size_t)siphash24(g_khash, &x, sizeof x); }
};

// ---------------------------------------------------------------- basic types
struct Endpoint {
    uint32_t ip = 0;   // network order
    uint16_t port = 0; // network order
    bool operator==(const Endpoint& o) const { return ip == o.ip && port == o.port; }
    bool operator!=(const Endpoint& o) const { return !(*this == o); }
};
sockaddr_in sa_of(const Endpoint& e) {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = e.ip;
    a.sin_port = e.port;
    return a;
}

struct Bucket {
    double tokens = -1; // < 0: never used, starts full
    uint64_t last = 0;
    void refill(double rate, double burst, uint64_t t) {
        if (tokens < 0) {
            tokens = burst;
            last = t;
        } else if (t > last) {
            tokens = std::min(burst, tokens + (double)(t - last) * rate / 1000.0);
            last = t;
        }
    }
    bool has(double rate, double burst, uint64_t t, double cost = 1) {
        refill(rate, burst, t);
        return tokens >= cost;
    }
    bool take(double rate, double burst, uint64_t t, double cost = 1) {
        if (!has(rate, burst, t, cost)) return false;
        tokens -= cost;
        return true;
    }
};

struct Member {
    bool used = false;
    NamedMember who = {};  // IDENT: who plays (id 0: it did not say)
    uint32_t account = 0;  // with who, a registered player's
    uint64_t ticket = 0;
    Endpoint pub;          // last address seen from it (validated by cookie)
    uint32_t count_ip = 0; // the IP its per-IP count was charged to
    Addr4 lan = {};
    uint64_t last = 0;     // last authenticated message
    uint8_t key[16] = {};
    uint8_t old_key[16] = {}; // before its last REJOIN: good for another one until `key` is first used
    bool has_old_key = false;
    uint64_t rejoin = 0;   // the nonce of its last REJOIN
    bool bound = false;    // relay
    Endpoint relay;
    Bucket pps, bps;
    bool seq_init = false;
    uint32_t seq_hi = 0;
    uint64_t seq_win = 0;
    uint8_t tells = 0;     // Tells
    uint64_t ping_sum = 0; // ms, of all the times its game told the referee its ping
    uint32_t ping_times = 0;
};

// Who the host put out of a room (KICK), and how it is known again if it comes back
struct PutOut {
    uint64_t ticket = 0;   // its game, which may not have heard of it yet
    uint32_t id = 0;       // the same game, as the host knows it
    uint32_t ip = 0;
    uint32_t account = 0;  // 0: a guest
};

struct RoomS {
    uint32_t id = 0;
    uint32_t hist = 0; // its number in the history
    uint32_t battle = 0, battle_begin = 0; // the last battle's number there, and the frame it began at
    int battles = 0;
    char code[CODE_LEN] = {};
    bool is_public = false;
    uint8_t state = ROOM_LOBBY;
    bool by_address = false; // it started with its host alone: the others joined the host by address
    uint16_t rev = 0;
    uint64_t build = 0, disc = 0;
    Seats seats = {}; // as its host said (SEATS)
    About about = {}; // what its host runs, as it said (ABOUT); proto 0: it did not
    uint8_t nonce[16] = {};
    uint64_t created = 0, active = 0;
    Member m[ROOM_SLOTS];
    std::vector<PutOut> put_out; // the last PUT_OUT_MOST
    template <class T> bool is_out(T PutOut::*known_by, T value) const {
        return std::any_of(put_out.begin(), put_out.end(), [&](const PutOut& p) { return p.*known_by == value; });
    }
    int count() const {
        int n = 0;
        for (const Member& x : m) n += x.used;
        return n;
    }
    int most() const { return seats.players ? std::min<int>(seats.players, ROOM_SLOTS) : ROOM_SLOTS; }
    bool full() const { return count() >= most(); }
    bool has_base_for_one_more() const { return !seats.bases || count() < seats.bases; }   // computer teams make room
};

struct Stats {
    uint64_t ref_rooms = 0, ref_frames = 0, ref_pkts = 0, ref_overflow = 0; // input referee
    uint64_t rx = 0, malformed = 0, ratelimited = 0, cookies = 0, bad_mac = 0, relay_drop = 0;
    uint64_t relay_pkts = 0, relay_bytes = 0, send_fail = 0, errors = 0, rooms_made = 0, starts = 0, lists = 0;
};

// ---------------------------------------------------------------- state
int g_sock = -1;
std::unordered_map<uint32_t, RoomS> g_rooms;                // id (server random) -> room
std::unordered_map<uint64_t, uint32_t> g_codes;             // packed code (server random) -> id
std::unordered_map<uint64_t, uint32_t, KeyedHash> g_tickets; // member ticket -> room id
std::unordered_map<uint64_t, int, KeyedHash> g_ip_members;  // ip -> members charged to it
std::vector<Bucket> g_ctrl, g_joinfail, g_list;             // LIMIT_SLOTS each
Stats g_st;

size_t limit_slot(uint32_t ip) { return (size_t)siphash24(g_khash, &ip, sizeof ip) & (LIMIT_SLOTS - 1); }

uint64_t code_key(const char* c) {
    uint64_t k = 0;
    memcpy(&k, c, CODE_LEN);
    return k;
}
bool normalize_code(const char* in, char* out) {
    for (int i = 0; i < CODE_LEN; i++) {
        char c = in[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        bool ok = false;
        for (int j = 0; j < 32; j++) ok |= CODE_ALPHABET[j] == c;
        if (!ok) return false;
        out[i] = c;
    }
    return true;
}

// Only private / CGNAT / link-local LAN addresses are passed to peers (no aiming punches at others).
Addr4 sanitize_lan(const Addr4& a) {
    uint32_t ip = ntohl(a.ip);
    bool priv = (ip >> 24) == 10 || (ip >> 20) == (172u << 4 | 1) || (ip >> 16) == (192u << 8 | 168) ||
                (ip >> 16) == (169u << 8 | 254) || (ip >> 22) == (100u << 2 | 1);
    if (!priv || a.port == 0) return Addr4{0, 0};
    return a;
}

// ---------------------------------------------------------------- sending
template <class T> void init(T& p, uint8_t type) {
    memset(&p, 0, sizeof p);
    p.h.magic = MAGIC;
    p.h.version = VERSION;
    p.h.type = type;
}
void send_raw(const void* p, size_t n, const Endpoint& to) {
    sockaddr_in a = sa_of(to);
    if (sendto(g_sock, p, n, MSG_DONTWAIT, (const sockaddr*)&a, sizeof a) < 0) g_st.send_fail++;
}
template <class T> void send_pkt(const T& p, const Endpoint& to) { send_raw(&p, sizeof p, to); }

uint64_t cookie_for(const Endpoint& e, uint64_t epoch) {
    uint8_t b[14];
    memcpy(b, &e.ip, 4);
    memcpy(b + 4, &e.port, 2);
    memcpy(b + 6, &epoch, 8);
    return siphash24(g_kcookie, b, sizeof b);
}
uint64_t cookie_now(const Endpoint& e, uint64_t t) { return cookie_for(e, t / COOKIE_EPOCH_MS); }
bool cookie_ok(const Endpoint& e, uint64_t c, uint64_t t) {
    uint64_t ep = t / COOKIE_EPOCH_MS;
    return mac_equal(c, cookie_for(e, ep)) || (ep > 0 && mac_equal(c, cookie_for(e, ep - 1)));
}

void send_cookie(uint64_t ticket, const Endpoint& to, uint64_t t) {
    Cookie c;
    init(c, T_COOKIE);
    c.ticket = ticket;
    c.cookie = cookie_now(to, t);
    send_pkt(c, to);
    g_st.cookies++;
}
void send_error(uint64_t ticket, uint8_t code, const Endpoint& to) {
    Error e;
    init(e, T_ERROR);
    e.ticket = ticket;
    e.code = code;
    send_pkt(e, to);
}

void send_room_to(const RoomS& r, int s, uint64_t t) {
    const Member& me = r.m[s];
    Room p;
    init(p, T_ROOM);
    p.ticket = me.ticket;
    p.cookie = cookie_now(me.pub, t);
    p.room = r.id;
    p.rev = r.rev;
    p.state = r.state;
    p.you = (uint8_t)s;
    memcpy(p.code, r.code, CODE_LEN);
    for (int i = 0; i < ROOM_SLOTS; i++) {
        const Member& x = r.m[i];
        if (!x.used) continue;
        p.m[i].flags = MEMBER_PRESENT;
        p.m[i].pub.ip = x.pub.ip;
        p.m[i].pub.port = x.pub.port;
        p.m[i].lan = x.lan;
    }
    send_pkt(p, me.pub);
}
void push_room(const RoomS& r, uint64_t t) {
    for (int i = 0; i < ROOM_SLOTS; i++)
        if (r.m[i].used) send_room_to(r, i, t);
}
void room_changed(RoomS& r, uint64_t t) {
    r.rev++;
    push_room(r, t);
}

void send_joined(const RoomS& r, int s, uint64_t t) {
    const Member& me = r.m[s];
    Joined j;
    init(j, T_JOINED);
    j.ticket = me.ticket;
    j.cookie = cookie_now(me.pub, t);
    j.room = r.id;
    j.slot = (uint8_t)s;
    memcpy(j.code, r.code, CODE_LEN);
    memcpy(j.key, me.key, 16);
    memcpy(j.nonce, r.nonce, 16);
    send_pkt(j, me.pub);
}

// ---------------------------------------------------------------- who plays (IDENT, NAMES)
uint8_t g_pass_key[32];
bool g_have_pass_key = false;

NamedMember named(const Member& m) { // with what it plays on, which is not in the history
    NamedMember w = m.who;
    if (w.flags & NAME_KNOWN) w.flags |= m.tells & TELLS_PHONE ? NAME_PHONE : m.tells & TELLS_PC ? NAME_PC : 0;
    return w;
}
void send_names_to(const RoomS& r, int s) {
    Names n;
    init(n, T_NAMES);
    n.ticket = r.m[s].ticket;
    n.room = r.id;
    for (int i = 0; i < ROOM_SLOTS; i++)
        if (r.m[i].used) n.m[i] = named(r.m[i]);
    send_pkt(n, r.m[s].pub);
}

// ---------------------------------------------------------------- history (HISTORY, HISTORY_PAGE)
struct HistPerson {
    HistoryPerson p = {};
    int slot = 0;
};
struct Hist {
    uint64_t change = 0; // its place in g_hist_order: the last change has the highest
    HistoryRoom r = {};
    std::vector<HistPerson> people;
};
std::unordered_map<uint32_t, Hist> g_hist; // by number
std::map<uint64_t, uint32_t> g_hist_order; // change -> number
uint64_t g_hist_boot = 0, g_hist_change = 0;
uint32_t g_hist_n = 0;

// the clock's time `ago` ms ago, never 0
uint32_t wall(uint64_t ago = 0) { return (uint32_t)std::max<time_t>(1, time(nullptr) - (time_t)(ago / 1000)); }

void hist_changed(Hist& h) {
    g_hist_order.erase(h.change);
    h.change = ++g_hist_change;
    g_hist_order[h.change] = h.r.n;
}
uint32_t hist_open(uint8_t mode) {
    if (g_hist.size() >= HISTORY_ROOMS)
        for (auto it = g_hist_order.begin(); it != g_hist_order.end(); ++it) { // the oldest that is closed
            if (!g_hist[it->second].r.ended) continue;
            g_hist.erase(it->second);
            g_hist_order.erase(it);
            break;
        }
    Hist& h = g_hist[++g_hist_n];
    h.r.n = g_hist_n;
    h.r.opened = wall();
    h.r.mode = mode;
    hist_changed(h);
    return g_hist_n;
}
Hist* hist_of(const RoomS& r) {
    auto it = g_hist.find(r.hist);
    return it == g_hist.end() ? nullptr : &it->second;
}
HistPerson* hist_person(Hist& h, int slot) {
    for (HistPerson& p : h.people)
        if (p.slot == slot && !p.p.left) return &p;
    return nullptr;
}
void hist_came(const RoomS& r, int slot) {
    Hist* h = hist_of(r);
    if (!h) return;
    if (h->people.size() >= (size_t)HISTORY_PEOPLE)
        for (auto it = h->people.begin(); it != h->people.end(); ++it)
            if (it->p.left) { // there is one: a room holds fewer
                h->people.erase(it);
                break;
            }
    HistPerson p;
    p.slot = slot;
    p.p.came = wall();
    h->people.push_back(p);
    hist_changed(*h);
}
void hist_named(const RoomS& r, int slot) {
    Hist* h = hist_of(r);
    HistPerson* p = h ? hist_person(*h, slot) : nullptr;
    if (!p) return;
    p->p.account = r.m[slot].account;
    p->p.flags = r.m[slot].who.flags;
    memcpy(p->p.name, r.m[slot].who.name, NAME_LEN);
    for (auto it = h->people.begin(); it != h->people.end(); ++it) // it was here before, and came back
        if (it->p.left && it->p.name[0] && it->p.account == p->p.account && !memcmp(it->p.name, p->p.name, NAME_LEN)) {
            p->p.came = it->p.came;
            h->people.erase(it);
            break;
        }
    hist_changed(*h);
}
void hist_gone(const RoomS& r, int slot, uint8_t why, uint64_t t) {
    Hist* h = hist_of(r);
    HistPerson* p = h ? hist_person(*h, slot) : nullptr;
    if (!p) return; // the referee said it first
    p->p.gone = why;
    p->p.left = wall(t - std::min(t, r.m[slot].last));
    hist_changed(*h);
}
void hist_close(const RoomS& r, uint8_t end, uint64_t t) {
    Hist* h = hist_of(r);
    if (!h) return;
    for (int i = 0; i < ROOM_SLOTS; i++)
        if (r.m[i].used) hist_gone(r, i, end == END_SILENT ? GONE_SILENT : GONE_CLOSED, t);
    h->r.end = r.by_address ? (uint8_t)END_ADDRESS : end;
    h->r.ended = wall(t - std::min(t, r.active));
    hist_changed(*h);
}

// ---- the battles played in the rooms (BATTLE, BATTLES, BATTLES_PAGE)
struct Battle {
    uint64_t change = 0; // as Hist's, in g_battle_order
    HistoryBattle b = {};
};
std::unordered_map<uint32_t, Battle> g_battles; // by number
std::map<uint64_t, uint32_t> g_battle_order;    // change -> number
uint64_t g_battle_change = 0;
uint32_t g_battle_n = 0;

void battle_changed(Battle& b) {
    g_battle_order.erase(b.change);
    b.change = ++g_battle_change;
    g_battle_order[b.change] = b.b.n;
}
Battle* battle_of(const RoomS& r) {
    auto it = g_battles.find(r.battle);
    return it == g_battles.end() ? nullptr : &it->second;
}
bool same_battle(const BattleSeen& a, const BattleSeen& b) {
    return a.type == b.type && a.map == b.map && !memcmp(a.level, b.level, LEVEL_ID);
}
// Who says it may change in the middle of a battle (a player who left), and one who came back in it has another `begin`:
// a battle that runs is the same one until it is said to be over, or another map is played.
void battle_seen(RoomS& r, uint32_t begin, const BattleSeen& now) {
    Battle* b = battle_of(r);
    const bool runs = b && b->b.battle.state == BATTLE_RUNS;
    if (!b || (runs ? !same_battle(b->b.battle, now) : begin > r.battle_begin)) {
        if (r.battles >= ROOM_BATTLES) return;
        if (runs) {
            b->b.battle.state = BATTLE_CUT;
            battle_changed(*b);
        }
        if (g_battles.size() >= HISTORY_BATTLES) { // the one that changed longest ago
            g_battles.erase(g_battle_order.begin()->second);
            g_battle_order.erase(g_battle_order.begin());
        }
        r.battles++;
        r.battle = ++g_battle_n;
        r.battle_begin = begin;
        b = &g_battles[r.battle];
        b->b.n = r.battle;
        b->b.room = r.hist;
        b->b.started = wall();
    } else if (!runs) {
        return; // over: said again from the menus
    }
    b->b.seen = wall();
    b->b.battle = now;
    battle_changed(*b);
}
BattleSeen battle_clean(BattleSeen b) { // what goes on to the panel is an id's characters, zero-filled
    bool end = b.map != MAP_CUSTOM;
    for (char& c : b.level) {
        end = end || !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_');
        if (end) c = 0;
    }
    return b;
}

// ---- from which countries they played (PLACES, PLACES_PAGE)
struct Place {
    uint64_t change = 0; // as Hist's, in g_place_order
    HistoryPlace p = {};
};
countries::List g_countries;
std::unordered_map<uint32_t, Place> g_places; // by month and country
std::map<uint64_t, uint32_t> g_place_order;   // change -> key in g_places
uint64_t g_place_change = 0;

uint32_t month_now() {
    const time_t now = time(nullptr);
    struct tm utc;
    gmtime_r(&now, &utc);
    return (uint32_t)((utc.tm_year + 1900) * 100 + utc.tm_mon + 1);
}
// A player's match is over. Its address says the country here, and goes no further.
void place_played(const Member& m) {
    const countries::Code country = g_countries.of(ntohl(m.pub.ip));
    const uint32_t month = month_now();
    const uint32_t key = month << 10 | (uint32_t)(country.letter[0] & 31) << 5 | (uint32_t)(country.letter[1] & 31);
    Place& place = g_places[key];
    place.p.month = month;
    memcpy(place.p.country, country.letter, sizeof place.p.country);
    place.p.players++;
    if (m.ping_times) {
        const uint32_t ping = (uint32_t)(m.ping_sum / m.ping_times);
        place.p.pings[ping <= PING_NEAR_MS ? 0 : ping <= PING_MIDDLE_MS ? 1 : 2]++;
        place.p.ping_sum += ping;
    }
    g_place_order.erase(place.change);
    place.change = ++g_place_change;
    g_place_order[place.change] = key;
}

// The maps server's requests alone have this MAC. A copied one is no use from elsewhere: it gets a cookie.
bool from_panel(const uint8_t* buf, HistoryReq& q, const Endpoint& from, uint64_t t) {
    memcpy(&q, buf, sizeof q);
    uint8_t mac[32], d = 1;
    if (g_have_pass_key) {
        pass::hmac(g_pass_key, buf, offsetof(HistoryReq, mac), mac);
        d = 0;
        for (int i = 0; i < HISTORY_MAC; i++) d |= (uint8_t)(mac[i] ^ q.mac[i]); // constant time
    }
    if (d) {
        g_st.bad_mac++;
        return false;
    }
    if (cookie_ok(from, q.cookie, t)) return true;
    send_cookie(q.ticket, from, t);
    return false;
}
HistoryPage page_for(const HistoryReq& q, uint8_t type) {
    HistoryPage page;
    init(page, type);
    page.ticket = q.ticket;
    page.boot = g_hist_boot;
    page.upto = q.boot == g_hist_boot ? q.after : 0;
    page.now = wall();
    return page;
}
void send_page(const HistoryPage& page, uint8_t* out, size_t n, const Endpoint& from) { // out: room for the page and the MAC
    uint8_t mac[32];
    memcpy(out, &page, sizeof page);
    pass::hmac(g_pass_key, out, n, mac);
    memcpy(out + n, mac, HISTORY_MAC);
    send_raw(out, n + HISTORY_MAC, from);
}

// The answer to BATTLES and to PLACES: the records that changed, all of one size. record(key) is the one of a key in `order`.
template <class Record>
void send_changed(const uint8_t* buf, uint8_t type, const std::map<uint64_t, uint32_t>& order, Record record, const Endpoint& from, uint64_t t) {
    HistoryReq q;
    if (!from_panel(buf, q, from, t)) return;
    uint8_t out[MAX_DATAGRAM];
    HistoryPage page = page_for(q, type);
    size_t n = sizeof page;
    for (auto it = order.upper_bound(page.upto); it != order.end(); ++it) {
        const auto r = record(it->second);
        if (n + sizeof r + HISTORY_MAC > sizeof out) {
            page.more = 1;
            break;
        }
        memcpy(out + n, &r, sizeof r);
        n += sizeof r;
        page.upto = it->first;
        page.count++;
    }
    send_page(page, out, n, from);
}
void on_battles(const uint8_t* buf, const Endpoint& from, uint64_t t) {
    send_changed(buf, T_BATTLES_PAGE, g_battle_order, [](uint32_t n) { return g_battles[n].b; }, from, t);
}
void on_places(const uint8_t* buf, const Endpoint& from, uint64_t t) {
    send_changed(buf, T_PLACES_PAGE, g_place_order, [](uint32_t key) { return g_places[key].p; }, from, t);
}

void on_history(const uint8_t* buf, const Endpoint& from, uint64_t t) {
    HistoryReq q;
    if (!from_panel(buf, q, from, t)) return;
    uint8_t out[MAX_DATAGRAM];
    HistoryPage page = page_for(q, T_HISTORY_PAGE);
    size_t n = sizeof page;
    for (auto it = g_hist_order.upper_bound(page.upto); it != g_hist_order.end(); ++it) {
        const Hist& h = g_hist[it->second];
        if (n + sizeof h.r + h.people.size() * sizeof(HistoryPerson) + HISTORY_MAC > sizeof out) {
            page.more = 1;
            break;
        }
        HistoryRoom r = h.r;
        r.people = (uint8_t)h.people.size();
        memcpy(out + n, &r, sizeof r);
        n += sizeof r;
        for (const HistPerson& p : h.people) {
            memcpy(out + n, &p.p, sizeof p.p);
            n += sizeof p.p;
        }
        page.upto = it->first;
        page.count++;
    }
    send_page(page, out, n, from);
}

// ---------------------------------------------------------------- rooms and members
void forget_member(Member& m) {
    auto it = g_ip_members.find(m.count_ip);
    if (it != g_ip_members.end() && --it->second <= 0) g_ip_members.erase(it);
    g_tickets.erase(m.ticket);
    m = Member();
}

void delete_room(uint32_t id, uint8_t end, uint64_t t) {
    auto it = g_rooms.find(id);
    if (it == g_rooms.end()) return;
    hist_close(it->second, end, t);
    for (Member& m : it->second.m)
        if (m.used) {
            if (it->second.state == ROOM_STARTED) place_played(m);
            forget_member(m);
        }
    g_codes.erase(code_key(it->second.code));
    g_rooms.erase(it);
}

void close_room(uint32_t id, uint8_t reason, uint8_t end, uint64_t t) { // tells every remaining member, then deletes
    auto it = g_rooms.find(id);
    if (it == g_rooms.end()) return;
    for (const Member& m : it->second.m)
        if (m.used) send_error(m.ticket, reason, m.pub);
    delete_room(id, end, t);
}

void ref_left(const RoomS& r, int slot); // input referee, below

// Removes slot s. The room may be deleted: callers must not touch r afterwards.
void remove_member(RoomS& r, int s, uint64_t t, bool tell_removed) {
    Member& m = r.m[s];
    if (!m.used) return;
    ref_left(r, s);
    if (tell_removed) send_error(m.ticket, ERR_NOT_MEMBER, m.pub);
    hist_gone(r, s, tell_removed ? GONE_SILENT : GONE_LEFT, t);
    if (r.state == ROOM_STARTED) place_played(m);
    forget_member(m);
    uint32_t id = r.id;
    if (r.state == ROOM_LOBBY && s == 0) {
        close_room(id, ERR_ROOM_CLOSED, tell_removed ? END_HOST_SILENT : END_LEFT, t);
        return;
    }
    if (r.count() == 0) {
        delete_room(id, END_LEFT, t);
        return;
    }
    room_changed(r, t);
}

// The host's KICK, or a player it put out who came back under another address
void put_out(RoomS& r, int s, uint64_t t) {
    const Member& m = r.m[s];
    if (r.put_out.size() >= PUT_OUT_MOST) r.put_out.erase(r.put_out.begin());
    r.put_out.push_back({m.ticket, m.who.id, m.pub.ip, m.account});
    send_error(m.ticket, ERR_KICKED, m.pub);
    remove_member(r, s, t, false); // for the history it left: the panel knows no other word for it
}

RoomS* create_room(uint8_t mode, uint64_t build, uint64_t disc, uint64_t t) {
    if (g_rooms.size() >= MAX_ROOMS) return nullptr;
    RoomS r;
    for (int a = 0; a < 16 && !r.id; a++) {
        uint32_t id = 0;
        if (!random_bytes(&id, sizeof id)) return nullptr;
        if (id && !g_rooms.count(id)) r.id = id;
    }
    bool have_code = false;
    for (int a = 0; a < 32 && !have_code; a++) {
        uint8_t b[CODE_LEN];
        if (!random_bytes(b, sizeof b)) return nullptr;
        for (int i = 0; i < CODE_LEN; i++) r.code[i] = CODE_ALPHABET[b[i] & 31]; // 256 % 32 == 0: unbiased
        have_code = !g_codes.count(code_key(r.code));
    }
    if (!r.id || !have_code || !random_bytes(r.nonce, sizeof r.nonce)) return nullptr;
    r.is_public = mode != MODE_CREATE;
    r.build = build;
    r.disc = disc;
    r.created = r.active = t;
    g_codes[code_key(r.code)] = r.id;
    r.hist = hist_open(mode);
    g_st.rooms_made++;
    return &(g_rooms[r.id] = r);
}

int add_member(RoomS& r, uint64_t ticket, const Endpoint& from, const Addr4& lan, uint64_t t) {
    int s = 0;
    while (s < ROOM_SLOTS && r.m[s].used) s++;
    if (s == ROOM_SLOTS) return -1;
    Member m;
    if (!random_bytes(m.key, sizeof m.key)) return -1;
    m.used = true;
    m.ticket = ticket;
    m.pub = from;
    m.count_ip = from.ip;
    m.lan = sanitize_lan(lan);
    m.last = t;
    r.m[s] = m;
    g_tickets[ticket] = r.id;
    g_ip_members[from.ip]++;
    r.active = t;
    hist_came(r, s);
    return s;
}

int slot_of(const RoomS& r, uint64_t ticket) {
    for (int i = 0; i < ROOM_SLOTS; i++)
        if (r.m[i].used && r.m[i].ticket == ticket) return i;
    return -1;
}

// ---------------------------------------------------------------- handlers
void on_ping(const uint8_t* buf, const Endpoint& from) {
    Ping p;
    memcpy(&p, buf, sizeof p);
    p.h.type = T_PONG;
    send_pkt(p, from); // same size as the request: no amplification, no cookie needed
}

uint8_t same_flags(const RoomS& r, uint64_t build, uint64_t disc) {
    return (uint8_t)((r.build == build ? SAME_BUILD : 0) | (r.disc == disc ? SAME_DISC : 0));
}

void on_find(const uint8_t* buf, const Endpoint& from, uint64_t t) {
    Find f;
    memcpy(&f, buf, sizeof f);
    if (f.ticket == 0 || f.mode < MODE_QUICK || f.mode > MODE_PUBLIC) return;
    if (!cookie_ok(from, f.cookie, t)) return send_cookie(f.ticket, from, t);

    const uint64_t ticket = f.ticket; // aligned copy: packed fields must not bind to const& (find())
    auto known = g_tickets.find(ticket);
    if (known != g_tickets.end()) { // retry (JOINED lost) or NAT rebinding: idempotent
        auto rit = g_rooms.find(known->second);
        int s = rit == g_rooms.end() ? -1 : slot_of(rit->second, f.ticket);
        if (s < 0) return; // cannot happen: tables are kept consistent
        RoomS& r = rit->second;
        bool moved = r.m[s].pub != from;
        r.m[s].pub = from;
        r.m[s].last = t;
        send_joined(r, s, t);
        if (moved) room_changed(r, t);
        else send_room_to(r, s, t);
        return;
    }

    auto ipc = g_ip_members.find(from.ip);
    if (ipc != g_ip_members.end() && ipc->second >= MAX_MEMBERS_PER_IP) return send_error(f.ticket, ERR_LIMIT, from);

    RoomS* r = nullptr;
    if (f.mode == MODE_QUICK) {
        for (auto& kv : g_rooms) {
            RoomS& c = kv.second;
            if (!c.is_public || c.state != ROOM_LOBBY || c.build != f.build || c.disc != f.disc) continue;
            if (c.is_out(&PutOut::ip, from.ip)) continue;
            int n = c.count();
            if (c.full() || !c.has_base_for_one_more()) continue;
            bool self = false; // a stale membership of this same socket (new ticket) must not pair with itself
            for (const Member& m : c.m) self |= m.used && m.pub == from;
            if (self) continue;
            if (!r || n > r->count() || (n == r->count() && c.created < r->created)) r = &c;
        }
        if (!r) r = create_room(MODE_QUICK, f.build, f.disc, t);
        if (!r) return send_error(f.ticket, ERR_BUSY, from);
    } else if (f.mode == MODE_CREATE || f.mode == MODE_PUBLIC) { // PUBLIC: LIST shows it, QUICK may fill it
        r = create_room(f.mode, f.build, f.disc, t);
        if (!r) return send_error(f.ticket, ERR_BUSY, from);
    } else {
        Bucket& jb = g_joinfail[limit_slot(from.ip)];
        if (!jb.has(JOINFAIL_RATE, JOINFAIL_BURST, t)) return send_error(f.ticket, ERR_LIMIT, from);
        char code[CODE_LEN];
        auto cit = normalize_code(f.code, code) ? g_codes.find(code_key(code)) : g_codes.end();
        auto rit = cit == g_codes.end() ? g_rooms.end() : g_rooms.find(cit->second);
        if (rit == g_rooms.end()) {
            jb.take(JOINFAIL_RATE, JOINFAIL_BURST, t);
            return send_error(f.ticket, ERR_NO_SUCH_ROOM, from);
        }
        r = &rit->second;
        if (r->is_out(&PutOut::ip, from.ip)) return send_error(f.ticket, ERR_KICKED, from);
        if (r->state != ROOM_LOBBY) return send_error(f.ticket, ERR_ROOM_STARTED, from);
        if (r->build != f.build || r->disc != f.disc) {
            RoomAbout a; // older games drop it (unknown type)
            init(a, T_ROOM_ABOUT);
            a.ticket = f.ticket;
            a.same = same_flags(*r, f.build, f.disc);
            a.about = r->about;
            send_pkt(a, from);
            return send_error(f.ticket, ERR_INCOMPATIBLE, from);
        }
        uint32_t id = r->id;
        for (int i = 0; i < ROOM_SLOTS; i++) // same socket, older ticket: that membership is stale
            if (r->m[i].used && r->m[i].pub == from) {
                remove_member(*r, i, t, false);
                auto again = g_rooms.find(id);
                if (again == g_rooms.end()) return send_error(f.ticket, ERR_ROOM_CLOSED, from);
                r = &again->second;
            }
        if (r->full()) return send_error(f.ticket, ERR_ROOM_FULL, from);
    }

    int s = add_member(*r, f.ticket, from, f.lan, t);
    if (s < 0) {
        if (r->count() == 0) delete_room(r->id, END_LEFT, t);
        return send_error(f.ticket, ERR_BUSY, from);
    }
    send_joined(*r, s, t);
    room_changed(*r, t);
}

// LIST: the open public rooms of this build + disc, the fullest (then the oldest) first, at most LIST_ROOMS of them,
// then OTHERS: the players waiting in open public rooms of another build and/or disc (why nobody comes).
// Only after the cookie check; ROOMS + OTHERS (97 + 17 B) are at most 3x the request (38 B).
void on_list(const uint8_t* buf, const Endpoint& from, uint64_t t) {
    List l;
    memcpy(&l, buf, sizeof l);
    if (l.ticket == 0) return;
    if (!cookie_ok(from, l.cookie, t)) return send_cookie(l.ticket, from, t);
    if (!g_list[limit_slot(from.ip)].take(LIST_RATE, LIST_BURST, t)) return void(g_st.ratelimited++);
    auto better = [](const RoomS* a, const RoomS* b) {
        const int x = a->count(), y = b->count();
        return x != y ? x > y : a->created < b->created;
    };
    const RoomS* best[LIST_ROOMS];
    int nb = 0;
    unsigned total = 0, other_build = 0, other_disc = 0, other_both = 0; // players
    for (const auto& kv : g_rooms) {
        const RoomS& c = kv.second;
        const int n = c.count();
        if (!c.is_public || c.state != ROOM_LOBBY || n < 1 || c.full()) continue;
        const bool same_build = c.build == l.build, same_disc = c.disc == l.disc;
        if (!same_build || !same_disc) {
            (same_disc ? other_build : same_build ? other_disc : other_both) += (unsigned)n;
            continue;
        }
        total++;
        int i = nb;
        if (nb < LIST_ROOMS) nb++;
        else if (better(&c, best[LIST_ROOMS - 1])) i = LIST_ROOMS - 1;
        else continue;
        for (; i > 0 && better(&c, best[i - 1]); i--) best[i] = best[i - 1];
        best[i] = &c;
    }
    Rooms out;
    init(out, T_ROOMS);
    out.ticket = l.ticket;
    out.cookie = cookie_now(from, t);
    out.total = (uint16_t)std::min(total, 65535u);
    out.count = (uint8_t)nb;
    for (int i = 0; i < nb; i++) {
        memcpy(out.r[i].code, best[i]->code, CODE_LEN);
        out.r[i].players = (uint8_t)best[i]->count();
    }
    send_pkt(out, from);
    Others o; // older games drop it (unknown type)
    init(o, T_OTHERS);
    o.ticket = l.ticket;
    o.build = (uint8_t)std::min(other_build, 255u);
    o.disc = (uint8_t)std::min(other_disc, 255u);
    o.both = (uint8_t)std::min(other_both, 255u);
    send_pkt(o, from);
    g_st.lists++;
}

uint8_t far_of(const countries::Code& here, const countries::Code& there) {
    const int km = countries::distance(here, there);
    return km < 0 ? FAR_NOT_KNOWN : km <= NEAR_KM ? FAR_NEAR : km <= MIDDLE_KM ? FAR_MIDDLE : FAR_AWAY;
}

// LIST_ALL: every open public room, the ones this game can join first, then the fullest (then the oldest), at most
// LIST_ROOMS of them, each with what its host runs. The same limits as LIST.
// LIST_HOSTS: the names of the same rooms' hosts. LIST_SEATS: who has the bases of their maps. LIST_FAR: how far the hosts are.
void on_list_all(const uint8_t* buf, const Endpoint& from, uint64_t t) {
    ListAll l;
    memcpy(&l, buf, sizeof l);
    if (l.ticket == 0) return;
    if (!cookie_ok(from, l.cookie, t)) return send_cookie(l.ticket, from, t);
    if (!g_list[limit_slot(from.ip)].take(LIST_RATE, LIST_BURST, t)) return void(g_st.ratelimited++);
    struct Entry { const RoomS* r; int players; uint8_t same; };
    const uint8_t all = SAME_BUILD | SAME_DISC;
    std::vector<Entry> open;
    unsigned total = 0, others = 0;
    for (const auto& kv : g_rooms) {
        const RoomS& c = kv.second;
        const int n = c.count();
        if (!c.is_public || c.state != ROOM_LOBBY || n < 1 || c.full()) continue;
        open.push_back({&c, n, same_flags(c, l.build, l.disc)});
        (open.back().same == all ? total : others)++;
    }
    const size_t count = std::min<size_t>(open.size(), LIST_ROOMS);
    std::partial_sort(open.begin(), open.begin() + (std::ptrdiff_t)count, open.end(), [&](const Entry& a, const Entry& b) {
        if ((a.same == all) != (b.same == all)) return a.same == all;
        return a.players != b.players ? a.players > b.players : a.r->created < b.r->created;
    });
    if (l.h.type == T_LIST_HOSTS) {
        Hosts h;
        init(h, T_HOSTS);
        h.ticket = l.ticket;
        h.count = (uint8_t)count;
        for (size_t i = 0; i < count; i++) {
            const NamedMember w = named(open[i].r->m[0]);
            memcpy(h.r[i].code, open[i].r->code, CODE_LEN);
            h.r[i].flags = w.flags;
            memcpy(h.r[i].name, w.name, sizeof w.name);
        }
        return send_pkt(h, from);
    }
    if (l.h.type == T_LIST_SEATS) {
        RoomsSeats s;
        init(s, T_ROOMS_SEATS);
        s.ticket = l.ticket;
        s.count = (uint8_t)count;
        for (size_t i = 0; i < count; i++) {
            memcpy(s.r[i].code, open[i].r->code, CODE_LEN);
            s.r[i].seats = open[i].r->seats;
        }
        return send_pkt(s, from);
    }
    if (l.h.type == T_LIST_FAR) {
        RoomsFar f;
        init(f, T_ROOMS_FAR);
        f.ticket = l.ticket;
        f.count = (uint8_t)count;
        const countries::Code here = g_countries.of(ntohl(from.ip));
        for (size_t i = 0; i < count; i++) {
            memcpy(f.r[i].code, open[i].r->code, CODE_LEN);
            const countries::Code host = g_countries.of(ntohl(open[i].r->m[0].pub.ip));
            f.r[i].how_far = far_of(here, host);
            if (open[i].r->m[0].tells & TELLS_COUNTRY) memcpy(f.r[i].country, host.letter, sizeof host.letter);
        }
        return send_pkt(f, from);
    }
    RoomsAll out;
    init(out, T_ROOMS_ALL);
    out.ticket = l.ticket;
    out.cookie = cookie_now(from, t);
    out.total = (uint16_t)std::min(total, 65535u);
    out.others = (uint16_t)std::min(others, 65535u);
    out.count = (uint8_t)count;
    for (size_t i = 0; i < count; i++) {
        memcpy(out.r[i].code, open[i].r->code, CODE_LEN);
        out.r[i].players = (uint8_t)open[i].players;
        out.r[i].same = open[i].same;
        out.r[i].about = open[i].r->about;
    }
    send_pkt(out, from);
    g_st.lists++;
}

// Common checks for member messages. Returns the room (slot in *slot) or nullptr after replying
// COOKIE / NOT_MEMBER or dropping a bad MAC. buf is the mutable receive buffer (mac zeroed).
RoomS* auth_member(uint8_t* buf, size_t n, size_t mac_off, uint64_t ticket, uint64_t cookie, uint32_t room,
                   uint8_t slot, const Endpoint& from, uint64_t t, int* slot_out) {
    if (ticket == 0) return nullptr;
    if (!cookie_ok(from, cookie, t)) {
        send_cookie(ticket, from, t);
        return nullptr;
    }
    auto it = g_rooms.find(room);
    if (it == g_rooms.end() || slot >= ROOM_SLOTS || !it->second.m[slot].used || it->second.m[slot].ticket != ticket) {
        const bool out = it != g_rooms.end() && it->second.is_out(&PutOut::ticket, ticket);
        send_error(ticket, out ? ERR_KICKED : ERR_NOT_MEMBER, from);
        return nullptr;
    }
    RoomS& r = it->second;
    uint64_t got;
    memcpy(&got, buf + mac_off, 8);
    if (!mac_equal(got, packet_mac(r.m[slot].key, buf, n, mac_off))) {
        g_st.bad_mac++;
        return nullptr;
    }
    r.m[slot].has_old_key = false;
    r.m[slot].last = t;
    r.active = t;
    *slot_out = slot;
    return &r;
}

void on_heartbeat(uint8_t* buf, const Endpoint& from, uint64_t t) {
    Heartbeat h;
    memcpy(&h, buf, sizeof h);
    int s;
    RoomS* r = auth_member(buf, sizeof h, offsetof(Heartbeat, mac), h.ticket, h.cookie, h.room, h.slot, from, t, &s);
    if (!r) return;
    Member& m = r->m[s];
    Addr4 lan = sanitize_lan(h.lan);
    bool changed = m.pub != from || m.lan.ip != lan.ip || m.lan.port != lan.port;
    m.pub = from;
    m.lan = lan;
    if (changed) room_changed(*r, t);
    else send_room_to(*r, s, t);
}

void on_seats(uint8_t* buf, const Endpoint& from, uint64_t t) {
    SeatsReq q;
    memcpy(&q, buf, sizeof q);
    int s;
    RoomS* r = auth_member(buf, sizeof q, offsetof(SeatsReq, mac), q.ticket, q.cookie, q.room, q.slot, from, t, &s);
    if (r && s == 0) r->seats = q.seats; // the host's alone, as ABOUT
}

void on_about(uint8_t* buf, const Endpoint& from, uint64_t t) {
    AboutReq q;
    memcpy(&q, buf, sizeof q);
    int s;
    RoomS* r = auth_member(buf, sizeof q, offsetof(AboutReq, mac), q.ticket, q.cookie, q.room, q.slot, from, t, &s);
    if (!r || s != 0) return; // the host's alone: the room is its game's
    HostCanDo can;
    init(can, T_HOST_CAN);
    can.ticket = q.ticket;
    can.room = r->id;
    can.what = HOST_CAN_KICK;
    send_pkt(can, from);
    const About a = about_clean(q.about);
    if (!memcmp(&a, &r->about, sizeof a)) return;
    r->about = a;
    if (Hist* h = hist_of(*r)) {
        h->r.about = a;
        hist_changed(*h);
    }
}

void on_kick(uint8_t* buf, const Endpoint& from, uint64_t t) {
    KickReq q;
    memcpy(&q, buf, sizeof q);
    int s;
    RoomS* r = auth_member(buf, sizeof q, offsetof(KickReq, mac), q.ticket, q.cookie, q.room, q.slot, from, t, &s);
    if (!r) return;
    if (s != 0) return send_error(q.ticket, ERR_NOT_HOST, from);
    const uint32_t id = q.id; // aligned copy (see on_find)
    if (!id) return;
    for (int i = 1; i < ROOM_SLOTS; i++)
        if (r->m[i].used && r->m[i].who.id == id) {
            put_out(*r, i, t);
            break;
        }
    if (!r->is_out(&PutOut::id, id)) return; // it did not say who it is yet: the host asks again
    Kicked k;
    init(k, T_KICKED);
    k.ticket = q.ticket;
    k.room = r->id;
    k.id = id;
    send_pkt(k, from);
}

void on_battle(uint8_t* buf, const Endpoint& from, uint64_t t) {
    BattleReq q;
    memcpy(&q, buf, sizeof q);
    int s;
    RoomS* r = auth_member(buf, sizeof q, offsetof(BattleReq, mac), q.ticket, q.cookie, q.room, q.slot, from, t, &s);
    if (!r || r->state != ROOM_STARTED || q.battle.state >= BATTLE_NONE) return;
    battle_seen(*r, q.begin, battle_clean(q.battle));
}

void on_ident(uint8_t* buf, const Endpoint& from, uint64_t t) {
    Ident q;
    memcpy(&q, buf, sizeof q);
    int s;
    RoomS* r = auth_member(buf, sizeof q, offsetof(Ident, mac), q.ticket, q.cookie, q.room, q.slot, from, t, &s);
    if (!r || !q.id) return;
    NamedMember w = {};
    w.id = q.id;
    w.flags = NAME_KNOWN;
    uint32_t account = 0;
    for (int i = 0; i < ROOM_SLOTS; i++) // an id is its first game's: nobody puts a name on another player
        if (i != s && r->m[i].used && r->m[i].who.id == q.id) return send_names_to(*r, s);
    if (g_have_pass_key && pass::open(g_pass_key, q.pass, (uint64_t)time(nullptr), w.name, &account)) w.flags |= NAME_REGISTERED;
    else {
        memcpy(w.name, q.name, sizeof w.name);
        name_clean(w.name);
        // the pass was good once and is out of date now: the player is still who it was
        if (r->m[s].who.id == q.id && (r->m[s].who.flags & NAME_REGISTERED)) {
            w = r->m[s].who;
            account = r->m[s].account;
        }
    }
    if (s != 0 && account && r->is_out(&PutOut::account, account)) { // the host may have put out a second game of its own
        r->m[s].who = w;
        r->m[s].account = account;
        return put_out(*r, s, t);
    }
    const bool changed = memcmp(&w, &r->m[s].who, sizeof w) != 0;
    r->m[s].who = w;
    r->m[s].account = account;
    if (changed) hist_named(*r, s);
    for (int i = 0; i < ROOM_SLOTS; i++)
        if (r->m[i].used && (changed || i == s)) send_names_to(*r, i);
}

void on_tell(uint8_t* buf, const Endpoint& from, uint64_t t) {
    Tell q;
    memcpy(&q, buf, sizeof q);
    int s;
    RoomS* r = auth_member(buf, sizeof q, offsetof(Tell, mac), q.ticket, q.cookie, q.room, q.slot, from, t, &s);
    if (!r || r->m[s].tells == q.tells) return;
    r->m[s].tells = q.tells;
    for (int i = 0; i < ROOM_SLOTS; i++)
        if (r->m[i].used) send_names_to(*r, i);
}

void on_member_req(uint8_t type, uint8_t* buf, const Endpoint& from, uint64_t t) {
    MemberReq q;
    memcpy(&q, buf, sizeof q);
    int s;
    RoomS* r = auth_member(buf, sizeof q, offsetof(MemberReq, mac), q.ticket, q.cookie, q.room, q.slot, from, t, &s);
    if (!r) return;
    Member& m = r->m[s];
    if (type == T_LEAVE) return remove_member(*r, s, t, false);
    if (type == T_START) {
        if (s != 0) return send_error(q.ticket, ERR_NOT_HOST, from);
        if (r->state == ROOM_STARTED && !r->by_address) return send_room_to(*r, s, t); // retry: ROOM lost
        if (r->by_address) return send_error(q.ticket, ERR_NEED_PLAYERS, from);
        // a match all the same when the others joined the host by address, but only the history hears of it
        r->by_address = r->count() < 2;
        r->state = ROOM_STARTED; // code stays mapped so late joiners hear ROOM_STARTED
        g_st.starts++;
        if (Hist* h = hist_of(*r)) {
            h->r.started = wall();
            hist_changed(*h);
        }
        if (r->by_address) return send_error(q.ticket, ERR_NEED_PLAYERS, from);
        return room_changed(*r, t);
    }
    // T_RELAY_BIND: the cookie proved this address, the MAC proved the member
    m.bound = true;
    m.relay = from;
    RelayOk ok;
    init(ok, T_RELAY_OK);
    ok.ticket = q.ticket;
    ok.cookie = cookie_now(from, t);
    ok.room = r->id;
    ok.slot = (uint8_t)s;
    send_pkt(ok, from);
}

// ---------------------------------------------------------------- input referee
// See "input referee" in tbmatch_proto.h. One Ref per room that asked for it; all of it is bounded: REF_MAX rooms,
// a ring of decided frames, a queue of REF_QUEUE inputs per player.
uint64_t now_us() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000 + (uint64_t)ts.tv_nsec / 1000;
}
const size_t REF_MAX = 256;
#ifndef TBM_REF_KEEP_FRAMES
#define TBM_REF_KEEP_FRAMES 7200
#endif
#ifndef TBM_REF_SILENT_MS
#define TBM_REF_SILENT_MS 10000
#endif
#ifndef TBM_REF_ALONE_MS
#define TBM_REF_ALONE_MS 60000
#endif
const uint32_t REF_RING = 600;       // decided frames kept (10 s): a game further behind is out
const uint32_t REF_RING_KEEP = TBM_REF_KEEP_FRAMES; // the same with REF_KEEP (2 minutes with REF_TICK_US, 274 KB a room)
const int REF_QUEUE = 8;
const uint32_t REF_BEHIND = 180;     // frames behind (3 s) ...
const uint64_t REF_BEHIND_US = 10 * 1000000ull; // ... for this long: out
const uint64_t REF_SILENT_US = TBM_REF_SILENT_MS * 1000ull; // nothing valid from a player: out (REF_KEEP: away)
const uint64_t REF_HEARD_US = 2 * 1000000ull;   // frames go only to a player heard this recently
const uint64_t REF_START_US = 30 * 1000000ull;  // players that never showed up are out, the clock starts
const uint64_t REF_LOAD_US = 30 * 1000000ull;   // the clock is held this long for a loading player, then it is out
const uint64_t REF_ALONE_US = TBM_REF_ALONE_MS * 1000ull; // REF_KEEP: nobody who can go on was heard for this long: all out
const uint64_t REF_SEATS_US = 1000000;          // REF_KEEP: REF_SEATS at least this often
const uint64_t REF_LEVEL_US = 250000;           // REF_KEEP: level again = behind by no more than its round trip and this
const uint64_t REF_REPLY_US = 15000;            // answers to REF_IN while the clock stands: at most one per this
const int REF_VOTE_KEEP = 8;                    // fingerprints kept per player for the desync vote
// Delivery (go-back-N): frames go out ahead of a player's last reported need, up to REF_WIN of them, REF_FRAMES_MAX
// new ones per packet at most; a packet is filled up with the frames before (redundancy against loss). If its need
// has not moved for max(its round trip, REF_GOBACK_MIN_MS) + REF_GOBACK_PAD_MS, sending starts again at its need.
// Before this, the window was REF_FRAMES_MAX from need, a cap of 12 frames per round trip: below 60 fps past ~185 ms.
const uint32_t REF_WIN = 48; // < REF_CLIENT_HOLD (tbmatch_proto.h): the game drops frames past that
static_assert(REF_WIN < REF_CLIENT_HOLD && REF_WIN >= (uint32_t)REF_FRAMES_MAX, "REF_WIN out of range");
const uint64_t REF_GOBACK_MIN_MS = 100, REF_GOBACK_PAD_MS = 50, REF_GOBACK_NO_RTT_MS = 300;
// REF_SYNC: one at a time in a room, SYNC_ROOMS that send at the same time on the whole server
const size_t SYNC_ROOMS = 4;
const uint16_t SYNC_RATE = 512;                 // KB/s
const double SYNC_BPS = 1.1 * SYNC_RATE * 1024, SYNC_BPS_BURST = 256 * 1024; // a little over: the sender's clock is not ours
const double SYNC_BACK_BPS = 32 * 1024, SYNC_BACK_BPS_BURST = 64 * 1024;     // from the receiver
const uint64_t SYNC_STILL_US = 5 * 1000000ull;  // nothing from the sender: another one
const uint64_t SYNC_LONGEST_US = 60 * 1000000ull; // ... nor may the pieces take longer
const uint64_t SYNC_TELL_US = 500000;
const int REALIGN_MAX = 3;                      // times a player is realigned ...
const uint64_t REALIGN_US = 5 * 60 * 1000000ull; // ... within this long; then it is out
// A player's inputs that say which frame they are for (REF_TIMED).
struct TimedInputs {
    struct Slot { bool filled = false; uint32_t frame = 0; uint8_t input[REF_INPUT] = {}; };
    Slot slots[REF_TIMED_AHEAD];    // the input for frame n is in slot n % REF_TIMED_AHEAD
    bool any = false;               // `newest` and `input` hold something
    uint32_t newest = 0;            // of the frames decided so far, the latest one it sent an input for
    uint8_t input[REF_INPUT] = {};  // ... and that input: it is repeated while there is no newer one

    void clear() { *this = TimedInputs(); }

    // An input for `frame` came, `next` is the next frame to decide. True: a late one, newer than what is being repeated.
    bool take(uint32_t frame, uint32_t next, const uint8_t* bytes) {
        if (frame - next < REF_TIMED_AHEAD) {
            Slot& slot = slots[frame % REF_TIMED_AHEAD];
            slot.filled = true;
            slot.frame = frame;
            memcpy(slot.input, bytes, REF_INPUT);
            return false;
        }
        const bool late = next - frame <= REF_TIMED_AHEAD;
        if (!late || (any && (frame == newest || frame - newest >= 0x80000000u))) return false;
        repeat_from(frame, bytes);
        return true;
    }

    bool has(uint32_t frame) const {
        const Slot& slot = slots[frame % REF_TIMED_AHEAD];
        return slot.filled && slot.frame == frame;
    }

    // `frame` is decided: true if it had an input, which is the one to repeat from here on
    bool use(uint32_t frame) {
        if (!has(frame)) return false;
        repeat_from(frame, slots[frame % REF_TIMED_AHEAD].input);
        return true;
    }

    // how many frames from `next` on its inputs reach
    uint32_t reach(uint32_t next) const {
        for (uint32_t n = REF_TIMED_AHEAD; n > 0; n--)
            if (has(next + n - 1)) return n;
        return 0;
    }

private:
    void repeat_from(uint32_t frame, const uint8_t* bytes) {
        any = true;
        newest = frame;
        memcpy(input, bytes, REF_INPUT);
    }
};

bool g_ref_free = false; // test only: tick as soon as every player has an input (no clock)

struct RefPlayer {
    int member = -1;      // room slot that plays it (set by its first REF_IN)
    bool gone = false, loading = false, pkt_init = false;
    bool away = false, catching = false, lost = false; // REF_KEEP, see SeatState
    bool fresh = false;   // its game came back with REJOIN: its next word says where it is
    uint8_t seat = 0;     // SeatState as last sent
    uint8_t want = 0;     // SyncKind it asked for
    uint8_t tried = 0;    // bit k: player k could not send it
    uint64_t realigned[REALIGN_MAX] = {}; // when it was, the oldest first
    uint8_t why = REF_WHY_UNKNOWN; // with gone
    int qn = 0, rep = REF_REPEAT;
    uint8_t q[REF_QUEUE][REF_INPUT] = {};
    uint8_t last[REF_INPUT] = {};
    bool timed = false;   // its inputs say their frames (REF_TIMED): they are in timed_inputs, not in q
    TimedInputs timed_inputs;
    uint32_t seq = 0;     // newest input counter queued
    uint32_t need = 0, pkt = 0, echo = 0, hash_frame = 0;
    uint32_t sent_hi = 0; // delivery: frames before this went out at least once
    uint64_t hash = 0, heard = 0, behind = 0, sent = 0, echo_at = 0;
    uint64_t moved = 0;   // when need last moved (0: never)
    uint16_t rtt = 0xFFFF;
    uint32_t vf[REF_VOTE_KEEP] = {}; // its last fingerprints (frame, value), for the desync vote
    uint64_t vh[REF_VOTE_KEEP] = {};
    int vn = 0;
    bool plays() const { return !gone && !away && !catching && !lost; }
    bool has_input(uint32_t frame) const { return timed ? timed_inputs.has(frame) : qn > 0; }
};
struct Sync {
    uint32_t id = 0;      // 0: none
    uint8_t kind = 0;
    int from = 0, to = 0; // players
    uint32_t after = 0;
    uint64_t told = 0, alive = 0, moving = 0; // moving: when the first piece came (0: none yet)
    Bucket data, back;
};
struct Ref {
    int players = 0;
    bool running = false;
    bool keep = false;    // REF_KEEP
    bool timed = false;   // REF_TIMED_INPUTS
    uint32_t tick_us = REF_TICK_US;
    uint64_t seats_at = 0, alone = 0; // REF_KEEP: when REF_SEATS last went out; since when nobody can go on (0: somebody can)
    uint32_t frame = 0;   // next frame to decide
    uint32_t voted = 0;   // newest fingerprint frame the vote looked at
    bool split_logged = false; // a desync without a majority was logged (once a room)
    uint32_t tx[ROOM_SLOTS] = {}; // sequence of what it sends, per member
    uint64_t opened = 0, next = 0, hold = 0;
    bool waits = false;   // REF_KEEP: nobody plays, and the clock stands for who catches up
    Sync sync;
    uint32_t syncs = 0;
    RefPlayer p[REF_PLAYERS];
    std::vector<RefDecided> ring = std::vector<RefDecided>(REF_RING);
    uint32_t held() const { return (uint32_t)ring.size(); }
};
std::unordered_map<uint32_t, Ref> g_refs;

void ref_send(const RoomS& r, int slot, uint32_t seq, const void* body, size_t n) {
    const Member& m = r.m[slot];
    if (!m.used || !m.bound) return;
    alignas(8) uint8_t buf[sizeof(RelayData) + sizeof(RefFrame) + REF_FRAMES_MAX * sizeof(RefDecided)];
    if (n > sizeof buf - sizeof(RelayData)) return;
    RelayData d;
    d.h.magic = MAGIC;
    d.h.version = VERSION;
    d.h.type = T_RELAY_DATA;
    d.room = r.id;
    d.from = REF_MEMBER;
    d.to = (uint8_t)slot;
    d.seq = seq;
    d.mac = 0;
    memcpy(buf, &d, sizeof d);
    memcpy(buf + sizeof d, body, n);
    const size_t off = offsetof(RelayData, mac);
    uint64_t mac = packet_mac(m.key, buf, sizeof d + n, off);
    memcpy(buf + off, &mac, 8);
    send_raw(buf, sizeof d + n, m.relay);
}

void ref_frames(const RoomS& r, Ref& f, int k, uint64_t now) { // the decided frames player k still needs
    RefPlayer& p = f.p[k];
    if (p.member < 0) return;
    uint8_t body[sizeof(RefFrame) + REF_FRAMES_MAX * sizeof(RefDecided)];
    RefFrame h = {};
    h.type = REF_FRAME;
    h.players = (uint8_t)f.players;
    h.flags = (uint8_t)((f.running ? REF_RUNNING : 0) | (f.hold ? REF_HELD : 0) | (p.gone ? REF_OUT : 0) |
                        (g_ref_free ? REF_FREE : 0) | REF_VOTE);
    h.queue = (uint8_t)(p.timed ? p.timed_inputs.reach(f.frame) : (uint32_t)p.qn);
    h.why = p.gone ? p.why : (uint8_t)REF_WHY_UNKNOWN;
    const uint64_t held = (now - p.echo_at) / 100;
    h.hold = held < 0xFFFF ? (uint16_t)held : 0xFFFF;
    h.next = f.frame;
    h.echo = p.echo;
    uint32_t first = p.need, count = 0;
    if (p.gone || p.fresh || p.lost || f.frame - first > f.held()) first = f.frame; // (also need > frame: a game cannot be ahead)
    else { // go-back-N, see REF_WIN
        uint32_t c = p.sent_hi;
        if (c - p.need > REF_WIN) c = p.need; // behind need (wraps to large) or stale
        const uint64_t rtt_ms = p.rtt == 0xFFFF ? REF_GOBACK_NO_RTT_MS : std::max<uint64_t>(p.rtt, REF_GOBACK_MIN_MS);
        if (c != p.need && now - p.moved > (rtt_ms + REF_GOBACK_PAD_MS) * 1000) c = p.need; // lost: send again
        const uint32_t end = p.need + std::min<uint32_t>({f.frame - p.need, REF_WIN, c - p.need + REF_FRAMES_MAX});
        first = end - p.need > (uint32_t)REF_FRAMES_MAX ? end - REF_FRAMES_MAX : p.need;
        count = end - first;
        p.sent_hi = end;
    }
    h.first = first;
    h.count = (uint8_t)count;
    for (int j = 0; j < REF_PLAYERS; j++) {
        h.rtt[j] = f.p[j].rtt;
        h.hash_frame[j] = f.p[j].hash_frame;
        h.hash[j] = f.p[j].hash;
    }
    memcpy(body, &h, sizeof h);
    for (uint32_t i = 0; i < count; i++)
        memcpy(body + sizeof h + i * sizeof(RefDecided), &f.ring[(first + i) % f.held()], sizeof(RefDecided));
    ref_send(r, p.member, ++f.tx[p.member], body, sizeof h + count * sizeof(RefDecided));
    p.sent = now;
    g_st.ref_pkts++;
}

void ref_out(const RoomS& r, Ref& f, int k, RefOutWhy why) {
    static const char* const text[] = {"?", "left", "never came", "silent", "too far behind", "behind",
                                       "loading too long", "desync"};
    if (f.p[k].gone) return;
    f.p[k].gone = true;
    f.p[k].why = why;
    f.p[k].loading = false;
    if (f.p[k].member >= 0) hist_gone(r, f.p[k].member, (uint8_t)(GONE_REFEREE + why), now_ms());
    log_line("referee room %08x: player %d out at frame %u (%s)", r.id, k + 1, f.frame,
             (size_t)why < sizeof text / sizeof *text ? text[why] : "?");
    // tell it now too: a game that stood still finds it waiting when it goes on, even if the room has closed
    // by then (the last other player left); after this, once a second while it is heard
    if (why != REF_WHY_LEFT) ref_frames(r, f, k, now_us());
}

// The desync vote: at the newest frame every player still in has a fingerprint for, a strict majority of them
// with the same value wins and the others are out (REF_WHY_DESYNC). No strict majority (2 players, 2 against 2):
// nobody is dropped here; the games see the mismatch themselves and end as before.
// With REF_KEEP a player outside is realigned instead, and without a majority the first one's game is the good one.
void ref_realign(const RoomS& r, Ref& f, int k, uint64_t now);
void ref_vote(const RoomS& r, Ref& f) {
    uint32_t at = 0;
    int live = 0;
    for (int k = 0; k < f.players; k++) {
        const RefPlayer& p = f.p[k];
        if (!p.plays() || p.member < 0) continue;
        if (!p.vn) return;
        const uint32_t newest = p.vf[(p.vn - 1) % REF_VOTE_KEEP];
        if (!live || newest - at >= 0x80000000u) at = newest; // the smallest of the newest
        live++;
    }
    if (live < 2 || at == 0 || at - f.voted - 1 >= 0x80000000u) return; // nothing new (also at <= voted)
    uint64_t v[REF_PLAYERS] = {};
    for (int k = 0; k < f.players; k++) {
        const RefPlayer& p = f.p[k];
        if (!p.plays() || p.member < 0) continue;
        bool found = false;
        for (int i = 0; i < REF_VOTE_KEEP && i < p.vn; i++)
            if (p.vf[i] == at) { v[k] = p.vh[i]; found = true; }
        if (!found) { // too old for one of them (a game far ahead): the next frame they all have
            f.voted = at;
            return;
        }
    }
    f.voted = at;
    int best = -1, best_n = 0;
    for (int k = 0; k < f.players; k++) {
        if (!f.p[k].plays() || f.p[k].member < 0) continue;
        int n = 0;
        for (int j = 0; j < f.players; j++) n += f.p[j].plays() && f.p[j].member >= 0 && v[j] == v[k];
        if (n > best_n) { best_n = n; best = k; }
    }
    if (best_n == live) return; // all the same
    if (best_n * 2 <= live && f.keep) {
        for (best = 0; !f.p[best].plays() || f.p[best].member < 0;) best++;
        log_line("referee room %08x: desync at fingerprint frame %u with no majority: player %d's game counts", r.id, at, best + 1);
    } else if (best_n * 2 <= live) {
        if (f.split_logged) return;
        f.split_logged = true;
        log_line("referee room %08x: desync at fingerprint frame %u with no majority: the games end it", r.id, at);
        return;
    } else log_line("referee room %08x: desync at fingerprint frame %u: %d of %d agree", r.id, at, best_n, live);
    const uint64_t now = now_us();
    for (int k = 0; k < f.players; k++) {
        if (!f.p[k].plays() || f.p[k].member < 0 || v[k] == v[best]) continue;
        if (f.keep) ref_realign(r, f, k, now);
        else ref_out(r, f, k, REF_WHY_DESYNC);
    }
}

// ---- REF_KEEP: seats
void ref_left(const RoomS& r, int slot) { // LEAVE: the seat is given up (without REF_KEEP the silence says it)
    auto it = g_refs.find(r.id);
    if (it == g_refs.end() || !it->second.keep) return;
    for (int k = 0; k < it->second.players; k++)
        if (it->second.p[k].member == slot) ref_out(r, it->second, k, REF_WHY_LEFT);
}

void ref_idle(RefPlayer& p) { // from here on its input is idle, until it plays again
    p.qn = 0;
    p.timed_inputs.clear();
    p.rep = REF_REPEAT;
    p.loading = false;
    p.behind = 0;
}

void ref_no_hash(RefPlayer& p) { // its fingerprints so far are of a game it no longer has
    p.hash_frame = 0;
    p.hash = 0;
    p.vn = 0;
}

void ref_realign(const RoomS& r, Ref& f, int k, uint64_t now) {
    RefPlayer& p = f.p[k];
    if (p.realigned[0] && now - p.realigned[0] < REALIGN_US) return ref_out(r, f, k, REF_WHY_DESYNC);
    memmove(p.realigned, p.realigned + 1, sizeof p.realigned - sizeof *p.realigned);
    p.realigned[REALIGN_MAX - 1] = now;
    p.lost = true;
    ref_idle(p);
    ref_no_hash(p);
    log_line("referee room %08x: player %d needs the others' match", r.id, k + 1);
}

// a player's word came: whether it plays again. Nothing it sent before counts
void ref_back(const RoomS& r, Ref& f, int k) {
    RefPlayer& p = f.p[k];
    if (p.away) {
        p.away = false;
        p.catching = true;
        ref_idle(p);
        log_line("referee room %08x: player %d is heard again, %u frames behind", r.id, k + 1, f.frame - p.need);
    }
    if (!p.catching || p.lost || p.fresh || p.loading) return;
    const uint64_t rtt_ms = p.rtt == 0xFFFF ? REF_GOBACK_NO_RTT_MS : p.rtt;
    if ((uint64_t)(f.frame - p.need) * f.tick_us > rtt_ms * 1000 + REF_LEVEL_US) return;
    p.catching = false;
    log_line("referee room %08x: player %d plays again from frame %u", r.id, k + 1, f.frame);
}

void ref_seats(const RoomS& r, Ref& f, uint64_t now) {
    RefSeats s = {};
    s.type = REF_SEATS;
    s.players = (uint8_t)f.players;
    s.oldest = f.frame > f.held() ? f.frame - f.held() : 0;
    s.next = f.frame;
    bool changed = false;
    for (int k = 0; k < f.players; k++) {
        RefPlayer& p = f.p[k];
        s.seat[k] = p.gone ? SEAT_OUT : p.away ? SEAT_AWAY : p.lost ? SEAT_LOST : p.catching ? SEAT_CATCHING : SEAT_HERE;
        changed |= s.seat[k] != p.seat;
        p.seat = s.seat[k];
    }
    if (!changed && now - f.seats_at < REF_SEATS_US) return;
    f.seats_at = now;
    for (int k = 0; k < f.players; k++)
        if (f.p[k].member >= 0 && now - f.p[k].heard < REF_HEARD_US)
            ref_send(r, f.p[k].member, ++f.tx[f.p[k].member], &s, sizeof s);
}

// ---- REF_SYNC: a player gets the match from another one
void sync_tell(const RoomS& r, Ref& f, bool on, uint64_t now) {
    Sync& y = f.sync;
    RefSync s;
    s.type = REF_SYNC;
    s.kind = y.kind;
    s.on = on;
    s.from = (uint8_t)y.from;
    s.to = (uint8_t)y.to;
    s.from_member = (uint8_t)f.p[y.from].member;
    s.to_member = (uint8_t)f.p[y.to].member;
    s.id = y.id;
    s.after = y.after;
    s.rate = SYNC_RATE;
    for (int k : {y.from, y.to}) ref_send(r, f.p[k].member, ++f.tx[f.p[k].member], &s, sizeof s);
    y.told = now;
}

void sync_end(const RoomS& r, Ref& f, const char* how, uint64_t now) {
    log_line("referee room %08x: sync %u, player %d to %d: %s", r.id, f.sync.id, f.sync.from + 1, f.sync.to + 1, how);
    sync_tell(r, f, false, now);
    f.sync = Sync();
}

size_t syncs_moving() { // rooms
    size_t n = 0;
    for (const auto& kv : g_refs) n += kv.second.sync.moving != 0;
    return n;
}

void ref_sync(const RoomS& r, Ref& f, uint64_t now) {
    Sync& y = f.sync;
    if (y.id) {
        const RefPlayer &a = f.p[y.from], &b = f.p[y.to];
        const bool still = now - y.alive > SYNC_STILL_US || (y.moving && now - y.moving > SYNC_LONGEST_US);
        if (b.gone || b.away) sync_end(r, f, "the receiver is gone", now);
        else if (!a.plays() || still) {
            f.p[y.to].tried |= (uint8_t)(1u << y.from);
            sync_end(r, f, still ? "nothing comes" : "the sender dropped out", now);
        } else if (now - y.told > SYNC_TELL_US) sync_tell(r, f, true, now);
        return;
    }
    if (syncs_moving() >= SYNC_ROOMS) return;
    for (int k = 0; k < f.players; k++) {
        RefPlayer& p = f.p[k];
        if (!p.want || p.gone || p.away) continue;
        int best = -1;
        bool any = false;
        for (int j = 0; j < f.players; j++) {
            const RefPlayer& a = f.p[j];
            if (j == k || !a.plays() || a.member < 0 || now - a.heard > REF_HEARD_US) continue;
            any = true;
            if (!((p.tried >> j) & 1) && (best < 0 || a.rtt < f.p[best].rtt)) best = j;
        }
        if (best < 0) {
            if (any) p.tried = 0; // everyone was: from the start
            continue;
        }
        y.id = ++f.syncs;
        y.kind = p.want;
        y.from = best;
        y.to = k;
        y.after = f.frame;
        y.alive = now;
        log_line("referee room %08x: sync %u, player %d to %d: the %s", r.id, y.id, best + 1, k + 1,
                 y.kind == SYNC_START ? "start" : "match");
        return sync_tell(r, f, true, now);
    }
}

void on_sync_state(const RoomS& r, Ref& f, int slot, uint32_t pkt, const uint8_t* b, size_t n, uint64_t now) {
    RefSyncState s;
    if (n != sizeof s) return void(g_st.malformed++);
    memcpy(&s, b, sizeof s);
    if (!f.keep || s.player >= f.players || f.p[s.player].member != slot || s.kind < SYNC_START || s.kind > SYNC_MATCH)
        return void(g_st.malformed++);
    RefPlayer& p = f.p[s.player];
    Sync& y = f.sync;
    if (p.gone) return;
    p.heard = now;
    if (s.state == SYNC_WANT) {
        if (p.lost || p.fresh) p.want = s.kind;
        return;
    }
    if (!y.id || s.id != y.id || s.kind != y.kind) return; // one that is over
    if (s.state == SYNC_WAIT && (s.player == y.from || s.player == y.to)) y.alive = now;
    if (s.state == SYNC_FAILED && (s.player == y.from || s.player == y.to)) {
        f.p[y.to].tried |= (uint8_t)(1u << y.from);
        sync_end(r, f, s.player == y.from ? "the sender can't" : "the receiver can't use it", now);
    }
    if (s.state != SYNC_DONE || s.player != y.to) return;
    if (y.kind == SYNC_MATCH) {
        if (f.frame - s.need >= f.held() - REF_FRAMES_MAX) return sync_end(r, f, "it came too late", now); // asked for again
        p.lost = p.fresh = false;
        p.catching = true;
        p.need = p.sent_hi = s.need;
        p.moved = now;
        p.pkt_init = true; // what it sent before this counts no more
        p.pkt = pkt;
        ref_idle(p);
        ref_no_hash(p);
    }
    p.want = p.tried = 0;
    sync_end(r, f, "done", now);
}

// May this SYNC_DATA go from one member to the other?
bool sync_pass(uint32_t room, int from, int to, size_t n, uint64_t t) {
    auto it = g_refs.find(room);
    if (it == g_refs.end() || !it->second.sync.id) return false;
    Sync& y = it->second.sync;
    const int a = it->second.p[y.from].member, b = it->second.p[y.to].member;
    if (from == b && to == a) return y.back.take(SYNC_BACK_BPS, SYNC_BACK_BPS_BURST, t, (double)n);
    if (from != a || to != b || !y.data.take(SYNC_BPS, SYNC_BPS_BURST, t, (double)n)) return false;
    y.alive = now_us();
    if (!y.moving) y.moving = y.alive;
    return true;
}

// Who is away or has lost its place, and whether the clock may run: somebody who holds the game must be there.
bool ref_keep(const RoomS& r, Ref& f, uint64_t now) {
    bool heard = false;
    for (int k = 0; k < f.players; k++) {
        RefPlayer& p = f.p[k];
        if (p.gone) continue;
        if (!p.away && now - p.heard > REF_SILENT_US) {
            p.away = true;
            p.want = 0;
            ref_idle(p);
            log_line("referee room %08x: player %d is away at frame %u: its seat is kept", r.id, k + 1, f.frame);
        }
        if (!p.lost && !p.fresh && f.frame - p.need >= f.held() - REF_FRAMES_MAX) {
            p.lost = true;
            ref_idle(p);
            log_line("referee room %08x: player %d is further behind than the frames held", r.id, k + 1);
        }
        heard |= !p.lost && !p.fresh && now - p.heard < REF_HEARD_US;
    }
    if (heard) {
        f.alone = 0;
        return true;
    }
    if (!f.alone) f.alone = now;
    if (now - f.alone > REF_ALONE_US)
        for (int k = 0; k < f.players; k++) ref_out(r, f, k, REF_WHY_SILENT);
    return false;
}

// REJOIN: a member's game that was closed is back, maybe at another address. It gets its seat and a new key; the relay's
// replay window and its inputs start again. Asked again with the same nonce (JOINED lost), the answer is the same.
void on_rejoin(uint8_t* buf, const Endpoint& from, uint64_t t) {
    Rejoin q;
    memcpy(&q, buf, sizeof q);
    if (q.ticket == 0 || q.nonce == 0) return void(g_st.malformed++);
    if (!cookie_ok(from, q.cookie, t)) return send_cookie(q.ticket, from, t);
    const uint32_t id = q.room; // aligned copy (see on_find)
    auto it = g_rooms.find(id);
    auto fit = g_refs.find(id);
    RefPlayer* p = nullptr;
    bool kept = it != g_rooms.end() && fit != g_refs.end() && fit->second.keep && it->second.state == ROOM_STARTED &&
                q.slot < ROOM_SLOTS && it->second.m[q.slot].used && it->second.m[q.slot].ticket == q.ticket;
    if (kept)
        for (int k = 0; k < fit->second.players; k++)
            if (fit->second.p[k].member == q.slot) p = &fit->second.p[k];
    if (!kept || (p && p->gone)) return send_error(q.ticket, ERR_NOT_MEMBER, from);
    RoomS& r = it->second;
    Member& m = r.m[q.slot];
    const uint64_t got = q.mac;
    const bool by_key = mac_equal(got, packet_mac(m.key, buf, sizeof q, offsetof(Rejoin, mac)));
    if (!by_key && !(m.has_old_key && mac_equal(got, packet_mac(m.old_key, buf, sizeof q, offsetof(Rejoin, mac)))))
        return void(g_st.bad_mac++);
    if (q.nonce != m.rejoin) {
        uint8_t key[16];
        if (!random_bytes(key, sizeof key)) return;
        if (by_key) memcpy(m.old_key, m.key, sizeof m.key); // else its last JOINED never came: the key it has stays good
        memcpy(m.key, key, sizeof key);
        m.has_old_key = true;
        m.rejoin = q.nonce;
        m.bound = m.seq_init = false;
        if (p) {
            p->pkt_init = false;
            p->seq = p->echo = 0;
            ref_no_hash(*p);
            p->rtt = 0xFFFF;
            p->lost = false;
            p->want = p->tried = 0;
            p->fresh = p->catching = true;
            ref_idle(*p);
        }
        log_line("referee room %08x: member %d is back in its seat", r.id, q.slot);
    }
    if (m.count_ip != from.ip) { // the count per address goes with it
        auto ipc = g_ip_members.find(m.count_ip);
        if (ipc != g_ip_members.end() && --ipc->second <= 0) g_ip_members.erase(ipc);
        g_ip_members[from.ip]++;
        m.count_ip = from.ip;
    }
    const bool moved = m.pub != from;
    m.pub = from;
    m.last = r.active = t;
    send_joined(r, q.slot, t);
    if (moved) room_changed(r, t);
}

void ref_tick(Ref& f) { // decide one frame
    RefDecided d = {};
    for (int k = 0; k < f.players; k++) {
        RefPlayer& p = f.p[k];
        if (p.gone) {
            d.gone |= (uint8_t)(1u << k);
            continue;
        }
        if (p.timed && p.timed_inputs.use(f.frame)) {
            p.rep = 0;
        } else if (!p.timed && p.qn > 0) {
            memcpy(p.last, p.q[0], REF_INPUT);
            memmove(p.q[0], p.q[1], (size_t)(REF_QUEUE - 1) * REF_INPUT);
            p.qn--;
            p.rep = 0;
        } else if (p.rep < REF_REPEAT) {
            p.rep++;
        } else {
            d.idle |= (uint8_t)(1u << k);
            continue;
        }
        if (p.timed && p.timed_inputs.any) memcpy(p.last, p.timed_inputs.input, REF_INPUT);
        memcpy(d.in[k], p.last, REF_INPUT);
    }
    f.ring[f.frame % f.held()] = d;
    f.frame++;
    g_st.ref_frames++;
}

// the inputs of a packet that take the next free frames, in the order they were made
void ref_queue_inputs(RefPlayer& p, const RefIn& in, const uint8_t* inputs) {
    const uint32_t fresh = in.seq - p.seq; // inputs not queued yet
    if (fresh != 0 && fresh < 0x80000000u) {
        const uint32_t take = p.plays() ? std::min<uint32_t>(fresh, in.count) : 0;
        const uint8_t* src = inputs + (size_t)(in.count - take) * REF_INPUT;
        for (uint32_t i = 0; i < take; i++) {
            if (p.qn == REF_QUEUE) { // guard only: a game holds samples back long before this
                memmove(p.q[0], p.q[1], (size_t)(REF_QUEUE - 1) * REF_INPUT);
                p.qn--;
                g_st.ref_overflow++;
            }
            memcpy(p.q[p.qn++], src + (size_t)i * REF_INPUT, REF_INPUT);
        }
        p.seq = in.seq;
    }
}

// the inputs of a packet that say which frames they are for (REF_TIMED)
void ref_timed_inputs(const Ref& f, RefPlayer& p, const RefIn& in, const uint8_t* inputs) {
    for (uint32_t i = 0; i < in.count; i++) {
        const uint32_t frame = in.seq - in.count + 1 + i;
        if (p.timed_inputs.take(frame, f.frame, inputs + (size_t)i * REF_INPUT)) p.rep = 0; // late, but the player is there
    }
}

// The inputs of a REF_IN. A packet that others overtook does not change the kind back.
void ref_inputs(const Ref& f, RefPlayer& p, const RefIn& in, uint32_t pkt, const uint8_t* inputs) {
    const bool timed = (in.flags & REF_TIMED) != 0;
    if (timed != p.timed) {
        const bool overtaken = p.pkt_init && pkt - p.pkt >= 0x80000000u;
        if (overtaken) return;
        p.timed = timed;
        p.qn = 0;
        p.timed_inputs.clear();
    }
    if (!timed) ref_queue_inputs(p, in, inputs);
    else if (p.plays()) ref_timed_inputs(f, p, in, inputs);
}

void on_ref(RoomS& r, int slot, uint32_t pkt, const uint8_t* b, size_t n) {
    if (n < 1) return void(g_st.malformed++);
    const uint64_t now = now_us();
    auto it = g_refs.find(r.id);
    if (b[0] == REF_OPEN) {
        RefOpenTick asked = {{}, REF_TICK_US}; // the shorter ones have no tick, the shortest no flags
        const RefOpenEx& o = asked.open;
        if ((n != sizeof(RefOpen) && n != sizeof o && n != sizeof asked) || slot != 0) return void(g_st.malformed++);
        memcpy(&asked, b, n);
        const bool says_tick = (o.flags & REF_OWN_TICK) != 0;
        if (says_tick != (n == sizeof asked) || asked.tick_us < REF_TICK_LEAST_US || asked.tick_us > REF_TICK_MOST_US)
            return void(g_st.malformed++);
        if (o.players < 2 || o.players > REF_PLAYERS || o.players > r.count()) return void(g_st.malformed++);
        if (it == g_refs.end()) {
            if (g_refs.size() >= REF_MAX) return; // full: no answer, the game plays without a referee
            it = g_refs.emplace(r.id, Ref()).first;
            it->second.players = o.players;
            it->second.opened = now;
            it->second.keep = (o.flags & REF_KEEP) != 0;
            it->second.timed = (o.flags & REF_TIMED_INPUTS) != 0;
            it->second.tick_us = asked.tick_us;
            if (it->second.keep) it->second.ring.resize(REF_RING_KEEP);
            g_st.ref_rooms++;
            if (Hist* h = hist_of(r)) {
                h->r.referee = o.players;
                hist_changed(*h);
            }
            log_line("referee room %08x: opened for %d players, %.2f frames a second%s%s%s", r.id, o.players,
                     1e6 / asked.tick_us, it->second.keep ? ", seats kept" : "",
                     it->second.timed ? ", inputs with their frames" : "", g_ref_free ? " (free clock)" : "");
        }
        RefOkEx ok;
        ok.type = REF_OK;
        ok.players = (uint8_t)it->second.players;
        ok.tick_us = it->second.tick_us;
        ok.flags = (uint8_t)((it->second.keep ? REF_KEEP : 0) | (it->second.timed ? REF_TIMED_INPUTS : 0) |
                             (says_tick ? REF_OWN_TICK : 0));
        static_assert(offsetof(RefOkEx, flags) == sizeof(RefOk), "RefOkEx is RefOk and the flags");
        return ref_send(r, 0, ++it->second.tx[0], &ok, n == sizeof(RefOpen) ? sizeof(RefOk) : sizeof ok);
    }
    if (it == g_refs.end()) return void(g_st.relay_drop++);
    Ref& f = it->second;
    RefIn in;
    if (b[0] == REF_BYE) {
        if (n != 2 || b[1] >= f.players || f.p[b[1]].member != slot) return void(g_st.malformed++);
        return ref_out(r, f, b[1], REF_WHY_LEFT);
    }
    if (b[0] == REF_SYNC_STATE) return on_sync_state(r, f, slot, pkt, b, n, now);
    if (b[0] != REF_IN || n < sizeof in) return void(g_st.malformed++);
    memcpy(&in, b, sizeof in);
    const bool timed = (in.flags & REF_TIMED) != 0;
    if (in.count > REF_IN_MAX || n != sizeof in + (size_t)in.count * REF_INPUT || in.player >= f.players || (timed && !f.timed))
        return void(g_st.malformed++);
    RefPlayer& p = f.p[in.player];
    if (p.member < 0) {
        for (int j = 0; j < f.players; j++)
            if (f.p[j].member == slot) return void(g_st.malformed++); // one player per member
        p.member = slot;
        p.heard = now;
    }
    if (p.member != slot) return void(g_st.malformed++);
    if (p.gone) { // tell it, at most once a second
        if (now - p.sent > 1000000) ref_frames(r, f, in.player, now);
        return;
    }
    p.heard = now;
    ref_inputs(f, p, in, pkt, b + sizeof in);
    if (!p.pkt_init || (pkt - p.pkt != 0 && pkt - p.pkt < 0x80000000u)) { // the newest packet's word counts
        p.pkt_init = true;
        p.pkt = pkt;
        if (p.fresh) { // a game that was closed: where it starts from
            p.lost = in.need == REF_NO_FRAME || f.frame - in.need >= f.held() - REF_FRAMES_MAX;
            if (!p.lost) {
                p.fresh = false;
                p.need = p.sent_hi = in.need;
                p.moved = now;
            }
        }
        if (!p.lost && in.need != REF_NO_FRAME && in.need - p.need < 0x80000000u && f.frame - in.need < 0x80000000u) {
            if (in.need != p.need || !p.moved) p.moved = now;
            p.need = in.need;
        }
        p.loading = (in.flags & REF_LOADING) != 0;
        p.echo = in.clock;
        p.echo_at = now;
        p.rtt = in.rtt;
        if (f.running && !p.loading && in.rtt != 0xFFFF) {
            r.m[slot].ping_sum += in.rtt;
            r.m[slot].ping_times++;
        }
        if (!p.lost && in.hash_frame - p.hash_frame < 0x80000000u) {
            const bool fresh = in.hash_frame != p.hash_frame;
            p.hash_frame = in.hash_frame;
            p.hash = in.hash;
            if (fresh && in.hash_frame && in.hash) {
                p.vf[p.vn % REF_VOTE_KEEP] = in.hash_frame;
                p.vh[p.vn % REF_VOTE_KEEP] = in.hash;
                p.vn++;
                ref_vote(r, f);
            }
        }
    }
    if (f.keep && f.running) ref_back(r, f, in.player);
    // the clock stands (not started, held, or free): answer here, the tick will not
    if ((!f.running || f.hold || f.waits || g_ref_free) && now - p.sent > REF_REPLY_US) ref_frames(r, f, in.player, now);
}

// Nobody plays, but somebody who holds the match is running the frames it missed: a slow PC, say, when the other player has
// just been closed. The clock stands until it is level, or a PC slower than the clock would never be, and who needs the match
// would have nobody to get it from. Not for one that runs no frame any more.
bool ref_waits(const Ref& f, uint64_t now) {
    bool one_catches_up = false;
    for (int k = 0; k < f.players; k++) {
        const RefPlayer& p = f.p[k];
        if (p.plays()) return false;
        one_catches_up |= p.catching && !p.gone && !p.away && !p.lost && !p.fresh && now - p.moved < REF_SILENT_US;
    }
    return one_catches_up;
}

// too far behind, or loading for too long: out; with REF_KEEP the others go on and it plays again once it is level
void ref_late(const RoomS& r, Ref& f, int k, RefOutWhy why) {
    if (!f.keep) return ref_out(r, f, k, why);
    f.p[k].catching = true;
    ref_idle(f.p[k]);
    log_line("referee room %08x: player %d is %u frames behind: the others go on", r.id, k + 1, f.frame - f.p[k].need);
}

// Runs the clocks. Returns the time of the next tick (0: none).
uint64_t ref_service() {
    uint64_t soonest = 0;
    for (auto it = g_refs.begin(); it != g_refs.end();) {
        Ref& f = it->second;
        auto rit = g_rooms.find(it->first);
        const uint64_t now = now_us();
        int live = 0, shown = 0;
        for (int k = 0; k < f.players; k++) {
            live += !f.p[k].gone;
            shown += f.p[k].member >= 0;
        }
        if (rit == g_rooms.end() || live == 0) {
            it = g_refs.erase(it);
            continue;
        }
        const RoomS& r = rit->second;
        if (!f.running) {
            if (shown < f.players && now - f.opened < REF_START_US) {
                ++it;
                continue;
            }
            for (int k = 0; k < f.players; k++)
                if (f.p[k].member < 0 && !f.keep) ref_out(r, f, k, REF_WHY_NEVER_CAME);
            f.running = true;
            f.next = now;
            log_line("referee room %08x: clock started, %d of %d players", r.id, shown, f.players);
        }
        if (f.keep) {
            const bool go = ref_keep(r, f, now);
            ref_sync(r, f, now);
            ref_seats(r, f, now);
            if (!go) { // nobody to play for: the clock stands
                f.next = now;
                ++it;
                continue;
            }
        }
        f.waits = f.keep && ref_waits(f, now);
        if (f.waits) {
            f.next = now;
            ++it;
            continue;
        }
        bool loading = false, ready = true;
        int playing = 0;
        for (int k = 0; k < f.players; k++) {
            RefPlayer& p = f.p[k];
            if (!p.plays()) continue;
            if (now - p.heard > REF_SILENT_US) ref_out(r, f, k, REF_WHY_SILENT);
            else if (f.frame - p.need >= f.held() - REF_FRAMES_MAX) ref_out(r, f, k, REF_WHY_TOO_FAR);
            else if (f.frame - p.need > REF_BEHIND && !f.hold) {
                if (!p.behind) p.behind = now;
                else if (now - p.behind > REF_BEHIND_US) ref_late(r, f, k, REF_WHY_BEHIND);
            } else p.behind = 0;
            if (!p.plays()) continue;
            loading |= p.loading;
            playing++;
            ready &= p.has_input(f.frame);
        }
        if (loading) {
            if (!f.hold) f.hold = now;
            if (now - f.hold > REF_LOAD_US) {
                for (int k = 0; k < f.players; k++)
                    if (f.p[k].plays() && f.p[k].loading) ref_late(r, f, k, REF_WHY_LOADING);
            }
            ++it;
            continue;
        }
        if (f.hold) {
            f.hold = 0;
            f.next = now;
        }
        int ticks = 0;
        if (g_ref_free) {
            if (ready && playing) {
                ref_tick(f);
                ticks = 1;
                soonest = now; // look again at once: more inputs may be queued
            }
        } else {
            if (now > f.next + 5 * (uint64_t)f.tick_us) f.next = now; // the server stalled: no burst
            for (; now >= f.next && ticks < 5; ticks++, f.next += f.tick_us) ref_tick(f);
            if (!soonest || f.next < soonest) soonest = f.next;
        }
        if (ticks)
            for (int k = 0; k < f.players; k++)
                if (!f.p[k].gone && now - f.p[k].heard < REF_HEARD_US) ref_frames(r, f, k, now);
        ++it;
    }
    return soonest;
}

bool seq_accept(Member& m, uint32_t seq) { // 64-packet sliding replay window
    if (!m.seq_init) {
        m.seq_init = true;
        m.seq_hi = seq;
        m.seq_win = 1;
        return true;
    }
    uint32_t ahead = seq - m.seq_hi;
    if (ahead != 0 && ahead < 0x80000000u) {
        m.seq_win = ahead >= 64 ? 1 : (m.seq_win << ahead) | 1;
        m.seq_hi = seq;
        return true;
    }
    uint32_t back = m.seq_hi - seq;
    if (back >= 64) return false;
    uint64_t bit = 1ULL << back;
    if (m.seq_win & bit) return false;
    m.seq_win |= bit;
    return true;
}

void on_relay_data(uint8_t* buf, size_t n, const Endpoint& from, uint64_t t) {
    RelayData d;
    memcpy(&d, buf, sizeof d);
    const uint32_t room_id = d.room; // aligned copy (see on_find)
    auto it = g_rooms.find(room_id);
    const bool sync = d.h.type == T_SYNC_DATA; // a limit of its own, sync_pass
    const bool ref = d.to == REF_MEMBER; // to the input referee, not to a member
    if (d.h.version != VERSION || it == g_rooms.end() || d.from >= ROOM_SLOTS || ((!ref || sync) && d.to >= ROOM_SLOTS) ||
        d.from == d.to) {
        g_st.relay_drop++;
        return;
    }
    RoomS& r = it->second;
    Member& a = r.m[d.from];
    Member& b = r.m[ref ? d.from : d.to];
    if (!a.used || !a.bound || a.relay != from || !b.used || !b.bound) { // cheap checks before hashing
        g_st.relay_drop++;
        return;
    }
    const size_t off = offsetof(RelayData, mac);
    if (!mac_equal(d.mac, packet_mac(a.key, buf, n, off))) {
        g_st.bad_mac++;
        return;
    }
    const bool host = d.from == 0;
    const bool metered = !sync && !(ref && g_ref_free); // tests: the free clock runs as fast as the games send
    if (!seq_accept(a, d.seq) || (sync && !sync_pass(room_id, d.from, d.to, n, t)) ||
        (metered &&
         (!a.pps.take(host ? RELAY_HOST_PPS : RELAY_PPS, host ? RELAY_HOST_PPS_BURST : RELAY_PPS_BURST, t) ||
          !a.bps.take(host ? RELAY_HOST_BPS : RELAY_BPS, host ? RELAY_HOST_BPS_BURST : RELAY_BPS_BURST, t,
                      (double)n)))) {
        g_st.relay_drop++;
        return;
    }
    a.has_old_key = false;
    a.last = t;
    r.active = t;
    if (ref) return on_ref(r, d.from, d.seq, buf + sizeof d, n - sizeof d);
    uint64_t mac = packet_mac(b.key, buf, n, off); // re-MAC for the receiver (buf mac field is 0)
    memcpy(buf + off, &mac, 8);
    send_raw(buf, n, b.relay);
    g_st.relay_pkts++;
    g_st.relay_bytes += n;
}

void handle_packet(uint8_t* buf, size_t n, const Endpoint& from, uint64_t t) {
    Header h;
    memcpy(&h, buf, sizeof h);
    if (h.magic != MAGIC) return void(g_st.malformed++);
    if (h.type == T_RELAY_DATA || h.type == T_SYNC_DATA) { // per-member limits, checked inside
        if (n < sizeof(RelayData) || n > sizeof(RelayData) + MAX_RELAY_PAYLOAD) return void(g_st.malformed++);
        return on_relay_data(buf, n, from, t);
    }
    if (!g_ctrl[limit_slot(from.ip)].take(CTRL_RATE, CTRL_BURST, t)) return void(g_st.ratelimited++);
    if (h.version != VERSION) { // small reply (15 B) only to requests at least 22 B long
        if (n < sizeof(Cookie)) return void(g_st.malformed++);
        uint64_t ticket;
        memcpy(&ticket, buf + sizeof(Header), 8);
        return send_error(ticket, ERR_BAD_VERSION, from);
    }
    switch (h.type) {
    case T_PING:
        if (n >= sizeof(Ping)) return on_ping(buf, from);
        break;
    case T_FIND:
        if (n == sizeof(Find)) return on_find(buf, from, t);
        break;
    case T_LIST:
        if (n == sizeof(List)) return on_list(buf, from, t);
        break;
    case T_LIST_ALL:
    case T_LIST_HOSTS:
    case T_LIST_SEATS:
    case T_LIST_FAR:
        if (n == sizeof(ListAll)) return on_list_all(buf, from, t);
        break;
    case T_ABOUT:
        if (n == sizeof(AboutReq)) return on_about(buf, from, t);
        break;
    case T_TELL:
        if (n == sizeof(Tell)) return on_tell(buf, from, t);
        break;
    case T_SEATS:
        if (n == sizeof(SeatsReq)) return on_seats(buf, from, t);
        break;
    case T_HISTORY:
        if (n == sizeof(HistoryReq)) return on_history(buf, from, t);
        break;
    case T_BATTLES:
        if (n == sizeof(HistoryReq)) return on_battles(buf, from, t);
        break;
    case T_PLACES:
        if (n == sizeof(HistoryReq)) return on_places(buf, from, t);
        break;
    case T_KICK:
        if (n == sizeof(KickReq)) return on_kick(buf, from, t);
        break;
    case T_BATTLE:
        if (n == sizeof(BattleReq)) return on_battle(buf, from, t);
        break;
    case T_IDENT:
        if (n == sizeof(Ident)) return on_ident(buf, from, t);
        break;
    case T_HEARTBEAT:
        if (n == sizeof(Heartbeat)) return on_heartbeat(buf, from, t);
        break;
    case T_REJOIN:
        if (n == sizeof(Rejoin)) return on_rejoin(buf, from, t);
        break;
    case T_START:
    case T_LEAVE:
    case T_RELAY_BIND:
        if (n == sizeof(MemberReq)) return on_member_req(h.type, buf, from, t);
        break;
    default: // includes server->client types: never answer those (no reflection loops)
        break;
    }
    g_st.malformed++;
}

void housekeeping(uint64_t t) {
    std::vector<uint32_t> ids;
    ids.reserve(g_rooms.size());
    for (const auto& kv : g_rooms) ids.push_back(kv.first);
    for (uint32_t id : ids) {
        auto it = g_rooms.find(id);
        if (it == g_rooms.end()) continue;
        RoomS& r = it->second;
        if (r.state == ROOM_STARTED) {
            if (t - r.active > RELAY_IDLE_MS) delete_room(id, END_SILENT, t);
            continue;
        }
        if (t - r.created > LOBBY_MAX_MS) {
            for (const Member& m : r.m) // why first; older games skip this code and act on ROOM_CLOSED
                if (m.used) send_error(m.ticket, ERR_LOBBY_EXPIRED, m.pub);
            close_room(id, ERR_ROOM_CLOSED, END_EXPIRED, t);
            continue;
        }
        if (r.m[0].used && t - r.m[0].last > MEMBER_TIMEOUT_MS) {
            remove_member(r, 0, t, true); // host gone: closes the room
            continue;
        }
        for (int s = 1; s < ROOM_SLOTS; s++) {
            auto again = g_rooms.find(id);
            if (again == g_rooms.end()) break;
            if (again->second.m[s].used && t - again->second.m[s].last > MEMBER_TIMEOUT_MS)
                remove_member(again->second, s, t, true);
        }
    }
}

void log_stats(uint64_t interval_ms, uint64_t pkts_before, uint64_t bytes_before) {
    size_t lobby = 0, started = 0, members = 0, bound = 0;
    for (const auto& kv : g_rooms) {
        (kv.second.state == ROOM_STARTED ? started : lobby)++;
        for (const Member& m : kv.second.m) {
            members += m.used;
            bound += m.used && m.bound;
        }
    }
    double sec = interval_ms ? interval_ms / 1000.0 : 1;
    log_line("stats rooms=%zu lobby=%zu started=%zu members=%zu bound=%zu relay_pps=%.1f relay_kBps=%.1f "
         "rx=%llu relayed=%llu relay_drop=%llu bad_mac=%llu ratelimited=%llu malformed=%llu cookies=%llu "
         "send_fail=%llu errors=%llu rooms_made=%llu starts=%llu lists=%llu "
         "referees=%zu ref_rooms=%llu ref_frames=%llu ref_pkts=%llu ref_overflow=%llu",
         g_rooms.size(), lobby, started, members, bound, (g_st.relay_pkts - pkts_before) / sec,
         (g_st.relay_bytes - bytes_before) / 1024.0 / sec, (unsigned long long)g_st.rx,
         (unsigned long long)g_st.relay_pkts, (unsigned long long)g_st.relay_drop, (unsigned long long)g_st.bad_mac,
         (unsigned long long)g_st.ratelimited, (unsigned long long)g_st.malformed, (unsigned long long)g_st.cookies,
         (unsigned long long)g_st.send_fail, (unsigned long long)g_st.errors, (unsigned long long)g_st.rooms_made,
         (unsigned long long)g_st.starts, (unsigned long long)g_st.lists, g_refs.size(),
         (unsigned long long)g_st.ref_rooms, (unsigned long long)g_st.ref_frames,
         (unsigned long long)g_st.ref_pkts, (unsigned long long)g_st.ref_overflow);
}

// ---------------------------------------------------------------- startup
bool siphash_selftest() { // reference vectors: key 00..0f, messages 00..(len-1)
    uint8_t k[16], m[15];
    for (int i = 0; i < 16; i++) k[i] = (uint8_t)i;
    for (int i = 0; i < 15; i++) m[i] = (uint8_t)i;
    return siphash24(k, m, 0) == 0x726fdb47dd0e0e31ULL && siphash24(k, m, 15) == 0xa129ca6149be45e5ULL;
}

// Reads the 32-byte key, creating it (0600, atomic temp + rename) if missing. Never logs it.
bool load_key(uint8_t out[32]) {
    const char* path = getenv("TBMATCH_KEY_FILE");
    if (!path || !*path) {
        log_line("TBMATCH_KEY_FILE not set: using an ephemeral key (cookies reset on restart)");
        return random_bytes(out, 32);
    }
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0 && errno == ENOENT) {
        uint8_t k[32];
        if (!random_bytes(k, sizeof k)) return false;
        std::string tmp = std::string(path) + ".tmp";
        unlink(tmp.c_str()); // leftover of a crash mid-write
        int w = open(tmp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
        bool ok = w >= 0 && write(w, k, sizeof k) == (ssize_t)sizeof k && fsync(w) == 0;
        if (w >= 0) close(w);
        ok = ok && rename(tmp.c_str(), path) == 0;
        memset(k, 0, sizeof k);
        if (!ok) {
            log_line("cannot create key file %s: %s (is its directory writable by this user?)", path, strerror(errno));
            unlink(tmp.c_str());
            return false;
        }
        std::string dir = path;
        size_t slash = dir.rfind('/');
        dir = slash == std::string::npos ? "." : slash == 0 ? "/" : dir.substr(0, slash);
        int d = open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (d >= 0) {
            fsync(d);
            close(d);
        }
        log_line("created key file %s", path);
        fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    }
    if (fd < 0) {
        log_line("cannot open key file %s: %s", path, strerror(errno));
        return false;
    }
    struct stat st;
    bool ok = fstat(fd, &st) == 0;
    if (ok && (!S_ISREG(st.st_mode) || st.st_size != 32)) {
        log_line("key file %s must be a regular file of exactly 32 bytes (delete it to regenerate)", path);
        ok = false;
    } else if (ok && (st.st_mode & 077)) {
        log_line("key file %s is accessible by group/others: run chmod 600 on it", path);
        ok = false;
    }
    ok = ok && read(fd, out, 32) == 32;
    close(fd);
    return ok;
}

// The key shared with the maps server (pass.h): 64 hex digits in TBMATCH_PASS_KEY_FILE. Without it everyone is a guest.
void load_pass_key() {
    const char* path = getenv("TBMATCH_PASS_KEY_FILE");
    char b[128] = {};
    if (path && *path) {
        const int fd = open(path, O_RDONLY | O_CLOEXEC);
        if (fd >= 0) {
            if (read(fd, b, sizeof b - 1) > 0) g_have_pass_key = pass::read_key(b, g_pass_key);
            close(fd);
        }
        memset(b, 0, sizeof b);
    }
    log_line(g_have_pass_key ? "registered players: known by their pass" : "registered players: no key (TBMATCH_PASS_KEY_FILE), everyone is a guest");
}

// The list of countries.h in TBMATCH_COUNTRIES_FILE. Without it players count all the same, of a country not known.
void load_countries() {
    const char* path = getenv("TBMATCH_COUNTRIES_FILE");
    if (path && *path && g_countries.load(path)) log_line("countries: %zu ranges of addresses", g_countries.size());
    else log_line("countries: no list (TBMATCH_COUNTRIES_FILE), where players are is not known");
}

// bind: the local address to listen on (network order). On a host with several addresses, bind the one the
// games use: with INADDR_ANY the kernel answers from the route's primary address, and games (and their NATs)
// drop replies that come from another address than the one they sent to.
bool open_socket(int port, in_addr_t bind_addr) {
    g_sock = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_UDP);
    if (g_sock < 0) return false;
    int buf = 4 << 20; // absorb bursts; the kernel caps it at net.core.[rw]mem_max
    setsockopt(g_sock, SOL_SOCKET, SO_RCVBUF, &buf, sizeof buf);
    setsockopt(g_sock, SOL_SOCKET, SO_SNDBUF, &buf, sizeof buf);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = bind_addr;
    return bind(g_sock, (sockaddr*)&a, sizeof a) == 0;
}

int healthcheck(int port, in_addr_t bind_addr) {
    int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, IPPROTO_UDP);
    if (s < 0) return 1;
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = bind_addr == htonl(INADDR_ANY) ? htonl(INADDR_LOOPBACK) : bind_addr;
    if (connect(s, (sockaddr*)&a, sizeof a) != 0) return close(s), 1;
    for (int attempt = 0; attempt < 3; attempt++) {
        Ping p;
        init(p, T_PING);
        if (!random_bytes(&p.token, sizeof p.token)) break;
        if (send(s, &p, sizeof p, 0) != (ssize_t)sizeof p) continue;
        uint64_t deadline = now_ms() + 700;
        for (uint64_t t = now_ms(); t < deadline; t = now_ms()) {
            pollfd pf = {s, POLLIN, 0};
            if (poll(&pf, 1, (int)(deadline - t)) <= 0) break;
            Ping r;
            if (recv(s, &r, sizeof r, 0) == (ssize_t)sizeof r && r.h.magic == MAGIC && r.h.version == VERSION &&
                r.h.type == T_PONG && r.token == p.token) {
                close(s);
                return 0;
            }
        }
    }
    close(s);
    return 1;
}

int parse_port(const char* s) {
    char* end = nullptr;
    long v = strtol(s, &end, 10);
    return (end && *end == 0 && v >= 1 && v <= 65535) ? (int)v : -1;
}

// a dotted IPv4 address; empty = all addresses
bool parse_bind(const char* s, in_addr_t& out) {
    if (!*s) { out = htonl(INADDR_ANY); return true; }
    in_addr a;
    if (inet_pton(AF_INET, s, &a) != 1) return false;
    out = a.s_addr;
    return true;
}

} // namespace

int main(int argc, char** argv) {
    int port = DEFAULT_PORT;
    if (const char* e = getenv("TBMATCH_PORT")) port = parse_port(e);
    in_addr_t bind_addr = htonl(INADDR_ANY);
    bool bind_ok = true;
    if (const char* e = getenv("TBMATCH_BIND")) bind_ok = parse_bind(e, bind_addr);
    bool health = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--port") && i + 1 < argc) port = parse_port(argv[++i]);
        else if (!strcmp(argv[i], "--bind") && i + 1 < argc) bind_ok = parse_bind(argv[++i], bind_addr);
        else if (!strcmp(argv[i], "--health") || !strcmp(argv[i], "--healthcheck")) health = true;
        else {
            fprintf(stderr, "usage: tbmatch [--port N] [--bind IPv4] [--health]\n"
                            "env: TBMATCH_KEY_FILE (32-byte key, created 0600 if missing), TBMATCH_PASS_KEY_FILE\n"
                            "     (64 hex digits shared with the maps server), TBMATCH_COUNTRIES_FILE (countries.h),\n"
                            "     TBMATCH_PORT, TBMATCH_BIND\n");
            return 2;
        }
    }
    if (port < 0) {
        fprintf(stderr, "tbmatch: port must be 1-65535\n");
        return 2;
    }
    if (!bind_ok) {
        fprintf(stderr, "tbmatch: --bind / TBMATCH_BIND must be an IPv4 address like 203.0.113.7\n");
        return 2;
    }
    if (health) return healthcheck(port, bind_addr);
    if (const char* e = getenv("TBM_REF_FREE")) { // tests only: the referee ticks without a clock
        const uint32_t a = ntohl(bind_addr);
        const bool local = (a >> 24) == 127 || (a >> 24) == 10 || (a >> 20) == 0xAC1 || (a >> 16) == 0xC0A8;
        if (!strcmp(e, "1") && !local) {
            fprintf(stderr, "tbmatch: TBM_REF_FREE=1 is for tests: it needs --bind with a loopback or private "
                            "address\n");
            return 2;
        }
        g_ref_free = !strcmp(e, "1");
    }

    umask(077);
    setvbuf(stdout, nullptr, _IOLBF, 0);
    if (!siphash_selftest()) {
        log_line("SipHash self-test failed: refusing to start");
        return 1;
    }
    uint8_t master[32];
    if (!load_key(master)) return 1;
    load_pass_key();
    load_countries();
    if (!random_bytes(&g_hist_boot, sizeof g_hist_boot)) return 1;
    memcpy(g_kcookie, master, 16);
    memcpy(g_khash, master + 16, 16);
    memset(master, 0, sizeof master);
    g_ctrl.assign(LIMIT_SLOTS, Bucket());
    g_joinfail.assign(LIMIT_SLOTS, Bucket());
    g_list.assign(LIMIT_SLOTS, Bucket());
    g_rooms.reserve(MAX_ROOMS);

    struct sigaction sa = {};
    sa.sa_handler = on_signal; // no SA_RESTART: poll() returns EINTR and the loop sees g_stop
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGINT, &sa, nullptr);
    signal(SIGPIPE, SIG_IGN);

    char bind_str[INET_ADDRSTRLEN] = "?";
    inet_ntop(AF_INET, &bind_addr, bind_str, sizeof bind_str);
    if (!open_socket(port, bind_addr)) {
        log_line("cannot bind UDP %s:%d: %s", bind_str, port, strerror(errno));
        return 1;
    }
    log_line("tbmatch protocol %d listening on UDP %s:%d", VERSION, bind_str, port);
    if (g_ref_free) log_line("TEST MODE: the referee clock is free (TBM_REF_FREE=1): not for a public server");

    uint64_t t = now_ms(), next_house = t + HOUSE_MS, next_stats = t + STATS_MS, last_stats = t;
    uint64_t stat_pkts = 0, stat_bytes = 0;
    alignas(8) uint8_t buf[2048];
    while (!g_stop) {
        t = now_ms();
        int wait = next_house > t ? (int)std::min<uint64_t>(next_house - t, HOUSE_MS) : 0;
        if (const uint64_t due = ref_service()) { // a referee clock runs: wake for its next tick
            const uint64_t us = now_us();
            wait = due > us ? std::min(wait, (int)((due - us + 999) / 1000)) : 0;
        }
        pollfd pf = {g_sock, POLLIN, 0};
        int pr = poll(&pf, 1, wait);
        if (pr < 0 && errno != EINTR) {
            log_line("poll failed: %s", strerror(errno));
            break;
        }
        for (int burst = 0; pr > 0 && burst < 1024 && !g_stop; burst++) {
            sockaddr_in fa;
            socklen_t fl = sizeof fa;
            ssize_t n = recvfrom(g_sock, buf, sizeof buf, MSG_DONTWAIT | MSG_TRUNC, (sockaddr*)&fa, &fl);
            if (n < 0) {
                if (errno == EINTR) continue;
                break; // EAGAIN: drained (other errors: try again next round)
            }
            g_st.rx++;
            if (fl != sizeof fa || fa.sin_family != AF_INET || fa.sin_port == 0 || n < (ssize_t)sizeof(Header) ||
                n > MAX_DATAGRAM) {
                g_st.malformed++;
                continue;
            }
            Endpoint from;
            from.ip = fa.sin_addr.s_addr;
            from.port = fa.sin_port;
            try {
                handle_packet(buf, (size_t)n, from, now_ms());
            } catch (...) { // e.g. bad_alloc: lose this packet, keep serving
                g_st.errors++;
            }
        }
        t = now_ms();
        if (t >= next_house) {
            try {
                housekeeping(t);
            } catch (...) {
                g_st.errors++;
            }
            next_house = t + HOUSE_MS;
        }
        if (t >= next_stats) {
            log_stats(t - last_stats, stat_pkts, stat_bytes);
            last_stats = t;
            stat_pkts = g_st.relay_pkts;
            stat_bytes = g_st.relay_bytes;
            next_stats = t + STATS_MS;
        }
    }
    log_stats(now_ms() - last_stats, stat_pkts, stat_bytes);
    log_line("shutting down");
    close(g_sock);
    return 0;
}
