// launcher_link.cpp - the launcher's ONLINE page and a game it started in the background (launcher/online.cpp).
// --background: the game boots without showing its window and without sound, runs the waiting room as usual
// (netplay.cpp) and shows its window when the session's match begins (its first lockstep frame).
// --control PORT: every 250 ms (and at once when it changes) the waiting room's state goes as one line of text to
// 127.0.0.1:PORT, the launcher's socket; the launcher answers with commands: "start" (the host's START), "leave"
// (the waiting room or the session), "emote N", "chat TEXT", "pass HEX" (netplay_pass: a registered player's). Only datagrams from 127.0.0.1:PORT are read.
// State line: "TBROOM 1 stage=N host=0|1 quick=0|1 code=ABCDE count=N me=N slots=N percent=N start=0|1
// playing=0|1 slot=a,b,c,d,e,f ping=a,b,c,d,e,f names=a,b,c,d,e,f regs=a,b,c,d,e,f error=text" (error last: the rest of the line;
// names: each player's nickname in hex, empty when it chose none; regs: 1 a registered player).
// The battles, once the menus have them (every 2 s): "TBMAPS 1 map:type/most,type/most;map:..." (BATTLE SELECT's maps:
// each record's battle type as the records hold it and the most players) and "TBTEXT 1 limits=a|b|.. toys=a|b|.."
// (the rows' words in the game's text, its language; seconds=: what the limits stand for, points=: the score that POINTS
// stands for in each battle type), and what the toys are ("TBTOYS", "TBNAMES": cdrom.cpp cd_toys_lines). The host's launcher answers with "battle TYPE MAP LIMIT TOYS"
// (netplay_set_battle: it comes with START) or "battle off", and "rules RADAR STATS REFEREE" (netplay_set_rules: the
// host's rules for the match, MatchRules; REFEREE 1: the match server as input referee). When a session ends: "TBBYE 1 why".
// The host's or the solo player's own set, what the crates build and the weapons that needs: "weapons STAMP FILES"
// (weapon_set_change; another stamp: read again), before its battle goes out with TOYS_SET. What the set of the room
// is goes back as "TBSET 1 " and weapon_set_words: a guest's launcher has it from there alone.
// Chat: the launcher sends "chat TEXT" (netplay_chat); what anyone says comes as "TBCHAT 1 PLAYER KIND HEX"
// (netplay_chat_take: kind 0 typed, 1 quick chat). With a battle from the launcher the window waits for the
// battle itself (the GAME overlay), not just the first frame of the match.
// Between battles (a battle was played and the menus are back at BATTLE SELECT) the window hides again and the state
// line says between=1; the host's launcher sends its next battle ("battle ...") and "next": the host's game puts it
// in its own input of one frame (launcher_link_input, read by the flow in online_menu.cpp), so every game takes it
// on the same frame, and the window shows when that battle has loaded. The state line also says battle=1 in a battle.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "psx.h"
#include "region.h"
#include "platform_common.h"
#include "settings.h"
#include "tbmap.h"
#include "weapon_set.h"

#ifdef _WIN32
typedef SOCKET LinkSock;
static const LinkSock NO_SOCK = INVALID_SOCKET;
static void sock_close(LinkSock s) { closesocket(s); }
#else
typedef int LinkSock;
static const LinkSock NO_SOCK = -1;
static void sock_close(LinkSock s) { close(s); }
#endif

namespace {
// --solo: the launcher's Offline Battle, a battle on this PC (online_menu.cpp: g_quick). Its state line is a room of one
// that can start, with the controllers plugged in (pads=N); "humans N" sets its players (1-4, as many as the
// keyboard and the controllers can seat), "cpus N" the computer teams (-1: as many as the map holds), "start" the
// battle (the window shows once it has loaded); when the battle is over the game ends, and the launcher's room starts another one.
bool s_solo = false;
int s_solo_players = 1;
int s_solo_cpus = -1;          // -1: as many as the map holds
int s_solo_state = 0;          // 0 waiting, 1 asked to start, 2 the battle is on
bool s_background = false;   // the window is not shown yet (or hidden again between battles)
bool s_seen_battle = false;  // this session has played a battle (the GAME overlay was loaded)
bool s_between = false;      // back at BATTLE SELECT after a battle, the window hidden
bool s_next = false;         // the host's launcher said "next": its battle goes out with the next frame
LinkSock s_sock = NO_SOCK;
sockaddr_in s_to = {};
std::string s_last;          // the state line sent last
long long s_sent_ms = 0;
long long s_maps_ms = 0;     // the battles were sent then

const u32 MAP_FILE = ra(0x800CDBB4u); // -> BATTLE SELECT's maps (six.cpp six_menu_maps): +4 per map a u16 count and
                                      // a u16 first record; records of 4 bytes (most players, battle type, u16 level)
const u32 STRINGS = ra(0x80046B14u);  // -> the game's text, by byte offset (online_menu.cpp)
const u32 TXT_LIMITS = 640, TXT_TOYS = 660; // the limits (5) and the toys (25), 4 bytes apart
const u32 POINTS = ra(0x800CF6D0u);   // BATTLE SELECT's scores to reach: three u16 a battle type, POINTS being the first
// what BATTLE SELECT's START sets for the time limits (MNU 800CBAB0: 7500, 15000 and 22500 ticks, 25 a second); 0: none
const int LIMIT_SECONDS[5] = {0, 300, 600, 900, 0};
const int MAPS_MOST = 48;             // the game's 46 and the port's two extra maps (cdrom.cpp)

std::string game_word(u32 off) {
    const u32 t = mem_read32(STRINGS);
    if ((t & RAM_MASK) == 0 || (t & RAM_MASK) >= RAM_BYTES - 0x1000) return "";
    const u32 a = mem_read32(t + off) & RAM_MASK;
    std::string s;
    for (u32 i = 0; a && i < 24; i++) {
        const u8 ch = g_ram[(a + i) & RAM_MASK];
        if (!ch) break;
        if (ch == ' ' || ch == '\n') s += '_';                     // a space, or the line break of a two-line word
        else if (ch >= 32 && ch < 127 && ch != '|') s += (char)ch; // the rest (control bytes, accents) left out
    }
    return s;
}

// BATTLE SELECT's maps and the rows' words, if the menus have them in memory
std::string maps_lines() {
    const u32 a = mem_read32(MAP_FILE) & RAM_MASK;
    if (!a || a >= RAM_BYTES - 0x1000) return "";
    const u32 t = 0x80000000u | a;
    std::string m = "TBMAPS 1 ";
    for (int k = 0; k < MAPS_MOST; k++) {
        const u32 n = mem_read16(t + 4 + 4 * k), first = mem_read16(t + 6 + 4 * k);
        if (n == 0 || n > 8 || (a + (first + n) * 4) >= RAM_BYTES - 0x1000) continue;
        std::string recs;
        for (u32 r = 0; r < n; r++) {
            const u32 at = t + (first + r) * 4;
            recs += (recs.empty() ? "" : ",") + std::to_string(mem_read8(at + 1)) + "/" + std::to_string(mem_read8(at));
        }
        m += std::to_string(k) + ":" + recs + ";";
    }
    // the custom levels (cdrom.cpp): their base map's records of the types they offer, and their names
    std::string names = "TBPACKS 1 ", buddies = "TBBUDDIES 1 ", armed = "TBARMED 1 ";   // the last: those with weapons of their own; the second: map:most, those that say how many a team can have
    for (u32 f = cd_session_pack_file();; f++) {
        u32 base, modes;
        std::string name;
        if (!cd_pack_info(f, base, modes, name) || f >= 64) break;
        const u32 at_map = extra_rec(f);   // its own battles (format 2), or its base map's
        (void)base;
        const u32 n = mem_read16(t + 4 + 4 * at_map), first = mem_read16(t + 6 + 4 * at_map);
        if (n == 0 || n > 8 || (a + (first + n) * 4) >= RAM_BYTES - 0x1000) continue;
        std::string recs;
        for (u32 r = 0; r < n; r++) {
            const u32 at = t + (first + r) * 4, type = mem_read8(at + 1);
            if (modes && !(modes & tbmap::mode_of_record(type))) continue;
            recs += (recs.empty() ? "" : ",") + std::to_string(type) + "/" + std::to_string(mem_read8(at));
        }
        if (recs.empty()) continue;
        m += std::to_string(f) + ":" + recs + ";";
        std::string w;
        for (char ch : name) w += ch == ' ' || ch == '|' || ch == '/' || ch == '\n' ? '_' : ch;
        names += std::to_string(f) + "=" + w + "/" + cd_pack_id(f) + "|";   // the id: the map picker's picture
        if (cd_pack_weapons(cd_pack_hash(f))) armed += (armed.back() == ' ' ? "" : ",") + std::to_string(f);
        if (const int most = cd_pack_team_max(f)) buddies += std::to_string(f) + ":" + std::to_string(most) + ";";
    }
    std::string w = "TBTEXT 1 limits=";
    for (int i = 0; i < 5; i++) w += (i ? "|" : "") + game_word(TXT_LIMITS + 4 * i);
    w += " toys=";
    for (int i = 0; i < 25; i++) w += (i ? "|" : "") + game_word(TXT_TOYS + 4 * i);
    w += " seconds=";
    for (int i = 0; i < 5; i++) w += (i ? "|" : "") + std::to_string(LIMIT_SECONDS[i]);
    w += " points=";
    for (int i = 0; i < 4; i++) w += (i ? "|" : "") + std::to_string(mem_read16(POINTS + 6 * i));
    return m + "\n" + w + "\n" + names + "\n" + buddies + "\n" + armed + "\n" + cd_toys_lines();
}

} // namespace

// netplay.cpp, at the host's START: does the battle from the launcher fit the room's players as they are now (someone
// may have come in after the launcher last sent it) and its computer teams (players: all of them)? The rule of the
// launcher's map list (app.cpp map_fits): a record of the battle type for at least that many (exactly that many for the
// Bomb Ball maps). A record's most players are the map's bases. No maps in memory: nothing to check against, it goes as
// picked.
bool launcher_battle_fits(const BattleSetup& b, int players) {
    if (!b.on || b.type >= tbmap::BATTLE_TYPE_COUNT) return true;
    const u32 a = mem_read32(MAP_FILE) & RAM_MASK;
    if (!a || a >= RAM_BYTES - 0x1000) return true;
    const u32 t = 0x80000000u | a, file = extra_rec(b.map), n = mem_read16(t + 4 + 4 * file), first = mem_read16(t + 6 + 4 * file);
    if (n == 0 || n > 8 || (a + (first + n) * 4) >= RAM_BYTES - 0x1000) return true; // not the table (yet): as picked
    const int type = (int)tbmap::BATTLE_TYPES[b.type].record;
    const bool exact = b.map == 34 || b.map == 42 || b.map == 43 || b.map == 44;
    for (u32 r = 0; r < n; r++) {
        const u32 at = t + (first + r) * 4;
        const int most = mem_read8(at), rt = (int)extra_type(b.map, mem_read8(at + 1));
        if (rt == type && (exact ? most == players : most >= players)) return true;
    }
    return false;
}

namespace {
long long now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// Offline Battle: the battle picked so far has custom weapons, the set of the settings or the level's own
bool solo_custom() {
    const BattleSetup b = netplay_battle_pick();
    return weapon_set_on() || (b.on && cd_pack_weapons(cd_pack_hash(b.map)));
}

// the HD graphics can come on as the game runs: with the software renderer too, unless the hardware one did not start
bool can_hd() { return g_settings.renderer == 1 || !g_settings.no_hardware; }

std::string state_line() {
    if (s_solo) {
        char line[260];
        const bool custom = solo_custom();
        snprintf(line, sizeof line, "TBROOM 1 stage=%d host=1 quick=0 code=- count=1 me=0 slots=4 percent=0 start=%d playing=%d "
                 "slot=3,0,0,0,0,0 ping=-1,-1,-1,-1,-1,-1 solo=1 pads=%d custom=%d nohd=%d,0,0,0,0,0 hd=%d canhd=%d error=", s_solo_state ? 5 : 4,
                 s_solo_state ? 0 : 1, s_solo_state == 2 ? 1 : 0, gamepad_count(), custom, custom && !settings_hd(g_settings),
                 settings_hd(g_settings), can_hd());
        return line;
    }
    const LobbyInfo L = netplay_lobby();
    const bool playing = netplay_active() && !s_background;
    char head[256];
    const bool in_battle = playing && rec_loaded_overlays().find("GAME") != std::string::npos;
    snprintf(head, sizeof head, "TBROOM 1 stage=%d host=%d quick=%d code=%s count=%d me=%d slots=%d percent=%d start=%d playing=%d"
             " battle=%d between=%d players=%d",
             (int)L.stage, L.host ? 1 : 0, L.quick ? 1 : 0, L.code.empty() ? "-" : L.code.c_str(), L.count,
             netplay_active() ? netplay_local_slot() : L.me, L.slots,
             L.percent, L.can_start ? 1 : 0, playing ? 1 : 0, in_battle ? 1 : 0, s_between ? 1 : 0,
             netplay_active() ? netplay_pings().players : L.count);
    std::string s = head;
    // the battle so far: this machine's choice when it hosts, else what the host's Lobby said
    const BattleSetup b = L.host || (netplay_active() && netplay_local_slot() == 0) ? netplay_battle_pick() : netplay_room_battle();
    char pick[112];
    snprintf(pick, sizeof pick, " pick=%d,%d,%d,%d,%d,%d,%d,%d,%d", b.on, b.type, b.map, b.limit, b.toys, b.cpus, b.buddies, b.stars, b.more);
    s += pick;
    s += " slot=";
    for (int k = 0; k < 6; k++) s += std::to_string(L.slot[k]) + (k < 5 ? "," : "");
    s += " ping=";
    for (int k = 0; k < 6; k++) s += std::to_string(L.ping[k]) + (k < 5 ? "," : "");
    s += " names=";
    for (int k = 0; k < 6; k++) {
        for (unsigned char ch : L.name[k]) {
            char hx[3];
            snprintf(hx, sizeof hx, "%02x", ch);
            s += hx;
        }
        if (k < 5) s += ",";
    }
    // custom weapons are played with the HD graphics alone: who has them off, and this machine (canhd: it can turn them on, "hd")
    s += std::string(" custom=") + (L.custom ? "1" : "0") + " nohd=";
    for (int k = 0; k < 6; k++) s += std::string(L.no_hd[k] ? "1" : "0") + (k < 5 ? "," : "");
    s += std::string(" hd=") + (settings_hd(g_settings) ? "1" : "0") + " canhd=" + (can_hd() ? "1" : "0");
    s += " regs=";
    for (int k = 0; k < 6; k++) s += std::string(L.reg[k] ? "1" : "0") + (k < 5 ? "," : "");
    std::string err = L.error.empty() ? L.note : L.error;
    for (char& ch : err) if (ch == '\n' || ch == '\r') ch = ' ';
    s += " error=" + err;
    return s;
}

void command(const std::string& c) {
    if (c.compare(0, 5, "pass ") == 0) { netplay_pass(c.c_str() + 5); return; } // never in the log
    plog("launcher: %s\n", c.c_str());
    if (c == "hd") {   // the player said yes to the HD graphics for a battle with custom weapons: on from the next picture
        if (gpu_go_hardware()) g_settings.hd_graphics = true;
        else plog("launcher: no hardware renderer here: the HD graphics stay off\n");
        return;
    }
    if (c == "start" && s_solo) {
        if (s_solo_state) return;
        if (solo_custom() && !settings_hd(g_settings)) { plog("launcher: custom weapons need the HD graphics: not started\n"); return; }
        const BattleSetup b = netplay_battle_pick();
        if (!b.on) { plog("launcher: no battle picked yet: not started\n"); return; }
        g_quick = QuickBattle();
        g_quick.on = true;
        g_quick.map = b.map;
        g_quick.type = b.type;
        g_quick.limit = b.limit;
        g_quick.toys = b.toys;
        g_quick.buddies = b.buddies;
        g_quick.stars = b.stars;
        g_quick.more = b.more;
        g_quick.cpus = s_solo_cpus;
        g_quick.players = s_solo_players;
        s_solo_state = 1;
        plog("launcher: offline battle: %d players, map %d, type %d, limit %d, toys %d, computer teams %d, stars %d\n", g_quick.players,
             g_quick.map, g_quick.type, g_quick.limit, g_quick.toys, g_quick.cpus, g_quick.stars);
    } else if (c.compare(0, 7, "humans ") == 0) s_solo_players = std::clamp(atoi(c.c_str() + 7), 1, 4);
    else if (c.compare(0, 5, "cpus ") == 0) s_solo_cpus = std::clamp(atoi(c.c_str() + 5), -1, 5);
    else if (c == "leave" && s_solo) platform_request_quit();
    else if (c == "start") netplay_lobby_start();
    else if (c == "leave") {
        if (netplay_lobby().stage != LOBBY_OFF) netplay_lobby_leave(); // --exit-after-session: the game ends
        else if (!netplay_leave()) platform_request_quit();
    } else if (c.compare(0, 6, "emote ") == 0) netplay_emote(atoi(c.c_str() + 6));
    else if (c.compare(0, 5, "chat ") == 0) netplay_chat(c.c_str() + 5);
    else if (c == "next") s_next = s_between && netplay_local_slot() == 0; // only the host's counts
    else if (c == "battle off") netplay_set_battle(BattleSetup{});
    else if (c.compare(0, 7, "battle ") == 0) {
        int t = 0, m = 0, l = 1, y = 0, n = 0, u = 0, s = 0, e = 0; // n: computer teams, online; u: buddies; s: the teams' stars; e: the extended limits (an older launcher sends fewer numbers: none, the map's, none, no)
        if (sscanf(c.c_str() + 7, "%d %d %d %d %d %d %d %d", &t, &m, &l, &y, &n, &u, &s, &e) >= 4 && t >= 0 && t < 4 && m >= 0 && m < 64 &&   // 48 on: custom levels
            l >= 0 && l < 5 && y >= 0 && y <= TOYS_SET && n >= 0 && n < 5 && (u == 0 || (u >= 4 && u <= 6)) && s >= 0 && s < STARS_END && e >= 0 && e <= 1)
            netplay_set_battle(BattleSetup{1, (u8)t, (u8)m, (u8)l, (u8)y, (u8)n, (u8)u, (u16)s, (u8)e});
    } else if (c.compare(0, 8, "weapons ") == 0) {
        static std::string s_read;
        if (netplay_active() || (s_solo && s_solo_state) || c == s_read) return;
        s_read = c;
        const size_t files = c.find(' ', 8);
        weapon_set_change(files == std::string::npos ? "" : c.substr(files + 1));
    } else if (c.compare(0, 6, "rules ") == 0) {
        int r = 1, s = 0, f = 1; // f: the server as input referee (an older launcher sends two numbers: on)
        if (sscanf(c.c_str() + 6, "%d %d %d", &r, &s, &f) >= 2 && r >= 0 && r <= 2 && s >= 0 && s <= 1)
            netplay_set_rules(MatchRules{(u8)r, (u8)s, (u8)(f ? 1 : 0)});
    }
}
} // namespace

void launcher_link_start(int argc, char** argv) {
    int port = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--background")) s_background = true;
        else if (!strcmp(argv[i], "--control") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--solo")) s_solo = true;
    }
    if (port <= 0 || port > 65535) return;
#ifdef _WIN32
    WSADATA wd;
    if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) return;
#endif
    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_sock == NO_SOCK) return;
#ifdef _WIN32
    u_long nb = 1;
    ioctlsocket(s_sock, FIONBIO, &nb);
#else
    fcntl(s_sock, F_SETFL, fcntl(s_sock, F_GETFL, 0) | O_NONBLOCK);
#endif
    s_to.sin_family = AF_INET;
    s_to.sin_port = htons((u16)port);
    s_to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    plog("launcher: the waiting room goes to the launcher (port %d)%s\n", port, s_background ? ", the window waits for the match" : "");
}

bool launcher_background() { return s_background; }

void launcher_link_bye(const char* why) {
    if (s_sock == NO_SOCK || !why) return;
    std::string s = std::string("TBBYE 1 ") + why;
    for (char& ch : s) if (ch == '\n' || ch == '\r') ch = ' ';
    for (int i = 0; i < 2; i++) sendto(s_sock, s.data(), (int)s.size(), 0, (const sockaddr*)&s_to, sizeof s_to);
}

void launcher_link_input() {
    static BattleSetup b;       // its stars go out a frame before the rest
    static bool stars_out;
    if (!s_next) return;
    if (!stars_out) b = netplay_battle_pick();
    if (!b.on || !netplay_active()) { s_next = stars_out = false; return; }
    PadState& p = g_pads[0];
    p.rx = 0x5A;
    if (b.stars && !stars_out) {
        stars_out = true;
        p.buttons = 0;
        p.lx = (u8)(b.stars >> 8);
        p.ly = (u8)b.stars;
        p.ry = 0xA9;
        return;
    }
    s_next = stars_out = false;
    p.buttons = (u16)(b.cpus | b.more << 3);
    p.lx = (u8)(b.type << 6 | (b.map & 63));
    p.ly = (u8)(b.limit << 5 | (b.toys & 31));
    p.ry = (u8)(0xA5 + (b.buddies ? b.buddies - 3 : 0));
    plog("launcher: the next battle (type %d, map %d, limit %d, toys %d, computer teams %d, buddies %d, stars %d, limits %d) goes out with this frame\n", b.type, b.map, b.limit, b.toys, b.cpus, b.buddies, b.stars, b.more);
}

bool launcher_solo() { return s_solo; }
void launcher_solo_over() {
    if (s_solo_state != 2) return;
    plog("launcher: the solo battle is over: back to the launcher\n");
    platform_request_quit();
    s_solo_state = 3;
}
// one player: the battle goes on under the menu, as online; more: the game waits for everyone (online_pause.cpp)
bool launcher_solo_battle() { return s_solo && s_solo_state == 2 && g_quick.players == 1; }
// Before the battle the game waits unseen on HOME: nobody moves its menus from there, whoever tries a controller
// meanwhile. From "start" on only the battle's players have a pad.
void launcher_solo_pads() {
    if (!s_solo) return;
    for (int p = 0; p < 8; p++) {
        PadState& s = g_pads[p];
        if (p >= (s_solo_state ? g_quick.players : 1)) s.connected = false;
        else if (s_solo_state || rec_loaded_overlays().find("MNU") == std::string::npos) continue;
        s.buttons = 0;
        s.lx = s.ly = s.rx = s.ry = 0x80;
    }
}

// every frame, on the game thread: the window once the match begins; the state out, the commands in

void launcher_link_tick() {
    // the window: at the match's first frame, or with a battle from the launcher once the battle has loaded
    const bool game = rec_loaded_overlays().find("GAME") != std::string::npos;
    if (!netplay_active()) s_seen_battle = s_between = false;
    else if (game) s_seen_battle = true;
    if (s_background && netplay_active() && !netplay_warping() && (!netplay_battle().on || game)) {
        s_background = s_between = false;
        plog("launcher: the match begins: the window shows\n");
        platform_show_window();
    }
    // solo: the window when the battle has loaded; the game ends when the battle is over (back in the menus)
    if (s_solo && s_solo_state) {
        const bool battle = rec_loaded_overlays().find("GAME") != std::string::npos;
        if (s_solo_state == 1 && battle) {
            s_solo_state = 2;
            s_background = false;
            plog("launcher: the solo battle begins: the window shows\n");
            platform_show_window();
        } else if (!battle && rec_loaded_overlays().find("MNU") != std::string::npos) launcher_solo_over();
    }
    // between battles (the launcher's sessions only): the window goes, the launcher shows the room
    if (s_sock != NO_SOCK && !s_background && s_seen_battle && netplay_active() && netplay_battle().on && !game &&
        online_flow_party()) {
        s_background = s_between = true;
        plog("launcher: the battle is over: the window hides, the launcher shows\n");
        platform_hide_window();
    }
    if (s_sock == NO_SOCK) return;
    char buf[256];
    for (;;) {
        sockaddr_in from = {};
        socklen_t fl = sizeof from;
        const int n = (int)recvfrom(s_sock, buf, sizeof buf - 1, 0, (sockaddr*)&from, &fl);
        if (n <= 0) break;
        if (from.sin_addr.s_addr != s_to.sin_addr.s_addr || from.sin_port != s_to.sin_port) continue;
        buf[n] = 0;
        command(buf);
    }
    const long long t = now_ms();
    if (!netplay_active() && t - s_maps_ms >= 2000) { // the battles, for the launcher's choice
        s_maps_ms = t;
        const std::string ml = maps_lines();
        for (size_t at = 0; at < ml.size();) { // one datagram a line: TBMAPS, TBTEXT, TBPACKS, TBBUDDIES, TBARMED, TBTOYS, TBNAMES
            size_t nl = ml.find('\n', at);
            if (nl == std::string::npos) nl = ml.size();
            sendto(s_sock, ml.data() + at, (int)(nl - at), 0, (const sockaddr*)&s_to, sizeof s_to);
            at = nl + 1;
        }
    }
    static long long s_set_ms;
    if (t - s_set_ms >= 1000) {   // the recipes of the room's set
        s_set_ms = t;
        static HostSet own;
        weapon_set_host(own);
        const std::string words = "TBSET 1 " + (s_solo ? weapon_set_words(own.numbers) : netplay_room_set());
        sendto(s_sock, words.data(), (int)words.size(), 0, (const sockaddr*)&s_to, sizeof s_to);
    }
    std::string said; // the chat, as it comes (typed and quick, this player's own too)
    while (netplay_chat_take(said)) {
        const std::string cl = "TBCHAT 1 " + said;
        sendto(s_sock, cl.data(), (int)cl.size(), 0, (const sockaddr*)&s_to, sizeof s_to);
    }
    const std::string s = state_line();
    if (s == s_last && t - s_sent_ms < 250) return;
    s_last = s;
    s_sent_ms = t;
    sendto(s_sock, s.data(), (int)s.size(), 0, (const sockaddr*)&s_to, sizeof s_to);
}
