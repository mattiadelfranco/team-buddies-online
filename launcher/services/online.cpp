// online.cpp - the listed rooms of the matchmaking server for the launcher's ONLINE page (online.h). The same
// exchange as the game's room list (game/online/netplay.cpp, list_ask): LIST with the game's build and disc, a COOKIE
// answer means the same LIST again with it, ROOMS is the answer (a newer server adds OTHERS: the players it can't
// meet). LIST_ALL goes with it until the server answers that with ROOMS_ALL, which says more; then it goes alone. A server that never answers is said so after 5 s.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
typedef int socklen_t;
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int SOCKET;
static const SOCKET INVALID_SOCKET = -1;
static void closesocket(SOCKET s) { close(s); }
#endif
#include "online.h"
#include "server/tbmatch_proto.h"
#include "shared/chat_text.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <random>
#include <thread>

namespace {
const uint32_t LIST_EVERY = 2000, LIST_QUIET = 5000; // ms, as the game's
struct Job {
    std::atomic<bool> stop{false};
    std::mutex m;
    OnlineList info;
    void (*on_change)() = nullptr;
};
std::shared_ptr<Job> s_job; // the window thread's; a stopped job's thread ends by itself

uint32_t now_ms() {
    using namespace std::chrono;
    return (uint32_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void set(Job& job, OnlineState st, const OnlineList* rooms = nullptr) {
    {
        std::lock_guard<std::mutex> lk(job.m);
        if (rooms) job.info = *rooms;
        job.info.state = st;
    }
    if (job.on_change && !job.stop) job.on_change();
}

bool take_code(const char* from, std::string& code) { // false: not a room code
    for (int j = 0; j < tbm::CODE_LEN; j++) {
        if (!from[j] || !strchr(tbm::CODE_ALPHABET, from[j])) return false;
        code += from[j];
    }
    return true;
}

void ask(Job& job, SOCKET sk, const sockaddr_in& to, uint64_t build, uint64_t disc) {
    std::random_device rd;
    tbm::List q;
    memset(&q, 0, sizeof q);
    q.h.magic = tbm::MAGIC;
    q.h.version = tbm::VERSION;
    q.h.type = tbm::T_LIST;
    q.ticket = ((uint64_t)rd() << 32 | rd()) | 1;
    q.build = build;
    q.disc = disc;
    tbm::ListAll qa;
    memset(&qa, 0, sizeof qa);
    qa.h = q.h;
    qa.h.type = tbm::T_LIST_ALL;
    qa.ticket = q.ticket;
    qa.build = build;
    qa.disc = disc;
    const uint32_t t0 = now_ms();
    uint32_t last = 0;
    bool sent = false, again = false, heard = false, heard_all = false;
    std::vector<tbm::NamedHost> hosts; // LIST_HOSTS: asked for after each ROOMS_ALL (an older server drops it)
    const auto name_hosts = [&](OnlineList& l) {
        for (OnlineRoom& r : l.rooms)
            for (const tbm::NamedHost& w : hosts)
                if (!r.code.compare(0, std::string::npos, w.code, tbm::CODE_LEN)) { r.host = w.name; r.reg = (w.flags & tbm::NAME_REGISTERED) != 0; r.device = tbm::device_of(w.flags); }
    };
    std::vector<tbm::SeatsOfRoom> seats; // LIST_SEATS, the same way
    const auto seat_rooms = [&](OnlineList& l) {
        for (OnlineRoom& r : l.rooms)
            for (const tbm::SeatsOfRoom& w : seats)
                if (!r.code.compare(0, std::string::npos, w.code, tbm::CODE_LEN)) r.seats = w.seats;
    };
    std::vector<tbm::FarRoom> distances; // LIST_FAR, the same way
    const auto place_rooms = [&](OnlineList& l) {
        for (OnlineRoom& r : l.rooms)
            for (const tbm::FarRoom& w : distances)
                if (!r.code.compare(0, std::string::npos, w.code, tbm::CODE_LEN)) { r.how_far = w.how_far; r.country.assign(w.country, strnlen(w.country, sizeof w.country)); }
    };
    unsigned char buf[512];
    while (!job.stop) {
        const uint32_t now = now_ms();
        if (!sent || again || now - last >= LIST_EVERY) {
            qa.cookie = q.cookie;
            sendto(sk, (const char*)&qa, sizeof qa, 0, (const sockaddr*)&to, sizeof to);
            if (!heard_all) sendto(sk, (const char*)&q, sizeof q, 0, (const sockaddr*)&to, sizeof to);
            last = now;
            sent = true;
            again = false;
        }
        if (!heard && now - t0 >= LIST_QUIET) {
            bool asking;
            {
                std::lock_guard<std::mutex> lk(job.m);
                asking = job.info.state == ONL_ASKING;
            }
            if (asking) set(job, ONL_NO_ANSWER);
        }
        fd_set rf;
        FD_ZERO(&rf);
        FD_SET(sk, &rf);
        timeval tv = {0, 100000};
        if (select((int)sk + 1, &rf, nullptr, nullptr, &tv) <= 0) continue;
        sockaddr_in from = {};
        socklen_t fl = sizeof from;
        const int n = (int)recvfrom(sk, (char*)buf, sizeof buf, 0, (sockaddr*)&from, &fl);
        if (n < (int)(sizeof(tbm::Header) + 8) || from.sin_addr.s_addr != to.sin_addr.s_addr || from.sin_port != to.sin_port)
            continue;
        tbm::Header h;
        uint64_t ticket;
        memcpy(&h, buf, sizeof h);
        memcpy(&ticket, buf + sizeof h, 8);
        if (h.magic != tbm::MAGIC || h.version != tbm::VERSION || ticket != q.ticket) continue;
        if (h.type == tbm::T_COOKIE && n == (int)sizeof(tbm::Cookie)) {
            tbm::Cookie c;
            memcpy(&c, buf, sizeof c);
            again = q.cookie != c.cookie; // LIST and LIST_ALL both got one
            q.cookie = c.cookie;
        } else if (h.type == tbm::T_ROOMS_ALL && n == (int)sizeof(tbm::RoomsAll)) {
            tbm::RoomsAll r;
            memcpy(&r, buf, sizeof r);
            q.cookie = r.cookie;
            heard = heard_all = true;
            OnlineList l;
            l.total = r.total;
            l.others = r.others;
            for (int k = 0; k < r.count && k < tbm::LIST_ROOMS; k++) {
                OnlineRoom room;
                if (!take_code(r.r[k].code, room.code)) continue;
                room.players = r.r[k].players;
                room.told = true;
                room.same = r.r[k].same;
                room.can_join = room.same == (tbm::SAME_BUILD | tbm::SAME_DISC);
                room.about = tbm::about_clean(r.r[k].about);
                l.rooms.push_back(room);
            }
            name_hosts(l);
            seat_rooms(l);
            place_rooms(l);
            set(job, ONL_OK, &l);
            qa.cookie = q.cookie;
            for (const uint8_t more : {tbm::T_LIST_HOSTS, tbm::T_LIST_SEATS, tbm::T_LIST_FAR}) {
                qa.h.type = more;
                sendto(sk, (const char*)&qa, sizeof qa, 0, (const sockaddr*)&to, sizeof to);
            }
            qa.h.type = tbm::T_LIST_ALL;
        } else if (h.type == tbm::T_HOSTS && n == (int)sizeof(tbm::Hosts)) {
            tbm::Hosts w;
            memcpy(&w, buf, sizeof w);
            hosts.assign(w.r, w.r + (std::min)((int)w.count, tbm::LIST_ROOMS));
            for (tbm::NamedHost& x : hosts) tbm::name_clean(x.name);
            OnlineList l;
            { std::lock_guard<std::mutex> lk(job.m); l = job.info; }
            name_hosts(l);
            set(job, ONL_OK, &l);
        } else if (h.type == tbm::T_ROOMS_SEATS && n == (int)sizeof(tbm::RoomsSeats)) {
            tbm::RoomsSeats w;
            memcpy(&w, buf, sizeof w);
            seats.assign(w.r, w.r + (std::min)((int)w.count, tbm::LIST_ROOMS));
            OnlineList l;
            { std::lock_guard<std::mutex> lk(job.m); l = job.info; }
            seat_rooms(l);
            set(job, ONL_OK, &l);
        } else if (h.type == tbm::T_ROOMS_FAR && n == (int)sizeof(tbm::RoomsFar)) {
            tbm::RoomsFar w;
            memcpy(&w, buf, sizeof w);
            distances.assign(w.r, w.r + (std::min)((int)w.count, tbm::LIST_ROOMS));
            OnlineList l;
            { std::lock_guard<std::mutex> lk(job.m); l = job.info; }
            place_rooms(l);
            set(job, ONL_OK, &l);
        } else if (h.type == tbm::T_ROOMS && n == (int)sizeof(tbm::Rooms) && !heard_all) {
            tbm::Rooms r;
            memcpy(&r, buf, sizeof r);
            q.cookie = r.cookie;
            heard = true;
            OnlineList l;
            {
                std::lock_guard<std::mutex> lk(job.m); // OTHERS follows: keep the last one meanwhile (no flicker)
                l.other_build = job.info.other_build;
                l.other_disc = job.info.other_disc;
                l.other_both = job.info.other_both;
            }
            l.total = r.total;
            for (int k = 0; k < r.count && k < tbm::LIST_ROOMS; k++) {
                OnlineRoom room;
                if (!take_code(r.r[k].code, room.code)) continue;
                room.players = r.r[k].players;
                l.rooms.push_back(room);
            }
            set(job, ONL_OK, &l);
        } else if (h.type == tbm::T_OTHERS && n == (int)sizeof(tbm::Others) && heard && !heard_all) {
            tbm::Others o;
            memcpy(&o, buf, sizeof o);
            bool changed;
            {
                std::lock_guard<std::mutex> lk(job.m);
                changed = job.info.other_build != o.build || job.info.other_disc != o.disc ||
                          job.info.other_both != o.both;
                job.info.other_build = o.build;
                job.info.other_disc = o.disc;
                job.info.other_both = o.both;
            }
            if (changed && job.on_change && !job.stop) job.on_change();
        }
    }
}

void run(std::shared_ptr<Job> job, std::string server, uint64_t build, uint64_t disc) {
    std::string name = server;
    int port = tbm::DEFAULT_PORT;
    const size_t c = server.rfind(':');
    if (c != std::string::npos) { name = server.substr(0, c); port = atoi(server.c_str() + c + 1); }
#ifdef _WIN32
    WSADATA wd;
    const bool wsa = WSAStartup(MAKEWORD(2, 2), &wd) == 0;
#else
    const bool wsa = true;
#endif
    addrinfo hints = {}, *res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    sockaddr_in to = {};
    SOCKET sk = INVALID_SOCKET;
    if (wsa && !name.empty() && port > 0 && port <= 65535 &&
        getaddrinfo(name.c_str(), std::to_string(port).c_str(), &hints, &res) == 0 && res) {
        memcpy(&to, res->ai_addr, sizeof to);
        freeaddrinfo(res);
        sk = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    }
    if (sk == INVALID_SOCKET) set(*job, ONL_NO_SERVER);
    else {
        ask(*job, sk, to, build, disc);
        closesocket(sk);
    }
#ifdef _WIN32
    if (wsa) WSACleanup();
#endif
}
} // namespace

void online_list_start(const std::string& server, uint64_t build, uint64_t disc, void (*on_change)()) {
    online_list_stop();
    s_job = std::make_shared<Job>();
    s_job->on_change = on_change;
    if (server.empty()) { s_job->info.state = ONL_NO_SERVER; return; }
    s_job->info.state = ONL_ASKING;
    std::thread(run, s_job, server, build, disc).detach();
}

void online_list_stop() {
    if (!s_job) return;
    s_job->stop = true;
    s_job.reset();
}

void online_list_feed(const OnlineList& l) {
    online_list_stop();
    s_job = std::make_shared<Job>();
    s_job->info = l;
}

OnlineList online_list() {
    if (!s_job) return OnlineList{};
    std::lock_guard<std::mutex> lk(s_job->m);
    return s_job->info;
}

// ---------------------------------------------------------------- the background game's waiting room
namespace {
SOCKET s_link = INVALID_SOCKET;
BattleCatalog s_cat;
std::string s_bye;
bool s_chat_new = false; // a chat line came since room_chat_new() last asked
std::vector<RoomChat> s_chat; // the room's chat so far (the last CHAT_KEPT lines)
const size_t CHAT_KEPT = 50;
void take_chat(const char* s) { // "PLAYER KIND HEX"
    RoomChat c;
    char hex[2 * chat_text::BYTES + 1] = {};
    static_assert(sizeof hex == 321, "the length that sscanf is given below");
    if (sscanf(s, "%d %d %320s", &c.player, &c.kind, hex) != 3 || c.player < 0 || c.player > 5) return;
    std::string text;
    for (size_t i = 0; hex[i] && hex[i + 1]; i += 2) {
        const char two[3] = {hex[i], hex[i + 1], 0};
        text += (char)strtol(two, nullptr, 16);
    }
    c.text = chat_text::clean(text.c_str(), text.size());
    if (c.text.empty()) return;
    s_chat.push_back(c);
    if (s_chat.size() > CHAT_KEPT) s_chat.erase(s_chat.begin());
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t p = 0;
    for (;;) {
        const size_t q = s.find(sep, p);
        out.push_back(s.substr(p, q == std::string::npos ? std::string::npos : q - p));
        if (q == std::string::npos) return out;
        p = q + 1;
    }
}

std::string word(std::string w) { // the game's word: '_' was a space
    for (char& ch : w) if (ch == '_') ch = ' ';
    return w;
}

void take_maps(const std::string& body) {
    s_cat.maps.clear();
    for (const std::string& e : split(body, ';')) {
        const size_t c = e.find(':');
        if (c == std::string::npos) continue;
        const int k = atoi(e.c_str());
        if (k < 0 || k >= 64) continue;
        if ((int)s_cat.maps.size() <= k) s_cat.maps.resize(k + 1);
        for (const std::string& r : split(e.substr(c + 1), ',')) {
            const size_t sl = r.find('/');
            if (sl != std::string::npos) s_cat.maps[k].push_back({atoi(r.c_str()), atoi(r.c_str() + sl + 1)});
        }
    }
}

void take_packs(const std::string& body) {
    s_cat.custom.clear();
    for (const std::string& e : split(body, '|')) {
        const size_t eq = e.find('=');
        if (eq == std::string::npos) continue;
        const std::string v = e.substr(eq + 1);
        const size_t sl = v.rfind('/');
        s_cat.custom.push_back({atoi(e.c_str()), word(v.substr(0, sl)), sl == std::string::npos ? "" : v.substr(sl + 1)});
    }
}

void take_buddies(const std::string& body) { // "MAP:MOST;MAP:MOST;"
    s_cat.buddies.clear();
    for (const std::string& e : split(body, ';'))
        if (const size_t c = e.find(':'); c != std::string::npos) s_cat.buddies.push_back({atoi(e.c_str()), atoi(e.c_str() + c + 1)});
}

std::vector<int> numbers(const std::string& s, char sep) {
    std::vector<int> out;
    for (const std::string& n : split(s, sep)) out.push_back(atoi(n.c_str()));
    return out;
}

void take_toys(const std::string& body) { // "a,b,..|a,b,..;MAP:CHOICE;MAP:a,b,.."
    const std::vector<std::string> parts = split(body, ';');
    s_cat.toy_sets.clear();
    s_cat.map_toys.clear();
    for (const std::string& set : split(parts[0], '|')) s_cat.toy_sets.push_back(numbers(set, ','));
    for (size_t i = 1; i < parts.size(); i++) {
        const size_t c = parts[i].find(':');
        const int map = atoi(parts[i].c_str());
        if (c == std::string::npos || map < 0 || map >= 64) continue;
        if ((int)s_cat.map_toys.size() <= map) s_cat.map_toys.resize(map + 1);
        const std::vector<int> v = numbers(parts[i].substr(c + 1), ',');
        if (v.size() == 1) s_cat.map_toys[map].set = v[0];
        else s_cat.map_toys[map].own = v;
    }
}

std::string from_hex(const std::string& hex) {
    std::string out;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) out += (char)strtol(hex.substr(i, 2).c_str(), nullptr, 16);
    return out;
}
void take_armed(const std::string& body) { // "MAP,MAP"
    s_cat.armed.clear();
    if (!body.empty()) s_cat.armed = numbers(body, ',');
}
void take_set(const std::string& body) { // "NAME;a,b,..;TOY=NAME,TOY=NAME", the names in hex; empty: there is none
    const std::vector<std::string> parts = split(body, ';');
    s_cat.set_name.clear();
    s_cat.set_toys.clear();
    s_cat.set_names.clear();
    if (parts.size() < 2) return;
    const std::vector<int> toys = numbers(parts[1], ',');
    if (toys.size() != 12 && toys.size() != 24) return;
    s_cat.set_name = from_hex(parts[0]);
    if (parts.size() > 2)
        for (const std::string& toy : split(parts[2], ','))
            if (const size_t eq = toy.find('='); eq != std::string::npos) s_cat.set_names[kSetToy + atoi(toy.c_str())] = from_hex(toy.substr(eq + 1));
    for (const int toy : toys) s_cat.set_toys.push_back(s_cat.set_names.count(kSetToy + toy) ? kSetToy + toy : toy);
}

void take_names(const std::string& body) { // each toy's class, a digit, and its name in capitals: "Uzi 9mm" here
    s_cat.toy_names.clear();
    for (const std::string& e : split(body, '|')) {
        BattleCatalog::Toy t{e.empty() ? 0 : e[0] - '0', e.empty() ? "" : e.substr(1)};
        while (!t.name.empty() && t.name.back() == ' ') t.name.pop_back();
        for (size_t i = 1; i < t.name.size(); i++)
            if (t.name[i - 1] != ' ' && t.name[i] >= 'A' && t.name[i] <= 'Z') t.name[i] = (char)(t.name[i] - 'A' + 'a');
        s_cat.toy_names.push_back(t);
    }
}

void take_facts(const std::string& body) { // "signs,level,level,level,count,better|..."
    s_cat.toy_facts.clear();
    for (const std::string& e : split(body, '|')) {
        const std::vector<int> n = numbers(e, ',');
        BattleCatalog::Facts facts;
        if (n.size() == 6) {
            facts.signs = n[0];
            for (int i = 0; i < 3; i++) facts.level[i] = std::clamp(n[(size_t)i + 1], 0, 5);
            facts.count = n[4];
            facts.better = n[5];
        }
        s_cat.toy_facts.push_back(facts);
    }
}

void take_text(const std::string& body) {
    for (const std::string& part : split(body, ' ')) {
        const size_t eq = part.find('=');
        if (eq == std::string::npos) continue;
        std::vector<std::string> words;
        for (const std::string& w : split(part.substr(eq + 1), '|')) words.push_back(word(w));
        if (part.compare(0, eq, "limits") == 0) s_cat.limits = words;
        else if (part.compare(0, eq, "toys") == 0) s_cat.toys = words;
        else if (part.compare(0, eq, "seconds") == 0) s_cat.seconds = numbers(part.substr(eq + 1), '|');
        else if (part.compare(0, eq, "points") == 0) s_cat.points = numbers(part.substr(eq + 1), '|');
    }
    s_cat.have = !s_cat.maps.empty() && s_cat.limits.size() == 5 && s_cat.toys.size() == 25;
}
sockaddr_in s_game = {}; // where the game's lines come from (its own socket)
bool s_game_known = false;
#ifdef _WIN32
bool s_link_wsa = false;
#endif

void parse_list(const std::string& v, int* out, int most = 6) {
    size_t p = 0;
    for (int k = 0; k < most && p <= v.size(); k++) {
        out[k] = atoi(v.c_str() + p);
        const size_t c = v.find(',', p);
        if (c == std::string::npos) break;
        p = c + 1;
    }
}
} // namespace

const BattleCatalog& room_battles() { return s_cat; }
void room_battles_reset() { s_cat = BattleCatalog(); }
void room_battles_feed(const char* line) {
    if (strncmp(line, "TBMAPS 1 ", 9) == 0) take_maps(line + 9);
    else if (strncmp(line, "TBTEXT 1 ", 9) == 0) take_text(line + 9);
    else if (strncmp(line, "TBPACKS 1 ", 10) == 0) take_packs(line + 10);
    else if (strncmp(line, "TBBUDDIES 1 ", 12) == 0) take_buddies(line + 12);
    else if (strncmp(line, "TBTOYS 1 ", 9) == 0) take_toys(line + 9);
    else if (strncmp(line, "TBNAMES 1 ", 10) == 0) take_names(line + 10);
    else if (strncmp(line, "TBFACTS 1 ", 10) == 0) take_facts(line + 10);
    else if (strncmp(line, "TBARMED 1 ", 10) == 0) take_armed(line + 10);
    else if (strncmp(line, "TBSET 1 ", 8) == 0) take_set(line + 8);
}
std::string room_bye() { return s_bye; }
const std::vector<RoomChat>& room_chat() { return s_chat; }
void room_chat_feed(int player, int kind, const char* text) {
    if (player < 0) s_chat.clear();
    else s_chat.push_back({player, kind, text});
}
bool room_chat_new() { const bool n = s_chat_new; s_chat_new = false; return n; }

int room_link_open() {
    room_link_close();
    room_battles_reset();
    s_bye.clear();
    s_chat.clear();
#ifdef _WIN32
    WSADATA wd;
    if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) return 0;
    s_link_wsa = true;
#endif
    s_link = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_link == INVALID_SOCKET) return 0;
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t al = sizeof a;
    if (bind(s_link, (const sockaddr*)&a, sizeof a) != 0 || getsockname(s_link, (sockaddr*)&a, &al) != 0) {
        room_link_close();
        return 0;
    }
#ifdef _WIN32
    u_long nb = 1;
    ioctlsocket(s_link, FIONBIO, &nb);
#else
    fcntl(s_link, F_SETFL, fcntl(s_link, F_GETFL, 0) | O_NONBLOCK);
#endif
    s_game_known = false;
    return ntohs(a.sin_port);
}

std::vector<std::string> room_link_args(int port) {
#ifdef _WIN32
    const long number = (long)GetCurrentProcessId();
#else
    const long number = (long)getpid();
#endif
    return {"--background", "--control", std::to_string(port), "--launcher", std::to_string(number)};
}

bool room_link_poll(RoomView& v) {
    if (s_link == INVALID_SOCKET) return false;
    char buf[8192];
    std::string line;
    for (;;) {
        sockaddr_in from = {};
        socklen_t fl = sizeof from;
        const int n = (int)recvfrom(s_link, buf, sizeof buf - 1, 0, (sockaddr*)&from, &fl);
        if (n <= 0) break;
        if (from.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) continue;
        buf[n] = 0;
        if (strncmp(buf, "TBMAPS 1 ", 9) == 0) { take_maps(buf + 9); continue; }
        if (strncmp(buf, "TBTEXT 1 ", 9) == 0) { take_text(buf + 9); continue; }
        if (strncmp(buf, "TBPACKS 1 ", 10) == 0) { take_packs(buf + 10); continue; }
        if (strncmp(buf, "TBBUDDIES 1 ", 12) == 0) { take_buddies(buf + 12); continue; }
        if (strncmp(buf, "TBTOYS 1 ", 9) == 0) { take_toys(buf + 9); continue; }
        if (strncmp(buf, "TBNAMES 1 ", 10) == 0) { take_names(buf + 10); continue; }
        if (strncmp(buf, "TBFACTS 1 ", 10) == 0) { take_facts(buf + 10); continue; }
        if (strncmp(buf, "TBARMED 1 ", 10) == 0) { take_armed(buf + 10); continue; }
        if (strncmp(buf, "TBSET 1 ", 8) == 0) { take_set(buf + 8); continue; }
        if (strncmp(buf, "TBBYE 1 ", 8) == 0) { s_bye = buf + 8; continue; }
        if (strncmp(buf, "TBCHAT 1 ", 9) == 0) { take_chat(buf + 9); s_chat_new = true; continue; }
        if (strncmp(buf, "TBROOM 1 ", 9) != 0) continue;
        line = buf;
        s_game = from;
        s_game_known = true;
    }
    if (line.empty()) return false;
    RoomView r;
    r.heard = true;
    const size_t e = line.find(" error=");
    if (e != std::string::npos) r.error = line.substr(e + 7);
    const std::string head = line.substr(9, e == std::string::npos ? std::string::npos : e - 9);
    size_t p = 0;
    while (p < head.size()) {
        size_t sp = head.find(' ', p);
        if (sp == std::string::npos) sp = head.size();
        const std::string kv = head.substr(p, sp - p);
        p = sp + 1;
        const size_t eq = kv.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = kv.substr(0, eq), val = kv.substr(eq + 1);
        const int i = atoi(val.c_str());
        if (k == "stage") r.stage = i;
        else if (k == "host") r.host = i != 0;
        else if (k == "quick") r.quick = i != 0;
        else if (k == "code") r.code = val == "-" ? "" : val;
        else if (k == "count") r.count = i;
        else if (k == "me") r.me = i;
        else if (k == "slots") r.slots = i;
        else if (k == "percent") r.percent = i;
        else if (k == "start") r.can_start = i != 0;
        else if (k == "playing") r.playing = i != 0;
        else if (k == "solo") r.solo = i != 0;
        else if (k == "pads") r.pads = i;
        else if (k == "battle") r.battle = i != 0;
        else if (k == "between") r.between = i != 0;
        else if (k == "players") r.players = i;
        else if (k == "bases") r.bases = i;
        else if (k == "rules") parse_list(val, r.rules, 4);
        else if (k == "level") r.level = from_hex(val);
        else if (k == "pick") {
            const std::vector<std::string> p = split(val, ',');
            for (size_t j = 0; j < p.size() && j < std::size(r.pick); j++) r.pick[j] = atoi(p[j].c_str());
        }
        else if (k == "stars") tbmap::stars_from_text(val, r.stars);
        else if (k == "slot") parse_list(val, r.slot);
        else if (k == "ping") parse_list(val, r.ping);
        else if (k == "advice") parse_list(val, r.advice, 3);
        else if (k == "kick") {
            const std::vector<std::string> ids = split(val, ',');
            for (size_t j = 0; j < ids.size() && j < std::size(r.kick); j++) r.kick[j] = (uint32_t)strtoul(ids[j].c_str(), nullptr, 10);
        }
        else if (k == "devices") parse_list(val, r.device);
        else if (k == "regs") { // an older game does not say: guests
            int reg[6] = {};
            parse_list(val, reg);
            for (int j = 0; j < 6; j++) r.reg[j] = reg[j] == 1;
        }
        else if (k == "names") { // hex of each nickname, comma-separated (a nickname may hold spaces)
            size_t a = 0;
            for (int j = 0; j < 6 && a <= val.size(); j++) {
                size_t b = val.find(',', a);
                if (b == std::string::npos) b = val.size();
                std::string n;
                for (size_t c = a; c + 1 < b && n.size() < 15; c += 2) {
                    const int ch = (int)strtol(val.substr(c, 2).c_str(), nullptr, 16);
                    if (ch >= ' ' && ch <= '~') n += (char)ch;
                }
                r.name[j] = n;
                a = b + 1;
            }
        }
    }
    v = r;
    return true;
}

void room_link_send(const char* cmd) {
    if (s_link == INVALID_SOCKET || !s_game_known) return;
    sendto(s_link, cmd, (int)strlen(cmd), 0, (const sockaddr*)&s_game, sizeof s_game);
}

void room_link_close() {
    if (s_link != INVALID_SOCKET) closesocket(s_link);
    s_link = INVALID_SOCKET;
    s_game_known = false;
#ifdef _WIN32
    if (s_link_wsa) WSACleanup();
    s_link_wsa = false;
#endif
}
