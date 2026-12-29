// launcher_link.cpp - the launcher's ONLINE page and a game it started in the background (launcher/services/online.cpp).
// --background: the game boots without showing its window and without sound, runs the waiting room as usual
// (netplay.cpp) and shows its window when the session's match begins (its first lockstep frame).
// --control PORT: every 250 ms (and at once when it changes) the waiting room's state goes as one line of text to
// 127.0.0.1:PORT, the launcher's socket; the launcher answers with commands: "start" (the host's START), "leave"
// (the waiting room or the session), "emote N", "chat TEXT", "pass HEX" (netplay_pass: a registered player's). Only datagrams from 127.0.0.1:PORT are read.
// --launcher N: the number of its process, so that the game notices when it is gone (go_on_without_launcher).
// State line: "TBROOM 1 stage=N host=0|1 quick=0|1 code=ABCDE count=N me=N slots=N percent=N start=0|1
// playing=0|1 slot=a,b,c,d,e,f ping=a,b,c,d,e,f names=a,b,c,d,e,f regs=a,b,c,d,e,f error=text" (error last: the rest of the line;
// names: each player's nickname in hex, empty when it chose none; regs: 1 a registered player).
// The battles (every 2 s; battle_list.cpp): "TBMAPS 1 map:type/most,type/most;map:..." (BATTLE SELECT's maps:
// each record's battle type as the records hold it and the most players) and "TBTEXT 1 limits=a|b|.. toys=a|b|.."
// (the rows' words in the game's text, in English; seconds=: what the limits stand for, points=: the score that POINTS
// stands for in each battle type), and what the toys are ("TBTOYS", "TBNAMES": cdrom.cpp cd_toys_lines). The host's launcher answers with "battle TYPE MAP LIMIT TOYS"
// (netplay_set_battle: it comes with START) or "battle off", and "rules RADAR STATS REFEREE" (netplay_set_rules: the
// host's rules for the match, MatchRules; REFEREE 1: the match server as input referee). When a session ends: "TBBYE 1 why".
// The host's or the solo player's own set, what the crates build and the weapons that needs: "weapons STAMP FILES"
// (weapon_set_change; another stamp: read again), before its battle goes out with TOYS_SET. What the set of the room
// is goes back as "TBSET 1 " and weapon_set_words: a guest's launcher has it from there alone.
// Chat: the launcher sends "chat TEXT" (netplay_chat); what anyone says comes as "TBCHAT 1 PLAYER KIND HEX"
// (netplay_chat_take: kind 0 typed, 1 quick chat). The window waits for the battle itself, not just the first
// frame of the match.
// Between battles (session_battle.cpp waits for the next) the window hides again and the state
// line says between=1; the host's launcher sends its next battle ("battle ...") and "next": the host's game puts it
// in its own input of one frame (launcher_link_input, read by session_battle.cpp), so every game takes it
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
#include "game/battle/match/battle_list.h"
#include "game/battle/match/match_turn.h"
#include "game/console/psx.h"
#include "game/platform/platform_common.h"
#include "shared/settings.h"
#include "shared/tbmap.h"
#include "game/battle/weapons/weapon_set.h"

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
// --solo: the launcher's Offline Battle, a battle on this PC (battle_start.cpp: g_quick). Its state line is a room of one
// that can start, with the controllers plugged in (pads=N); "humans N" sets its players (1-4, as many as the
// keyboard and the controllers can seat), "cpus N" the computer teams (-1: as many as the map holds), "start" the
// battle (the window shows once it has loaded); when the battle is over the game ends, and the launcher's room starts another one.
bool s_solo = false;
int s_solo_players = 1;
int s_solo_cpus = -1;          // -1: as many as the map holds
int s_solo_state = 0;          // 0 waiting, 1 asked to start, 2 the battle is on
bool s_background = false;   // the window is not shown yet (or hidden again between battles)
bool s_seen_battle = false;  // this session has played a battle
bool s_between = false;      // after a battle, until the next one: the window hidden
bool s_next = false;         // the host's launcher said "next": its battle goes out with the next frame
LinkSock s_sock = NO_SOCK;
sockaddr_in s_to = {};
std::string s_last;          // the state line sent last
long long s_sent_ms = 0;
long long s_maps_ms = 0;     // the battles were sent then

// ---- the launcher's process (--launcher N), whose child this one is
#ifdef _WIN32
HANDLE s_launcher = nullptr;
void launcher_is(int number) { s_launcher = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)number); }
bool launcher_has_ended() { return s_launcher && WaitForSingleObject(s_launcher, 0) == WAIT_OBJECT_0; }
#else
pid_t s_launcher = 0;
void launcher_is(int number) { s_launcher = (pid_t)number; }
bool launcher_has_ended() { return s_launcher && getppid() != s_launcher; }
#endif

} // namespace

// netplay.cpp, at the host's START: does the battle from the launcher fit the room's players as they are now (someone
// may have come in after the launcher last sent it) and its computer teams (players: all of them)? The rule of the
// launcher's map list (app.cpp map_fits): a record of the battle type for at least that many (exactly that many for the
// Bomb Ball maps). A record's most players are the map's bases. A map whose battles are not known goes as picked.
bool launcher_battle_fits(const BattleSetup& b, int players) {
    if (!b.on || b.type >= tbmap::BATTLE_TYPE_COUNT) return true;
    const std::vector<BattleOffered> battles = battles_offered(b.map);
    const bool exact = b.map == 34 || b.map == 42 || b.map == 43 || b.map == 44;
    const auto fits = [&](const BattleOffered& battle) {
        const int most = (int)battle.most_teams;
        return battle.record == tbmap::BATTLE_TYPES[b.type].record && (exact ? most == players : most >= players);
    };
    return battles.empty() || std::any_of(battles.begin(), battles.end(), fits);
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
    const bool in_battle = playing && match_is_on();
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
    snprintf(pick, sizeof pick, " pick=%d,%d,%d,%d,%d,%d,%d,%d stars=%s", b.on, b.type, b.map, b.limit, b.toys, b.cpus, b.buddies, b.more, tbmap::stars_as_text(b.stars).c_str());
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
        plog("launcher: offline battle: %d players, map %d, type %d, limit %d, toys %d, computer teams %d, stars %s\n", g_quick.players,
             g_quick.map, g_quick.type, g_quick.limit, g_quick.toys, g_quick.cpus, tbmap::stars_as_text(g_quick.stars).c_str());
    } else if (c.compare(0, 7, "humans ") == 0) s_solo_players = std::clamp(atoi(c.c_str() + 7), 1, 4);
    else if (c.compare(0, 5, "cpus ") == 0) s_solo_cpus = std::clamp(atoi(c.c_str() + 5), -1, tbmap::MOST_TEAMS - 1);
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
        int t = 0, m = 0, l = 1, y = 0, n = 0, u = 0, e = 0; // n: computer teams, online; u: buddies; e: the extended limits
        char stars_said[tbmap::MOST_TEAMS + 1] = "";
        static_assert(tbmap::MOST_TEAMS == 12, "the text below has room for as many");
        tbmap::TeamStars stars;
        if (sscanf(c.c_str() + 7, "%d %d %d %d %d %d %d %12s", &t, &m, &l, &y, &n, &u, &e, stars_said) == 8 && t >= 0 && t < 4 && m >= 0 && m < 64 &&   // 48 on: custom levels
            l >= 0 && l < 5 && y >= 0 && y <= TOYS_SET && n >= 0 && n < tbmap::MOST_TEAMS && (u == 0 || tbmap::members_allowed(u)) && tbmap::stars_from_text(stars_said, stars) && e >= 0 && e <= 1)
            netplay_set_battle(BattleSetup{1, (u8)t, (u8)m, (u8)l, (u8)y, (u8)n, (u8)u, stars, (u8)e});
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

// Closed or dead. The battle on the screen goes on, and after it the session does as without a launcher: the window stays.
// A game that waits unseen would wait for ever, so it ends
void go_on_without_launcher() {
    plog("launcher: it is gone: %s\n", s_background ? "the game waits unseen, so it ends" : "the game goes on without it");
    sock_close(s_sock);
    s_sock = NO_SOCK;
    if (s_background) command("leave");
}
} // namespace

void launcher_link_start(int argc, char** argv) {
    int port = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--background")) s_background = true;
        else if (!strcmp(argv[i], "--control") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--launcher") && i + 1 < argc) launcher_is(atoi(argv[++i]));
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
    static BattleSetup b;       // its stars, if a team has any, go out in two frames before the rest
    static u32 stars_out;       // of so many teams
    static bool told;           // a host without the launcher says the same battle again, once each time
    if (!session_between_battles()) told = false;
    else if (s_sock == NO_SOCK && netplay_local_slot() == 0 && !told) s_next = told = true;
    if (!s_next) return;
    if (!stars_out) b = s_sock == NO_SOCK ? netplay_battle() : netplay_battle_pick();
    if (!b.on || !netplay_active()) { s_next = false; stars_out = 0; return; }
    PadState& p = g_pads[0];
    p.rx = next_battle::MARK;
    if (b.stars != tbmap::TeamStars{} && stars_out < tbmap::MOST_TEAMS) {
        next_battle::write_stars(p, b.stars, stars_out);
        p.ry = stars_out ? next_battle::MORE_STARS : next_battle::STARS;
        stars_out += next_battle::STARS_IN_PAD;
        return;
    }
    s_next = false;
    stars_out = 0;
    p.buttons = (u16)(b.cpus | (b.more ? next_battle::EXTENDED : 0));
    p.lx = (u8)(b.type << 6 | (b.map & 63));
    p.ly = (u8)(b.limit << 5 | (b.toys & 31));
    p.ry = next_battle::sign_of(b.buddies);
    plog("launcher: the next battle (type %d, map %d, limit %d, toys %d, computer teams %d, buddies %d, stars %s, limits %d) goes out with this frame\n", b.type, b.map, b.limit, b.toys, b.cpus, b.buddies, tbmap::stars_as_text(b.stars).c_str(), b.more);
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
    if (s_sock != NO_SOCK && launcher_has_ended()) go_on_without_launcher();
    // the window: once the battle has loaded. A player who comes back sees the others' match on its way before that
    const bool game = netplay_active() && !session_between_battles() && match_is_on();
    const bool comes_back = !s_seen_battle && netplay_rushing() && !session_between_battles();
    if (!netplay_active()) s_seen_battle = s_between = false;
    else if (game) s_seen_battle = true;
    if (s_background && netplay_active() && !netplay_warping() && (game || comes_back)) {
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
    if (s_sock != NO_SOCK && !s_background && s_seen_battle && netplay_active() && session_between_battles()) {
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
        const std::string ml = battle_list_lines() + "\n" + cd_toys_lines();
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
