// session_watch.cpp - what this run of the game keeps written for the problem reports (shared/session_facts.h), only when the
// player lets the launcher send them: the graphics card, the battle, and in it the pictures shown against those expected.
//
// It only looks: nothing of the battle is written, so nothing changes for the other PCs of a match.
#include "game/battle/match/battle_program.h"
#include "game/battle/teams/teams.h"
#include "game/console/psx.h"
#include "game/data/battle_maps.h"
#include "game/platform/platform_common.h"
#include "shared/session_facts.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
extern u64 g_dbg_frames;                     // next_frame.cpp: vblanks

namespace {

const u32 BATTLE_STATE = ra(0x800BDF8Cu), BATTLE_RUNS = 1;
constexpr double ENOUGH = .75;               // of the pictures expected: with fewer a second is slow
constexpr double LONG_PAUSE = 5;             // seconds without a picture: the PC slept, or the watchdog has told it
constexpr int FIRST_SECONDS = 5;             // of a battle, not counted: its pictures and shaders are still being made
constexpr int SLOW_FROM = 20;                // so many slow seconds make a slow battle
constexpr int WRITTEN_EVERY = 30;            // seconds of battle, for a game that is cut short

std::mutex s_mutex;                          // the facts and the file: the game may be ended from another thread
session_facts::Facts s_facts;
std::string s_path;                          // "" while nothing is to be written

std::string number(double value, int decimals = 0) {
    char text[32];
    snprintf(text, sizeof text, "%.*f", decimals, value);
    return text;
}

void write_facts() {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_path.empty()) session_facts::write(s_path, s_facts);
}

// ---------------------------------------------------------------- a battle, a second at a time
struct Second {
    long long from = 0, last = 0;            // ticks: its first picture, and the last one
    u64 first_step = 0;
    int pictures = 0;
    long long longest = 0, card_wait = 0;
};

struct Battle {
    bool runs = false;
    int seen = 0, seconds = 0, low_seconds = 0, waits = 0, pings = 0, most_ping = 0;
    double time = 0, pictures = 0, wanted = 0, low_time = 0, low_pictures = 0, steps = 0, card_wait = 0, ping_sum = 0;
    double worst = 0;                        // seconds
    u32 buddies = 0;                         // the most there were at once
};
Second s_second;
Battle s_battle;
int s_slowest;                               // the slow seconds of the battle kept as "slow."

bool battle_runs() { return mem_read32(BATTLE_STATE) == BATTLE_RUNS && battle_is_loaded() && !netplay_warping(); }

u32 buddies_now() {
    u32 count = 0;
    for (u32 number = 0; number < teams_in_battle(); number++)
        place_where(team_at(number), MEMBERS, [&count](u32) { count++; return false; });
    return count;
}

// The battle's facts so far, each name after `group`
void tell(const std::string& group) {
    const Battle& b = s_battle;
    const u32 map = setup::chosen_map(MATCH_SETUP);
    std::lock_guard<std::mutex> lock(s_mutex);
    const auto fact = [&](const char* name, const std::string& value) { s_facts[group + name] = value; };
    fact("map", battle_maps::custom_level(map) ? "custom" : std::to_string(map));
    fact("type", std::to_string(setup::battle_type(MATCH_SETUP)));
    fact("teams", std::to_string(teams_in_battle()));
    fact("buddies", std::to_string(b.buddies));
    fact("players", std::to_string(netplay_active() ? netplay_pings().players : 0));
    fact("seconds", std::to_string(b.seen));
    if (b.time > 0) {
        fact("fps", number(b.pictures / b.time, 1));
        fact("fps_wanted", number(b.wanted / b.time, 1));
        fact("steps_hz", number(b.steps / b.time, 1));
        fact("card_wait", number(100 * b.card_wait / b.time));
        fact("worst_ms", number(1000 * b.worst));
    }
    fact("low_seconds", std::to_string(b.low_seconds));
    if (b.low_time > 0) fact("fps_low", number(b.low_pictures / b.low_time, 1));
    if (b.pings) {
        fact("ping_ms", number(b.ping_sum / b.pings));
        fact("ping_most_ms", std::to_string(b.most_ping));
    }
    fact("waits", std::to_string(b.waits));
}

// -> whether another player was waited for in this second
bool look_at_pings() {
    if (!netplay_active()) return false;
    const PingInfo info = netplay_pings();
    bool waited = false;
    for (int player = 0; player < info.players && player < (int)std::size(info.ms); player++) {
        waited |= info.stall[player];
        if (info.ms[player] < 0) continue;
        s_battle.ping_sum += info.ms[player];
        s_battle.pings++;
        s_battle.most_ping = std::max(s_battle.most_ping, info.ms[player]);
    }
    s_battle.waits += waited;
    return waited;
}

void second_over(long long now) {
    Battle& b = s_battle;
    const double hz = (double)plat_tick_hz(), time = (double)(now - s_second.from) / hz, longest = (double)s_second.longest / hz;
    b.seen++;
    b.buddies = std::max(b.buddies, buddies_now());
    const bool waited = look_at_pings();
    // not this PC's fault, or nobody looks: it says nothing about how fast the PC is
    const bool counts = b.seen > FIRST_SECONDS && !waited && !netplay_rushing() && longest < LONG_PAUSE && (plat_focused() || hidden_run());
    if (counts) {
        const double wanted = pictures_wanted();
        b.seconds++;
        b.time += time;
        b.pictures += s_second.pictures;
        b.wanted += wanted * time;
        b.steps += (double)(g_dbg_frames - s_second.first_step);
        b.card_wait += (double)s_second.card_wait / hz;
        b.worst = std::max(b.worst, longest);
        if (s_second.pictures < ENOUGH * wanted * time) {
            b.low_seconds++;
            b.low_time += time;
            b.low_pictures += s_second.pictures;
        }
    }
    const bool now_slow = counts && b.low_seconds == SLOW_FROM && s_slowest < SLOW_FROM;
    if (!now_slow && b.seen % WRITTEN_EVERY != 1) return;
    tell("battle.");
    if (b.low_seconds >= SLOW_FROM && b.low_seconds > s_slowest) {
        s_slowest = b.low_seconds;
        tell("slow.");
    }
    write_facts();
}

void battle_begins() {
    s_battle = Battle{};
    s_battle.runs = true;
    s_second = Second{};
    session_fact("battle.runs", "1");
}

void battle_ends() {
    s_battle.runs = false;
    session_fact("battle.runs", "0");
    write_facts();
}

} // namespace

void session_fact(const char* name, const std::string& value) {
    std::lock_guard<std::mutex> lock(s_mutex);
    std::string line = value;
    for (char& c : line) if (c == '\n' || c == '\r') c = ' ';
    s_facts[name] = line;
}

void session_watch_start(int argc, char** argv) {
    const char* const test = getenv("TB_SESSION_FACTS"); // test harness: the file to write, whatever the settings say
    if (!test && g_settings.problem_reports != REPORTS_YES) return;
    for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], "--version")) session_fact("version", argv[i + 1]);
    int width = 0, height = 0;
    platform_get_window_size(width, height);
    session_fact("window", std::to_string(width) + "x" + std::to_string(height));
    session_fact("gpu_api", present_backend());
    session_fact("refresh_hz", std::to_string(platform_refresh_hz()));
    session_fact("resolution", std::to_string(render_scale()) + "x");
    session_fact("anti_aliasing", k_aa_names[std::clamp(settings_aa(g_settings), 0, AA_COUNT - 1)]);
    session_fact("frame_rate", g_settings.frame_rate == FRAME_RATE_MONITOR ? "monitor" : g_settings.frame_rate ? std::to_string(g_settings.frame_rate) : "original");
    session_fact("vsync", settings_vsync(g_settings) ? "on" : "off");
    if (const int mb = graphics_memory_mb()) session_fact("vram_mb", std::to_string(mb));
    { std::lock_guard<std::mutex> lock(s_mutex); s_path = test ? test : g_base_dir + session_facts::FILE_NAME; }
    write_facts();
}

void session_watch_picture() {
    if (s_path.empty()) return;
    const bool runs = battle_runs();
    if (runs != s_battle.runs) {
        if (runs) battle_begins();
        else battle_ends();
    }
    if (!runs) return;
    const long long now = plat_ticks();
    Second& second = s_second;
    if (second.from) {
        second.pictures++;
        second.longest = std::max(second.longest, now - second.last);
        second.card_wait += g_present_wait;
        second.last = now;
        if (now - second.from < plat_tick_hz()) return;
        second_over(now);
    }
    second = Second{};
    second.from = second.last = now;
    second.first_step = g_dbg_frames;
}

void session_watch_apart() {
    if (s_path.empty()) return;
    tell("apart.");
    write_facts();
}

void session_watch_end(int code) {
    session_fact("ended", std::to_string(code));
    write_facts();
}
