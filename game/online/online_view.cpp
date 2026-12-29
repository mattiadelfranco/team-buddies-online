// online_view.cpp - online play: every machine shows only its own player's view, full screen.
//
// The game draws a match once per view. Its picture (battle_picture.cpp) builds view 0 and sends it to the GPU, then
// view 1 and so on; what all players share (timer, messages) is built first in the last round and goes out with the
// last view. Two things turn that into one full-screen picture per machine:
//   1. The split layout is set to "one full-screen view" for the whole match. That is emulated state, so every
//      machine does the same write at the same point (before each step of the match loop, f_SYS_80039C64); the
//      game then creates all views full screen, on top of each other.
//   2. The port leaves out the primitives of the other players' views. Which primitives belong to a view is known
//      from where the game put them: the primitive buffer's write position before and after the view is
//      drawn (OfOnlineView). This never touches emulated memory; the machines differ only in what they draw.
//   3. The radar, as the host's rules say (netplay_rules().radar): by default the map and every team's base, without
//      the other players' units (online_hides_on_radar): nobody sees where the others are, and the bases keep it a map
//      to find your way by; or everything the game draws on it; or no radar at all. Also drawing only. Where the radar
//      and the rest of the HUD go is the port's own (hud_views.cpp).
// Offline nothing changes: without a session the layout is left alone and no primitive is left out.
#include "game/console/psx.h"
#include "battle_replay.h"
#include "snapshot.h"
#include "game/recompiled/region.h"
#include "game/menus/loading_screen.h"
#include "game/menus/waiting_screen.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "game/battle/teams/teams.h"
#include <cstdlib>
#include <cstring>

bool g_view_filter;
bool g_gpu_skip_draw;
bool g_gpu_flat2d;
extern u64 g_dbg_frames;

namespace {

const u32 CFG = ra(0x8004B394u);       // match setup: u16 +0 views, u16 +2 human players, u32 +8 split layout (0 = full screen)
inline u32 links() { return g_six ? 0x8000B000u : ra(0x800BB37Cu); }   // per view 12 bytes: view, camera, player
const u32 DRAW_BUF = ra(0x80042F50u);  // -> frame buffer record in use; its first word = where the next primitive goes
const u32 MAX_VIEWS = 6;   // four in the game; six with g_six (six.cpp)

struct Range { u32 lo, hi, view; };
Range s_range[16];  // primitives built since the last list that drew some of them
int s_ranges;
bool s_drawn;       // the list being sent holds primitives of these ranges
u32 s_local;        // view of this machine's player

struct Span { u32 lo, hi; };

inline u32 rd32(u32 a) { u32 v; memcpy(&v, g_ram + (a & (RAM_MASK & ~3u)), 4); return v; }
inline u32 rd16(u32 a) { u16 v; memcpy(&v, g_ram + (a & (RAM_MASK & ~1u)), 2); return v; }

u32 prim_pos() { return rd32(rd32(DRAW_BUF)) & RAM_MASK; }
inline bool in_ram(u32 a) { return a >= 0x80000000u && a < 0x80000000u + RAM_BYTES; }

// this machine's player's team: the view's player (+8), the unit it steers (+0), its team (+792); 0 if none
u32 local_team() {
    const u32 p = rd32(links() + 12 * s_local + 8), u = in_ram(p) ? rd32(p) : 0;
    return in_ram(u) ? rd32(u + 792) : 0;
}

// test harness: TB_STEP_LOG=1 logs, every 300 vblanks of a match, its steps (150 = full speed)
bool step_log() {
    static const bool on = getenv("TB_STEP_LOG") != nullptr;
    return on;
}
void log_step() {
    static u64 from;
    static u32 steps;
    if (g_dbg_frames < from || g_dbg_frames - from > 400) from = g_dbg_frames, steps = 0; // another match
    if (g_dbg_frames - from >= 300) {
        plog("match: %u steps in %u vblanks, %u views\n", steps, (u32)(g_dbg_frames - from), rd16(CFG));
        from = g_dbg_frames, steps = 0;
    }
    steps++;
}

// The series of a session: who won each battle, from the game's RAM at the battle's last step (TEAMS: +84 the
// team's units in the battle, +16 lost). Every machine reads the same RAM there, so every machine counts the same
// without a packet. Only shown (notices), never written into the game, so runtimes without it can share the party.
// Only Death Match counts: its winner is the one players' team left (units, not lost); none left or more (the
// time ran out) is no winner. The other battle types end on their goal or the time with teams still in, which
// this RAM does not tell apart, so they are shown as not counted. The score starts again with the session and
// when a player leaves.
const u32 DEATH_MATCH = 1; // CFG + 18: the battle type
struct Series {
    bool battle = false;        // a battle of this session ran: its result is due when the menus come back
    u32 left = 0;               // as of its last step: the players' teams still in it (bits)
    u32 type = 0;               // and its battle type
    s8 player[MOST_TEAMS] = {}; // and each team's player (-1: a computer team, or none)
    int wins[FLOW_PLAYERS] = {};
    int battles = 0;
    u32 gone = 0;               // the players gone when this score started
} s_series;

int session_players() {
    int n = 0;
    while (n < FLOW_PLAYERS && g_pads[n].connected) n++;
    return n;
}

void series_step() {
    const int n = session_players();
    u32 left = 0;
    for (u32 i = 0; i < MOST_TEAMS; i++) {
        const int p = online_team_player((int)i, n);
        s_series.player[i] = (s8)p;
        const u32 t = team_at(i);
        if ((p >= 0 || online_team_cpu((int)i)) && team::alive(t) && !team::lost(t)) left |= 1u << i;
    }
    s_series.left = left;
    s_series.type = rd16(CFG + 18);
    s_series.battle = true;
}

} // namespace

void online_series_snap(Snap& s) {
    s.section("SERI");
    s.value(s_series);
}

void online_series_menus() {
    if (!s_series.battle) return;
    s_series.battle = false;
    const int n = session_players();
    u32 gone = 0;
    for (int i = 0; i < n; i++) if (netplay_player_gone(i)) gone |= 1u << i;
    if (gone != s_series.gone) { // the party changed: a new score from the next battle on
        s_series = Series{};
        s_series.gone = gone;
        plog("series: a player left, the score starts again\n");
        return;
    }
    int winner = -1, teams = 0;
    for (u32 i = 0; i < MOST_TEAMS; i++)
        if (s_series.left >> i & 1) teams++, winner = s_series.player[i];
    s_series.battles++;
    char head[40], score[64];
    if (s_series.type != DEATH_MATCH) snprintf(head, sizeof head, "NOT COUNTED: DEATH MATCH ONLY");
    else if (teams == 1 && winner >= 0 && winner < n) {
        s_series.wins[winner]++;
        snprintf(head, sizeof head, "PLAYER %d WINS", winner + 1);
    } else if (teams == 1 && winner < 0) snprintf(head, sizeof head, "A COMPUTER TEAM WINS");
    else snprintf(head, sizeof head, "NO WINNER");
    int k = snprintf(score, sizeof score, "SCORE");
    for (int i = 0; i < n && k < (int)sizeof score - 8; i++)
        k += snprintf(score + k, sizeof score - k, "  P%d %d", i + 1, s_series.wins[i]);
    notice_show(head, 8);
    notice_show(score, 8);
    plog("series: battle %d: %s (teams left %02X), %s\n", s_series.battles, head, s_series.left, score);
}

void view_match_step() {
    const SnapshotFixedPoint fixed_point;   // a snapshot can be taken or put back until this returns (snapshot.h)
    if (netplay_active()) netplay_fixed_point(!s_series.battle);
    battle_replay_test_step();
    bench_step();
    pad_tape_step();
    sched_battle_step();
    routine_test_step();
    calculations_test_step();
    if (step_log()) log_step();
    if (netplay_active()) series_step();
    // six players without a session (six.cpp's test harness): one view on screen as online
    const bool test = g_six && six_match_step() && !netplay_active();
    if (netplay_active() || netplay_ghosts() || test) {
        if (rd32(CFG + 8) != 0) { u32 zero = 0; memcpy(g_ram + ((CFG + 8) & (RAM_MASK & ~3u)), &zero, 4); }
        g_view_filter = true;
    } else if (g_view_filter && (rd32(CFG + 8) != 0 || rd16(CFG) < 2)) {
        // a session that ended in mid-match keeps the full-screen picture until that match is over
        g_view_filter = false;
        s_ranges = 0;
    }
    // also after a session that ended in mid-match: this machine keeps its own team until the menus
    const u32 was = s_local;
    s_local = test ? six_view() : (u32)online_player_view(netplay_local_slot());
    if (s_local != was && netplay_active()) plog("online view: this machine's player has view %u\n", s_local);
}

OfOnlineView::OfOnlineView(u32 its_view) : view(its_view), from(prim_pos()) {}

OfOnlineView::~OfOnlineView() {
    const u32 to = prim_pos();
    if (!g_view_filter || view >= MAX_VIEWS || to <= from) return;
    if (s_ranges == (int)(sizeof s_range / sizeof s_range[0])) s_ranges = 0; // lists that never went out
    s_range[s_ranges++] = {from, to, view};
}

bool view_list_begin() {
    s_drawn = false;
    if (!g_view_filter || !s_ranges) return false;
    // only when the views really lie on top of each other, and this machine's player has one
    const u32 n = rd16(CFG);
    bool same = n >= 2 && n <= MAX_VIEWS && s_local < n;
    const u32 v0 = rd32(links());
    for (u32 i = 1; same && i < n; i++) {
        const u32 v = rd32(links() + 12 * i);
        same = rd32(v) == rd32(v0) && rd32(v + 4) == rd32(v0 + 4);
    }
    if (!same) { s_ranges = 0; return false; }
    return true;
}

bool view_packet(u32 addr) {
    for (int i = 0; i < s_ranges; i++)
        if (addr >= s_range[i].lo && addr < s_range[i].hi) {
            s_drawn = true;
            return s_range[i].view != s_local;
        }
    return false;
}

void view_list_end() {
    if (s_drawn) s_ranges = 0;
}

// What the host's rules leave of the radar (netplay_rules().radar): 0 nothing, 1 not the other players' units, 2 everything
bool online_shows_radar() { return !g_view_filter || netplay_rules().radar != 0; }

bool online_hides_on_radar(u32 unit) {
    if (!g_view_filter || netplay_rules().radar != 1) return false;
    const u32 its_team = unit::team(unit);
    if (its_team < team_at(0) || its_team >= team_at(mem_read32(TEAM_COUNT))) return false;   // nobody's: Capture's groups
    return its_team != local_team();
}

// a match of a split screen whose views lie whole on top of each other
bool online_split_whole() { return g_view_filter && rd16(CFG + 2) >= 2; }

// soft reset (an online session starting or ending): the new run starts with nothing filtered
void online_view_reset() {
    loading_screen_reset();
    waiting_screen_gone();
    s_series = Series{};
    g_view_filter = false;
    g_gpu_skip_draw = false;
    s_ranges = 0;
    s_drawn = false;
    s_local = 0;
}
