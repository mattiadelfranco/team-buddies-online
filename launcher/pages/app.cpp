// app.cpp - the launcher: settings for teambuddies.ini, disc choice, patch notes, updates and Play. Shared by
// Windows and Linux; the window, files and processes come from the platform layer (plat.h).
// The launcher only edits the ini (atomically, through shared/settings.cpp) and starts the game; it hides while
// the game runs and comes back, re-reading the ini, when the game exits.
#include "launcher/ui/find_words.h"
#include "launcher/ui/frame.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/words.h"
#include "launcher/ui/look.h"
#include "launcher/ui/ui.h"
#include "shared/chat_text.h"
#include "shared/settings.h"
#include "shared/files.h"
#include "launcher/services/buddy_voices.h"
#include "launcher/services/update.h"
#include "launcher/services/earlier_install.h"
#include "launcher/services/update_impl.h" // release_notes: the snapshots give it a release's text
#include "launcher/services/online.h"
#include "launcher/services/problem_reports.h"
#include "launcher/services/community.h"
#include "community_page.h"
#include "account_page.h"
#include "disc_question.h"
#include "graphics_notice.h"
#include "problem_question.h"
#include "launcher/services/graphics_check.h"
#include "launcher/services/story_game.h"
#include "launcher/ui/music.h"
#include "launcher/ui/pad_presses.h"
#include "launcher/ui/sounds.h"
#include "shared/discord_ipc.h"
#include "shared/game_exit.h"
#include "shared/battle_places.h"
#include "shared/tbmap.h"
#include "launcher/services/toy_sets.h"
#include "launcher/services/map_dates.h"
#include "launcher/ui/window_size.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <mutex>
#include <atomic>
#include <random>
#include <thread>
#include <cstring>
#include <cerrno>
#include <cstdint>
#ifndef _WIN32
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static const float kWinW = winsize::kMinW, kWinH = winsize::kMinH;  // DIPs: the least size, which the snapshots show
static const wchar_t* const kDiscordUrl = L"https://discord.gg/WtsFn2d9ad"; // the project's server: help, bugs, news (README.md has it too)
static const wchar_t* const kFacebookUrl = L"https://www.facebook.com/teambuddiesonline"; // the project's page: news (README.md has it too)
static const wchar_t* const kSiteUrl = L"https://www.tbonline.it"; // the project's site
static const wchar_t* const kGameRepoUrl = L"https://github.com/mattiadelfranco/team-buddies-online"; // the code: this game's, and the level editor's
static const wchar_t* const kEditorRepoUrl = L"https://github.com/mattiadelfranco/teambuddies-level-editor";
enum { TIMER_POLL = 1, TIMER_SNACK, TIMER_PROGRESS, TIMER_DLG_TEST, TIMER_ROOM, TIMER_PICS, TIMER_EDITOR, TIMER_MUSIC, TIMER_PAD };

// ---------------------------------------------------------------- text helpers
static std::wstring file_name(const std::wstring& p) {
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? p : p.substr(s + 1);
}
static std::wstring dir_of(const std::wstring& p) {
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"" : p.substr(0, s + 1);
}
static bool exists(const std::wstring& p) {
    plat::FileInfo f = plat::file_info(p);
    return f.exists && !f.dir;
}
static bool absolute(const std::wstring& p) {
    return (!p.empty() && (p[0] == L'/' || p[0] == L'\\')) || p.find(L':') != std::wstring::npos;
}
static std::wstring ago(long long t) {
    long long s = std::max(0LL, plat::now_seconds() - t);
    if (s < 90) return T(L"just now");
    if (s < 120) return T(L"a minute ago");
    if (s < 3600) return TF(L"{0} minutes ago", {std::to_wstring(s / 60)});
    else if (s < 2 * 3600) return T(L"an hour ago");
    else if (s < 86400) return TF(L"{0} hours ago", {std::to_wstring(s / 3600)});
    else if (s < 2 * 86400) return T(L"yesterday");
    else if (s < 30 * 86400) return TF(L"{0} days ago", {std::to_wstring(s / 86400)});
    time_t tt = (time_t)t;
    struct tm lt = {};
#ifdef _WIN32
    localtime_s(&lt, &tt);
#else
    localtime_r(&tt, &lt);
#endif
    static const wchar_t* mon[] = {N_(L"Jan"), N_(L"Feb"), N_(L"Mar"), N_(L"Apr"), N_(L"May"), N_(L"Jun"), N_(L"Jul"), N_(L"Aug"), N_(L"Sep"), N_(L"Oct"), N_(L"Nov"), N_(L"Dec")};
    return TF(L"on {0} {1} {2}", {std::to_wstring(lt.tm_mday), T(mon[lt.tm_mon % 12]), std::to_wstring(lt.tm_year + 1900)});
}

// ---------------------------------------------------------------- app state
static std::wstring s_dir;         // folder of the launcher (and the game)
static std::string s_ini;          // teambuddies.ini (TB_INI overrides, like the game)
static std::wstring s_saves;       // savedata/SCES-02986 (TB_CARD_DIR overrides the savedata root, like the game)
static std::wstring s_legacy;      // folder of old cardN.mcd images
static int s_page = 3;             // 0 story mode, 1 settings, 2 patch notes, 3 online (the first shown), 4 maps, 5 offline battle, 6 community
static int s_tab = 0;              // settings: graphics, display, game, controls, buttons, story
static const int TAB_STORY = 5;
static bool s_game;                // the game is running
static bool s_dlg;                 // the update pop-up is open
static std::wstring s_snack;       // M3 snackbar message
static unsigned long long s_snack_until;
static float s_notes_scroll;
static std::wstring s_version;     // this build: the newest released version in the embedded CHANGELOG.md
enum UpdateState { UPD_IDLE, UPD_CHECKING, UPD_LATEST, UPD_AVAILABLE, UPD_FAILED, UPD_INSTALLING, UPD_INSTALL_FAILED, UPD_RESTARTING };
static int s_update = UPD_IDLE;
static std::wstring s_update_tag;  // the newer release's version (UPD_AVAILABLE and after)

// the disc the port plays: the boot executable's name in SYSTEM.CNF and the game's code (its save folder)
static const char* const kDiscKey = "SCES_029.86";
static const wchar_t* const kDiscCode = L"SCES-02986";
// discs it played up to 0.17.0: recognised only to say so
struct OldDisc { const char* key; const wchar_t* what; };
static const OldDisc k_old_discs[] = {{"SLUS_008.69", N_(L"the USA one")}, {"SCES_019.23", N_(L"the one in English, French and German")}};
static const wchar_t* const kOldDiscTitle = N_(L"This disc no longer works");
static std::wstring old_disc_detail(const OldDisc& d) {
    return TF(L"You need the European disc in English, Spanish and Italian ({0}). Yours is {1}", {kDiscCode, T(d.what)});
}
struct DiscInfo { int state = 0; std::wstring title, detail, track; bool old = false; } static s_disc; // 0 none, 1 recognised, 2 other game or an old disc, 3 missing
static std::wstring s_saves_root;   // savedata/ (or TB_CARD_DIR): s_saves is this + the disc's code
struct SaveInfo { int count = 0; long long newest = 0; bool legacy = false; } static s_save;
static std::vector<std::wstring> s_pads;

static void snack(const std::wstring& s) {
    s_snack = s;
    s_snack_until = plat::ticks_ms() + 6000;
    plat::set_timer(TIMER_SNACK, 6100);
    plat::redraw();
}

static void save() {
    if (!settings_save(s_ini)) snack(T(L"Couldn't save teambuddies.ini. Is the game folder read-only?"));
}

// .cue -> first FILE's .bin; Team Buddies has kDiscKey in SYSTEM.CNF near the start of the data track.
// Cached by path and timestamp: it runs whenever the window is activated.
static void check_disc() {
    static std::string last_path;
    static long long last_time;
    const std::wstring path = plat::from_ini_path(g_settings.disc);
    const plat::FileInfo fa = g_settings.disc.empty() ? plat::FileInfo() : plat::file_info(path);
    // only a playable result is kept: a missing track file may have been added since
    if (fa.exists && (s_disc.state == 1 || s_disc.state == 2) && last_path == g_settings.disc && last_time == fa.mtime) return;
    last_path = g_settings.disc;
    last_time = fa.mtime;
    s_disc = DiscInfo();
    if (g_settings.disc.empty()) return;
    if (!fa.exists || fa.dir) {
        s_disc.state = 3;
        s_disc.title = T(L"Disc image not found");
        s_disc.detail = path;
        return;
    }
    std::wstring bin = path;
    std::wstring low = path;
    std::transform(low.begin(), low.end(), low.begin(), ::towlower);
    if (low.size() > 4 && low.substr(low.size() - 4) == L".cue") {
        bin.clear();
        if (FILE* f = plat::open_file(path, "rb")) {
            char line[1024];
            while (fgets(line, sizeof line, f)) {
                std::string ln = line;
                size_t p = ln.find("FILE");
                if (p == std::string::npos) continue;
                size_t q0 = ln.find('"', p), q1 = q0 == std::string::npos ? q0 : ln.find('"', q0 + 1);
                if (q1 == std::string::npos) continue;
                std::wstring name = plat::from_ini_path(ln.substr(q0 + 1, q1 - q0 - 1));
                bin = absolute(name) ? name : dir_of(path) + name;
                break;
            }
            fclose(f);
        }
        if (bin.empty() || !exists(bin)) {
            s_disc.state = 3;
            s_disc.title = T(L"Track file missing");
            s_disc.detail = bin.empty() ? file_name(path) + T(L" lists no track file") : file_name(bin) + T(L" is not next to the .cue");
            return;
        }
    }
    bool found = false;
    const OldDisc* old = nullptr;
    if (FILE* f = plat::open_file(bin, "rb")) {
        static char buf[1 << 16];
        size_t total = 0, n;
        std::string tail;
        while (!found && !old && total < (8u << 20) && (n = fread(buf, 1, sizeof buf, f)) > 0) {
            std::string chunk = tail + std::string(buf, n);
            found = chunk.find(kDiscKey) != std::string::npos;
            for (const OldDisc& d : k_old_discs)
                if (!found && chunk.find(d.key) != std::string::npos) { old = &d; break; }
            tail = chunk.substr(chunk.size() > 16 ? chunk.size() - 16 : 0);
            total += n;
        }
        fclose(f);
    }
    s_disc.state = found ? 1 : 2;
    s_disc.old = old != nullptr;
    s_disc.title = found ? L"Team Buddies (Europe)" : T(old ? kOldDiscTitle : N_(L"Not Team Buddies"));
    s_disc.detail = old ? old_disc_detail(*old) : file_name(path) + L" · " + (found ? L"" : T(L"the port needs ")) + kDiscCode;
    s_disc.track = found ? bin : L"";
}

// the same search the game does: a .cue next to the launcher or up to two folders above
static void find_disc() {
    if (!g_settings.disc.empty()) return;
    std::wstring d = s_dir;
    for (int up = 0; up < 3 && !d.empty(); up++) {
        std::vector<std::wstring> cues = plat::list_files(d, L".cue");
        if (!cues.empty()) {
            std::sort(cues.begin(), cues.end());
            std::string a;
            if (plat::to_ini_path(d + cues[0], a)) { g_settings.disc = a; save(); }
            return;
        }
        if (d.size() < 2) break;
        size_t s = d.find_last_of(L"\\/", d.size() - 2);
        if (s == std::wstring::npos) break;
        d = d.substr(0, s + 1);
    }
}

// saves are one file each in savedata/SCES-02986 (card 1) and its card2 folder; an old memcards/card1.mcd
// still counts until the game's next start splits it up
static void check_saves() {
    SaveInfo v;
    for (const std::wstring& sub : {std::wstring(), std::wstring(L"card2") + plat::kSep}) {
        const std::wstring d = s_saves + sub;
        for (const std::wstring& n : plat::list_files(d, L".bin")) {
            v.count++;
            v.newest = std::max(v.newest, plat::file_info(d + n).mtime);
        }
    }
    const std::wstring mcd = s_legacy + L"card1.mcd";
    const plat::FileInfo fa = plat::file_info(mcd);
    if (fa.exists && !fa.dir && fa.size == 131072) {
        if (FILE* f = plat::open_file(mcd, "rb")) {
            unsigned char dir[128 * 16];
            if (fread(dir, 1, sizeof dir, f) == sizeof dir)
                for (int b = 1; b < 16; b++) if (dir[b * 128] == 0x51) { v.count++; v.legacy = true; } // first block of a save
            fclose(f);
        }
        if (v.legacy) v.newest = std::max(v.newest, fa.mtime);
    }
    s_save = v;
}

static void open_saves() {
    plat::make_dirs(s_saves);
    plat::open_folder(s_saves);
}

static bool s_text_input; // typed letters are wanted: Space is one of them, not a press of what is selected
static void text_input(bool on) { // after each frame: on while one of the ui's text fields is typed in
    s_text_input = on;
    plat::text_input(on);
}
static bool s_pad_last;   // the selection was last moved by a controller, not by the keyboard: the footer shows its buttons

static void check_pads() {
    std::vector<std::wstring> v;
    if (pads_here()) {
        SDL_UpdateGamepads();
        int n = 0;
        if (SDL_JoystickID* ids = SDL_GetGamepads(&n)) {
            for (int i = 0; i < n; i++) {
                const char* name = SDL_GetGamepadNameForID(ids[i]);
                v.push_back(name ? plat::from_utf8(name) : T(L"Controller"));
            }
            SDL_free(ids);
        }
    }
    if (v != s_pads) { s_pads = v; plat::redraw(); }
}

// aicache/: the pictures texture_filtering = ai has redrawn, kept by the game next to itself (like savedata/)
static long long s_aic_bytes; // its size, read at start, on activation, after the game and after Clear
static std::filesystem::path aicache_dir() {
#ifdef _WIN32
    return std::filesystem::path(s_dir + L"aicache");
#else
    return std::filesystem::path(plat::to_utf8(s_dir) + "aicache");
#endif
}
static std::vector<std::filesystem::path> aicache_files(long long* bytes) { // never throws
    std::vector<std::filesystem::path> v;
    std::error_code ec;
    long long n = 0;
    for (std::filesystem::directory_iterator it(aicache_dir(), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e;
        const auto size = it->is_regular_file(e) ? it->file_size(e) : 0;
        if (!e) n += (long long)size;
        v.push_back(it->path());
    }
    if (bytes) *bytes = n;
    return v;
}
static void aicache_scan() { aicache_files(&s_aic_bytes); }
static std::wstring mb_text(long long b) {
    wchar_t t[32];
    swprintf(t, 32, L"%.1f MB", std::max(b / 1048576.0, 0.1));
    return t;
}
static std::wstring mb_of(long long done, long long total) { // how far a download is
    wchar_t t[32];
    swprintf(t, 32, L"%.1f", done / 1048576.0);
    return TF(L"{0} of {1}", {t, mb_text(total)});
}
// the launcher runs while the game is closed, so it deletes the files itself (a game started some other way keeps
// what it has in memory and makes the folder again); a file it can't delete (in use, read-only) is reported
static void aicache_clear() {
    int left = 0;
    for (const auto& p : aicache_files(nullptr)) {
        std::error_code e;
        std::filesystem::remove_all(p, e);
        if (e) left++;
    }
    std::error_code e;
    std::filesystem::remove(aicache_dir(), e); // empty now, or kept with what is left
    aicache_scan();
    snack(left ? TF(L"Files of the cache that couldn't be deleted (in use or read-only): {0}. {1} left.", {std::to_wstring(left), mb_text(s_aic_bytes)})
               : T(L"Cache cleared."));
}

static void use_language();
static void refresh_all() {
    find_disc();
    check_disc();
    check_saves();
    check_pads();
    aicache_scan();
}

static bool s_room;              // the ONLINE page's game in the background (page_room)
static std::wstring game_name();
static void choose_disc() { plat::choose_disc(); }

// the .cue that lists this track file, in its folder ("" if none): a .bin was picked instead of its .cue
static std::wstring cue_of(const std::wstring& track) {
    std::wstring want = file_name(track);
    std::transform(want.begin(), want.end(), want.begin(), ::towlower);
    for (const std::wstring& n : plat::list_files(dir_of(track), L".cue")) {
        const std::wstring cue = dir_of(track) + file_name(n);
        FILE* f = plat::open_file(cue, "rb");
        if (!f) continue;
        char line[1024];
        bool lists = false;
        while (!lists && fgets(line, sizeof line, f)) {
            const std::string ln = line;
            const size_t p = ln.find("FILE"), q0 = p == std::string::npos ? p : ln.find('"', p);
            const size_t q1 = q0 == std::string::npos ? q0 : ln.find('"', q0 + 1);
            if (q1 == std::string::npos) continue;
            std::wstring name = file_name(plat::from_ini_path(ln.substr(q0 + 1, q1 - q0 - 1)));
            std::transform(name.begin(), name.end(), name.begin(), ::towlower);
            lists = name == want;
        }
        fclose(f);
        if (lists) return cue;
    }
    return L"";
}

// a disc in one .bin whose .cue got lost: a .cue made next to it. "" unless it is a whole raw data track
static std::wstring make_cue(const std::wstring& bin) {
    std::wstring low = file_name(bin);
    std::transform(low.begin(), low.end(), low.begin(), ::towlower);
    const plat::FileInfo fi = plat::file_info(bin);
    if (low.size() < 5 || low.substr(low.size() - 4) != L".bin" || low.find(L"(track") != std::wstring::npos) return L"";
    if (fi.size < 2 * 2352 || fi.size % 2352) return L"";
    unsigned char b[2352 + 16];
    FILE* f = plat::open_file(bin, "rb");
    const bool whole = f && fread(b, 1, sizeof b, f) == sizeof b;
    if (f) fclose(f);
    static const unsigned char sync[12] = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0};
    if (!whole || memcmp(b, sync, 12) || memcmp(b + 2352, sync, 12) || b[15] != 2) return L"";
    const std::wstring cue = bin.substr(0, bin.size() - 4) + L".cue";
    std::string name;
    if (plat::file_info(cue).exists || !plat::to_ini_path(file_name(bin), name)) return L"";
    f = plat::open_file(cue, "wb");
    if (!f) return L"";
    fprintf(f, "FILE \"%s\" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\n", name.c_str());
    return fclose(f) == 0 ? cue : L"";
}

// a file that can't be the disc
static void disc_problem(const std::wstring& title, const std::wstring& what) {
    if (disc_question_is_open()) { disc_question_refused(title, what); return; }
    snack(title + L". " + what);
    plat::redraw();
}

void app_disc_chosen(const std::wstring& picked) {
    if (s_room || s_game) { snack(T(L"Leave the game first, then change the disc.")); return; }
    const std::wstring name = file_name(picked);
    std::wstring path = picked, low = picked;
    std::transform(low.begin(), low.end(), low.begin(), ::towlower);
    const std::wstring ext = low.find_last_of(L'.') == std::wstring::npos ? L"" : low.substr(low.find_last_of(L'.'));
    if (ext == L".zip" || ext == L".7z" || ext == L".rar") {
        disc_problem(T(L"The disc is still packed"), TF(L"Unpack {0} first, then choose the .cue file that comes out of it.", {name}));
        return;
    }
    if (ext != L".cue") { // the game opens the .cue (it lists the tracks)
        path = cue_of(picked);
        if (path.empty()) path = make_cue(picked);
        if (path.empty()) { disc_problem(T(L"That isn't a .cue file"), TF(L"Choose the .cue of your disc copy, not {0}.", {name})); return; }
    }
    std::string a;
    if (!plat::to_ini_path(path, a)) {
        disc_problem(T(L"The game can't open that folder"), T(L"Its name has unusual characters. Move the disc's files to a folder with a plain name."));
        return;
    }
    const std::string had = g_settings.disc;
    const bool had_good = s_disc.state == 1;
    g_settings.disc = a;
    check_disc();
    if (s_disc.state != 1) {
        const DiscInfo bad = s_disc;
        if (had_good) { // the disc that works stays
            g_settings.disc = had;
            check_disc();
        } else {
            save();
        }
        if (bad.old) disc_problem(bad.title, bad.detail + L".");
        else disc_problem(bad.state == 2 ? T(L"That isn't a Team Buddies disc this version knows") : bad.title,
                     bad.detail + (bad.state == 2 ? L"." : T(L". Put the .cue and its .bin in the same folder, then choose the .cue again.")));
        return;
    }
    save();
    if (disc_question_is_open()) disc_question_found();
    plat::redraw();
}

// ---------------------------------------------------------------- game process
static void start(const std::vector<std::string>& args, bool hide = true);
static void play_story();
static void room_ended();
static bool level_editor_open();
// the waiting room of the ONLINE page's game (s_room) as it sent it last
static RoomView s_rv;
static bool s_set_open;          // a set of the player's being made or changed (set_draw)
static bool s_room_listed;       // it is a public room of this launcher's (--listed): others find it in the list
static std::string s_pick_sent;  // the "battle ..." line the game has, as far as the launcher knows

// the battles' game, for Online and Offline Battle, the maps' pictures and the level editor (Story Mode's is another program:
// story_game.h). Its file is TeamBuddiesEU (the plain name was the USA disc's game, now another copy of this launcher:
// tools/package_*.sh)
static std::wstring game_name() {
    std::wstring name = plat::kGameExe;
    const size_t dot = name.rfind(L'.');
    name.insert(dot == std::wstring::npos ? name.size() : dot, L"EU");
    return name;
}

// what Play and the level editor say when the disc's game is not in the folder
static std::wstring game_missing() {
    return TF(L"{0} is missing from this folder.", {game_name()});
}

// The launcher's song (music.h): while a game shows, it is silent. A room's game that waits unseen (s_room, not playing) leaves it on.
static bool s_music_ready; // the window is up: opening the sound device must not hold it back
static void music_follow() {
    if (!s_music_ready) return;
    const bool game = s_game && (!s_room || s_rv.playing);
    music_want(g_settings.launcher_music && !game, g_settings.launcher_music_volume / 100.0f);
}

// The Discord status (shared/discord_ipc.h) while the launcher shows; while a game does, it is the game's own (game/app/discord.cpp),
// whose time goes on from this one's (--since). A room's game that waits unseen leaves it here, as the song.
static long long s_since; // the launcher opened then; 0: no status in this run (test harness)
static void discord_status(std::string& what, std::string& more) {
    const auto of = [](int n, int most) { return std::to_string(n) + " of " + std::to_string(most) + " players"; };
    if (s_room ? s_rv.solo : s_page == 5) { what = "Offline Battle"; more = "Getting a battle ready"; }
    else if (s_room) { // never the room's code: a private room stays private
        what = s_rv.quick ? "Online, Quick Match" : "In an online room";
        if (s_rv.between) more = "Between two battles, " + std::to_string(s_rv.players) + " players";
        else if (s_rv.stage == 4) more = "Waiting to start, " + of(s_rv.count, s_rv.slots);
        else if (s_rv.stage == 5) more = "The battle is starting";
        else more = s_rv.quick ? "Looking for players" : "Connecting";
    } else if (level_editor_open()) { what = "In the level editor"; more = "Making a map"; }
    else {
        what = "In the launcher";
        if (s_page == 3) more = "Looking at the online rooms";
        else if (s_page == 4 || s_page == 6) more = "Browsing the maps";
        else if (s_page == 8) more = "Looking at the weapons";
    }
}
static void discord_follow() {
    if (!s_since) return;
    if (!g_settings.discord || (s_game && (!s_room || s_rv.playing))) { discord_ipc_hide(); return; }
    std::string what, more;
    discord_status(what, more);
    discord_ipc_show(what, more);
    discord_ipc_log(); // the launcher keeps no log of it
}

// What the disc gives is made in the background, never while a game shows or this version's files are being replaced: the
// voices first, which take less than a minute and which the game may be reading, then Story Mode's game
static void disc_follow() {
    const std::wstring cue = plat::from_ini_path(g_settings.disc);
    const bool may_work = s_disc.state == 1 && s_update != UPD_INSTALLING && s_update != UPD_RESTARTING;
    buddy_voices_follow(cue, may_work && !s_game);
    story_game_follow(cue, may_work && buddy_voices_over() && !(s_game && (!s_room || s_rv.playing)));
}

// whether battles can be drawn here is asked while no game shows
static void graphics_follow() {
    if (frame::phone()) { graphics_check_set(GRAPHICS_FINE); return; } // it is installed only where they can
    graphics_check_follow(s_dir + game_name(), s_dir, !s_game && s_update != UPD_INSTALLING && s_update != UPD_RESTARTING);
}

// no game is open, and the games' files are not being swapped
static bool may_start() { return !s_game && s_update != UPD_INSTALLING && s_update != UPD_RESTARTING; }

// what Story Mode needs of the disc: one like Team Buddies, though the check may have missed it
static bool story_has_disc() { return s_disc.state == 1 || (s_disc.state == 2 && !s_disc.old && story_game_state() == STORY_READY); }

static bool s_story_runs; // the game running is Story Mode's
static void run_game(const std::wstring& exe, const std::vector<std::string>& args, bool hide) {
    save();
    // let the game own the controllers while it runs
    pads_have(false);
    std::wstring err;
    online_list_stop(); // the game asks the server itself
    plat::text_input(false);
    if (!plat::start_game(exe, s_dir, args, err, hide)) {
        snack(TF(L"Couldn't start the game ({0}).", {err}));
        pads_have(true);
        return;
    }
    s_game = true;
    music_follow();
    discord_follow();
    disc_follow();
    ui::close_popup();
}

// The battles' game. args: the room to open or go to; hide: the launcher hides at once
static void start(const std::vector<std::string>& args, bool hide) {
    if (!may_start()) return;
    const std::wstring exe = s_dir + game_name();
    if (!exists(exe)) { snack(game_missing()); return; }
    if (graphics_notice_stops_battle()) return;
    std::vector<std::string> all = args; // online, the game's room says which version it is
    if (!s_version.empty()) { all.push_back("--version"); all.push_back(plat::to_utf8(s_version)); }
    if (s_since) { all.push_back("--since"); all.push_back(std::to_string(s_since)); }
    s_story_runs = false;
    run_game(exe, all, hide);
}

// Story Mode's game, told where the settings and the saves are: the launcher's folder, as the battles' game
static void play_story() {
    if (!may_start() || !story_has_disc() || story_game_state() != STORY_READY) return;
    std::string dir;
    if (!plat::to_ini_path(s_dir, dir)) {
        snack(T(L"The story can't open this folder: its name has unusual characters. Move Team Buddies to a folder with a plain name."));
        return;
    }
    s_story_runs = true;
    run_game(story_game_program(), {"--story", dir}, true);
}

static bool s_stopped;      // the room's game was ended from here: it did not answer
static void back_ask_look();
static std::string s_ed_weapon;   // the weapon the workshop opens on
static std::string s_solo_want; // a custom level the solo room opens with (the Maps page's Play), by id
static void game_exited(int code) {
    s_game = false;
    const bool stopped = s_stopped;
    if (s_stopped) { s_stopped = false; code = 0; }
    std::string bye; // an online session from here: why it ended, as the game said
    if (s_room) { room_link_poll(s_rv); bye = room_bye(); }
    room_ended();
    const bool story_hd = g_settings.story_hd;
    const int story_renderer = g_settings.story_renderer;
    const bool music = g_settings.launcher_music;
    const int music_volume = g_settings.launcher_music_volume;
    const int language = g_settings.language, problem_reports = g_settings.problem_reports;
    settings_load(s_ini); // the game saves hotkey changes (F2-F11) on exit
    if (g_settings.launcher_music != music || g_settings.launcher_music_volume != music_volume || g_settings.language != language ||
        g_settings.story_hd != story_hd || g_settings.story_renderer != story_renderer || g_settings.problem_reports != problem_reports) { // switched while the game was open: it wrote them as they were
        g_settings.launcher_music = music;
        g_settings.launcher_music_volume = music_volume;
        g_settings.language = language;
        g_settings.story_hd = story_hd;
        g_settings.story_renderer = story_renderer;
        g_settings.problem_reports = problem_reports;
        save();
    }
    problem_reports::game_ended(s_story_runs, code, stopped);
    pads_have(true);
    refresh_all();
    plat::game_ended();
    if (code == 0 && !bye.empty()) {
        std::wstring w = said(bye);
        if (!w.empty()) w[0] = (wchar_t)towupper(w[0]);
        snack(T(L"The online session ended: ") + w + L".");
    }
    if (graphics_notice_game_ended(code)) back_ask_look();
    else if (code != 0) {
        snack(TF(L"The game quit with an error (code {0}). {1} has the details.",
                 {std::to_wstring((unsigned)code), (s_story_runs ? L"story" + std::wstring(1, plat::kSep) : L"") + L"teambuddies.log"}));
        back_ask_look();
    }
}

// ---------------------------------------------------------------- patch notes (CHANGELOG.md, embedded)
struct NoteLine { int kind; std::wstring text; }; // 0 version, 1 section, 2 bullet, 3 paragraph
static std::vector<NoteLine> s_notes;

static std::wstring strip_md(std::wstring s) {
    std::wstring o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == L'`') continue;
        if (s[i] == L'*' && i + 1 < s.size() && s[i + 1] == L'*') { i++; continue; }
        o += s[i];
    }
    return o;
}

// CHANGELOG-style markdown (## version, ### section, - bullet, paragraphs) as lines to draw; version: the first
// "## 0.2.0 - ..." heading is this build's (the CHANGELOG's own, not a release's notes)
static void parse_notes(const std::wstring& all, std::vector<NoteLine>& out, bool version) {
    size_t p = 0;
    bool joined = false; // the line before was text of the same paragraph (no blank line since)
    while (p <= all.size()) {
        size_t e = all.find(L'\n', p);
        std::wstring ln = all.substr(p, e == std::wstring::npos ? std::wstring::npos : e - p);
        p = e == std::wstring::npos ? all.size() + 1 : e + 1;
        while (!ln.empty() && (ln.back() == L'\r' || ln.back() == L' ')) ln.pop_back();
        const bool follows = joined;
        joined = false;
        if (ln.empty() || ln.rfind(L"# ", 0) == 0) continue;
        if (follows && ln[0] != L'#' && ln.rfind(L"- ", 0) != 0) { // a paragraph wrapped over several lines
            out.back().text += L" " + strip_md(ln);
            joined = true;
            continue;
        }
        if (version && ln.rfind(L"## ", 0) == 0 && s_version.empty() && ln.size() > 3 && iswdigit(ln[3])) // "## 0.2.0 - 2026-10-31"
            s_version = ln.substr(3, ln.find(L' ', 3) == std::wstring::npos ? std::wstring::npos : ln.find(L' ', 3) - 3);
        if (ln.rfind(L"## ", 0) == 0) out.push_back({0, ln.substr(3)});
        else if (ln.rfind(L"### ", 0) == 0) out.push_back({1, ln.substr(4)});
        else if (ln.rfind(L"- ", 0) == 0) out.push_back({2, strip_md(ln.substr(2))});
        else if (ln.rfind(L"  ", 0) == 0 && !out.empty() && out.back().kind == 2) {
            size_t a = ln.find_first_not_of(L' ');
            out.back().text += L" " + strip_md(ln.substr(a));
        } else {
            out.push_back({3, strip_md(ln)});
            joined = true;
        }
    }
}

static void load_notes() { parse_notes(plat::from_utf8(plat::changelog()), s_notes, true); }

// ---------------------------------------------------------------- updates (update.cpp / update_linux.cpp)
// The check runs when the launcher opens (check_updates in the ini) and from the side bar; an install from the
// update card. Each runs on a worker thread that posts its result; the install's progress is polled for the bar.
static std::wstring s_update_raw_tag;          // the newer release's tag as GitHub has it ("v0.3.0")
static std::wstring s_update_error;            // why an install failed
static std::wstring s_worker_tag, s_worker_err; // a worker's answer, written before it posts, read after
static UpdateProgress s_progress;
static bool s_update_quiet;  // the check at start: offline is no news, only a check the player asked for says so
static bool s_update_auto;   // test harness (TB_UPDATE_AUTO): install what the check finds, then close
static std::string s_worker_notes;  // the check's notes (the CHANGELOG's, else the release's; UTF-8), as s_worker_tag
static std::wstring s_update_notes; // the newer release's notes, for the pop-up ("" if GitHub had none)
static void update_dialog_open();   // the pop-up the check at start opens (drawn further down)
static int s_cleanup_tries;  // after an update: the old launcher may still be closing, its files go a moment later

static int run_check() {
    std::wstring tag, err;
    std::string notes;
    int result = UPD_FAILED;
    if (update_latest(tag, err, &notes, s_version))
        result = !tag.empty() && update_newer(tag, s_version) ? UPD_AVAILABLE : UPD_LATEST;
    s_worker_tag = tag;
    s_worker_err = err;
    s_worker_notes = notes;
    update_log(L"check: latest '%ls' (this is %ls) %ls", tag.c_str(), s_version.c_str(), err.c_str());
    return result;
}

static void check_worker() { plat::post(MSG_UPDATE_CHECKED, run_check()); }

static void install_worker() {
    std::wstring err;
    const bool ok = update_install(s_dir, s_update_raw_tag, s_progress, err);
    s_worker_err = err;
    if (!ok) update_log(L"install failed: %ls", err.c_str());
    plat::post(MSG_UPDATE_INSTALLED, ok);
}

static void check_updates(bool quiet = false) {
    if (s_update == UPD_CHECKING || s_update == UPD_INSTALLING || s_update == UPD_RESTARTING) return;
    s_update = UPD_CHECKING;
    s_update_quiet = quiet;
    if (!plat::run_thread(check_worker)) s_update = quiet ? UPD_IDLE : UPD_FAILED;
    plat::redraw();
}

static void install_update() {
    if (s_update != UPD_AVAILABLE && s_update != UPD_INSTALL_FAILED) return;
    s_update = UPD_INSTALLING;
    s_update_error.clear();
    s_progress.phase = UPH_DOWNLOAD;
    s_progress.done = s_progress.total = 0;
    if (plat::run_thread(install_worker)) plat::set_timer(TIMER_PROGRESS, 100); // redraws the progress bar
    else {
        s_update = UPD_INSTALL_FAILED;
        s_update_error = T(L"couldn't start the download");
    }
    plat::redraw();
}

static void update_checked(int result) {
    s_update = result == UPD_FAILED && s_update_quiet ? UPD_IDLE : result;
    if (result == UPD_AVAILABLE) {
        s_update_raw_tag = s_worker_tag;
        s_update_tag = s_worker_tag.size() > 1 && (s_worker_tag[0] == L'v' || s_worker_tag[0] == L'V') ? s_worker_tag.substr(1) : s_worker_tag;
        s_update_notes = plat::from_utf8(s_worker_notes);
        // the check at start asks once (the side bar's check does not), unless this version was skipped: the card
        // still offers it
        if (s_update_quiet && !s_update_auto) {
            if (plat::to_utf8(s_update_raw_tag) != g_settings.update_skip) update_dialog_open();
            else update_log(L"popup: %ls was skipped, not shown", s_update_raw_tag.c_str());
        }
    }
    if (s_update_auto) {
        if (result == UPD_AVAILABLE) install_update();
        else plat::close();
    }
    plat::redraw();
}

static void open_release() { plat::open_url(update_release_page(s_update_raw_tag)); }

// the new files are in place: start the new launcher (it deletes the old files) and close this one
static void restart_updated() {
    if (plat::restart_updated(s_dir)) { plat::quit(); return; }
    s_update = UPD_LATEST;
    snack(T(L"Updated. Open the launcher again to use the new version."));
}

static void update_installed(bool ok) {
    plat::kill_timer(TIMER_PROGRESS);
    if (ok) {
        s_update = UPD_RESTARTING;
        restart_updated();
        return;
    }
    s_update = UPD_INSTALL_FAILED;
    s_update_error = s_worker_err;
    if (!s_update_error.empty()) s_update_error[0] = (wchar_t)towupper(s_update_error[0]);
    if (s_update_auto) plat::close();
    plat::redraw();
}

static void cleanup_tick() {
    if (!s_cleanup_tries) return;
    const bool clean = update_cleanup(s_dir);
    if (clean || --s_cleanup_tries == 0) {
        s_cleanup_tries = 0;
        update_log(L"cleanup %ls", clean ? L"done" : L"left files behind");
        if (s_update_auto) plat::close();
    }
}

// ---------------------------------------------------------------- drawing: shared pieces
enum Ids { // widget ids (segmented buttons use id*32+segment, keep these below 1000)
    ID_MIN = 1, ID_CLOSE, ID_SAVES, ID_SEAT, // ID_SEAT + 0..3: the Offline Battle page's four players
    ID_NAV = 10, ID_TABS = 20, ID_RESET = 30, ID_CHOOSE, ID_PLAY, ID_DISC_ROW,
    ID_RENDERER = 40, ID_SCALE, ID_TRUECOLOR, ID_TEXFILTER, ID_VSYNC, ID_FRAMERATE, ID_AA, ID_RECOMMEND,
    ID_STORY_HD = 48, ID_AICLEAR,
    ID_DISPLAY = 50, ID_WINSIZE, ID_ASPECT, ID_SCALING, ID_WIDESCREEN, ID_SHOWFPS, ID_FSRES, ID_HUDSCALE, ID_LAUNCHER_SIZE, ID_LAUNCHER_FULL,
    ID_INTRO = 60, ID_CPU, ID_VOLUME, ID_LAUNCHER_SOUNDS, ID_DISCORD, ID_SMOOTH, ID_LANGUAGE,
    ID_STORY_BAR = 66, ID_STORY_RETRY, ID_STORY_COPY, ID_SSAA,
    ID_TOUCH_CONTROLS = 69, ID_ICONS = 70, ID_VIBRATION, ID_ANALOG, ID_MOUSE_AIM, ID_AIM_ASSIST, ID_MOVE_TO_AIM, ID_ONLINE_CHAT, ID_VIEW_DISTANCE, ID_VIEW_DISTANCE_LARGE,
    ID_UPDATE = 80, ID_UPDATE_AUTO, ID_UPDATE_PAGE, ID_UPDATE_BAR,
    ID_DISCORD_LINK = 86, ID_FACEBOOK_LINK,
    ID_BIND_DEV = 90, ID_BIND_MODERN, ID_BIND_CLASSIC, ID_BIND = 100, // ID_BIND + action * 8 + 0/1: key slots, 2/3: their clear buttons, 4: controller
    ID_ONLINE = 800, ID_ONL_QUICK, ID_ONL_PUBLIC, ID_ONL_PRIVATE, ID_ONL_JOIN, ID_ONL_CODE, ID_ONL_NAME, ID_ONL_COUNTRY,
    ID_ONL_ROOM = 810, // + 0..11: the listed rooms' Join buttons
    ID_ONL_START = 830, ID_ONL_LEAVE, ID_ONL_EMOTE, // ID_ONL_EMOTE + 0..3: quick chat
    ID_ONL_CHAT = 836, ID_ONL_SEND, ID_ONL_COPY,                  // the room's typed chat
    ID_BT_TYPE = 840, ID_BT_MAP, ID_BT_LIMIT, ID_BT_TOYS, ID_BT_RADAR, ID_BT_STATS, ID_BT_REFEREE, ID_BT_ORDERS, ID_BT_BUDDIES, // the host's battle and rules
    ID_ADVICE_TAKE, ID_ADVICE_CLOSE, // the advice on the referee
    ID_MAPS = 860, ID_MAPS_ADD, ID_MAPS_FOLDER, ID_MAPS_LIST, ID_MAPS_WHICH, ID_MAPS_ORDER, ID_PICK_ORDER, ID_SITE_LINK, ID_GAME_REPO, ID_EDITOR_REPO, ID_ROOM_CPUS, ID_SOLO_HUMANS, ID_PICK_CLOSE, ID_BT_TILE, ID_TOYS_CLOSE,
    ID_ED_OPEN = 880, ID_ED_STOP, ID_ED_UPDATE, ID_ED_BAR, ID_ED_NEW, ID_ED_EMPTY, ID_ED_RANDOM, ID_ED_AI,
    ID_MAPS_ROW = 2000, // + 4 * row: Remove, its confirmation, Play, Edit
    ID_MAPS_SHARE = 30000, // + row
    ID_WPN_OPEN = 940, ID_WPN_ADD, ID_WPN_FOLDER, ID_WPN_TAB, ID_SET_NEW, ID_SET_CLOSE, ID_SET_SAVE, ID_SET_NAME, ID_SET_TOY_CLOSE, ID_SET_AS_MAP, ID_SET_PADS, ID_SET_FIND, ID_SET_FIND_CLEAR,
    ID_WPN_ROW = 40000, // + 4 * row: Edit, Remove, and Remove's two answers
    ID_SET_ROW = 50000, // + 4 * row: the same for the sets
    ID_SET_SLOT = 60000, // + slot: the set editor's twelve
    ID_SET_SUPER = 60100, // + slot: to the super version of its toy, and back
    ID_SET_TOY = 61000, // + place in the list: the toys to choose from
    ID_TOYS_MORE = 62000, // + tile: what a tile of the toys picker has at its end, Edit or Copy
    ID_PICK_TILE = 1000, // + map: the map picker's tiles
    ID_STARS_CLOSE = 1200, ID_STARS_NONE, ID_BT_STARS,
    ID_STARS_ROW = 1210, // + 6 * the team + the stars, 0 to 5: 72 of them
    ID_TOYS_TILE = 1100, // + choice: the toys picker's tiles
    ID_DLG = 900, ID_DLG_SKIP, ID_DLG_LATER, ID_DLG_UPDATE, ID_DLG_NOTES, // the update pop-up
    // 920 to 923: graphics_notice.cpp; 930 and 931: disc_question.cpp; 932 to 937: problem_question.cpp
    ID_REPORTS = 938, ID_REPORTS_READ,
    ID_BACK_ASK = 924, // + 1 and 2, its answers: the pop-up that asks whether to go back to the match
    ID_KICK_ASK = 927, // + 1 and 2: the one that asks whether to put a player out of the room
    ID_KICK = 1300,    // + seat
    ID_KICKED = 1310,  // + 1: the one that tells a player that the host put them out
    ID_HD = 910, ID_ROOM_TAB = 912, ID_MAX = 916, ID_MUSIC, ID_MUSIC_VOLUME,                                                          // the footer's HD switch, the story's
};

static float page_room_w() { return ui::W - frame::menu_w() - frame::edges().right; }
static float content_w() { return std::min(page_room_w() - (frame::phone() ? 56 : 80), 980.0f); } // on a large window: a column in the middle
static float content_x() { return frame::menu_w() + (page_room_w() - content_w()) / 2; }

// bottom of the navigation rail: this build's version, and the update check; a newer release shows as a
// board with the way to get it
static void update_panel() {
    using namespace ui;
    const float bottom = H - frame::foot_h() - 58; // the account's card is below
    const std::wstring date = plat::from_utf8(__DATE__); // "Nov  1 2026"
    const std::wstring ver = (s_version.empty() ? L"" : L"v" + s_version + L" · ") +
                             TF(L"built {0} {1} {2}", {T(date.substr(0, 3).c_str()), date.substr(date[4] == L' ' ? 5 : 4, date[4] == L' ' ? 1 : 2), date.substr(7)});
    const bool card = s_update == UPD_AVAILABLE || s_update == UPD_INSTALLING || s_update == UPD_RESTARTING || s_update == UPD_INSTALL_FAILED;
    if (!card) text(ver, {28, bottom - 32, frame::menu_w() - 40, 20}, F_BODY_SMALL, col::alpha(col::on_surface_variant, 0.7f)); // a card needs its room
    if (s_update == UPD_AVAILABLE) {
        Rc c = {16, bottom - 114, frame::menu_w() - 32, 106};
        look::board(c);
        text(TF(L"Version {0} is out", {s_update_tag}), {c.x + 16, c.y + 8, c.w - 32, 24}, F_LABEL, col::on_surface);
        text(s_version.empty() ? T(L"A newer version") : TF(L"You have {0}", {s_version}), {c.x + 16, c.y + 32, c.w - 32, 20}, F_BODY_SMALL, col::on_surface_variant);
        if (button_tertiary(ID_UPDATE, {c.x + 16, c.y + 60, c.w - 32, 36}, T(L"Update now"), ic::download)) install_update();
        return;
    }
    if (s_update == UPD_INSTALLING || s_update == UPD_RESTARTING) {
        // M3 linear progress: the download's share, then full while the files are checked and swapped
        Rc c = {16, bottom - 100, frame::menu_w() - 32, 92};
        look::board(c);
        const int phase = s_progress.phase;
        const long long done = s_progress.done, total = s_progress.total;
        std::wstring title = s_update == UPD_RESTARTING ? T(L"Installed ") : phase == UPH_DOWNLOAD ? T(L"Downloading ") : T(L"Installing ");
        text(title + s_update_tag, {c.x + 16, c.y + 10, c.w - 32, 24}, F_LABEL, col::on_surface);
        float share = s_update == UPD_RESTARTING || phase != UPH_DOWNLOAD ? 1.0f : total > 0 ? (float)std::min(1.0, (double)done / total) : 0.0f;
        look::bar({c.x + 16, c.y + 38, c.w - 32, 14}, 0, anim(ID_UPDATE_BAR, share, 12));
        std::wstring detail;
        if (s_update == UPD_RESTARTING) detail = T(L"Restarting…");
        else if (phase == UPH_CHECK) detail = T(L"Checking the files");
        else if (phase == UPH_REPLACE) detail = T(L"Replacing the files");
        else if (total > 0) detail = mb_of(done, total);
        else detail = mb_text(done);
        text(detail, {c.x + 16, c.y + 58, c.w - 32, 20}, F_BODY_SMALL, col::on_surface_variant);
        return;
    }
    if (s_update == UPD_INSTALL_FAILED) {
        // nothing was changed: try again, or take the release by hand
        Rc c = {16, bottom - 152, frame::menu_w() - 32, 148}; // the navigation ends right above
        look::board(c);
        text(T(L"Update failed"), {c.x + 16, c.y + 4, c.w - 32, 24}, F_LABEL, col::error);
        text(s_update_error + T(L". Your files are unchanged."), {c.x + 16, c.y + 25, c.w - 32, 57}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
        if (button_tonal(ID_UPDATE, {c.x + 16, c.y + 83, c.w - 32, 32}, T(L"Try again"), ic::sync)) install_update();
        if (button_text(ID_UPDATE_PAGE, {c.x + 16, c.y + 115, c.w - 32, 32}, T(L"Get it from GitHub"), ic::download)) open_release();
        return;
    }
    const bool busy = s_update == UPD_CHECKING;
    const std::wstring label = busy ? T(L"Checking…") : T(L"Check for updates");
    if (button_text(ID_UPDATE, {16, bottom - 90, text_width(label, F_LABEL) + 18 + 8 + 32, 36}, label, ic::sync, !busy)) check_updates();
    if (s_update == UPD_LATEST)
        text(T(L"You're up to date"), {28, bottom - 50, frame::menu_w() - 40, 20}, F_BODY_SMALL, col::success);
    else if (s_update == UPD_FAILED) text(T(L"Couldn't reach GitHub"), {28, bottom - 50, frame::menu_w() - 40, 20}, F_BODY_SMALL, col::error);
}

static void maps_scan(); // the Maps page
static AccountApp account_app();

// the ground of s_page
static void weapons_scan();   // the Weapons page's list
static void page_weapons();
static look::Ground page_ground() {
    static const look::Ground g[] = {look::G_DIRT, look::G_STONE, look::G_STONE, look::G_HEDGE, look::G_PLAN, look::G_GRASS, look::G_SEA, look::G_STONE, look::G_PLAN};
    return g[std::clamp(s_page, 0, 8)];
}

// The side bar's sections, as it lists them: s_page's value for each
static const int kSections[] = {3, 5, 4, 8, 6, 0, 1, 2};
// Story Mode is a computer's: its game is made there, from the player's disc
static bool has_section(int page) { return page != 0 || !frame::phone(); }
static void go_page(int page) {
    s_page = page;
    s_notes_scroll = 0;
    ui::close_popup();
    if (s_page == 4 || s_page == 6) maps_scan();
    if (s_page == 8) weapons_scan();
    community_leave();
    account_leave();
    ui::request_frame();
}
// The section before or after this one (a controller's shoulder buttons), the selection with it
static void go_section(int step) {
    std::vector<int> all;
    for (const int page : kSections) if (has_section(page)) all.push_back(page);
    const int count = (int)all.size(), at = (int)(std::find(all.begin(), all.end(), s_page) - all.begin());
    const int to = at == count ? 0 : std::clamp(at + step, 0, count - 1);
    if (all[(size_t)to] != s_page) go_page(all[(size_t)to]);
    ui::select(ID_NAV + all[(size_t)to]);
}

static void go_account() {
    s_page = 7;
    ui::close_popup();
    community_leave();
    account_leave();
    ui::request_frame();
}
// a section's news, in numbers: the player's maps that wait for them
static void waiting_mark(int waiting, Rc r) {
    ui::fill(r, col::tertiary_container, 10);
    ui::text(std::to_wstring(waiting), r, F_LABEL_SMALL, col::on_tertiary_container, A_CENTER);
}

// A phone's menu: every section in one column, a picture with its name under it, each as tall as a finger needs
static void phone_menu() {
    using namespace ui;
    const struct { const wchar_t* label; const char* art; int page; } items[] = {
        {T(L"Online"), "online", 3}, {T(L"Offline"), "offline", 5}, {T(L"Maps"), "maps", 4}, {T(L"Weapons"), "weapons", 8},
        {T(L"Community"), "community", 6}, {T(L"Settings"), "settings", 1}, {T(L"Patch notes"), "notes", 2}, {T(L"Account"), nullptr, 7}};
    const int count = (int)(sizeof items / sizeof items[0]);
    const float left = frame::edges().left + 6, w = frame::menu_w() - left, pitch = (H - 12) / count;
    const auto place = [&](int i) { return Rc{left, 6 + pitch * (float)i, w, pitch - 2}; };
    Rc chosen;
    for (int i = 0; i < count; i++) if (items[i].page == s_page) chosen = place(i);
    look::land(chosen, frame::menu_w(), frame::foot_h());
    for (int i = 0; i < count; i++) {
        const auto& it = items[i];
        const Rc r = place(i), pic = {r.x + (r.w - 46) / 2, r.y + 4, 46, r.h - 29};
        const bool sel = it.page == s_page;
        if (sel) look::use_ground();
        else look::use_night();
        if (!sel) state_layer(r, ID_NAV + it.page, col::on_surface, 12);
        if (it.art) look::art(it.art, pic);
        else look::buddy(account_kind() == ACC_PLAYER ? 0 : account_kind() == ACC_GUEST ? 1 : -1, pic);
        text(it.label, {r.x, r.b() - 24, r.w, 18}, F_LABEL_SMALL, col::on_surface, A_CENTER);
        if (const int waiting = it.page == 6 ? community::waiting_for_update() : 0) waiting_mark(waiting, {pic.r() - 4, r.y + 4, 24, 20});
        if (!clicked(ID_NAV + it.page, r) || sel) continue;
        if (it.page != 7) go_page(it.page);
        else if (!s_room) go_account();
    }
}

static void nav() {
    using namespace ui;
    if (frame::phone()) { phone_menu(); return; }
    // what the launcher is for first and larger, the rest under a line; page: s_page's value for it
    struct Item { const wchar_t* label; const char* art; int page; bool main; } items[] = { // in kSections' order
        {T(L"Online"), "online", 3, true}, {T(L"Offline Battle"), "offline", 5, true}, {T(L"Maps"), "maps", 4, true},
        {T(L"Weapons"), "weapons", 8, true}, {T(L"Community"), "community", 6, true},
        {T(L"Story Mode"), "story", 0, false}, {T(L"Settings"), "settings", 1, false}, {T(L"Patch notes"), "notes", 2, false}};
    // it ends above update_panel()'s cards: a low window has it tighter
    const float roomy = std::clamp((H - kWinH) / 84.0f, 0.0f, 1.0f), main_pitch = std::round(36 + 6 * roomy), main_h = main_pitch - 1,
                other_pitch = std::round(26 + 4 * roomy), other_h = other_pitch - 1, main_y = std::round(110 + 6 * roomy);
    const Rc account = {12, H - frame::foot_h() - 64, frame::menu_w() - 12, 54};
    float y = main_y;
    const int count = (int)(sizeof items / sizeof items[0]);
    int first_other = 0;   // the first under the line
    while (items[first_other].main) first_other++;
    Rc rects[sizeof items / sizeof items[0]], at = account;
    for (int i = 0; i < count; i++) {
        if (i && items[i - 1].main && !items[i].main) y += std::round(10 + 4 * roomy);
        rects[i] = {12, y, frame::menu_w() - 12, items[i].main ? main_h : other_h};
        y += items[i].main ? main_pitch : other_pitch;
        if (items[i].page == s_page) at = rects[i];
    }
    look::land(at, frame::menu_w(), frame::foot_h()); // the page's ground comes out to its item
    look::use_night();
    look::art("logo", {12, 6, 224, 98});
    line(32, rects[first_other].y - 5.5f - 2 * roomy, frame::menu_w() - 32, rects[first_other].y - 5.5f - 2 * roomy, col::outline_variant, 2);
    for (int i = 0; i < count; i++) {
        const Item& it = items[i];
        const Rc r = rects[i];
        const bool sel = s_page == it.page;
        if (sel) look::use_ground();
        else state_layer({r.x, r.y, r.w - 12, r.h}, ID_NAV + it.page, col::on_surface, 12);
        const float pic = it.main ? 34.0f : 22.0f;
        look::art(it.art, {r.x + 30 - 20, r.y + (r.h - pic) / 2, 40, pic});
        text(it.label, {r.x + 60, r.y, r.w - 64, r.h}, it.main ? F_HEAD : F_LABEL, col::on_surface);
        if (const int waiting = it.page == 6 ? community::waiting_for_update() : 0) waiting_mark(waiting, {r.r() - 46, r.y + (r.h - 20) / 2, 24, 20});
        if (sel) look::use_night();
        if (clicked(ID_NAV + it.page, r) && !sel) go_page(it.page);
    }
    if (account_card(account, s_page == 7) && s_page != 7 && !s_room) go_account();
    // the project's pages, in the browser: smaller, in a box of their own (the card of a failed update needs the room)
    if (s_update != UPD_INSTALL_FAILED) {
        const float row = std::round(24 + 3 * roomy), pad = std::round(3 + 4 * roomy), head = roomy == 1 ? 22.0f : 0.0f;
        const Rc box = {16, y + std::round(2 + 8 * roomy), frame::menu_w() - 32, 2 * pad + head + 3 * row};
        fill(box, 0x33000820, 12);
        stroke(box, col::outline_variant, 12, 1);
        const float x = box.x + 6, w = box.w - 12, half = 96;
        y = box.y + pad;
        if (head) text(T(L"On the web"), {box.x + 14, y, w, head}, F_LABEL_SMALL, col::on_surface_variant);
        y += head;
        const auto link = [&](int id, Rc r, const wchar_t* name, const wchar_t* url) {
            state_layer(r, id, col::on_surface, 8);
            text(name, {r.x + 32, r.y, r.w - 32, r.h}, F_LABEL_SMALL, col::on_surface);
            if (clicked(id, r)) plat::open_url(url);
        };
        const Rc site = {x, y, w, row};
        link(ID_SITE_LINK, site, T(L"Website"), kSiteUrl);
        icon(ic::globe, {x + 8, y, 18, row}, col::tertiary);
        icon(ic::external, {site.r() - 26, y, 18, row}, col::on_surface_variant);
        y += row;

        const Rc r = {x, y, half, row}; // Discord: a speech bubble (neither icon font has one here)
        link(ID_DISCORD_LINK, r, L"Discord", kDiscordUrl);
        const float bx = r.x + 8, by = r.y + (r.h - 15) / 2;
        fill({bx, by, 18, 12}, col::tertiary, 4);
        for (int i = 0; i < 4; i++) line(bx + 4 + i, by + 11, bx + 4, by + 16 - i, col::tertiary, 1.5f); // its tail
        for (float dx : {5.0f, 9.0f, 13.0f}) circle(bx + dx, by + 6, 1.3f, col::on_tertiary);

        const Rc f = {x + half, y, w - half, row}; // Facebook: an f in a disc
        link(ID_FACEBOOK_LINK, f, L"Facebook", kFacebookUrl);
        circle(f.x + 17, f.y + f.h / 2, 9, col::tertiary);
        text(L"f", {f.x + 7, f.y, 20, f.h}, F_LABEL, col::on_tertiary, A_CENTER);
        y += row;

        icon(ic::code, {x + 8, y, 18, row}, col::tertiary); // GitHub: a button for each of the two
        text(L"GitHub", {x + 32, y, 60, row}, F_LABEL_SMALL, col::on_surface);
        const struct { int id; const wchar_t *name, *url; } repos[] = {{ID_GAME_REPO, T(L"Game"), kGameRepoUrl}, {ID_EDITOR_REPO, T(L"Editor"), kEditorRepoUrl}};
        float gx = x + half - 4;
        for (const auto& g : repos) {
            const Rc b = {gx, y + 1, text_width(g.name, F_LABEL_SMALL) + 18, row - 2};
            fill(b, 0x26FFFFFF, 8);
            state_layer(b, g.id, col::on_surface, 8);
            text(g.name, b, F_LABEL_SMALL, col::on_surface, A_CENTER);
            if (clicked(g.id, b)) plat::open_url(g.url);
            gx += b.w + 6;
        }
    }
    update_panel();
}

// The launcher's song: a switch, and beside it how loud. At 0% it is off as well: the switch brings the usual volume back
static void music_controls(Rc r) {
    using namespace ui;
    Settings& s = g_settings;
    const bool on = s.launcher_music && s.launcher_music_volume > 0;
    const Rc sw = {r.x, r.y, 36, r.h}, track = {sw.r() + 12, r.y, 84, r.h};
    fill(r, 0x99000820, r.h / 2); // dark enough for white on every ground
    state_layer(sw, ID_MUSIC, 0xFFFFFFFF, r.h / 2);
    icon(on ? ic::sound : ic::sound_off, {sw.x + 7, sw.y, 24, sw.h}, 0xFFFFFFFF);
    if (clicked(ID_MUSIC, sw)) {
        s.launcher_music = !on;
        if (s.launcher_music_volume == 0) s.launcher_music_volume = Settings{}.launcher_music_volume;
        save();
        request_frame();
    }
    static bool moved; // since the last save: one write per drag
    if (slider(ID_MUSIC_VOLUME, track, s.launcher_music_volume, 0, 100)) {
        s.launcher_music = moved = true; // who moves it wants to hear it
        request_frame();
    }
    if (moved && !held(ID_MUSIC_VOLUME)) { moved = false; save(); }
    text(std::to_wstring(s.launcher_music_volume) + L"%", {track.r() + 12, r.y, r.r() - track.r() - 22, r.h}, F_LABEL,
         on ? 0xFFFFFFFF : 0xB3FFFFFF, A_RIGHT);
}

static void title_bar() {
    using namespace ui;
    if (frame::phone()) return; // no window to move: the song's switch is in the settings
    look::use_ground();
    if (music_can()) music_controls({W - winsize::kTitleButtons + 4, 6, 196, 30}); // none on a PC without sound
    if (icon_button(ID_MIN, {W - 144, 0, 48, 40}, ic::minimize, kInk)) plat::minimize();
    if (icon_button(ID_MAX, {W - 96, 0, 48, 40}, plat::maximized() ? ic::restore : ic::maximize, kInk)) plat::maximize();
    if (icon_button(ID_CLOSE, {W - 48, 0, 48, 40}, ic::close, 0xFFC42B1C)) plat::close();
}

// How Story Mode is drawn: battles are always in the HD look. The story's game reads it when it starts, and draws that look only
// with the hardware renderer. Here, and in the settings' Story tab
static void story_look_changed() {
    if (g_settings.story_hd) g_settings.story_renderer = 1;
    save();
}
static bool story_hd() { return g_settings.story_hd && g_settings.story_renderer == 1; }
static void story_hd_switch(Rc r) {
    using namespace ui;
    fill(r, 0x26FFFFFF, 12);
    bool on = story_hd();
    const std::wstring name = T(L"Story in HD"), beta = L"BETA";
    const float x = r.x + 14, nw = text_width(name, F_TITLE);
    text(name, {x, r.y + 5, nw + 2, 22}, F_TITLE, col::on_surface);
    const Rc b = {x + nw + 8, r.y + 7, text_width(beta, F_LABEL_SMALL) + 14, 18};
    fill(b, col::primary, 6);
    text(beta, b, F_LABEL_SMALL, col::on_primary, A_CENTER);
    text(s_game && s_story_runs ? T(L"Counts from the next game you start") : on ? T(L"The new look, still in the works") : T(L"Off: as on the PlayStation"),
         {x, r.y + 27, r.w - 14 - 72, 20}, F_BODY_SMALL, col::on_surface_variant);
    if (!toggle(ID_HD, {r.r() - 12 - 54, r.y, 54, r.h}, on)) return;
    g_settings.story_hd = on;
    story_look_changed();
}

// the disc: on Story Mode's page how it is, and the story's look; on the others, which do without, only what it is for
// What the keys or the controller in use do right now, in a row that ends at right, as far left as `left` at most; returns its
// width. The signs are the controller's own (A and B, or Cross and Circle), or the keyboard's keys.
static float key_hints(float left, float right, float middle) {
    using namespace ui;
    const int icons = g_settings.button_icons; // 0 auto, 1 PlayStation, 2 Xbox, 3 keyboard
    const bool pad = icons == 0 ? s_pad_last : icons != 3;
    const bool ps = pad && (icons == 1 || (icons == 0 && pad_look() == PAD_LOOK_PLAYSTATION));
    // a sign is a word (A, L1, Esc) or a shape of ours: the fonts have no Cross, Circle, Square, Triangle or d-pad
    struct Hint { std::wstring sign, sign2, does; u32 colour; bool round; };
    const std::wstring cross = L"\x01", circle_ = L"\x02", square = L"\x03", triangle = L"\x04", dpad = L"\x05", arrows = L"\x06";
    std::vector<Hint> list;
    if (pad && ui::keyboard_open()) { // its keys, and the buttons that are keys of it
        list.push_back({ps ? cross : L"A", L"", T(L"Choose"), ps ? 0xFF5B8DEF : 0xFF2F9E44, true});
        list.push_back({ps ? square : L"X", L"", T(L"Erase"), ps ? 0xFFC65BB5 : 0xFF2E6FD9, true});
        if (ui::keyboard_has(L' ')) list.push_back({ps ? triangle : L"Y", L"", T(L"Space"), ps ? 0xFF2F9E8A : 0xFFD99A1C, true});
        list.push_back({ps ? circle_ : L"B", L"", T(L"Back"), 0xFFD9372A, true});
        list.push_back({ps ? L"Options" : L"Menu", L"", T(L"Done"), 0xFFF4F1E6, false});
    } else if (pad) {
        list.push_back({dpad, L"", T(L"Navigate"), 0xFFF4F1E6, false});
        list.push_back({ps ? cross : L"A", L"", T(L"Choose"), ps ? 0xFF5B8DEF : 0xFF2F9E44, true});
        list.push_back({ps ? circle_ : L"B", L"", T(L"Back"), 0xFFD9372A, true});
        if (!s_room && !ui::popup_open()) list.push_back({ps ? L"L1" : L"LB", ps ? L"R1" : L"RB", T(L"Section"), 0xFFF4F1E6, false});
    } else {
        list.push_back({arrows, L"", T(L"Navigate"), 0xFFF4F1E6, false});
        list.push_back({T(L"Enter"), L"", ui::keyboard_open() ? T(L"Done") : T(L"Choose"), 0xFFF4F1E6, false});
        list.push_back({L"Esc", L"", T(L"Back"), 0xFFF4F1E6, false});
    }
    const float sign_h = 26, gap = 22;
    const auto sign_w = [&](const std::wstring& sign) { return sign == arrows ? 88.0f : sign[0] < 32 ? sign_h : std::max(sign_h, text_width(sign, F_LABEL) + 14); };
    float width = 28;
    for (const Hint& h : list) width += sign_w(h.sign) + (h.sign2.empty() ? 0 : sign_w(h.sign2) + 4) + 8 + text_width(h.does, F_LABEL) + gap;
    width -= gap;
    if (right - width < left + 120) return 0; // no room beside what the footer says
    const Rc box = {right - width, middle - 20, width, 40};
    fill(box, 0xDD080E32, 20);
    stroke(box, 0xFF4A63C8, 20, 2);
    float x = box.x + 14;
    const auto sign = [&](const std::wstring& what, u32 colour, bool round) {
        const Rc r = {x, middle - sign_h / 2, sign_w(what), sign_h};
        fill(r, kInk, round ? sign_h / 2 : 7);
        fill(r.inset(2, 2), colour, round ? sign_h / 2 - 2 : 5);
        const u32 ink = colour == 0xFFF4F1E6 ? 0xFF1C1406 : 0xFFFFFFFF;
        const float cx = r.x + r.w / 2, cy = middle, a = 5; // a shape is 2a wide
        const auto arrow = [&](float ax, int dx, int dy) { // one of the four, its point towards dx, dy
            const float px = ax + dx * a, py = cy + dy * a;
            line(ax - dx * a, cy - dy * a, px, py, ink, 2);
            line(px, py, px - dx * 4 + dy * 4, py - dy * 4 + dx * 4, ink, 2);
            line(px, py, px - dx * 4 - dy * 4, py - dy * 4 - dx * 4, ink, 2);
        };
        if (what == cross) {
            line(cx - a, cy - a, cx + a, cy + a, ink, 2.5f);
            line(cx - a, cy + a, cx + a, cy - a, ink, 2.5f);
        } else if (what == circle_) stroke({cx - a - 1, cy - a - 1, 2 * a + 2, 2 * a + 2}, ink, a + 1, 2.5f);
        else if (what == square) stroke({cx - a, cy - a, 2 * a, 2 * a}, ink, 1, 2.5f);
        else if (what == triangle) {
            line(cx, cy - a - 1, cx + a + 1, cy + a - 1, ink, 2.5f);
            line(cx + a + 1, cy + a - 1, cx - a - 1, cy + a - 1, ink, 2.5f);
            line(cx - a - 1, cy + a - 1, cx, cy - a - 1, ink, 2.5f);
        } else if (what == dpad) {
            fill({cx - 3, cy - 8, 6, 16}, ink, 1.5f);
            fill({cx - 8, cy - 3, 16, 6}, ink, 1.5f);
        } else if (what == arrows) {
            arrow(r.x + 14, -1, 0);
            arrow(r.x + 34, 0, -1);
            arrow(r.x + 54, 0, 1);
            arrow(r.x + 74, 1, 0);
        } else text(what, r, F_LABEL, ink, A_CENTER);
        x += r.w;
    };
    for (const Hint& h : list) {
        sign(h.sign, h.colour, h.round);
        if (!h.sign2.empty()) { x += 4; sign(h.sign2, h.colour, h.round); }
        x += 8;
        const float w = text_width(h.does, F_LABEL);
        text(h.does, {x, middle - 12, w + 2, 24}, F_LABEL, 0xFFFFFFFF);
        x += w + gap;
    }
    return width + 16;
}

// The on-screen keyboard, and over it what the controller's buttons do there
static void keyboard_draw() {
    const Rc k = ui::keyboard();
    if (k.w > 0 && ui::selection_shows()) key_hints(k.x, k.r(), k.y - 30);
}

static void footer() {
    using namespace ui;
    if (frame::foot_h() == 0) return;
    Rc f = {0, H - frame::foot_h(), W, frame::foot_h()};
    look::use_night();
    const bool story = s_page == 0, have = s_disc.state == 1; // chosen: changing it is no longer the thing to do
    std::wstring t = s_disc.title, d = s_disc.detail;
    u32 dot = have ? col::success : col::error;
    if (!have && !story) {
        t = T(L"No disc needed here");
        d = T(L"Only Story Mode needs yours. With it, the Buddies speak in battles too.");
        dot = col::success;
    } else if (s_disc.state == 0) {
        t = T(L"No disc yet");
        d = T(L"Pick your Team Buddies .cue and you're good to go");
        dot = col::primary;
    }
    circle(36, f.y + f.h / 2, 5, dot);
    const std::wstring label = have ? T(L"Change disc") : T(L"Choose disc");
    const float cw = text_width(label, F_LABEL) + 18 + 8 + 48;
    const Rc b = {W - 28 - cw, f.y + 18, cw, 44};
    const Rc hd = {W - 28 - 170 - 312, f.y + 13, 312, 52}; // in one place, whatever the button says
    const float room = (story ? hd.x : b.x) - 52 - 20;
    const float hints = selection_shows() ? key_hints(52, (story ? hd.x : b.x) - 20, f.y + f.h / 2) : 0; // they take the room they need
    text(t, {52, f.y + 20, room - hints, 22}, F_TITLE, col::on_surface);
    text(d, {52, f.y + 42, room - hints, 20}, F_BODY_SMALL, col::on_surface_variant);
    if (story) story_hd_switch(hd);
    if ((have || !story) && button_outlined(ID_CHOOSE, b, label, ic::disc)) choose_disc(); // without, the story's board has it
}

static void snackbar() {
    using namespace ui;
    if (s_snack.empty() || plat::ticks_ms() > s_snack_until) return;
    float w = std::min(text_width(s_snack, F_BODY) + 32, W - frame::menu_w() - 48);
    Rc r = {frame::menu_w() + (W - frame::menu_w() - w) / 2, H - frame::foot_h() - 64, w, 48};
    look::plate(r, 0xFF1D3A9E, 0xFF0B2470, 12);
    text(s_snack, {r.x + 16, r.y, r.w - 32, r.h - 4}, F_BODY, 0xFFFFFFFF);
}

static void page_header(const wchar_t* title, const wchar_t* sub) {
    using namespace ui;
    look::use_ground();
    const float y = frame::title_y();
    text(title, {content_x(), y, content_w() - 140, 44}, F_HEADLINE, col::on_surface);
    if (frame::phone()) text(sub, {content_x(), y + 41, content_w(), 20}, F_BODY_SMALL, col::on_surface_variant); // one line
    else text(sub, {content_x(), y + 46, content_w() - 40, 40}, F_BODY, col::on_surface_variant, A_LEFT, true);
}

// The game's logo, which a computer has over its menu: on a phone the menu has no room for it, so it is at the right of the titles
// of the pages to play from, where there are no buttons
static void phone_logo() {
    if (frame::phone()) look::art("logo", {content_x() + content_w() - 64, 5, 64, 44});
}

// one settings row: title + supporting text on the left, the control's rect returned on the right
// refresh rate of the monitor the launcher is on (the game follows the one its own window is on)
static int monitor_hz() { return plat::monitor_hz(); }

static float settings_top() { return frame::phone() ? 114.0f : 180.0f; } // of the settings' board
static int s_rows = 6; // rows on the settings tab being drawn
static int s_row;      // the next of them
static int s_rows_of;  // the tab they are of
static const float kPhoneRow = 64;
static float s_set_page_scroll;  // a phone's: its rows keep their height, and those that don't fit are further down
static Rc row(const std::wstring& title, const std::wstring& sub, float control_w, bool enabled = true) {
    using namespace ui;
    // 66 DIPs per row; a tab with more rows than fit above the footer packs them closer
    const float pitch = frame::phone() ? kPhoneRow : std::min(66.0f, std::floor((H - frame::foot_h() - settings_top() - 30) / s_rows)), top = std::floor((pitch - 42) / 2);
    const int i = s_row++;
    const float y = settings_top() + 5 + i * pitch - s_set_page_scroll, ch = std::min(44.0f, pitch - 7);
    float cx = content_x(), cw = content_w();
    u32 a = enabled ? 0 : 1;
    text(title, {cx, y + top - 1, cw - control_w - 24, 24}, F_TITLE, a ? col::alpha(col::on_surface, 0.38f) : col::on_surface);
    text(sub, {cx, y + top + 20, cw - control_w - 24, 22}, F_BODY_SMALL, a ? col::alpha(col::on_surface_variant, 0.38f) : col::on_surface_variant);
    if (i > 0) line(cx, y + 0.5f, cx + cw, y + 0.5f, col::outline_variant);
    return {cx + cw - control_w, y + (pitch - ch) / 2, control_w, ch};
}

// ---------------------------------------------------------------- pages
// s wrapped into r; what does not fit is cut at a word and ends in an ellipsis
static void text_fit(std::wstring s, Rc r, Font f, u32 c) {
    using namespace ui;
    if (text_height(s, f, r.w) > r.h + 1) {
        const std::wstring dots = L"\u2026";
        while (!s.empty() && text_height(s + dots, f, r.w) > r.h + 1) {
            const size_t sp = s.find_last_of(L' ');
            s.erase(sp == std::wstring::npos ? 0 : sp);
        }
        s += dots;
    }
    text(s, r, f, c, A_LEFT, true);
}

static void keycaps(float x, float y, const std::vector<std::wstring>& keys, const std::wstring& action, float colw) {
    using namespace ui;
    float kx = x;
    for (auto& k : keys) {
        float w = std::max(28.0f, text_width(k, F_LABEL_SMALL) + 16);
        look::plate({kx, y, w, 27}, 0xFFFFFFFF, 0xFFCBB27A, 7, 0, 3); // a key cap
        text(k, {kx, y, w, 24}, F_LABEL_SMALL, col::on_surface, A_CENTER);
        kx += w + 4;
    }
    text(action, {kx + 6, y, x + colw - kx - 10, 26}, F_BODY_SMALL, col::on_surface_variant);
}

// the keys on BindAction a (the first only unless all), arrows as arrows, long names as their caps
static std::vector<std::wstring> keys_of(int a, bool all = false, bool mouse = true) {
    std::vector<std::wstring> v;
    for (int i = 0; i < (all ? BIND_KEYS : 1); i++) {
        const int k = g_settings.bind.key[a][i];
        if (k < 0 || k >= KEY_COUNT || (!mouse && key_mouse(k))) continue;
        const std::string n = key_info(k).name;
        v.push_back(n == "Up" ? L"↑" : n == "Down" ? L"↓" : n == "Left" ? L"←" : n == "Right" ? L"→"
                    : said(std::string(n.size() > 6 ? key_info(k).cap : n.c_str()))); // long names as caps: SHIFT, LMB, ESC

    }
    return v;
}
static std::vector<std::wstring> keys_of(std::initializer_list<int> as) {
    std::vector<std::wstring> v;
    for (int a : as) for (auto& k : keys_of(a)) v.push_back(k);
    return v;
}

// the Story Mode page's controls, as teambuddies.ini has them (Settings, Buttons): the keyboard's keys in two columns, and
// a drawing of the mouse with what its buttons and wheel do pointed at them
static const struct { int a; const wchar_t* does; } kLegend[] = {
    {-1, N_(L"Move")}, {BA_CROSS, N_(L"Jump")}, {BA_SQUARE, N_(L"Fire, pick up")}, {BA_R1, N_(L"Lock on")},
    {BA_TRIANGLE, N_(L"Switch buddy")}, {BA_CIRCLE, N_(L"Break crate")}, {BA_L1, N_(L"Orders")}, {BA_L2, N_(L"Build")},
    {BA_R2, N_(L"Binoculars")}, {BA_SELECT, N_(L"Rotate view")}, {BA_START, N_(L"Pause")}};

// what the mouse key m (key_mouse) does, "" if nothing; the wheel's either way counts for up and down too
static std::wstring mouse_does(int m) {
    for (int a = 0; a < BA_FAST; a++)
        for (int k : g_settings.bind.key[a]) {
            const int km = key_mouse(k);
            if (km == m || (km == 6 && (m == 7 || m == 8))) {
                if (a == BA_R1 && m <= 5) return T(L"Lock on\ntwice: break crate"); // (game/battle/input/battle_mouse.cpp)
                for (auto& l : kLegend) if (l.a == a) return T(l.does);
                return T(bind_action(a).does);
            }
        }
    return m == 2 ? mouse_does(6) : L""; // the wheel's click is "Wheel" too, unless it has an action of its own
}

static void controls_legend(Rc c) {
    using namespace ui;
    look::board(c);
    const float cx = c.x + 20, cw = c.w - 36;
    const float kw = cw * 0.62f, colw = kw / 2, pitch = 31;
    text(T(L"Keyboard"), {cx, c.y + 10, kw, 26}, F_HEAD, col::on_surface);
    int n = 0;
    for (auto& l : kLegend) {
        std::vector<std::wstring> k = l.a < 0 ? keys_of({BA_UP, BA_LEFT, BA_DOWN, BA_RIGHT}) : keys_of(l.a, true, false);
        if (l.a >= 0 && k.empty()) continue; // on the mouse only: the drawing shows it
        keycaps(cx + n % 2 * colw, c.y + 48 + n / 2 * pitch, k, T(l.does), colw);
        n++;
    }
    // the mouse: a body with its two buttons and the wheel, each in its own colour with a line to what it does
    const float x0 = cx + kw + 16, w = cw - kw - 16, mx = x0 + w / 2, my = c.y + 98, bw = 76;
    text(T(L"Mouse"), {x0, c.y + 10, w, 26}, F_HEAD, col::on_surface);
    const u32 c_left = 0xFFB8327F, c_right = 0xFF1B62C4, c_wheel = 0xFF2C7A34;
    const std::wstring left = mouse_does(1), right = mouse_does(3), mid = mouse_does(2);
    const std::wstring up = mouse_does(7), down = mouse_does(8);
    const std::wstring scroll = up == down ? up : up.empty() ? down : down.empty() ? up : up + L" / " + down;
    // the side buttons, if the ini puts them on something: on one line under the body, or a line each when that is
    // too wide; the body gives up height for them so they end above the footer
    const std::wstring back = mouse_does(4), fwd = mouse_does(5);
    std::wstring side = back.empty() ? L"" : T(L"Back button: ") + back;
    if (!fwd.empty()) {
        const std::wstring f = T(L"Forward: ") + fwd, one = side + L"   " + f;
        side = side.empty() ? f : text_width(one, F_BODY_SMALL) <= w ? one : side + L"\n" + f;
    }
    const float side_h = side.empty() ? 0 : text_height(side, F_BODY_SMALL, w) + 6;
    const float bh = std::floor(std::clamp(c.b() - 18 - side_h - my, 84.f, 118.f));
    fill({mx - bw / 2, my, bw, bh}, 0xFFFFFFFF, bw / 2);
    stroke({mx - bw / 2, my, bw, bh}, col::outline, bw / 2, 2);
    line(mx - bw / 2 + 3, my + 50, mx + bw / 2 - 3, my + 50, col::outline, 1.5f); // where the buttons end
    line(mx, my + 2, mx, my + 50, col::outline, 1.5f);
    if (!left.empty()) fill({mx - bw / 2 + 6, my + 6, bw / 2 - 12, 40}, col::alpha(c_left, 0.85f), 13);
    if (!right.empty()) fill({mx + 6, my + 6, bw / 2 - 12, 40}, col::alpha(c_right, 0.85f), 13);
    fill({mx - 6, my + 12, 12, 26}, !scroll.empty() || !mid.empty() ? c_wheel : col::outline_variant, 6);
    stroke({mx - 6, my + 12, 12, 26}, col::outline, 6, 1.5f);
    const float lw = mx - bw / 2 - 14 - x0; // the room either side of the mouse for a label
    auto callout = [&](const std::wstring& does, const wchar_t* part, u32 c, float px, float py, bool on_left) {
        if (does.empty()) return;
        const float ex = on_left ? mx - bw / 2 - 10 : mx + bw / 2 + 10, ly = py + 34;
        line(px, py, px, ly, c, 1.5f);
        line(px, ly, ex, ly, c, 1.5f);
        circle(px, py, 3, c);
        const Rc r = {on_left ? x0 : ex + 4, ly - 20, lw, 20};
        text(part, r, F_LABEL_SMALL, c, on_left ? A_RIGHT : A_LEFT);
        text(does, {r.x, ly + 2, lw, 58}, F_BODY_SMALL, col::on_surface, on_left ? A_RIGHT : A_LEFT, true);
    };
    callout(left, T(L"Left click"), c_left, mx - bw / 4 - 2, my + 26, true);
    callout(right, T(L"Right click"), c_right, mx + bw / 4 + 2, my + 26, false);
    // the wheel: turned and pressed, above the mouse
    if (!scroll.empty() || !mid.empty()) {
        line(mx, my + 12, mx, my - 6, c_wheel, 1.5f);
        text(T(L"Wheel"), {x0, my - 62, w, 18}, F_LABEL_SMALL, c_wheel, A_CENTER);
        float y = my - 44;
        if (!scroll.empty()) { text(T(L"Scroll: ") + scroll, {x0, y, w, 18}, F_BODY_SMALL, col::on_surface, A_CENTER); y += 18; }
        if (!mid.empty()) text(T(L"Press: ") + mid, {x0, y, w, 18}, F_BODY_SMALL, col::on_surface, A_CENTER);
    }
    if (!side.empty()) text(side, {x0, my + bh + 6, w, side_h}, F_BODY_SMALL, col::on_surface_variant, A_CENTER, true);
}

static void page_room();
// The Story Mode page's board: Play, and until its game is made (story_game.h) how far it is
static void story_play(const Rc& pc, bool can_play) {
    using namespace ui;
    const StoryState st = story_game_state();
    const bool ready = st == STORY_READY, making = st == STORY_MAKING || st == STORY_WAITS;
    const float x0 = pc.r() - 190, w = x0 - pc.x - 40;
    const Rc side = {pc.x + 180, pc.y + 64, x0 - pc.x - 196, 50}; // beside Play
    text(making ? T(L"Getting the story ready") : T(L"Your story, your saves"), {pc.x + 20, pc.y + 11, w, 26}, F_HEAD, col::on_surface);
    std::wstring hint = s_pads.empty() ? T(L"The keyboard's ready. Plug a controller in whenever you like.")
                                       : TF(L"The keyboard's ready, and so is {0}.", {s_pads[0]});
    if (making) hint = T(L"Only this once. Online and Offline Battle are ready to play meanwhile.");
    else if (!ready) hint = TF(L"{0} is missing from this folder.", {story_game_program().substr(s_dir.size())});
    text_fit(hint, {pc.x + 20, pc.y + 38, w, 22}, F_BODY_SMALL, col::on_surface_variant);
    if (button_hero(ID_PLAY, {pc.x + 20, pc.y + 66, 148, 46}, T(L"Play"), ic::play, can_play && ready)) play_story();
    if (making) {
        const GameMaker& m = story_game_maker();
        look::bar({side.x + 4, side.y + 6, side.w - 8, 12}, 0, anim(ID_STORY_BAR, (float)m.pct / 100, 6));
        text(std::to_wstring(m.pct) + L"%", {side.x + 4, side.y + 24, 60, 22}, F_LABEL, col::on_surface);
        std::wstring left = st == STORY_MAKING ? m.time_left() : T(L"Goes on when no game is open");
        if (left.empty()) left = T(L"A few minutes left");
        text(left, {side.x + 64, side.y + 24, side.w - 68, 22}, F_BODY_SMALL,
             col::on_surface_variant, A_RIGHT);
    } else if (ready) { // the only game that has them: battles, offline and online, never show the intro
        const Rc ib = {side.x, side.y, std::min(side.w, 310.0f), side.h}, ir = {ib.x + 14, ib.y + 2, ib.w - 26, 46};
        fill(ib, col::surface_low, 12);
        text(T(L"Intro movies"), {ir.x, ir.y + 3, ir.w - 64, 22}, F_LABEL, col::on_surface);
        text_fit(T(L"Logos, movies and title first"), {ir.x, ir.y + 23, ir.w - 64, 20}, F_BODY_SMALL, col::on_surface_variant);
        bool intro = !g_settings.skip_intro;
        if (toggle(ID_INTRO, ir, intro)) { g_settings.skip_intro = !intro; save(); }
    }
    look::art("crates_pile", {x0, pc.y - 16, 172, 130});
}

// The same board when that game couldn't be made: why, and the ways on
static void story_failed(const Rc& pc) {
    using namespace ui;
    static std::wstring copied; // the error whose report is on the clipboard
    GameMaker& m = story_game_maker();
    const MakerWords w = maker_words(m.error);
    icon(ic::warning, {pc.x + 18, pc.y + 10, 24, 24}, col::error);
    text(w.title, {pc.x + 50, pc.y + 9, pc.w - 70, 26}, F_HEAD, col::error);
    text(w.what, {pc.x + 20, pc.y + 34, pc.w - 40, 38}, F_BODY_SMALL, col::on_surface, A_LEFT, true);
    if (button_hero(ID_STORY_RETRY, {pc.x + 20, pc.y + 78, 180, 40}, T(L"Try again"), ic::reset)) { copied.clear(); story_game_retry(); }
    const bool was = copied == m.error;
    if (button_text(ID_STORY_COPY, {pc.x + 212, pc.y + 78, 200, 40}, was ? T(L"Report copied") : T(L"Copy the report"), was ? ic::check : (wchar_t)0) && m.copy_report())
        copied = m.error;
}

// The same board without the disc, which only the story needs: what to choose, or what is wrong with the one chosen
static void story_asks_disc(const Rc& pc) {
    using namespace ui;
    const bool none = s_disc.state == 0;
    const float x = pc.x + (none ? 20 : 50), art = pc.r() - 190;
    if (!none) icon(ic::warning, {pc.x + 18, pc.y + 10, 24, 24}, col::error);
    text(none ? T(L"The story needs your disc") : s_disc.title, {x, pc.y + 9, art - x, 26}, F_HEAD, none ? col::on_surface : col::error);
    text(none ? T(L"Choose the .cue of your copy, or drop it on this window. It sits next to a big .bin file: keep the two together.")
              : s_disc.detail, {pc.x + 20, pc.y + 34, art - pc.x - 30, 38}, F_BODY_SMALL, col::on_surface, A_LEFT, true);
    if (button_hero(ID_PLAY, {pc.x + 20, pc.y + 76, 230, 42}, T(L"Choose the disc"), ic::disc, may_start())) choose_disc();
    if (!s_disc.old) // else the line above says it
        text(T(L"The European one in English, Italian and Spanish (SCES-02986)"), {pc.x + 264, pc.y + 76, art - pc.x - 274, 38}, F_BODY_SMALL,
             col::on_surface_variant, A_LEFT, true);
    look::art("story", {art + 30, pc.y + 10, 110, 100});
}

static void page_story() {
    using namespace ui;
    const float cx = content_x(), cw = content_w();
    std::wstring sub = T(L"The original game's story, for one player. Play opens its menu.");
    if (s_room) sub = T(L"A room is open. Leave it first to play here.");
    else if (s_game) sub = T(L"Team Buddies is up and running. Have fun!");
    page_header(T(L"Story Mode"), sub.c_str());

    const Rc pc = {cx, 112, cw, 126};
    look::board(pc);
    if (!story_has_disc()) story_asks_disc(pc);
    else if (story_game_state() == STORY_FAILED) story_failed(pc);
    else story_play(pc, may_start());

    // saves: the strip opens the savedata folder
    const Rc sc = {cx, 248, cw, 48};
    look::board(sc);
    state_layer({sc.x, sc.y, sc.w, sc.h - 5}, ID_SAVES, col::on_surface, 14);
    icon(ic::save, {sc.x + 18, sc.y, 24, sc.h - 5}, col::on_surface, F_ICON_LARGE);
    const std::wstring mv = s_save.count == 0 ? T(L"No saves yet")
                          : std::to_wstring(s_save.count) + (s_save.count == 1 ? T(L" save") : T(L" saves"));
    const std::wstring md = s_save.count == 0 ? TF(L"They'll land in {0}", {L"savedata" + std::wstring(1, plat::kSep) + kDiscCode})
                                              : T(L"Last saved ") + ago(s_save.newest);
    const float mw = text_width(mv, F_TITLE);
    text(mv, {sc.x + 60, sc.y, mw + 4, sc.h - 5}, F_TITLE, col::on_surface);
    text(md, {sc.x + 74 + mw, sc.y + 1, sc.w - 74 - mw - 150, sc.h - 5}, F_BODY_SMALL, col::on_surface_variant);
    icon(ic::folder, {sc.r() - 138, sc.y, 18, sc.h - 5}, col::link);
    text(T(L"Open folder"), {sc.r() - 112, sc.y, 100, sc.h - 5}, F_LABEL, col::link);
    if (clicked(ID_SAVES, sc)) open_saves();

    controls_legend({cx, 306, cw, 278});
}

// A battle on this PC, friends and computer teams. No game runs while it is being chosen: the page is the waiting room's,
// of a room that is the launcher's own (solo_view), and Start battle opens the game on it (solo_start)
static bool can_solo() { return may_start(); }
static bool solo_here() { return s_page == 5 && !s_room && can_solo(); }
static bool room_shows() { return s_room || solo_here(); }
static void weapons_scan();
// the page, on a custom level if there is one to play
static void solo_open(const std::string& level = "") {
    s_solo_want = level;
    s_page = 5;
    weapons_scan();
}
static void page_solo() {
    using namespace ui;
    if (solo_here() || (s_room && s_rv.solo)) {
        page_room();
        return;
    }
    std::wstring sub = T(L"Friends on this PC, computer teams, or both. No internet needed.");
    if (s_room) sub = T(L"An online room is open. Leave it first to play here.");
    else if (s_game) sub = T(L"Team Buddies is up and running. Have fun!");
    page_header(T(L"Offline Battle"), sub.c_str());
    phone_logo();
    const Rc c = {content_x(), frame::top(), content_w(), 176};
    look::board(c);
    // who can play on this PC right now: the keyboard and every controller, up to four
    const int ready = std::min(1 + (int)s_pads.size(), 4);
    const float bw = 62, pitch = 68, x0 = c.r() - 24 - (3 * pitch + bw);
    text(T(L"One battle, your rules"), {c.x + 20, c.y + 16, x0 - c.x - 40, 26}, F_HEAD, col::on_surface);
    text(ready == 1 ? T(L"Pick the map, the weapons and the computer teams. Plug in controllers to play with friends on a split screen.")
                    : TF(L"Up to {0} of you can play right now: one on the keyboard, one on each controller.", {std::to_wstring(ready)}),
         {c.x + 20, c.y + 48, x0 - c.x - 40, 110}, F_BODY, col::on_surface_variant, A_LEFT, true);
    for (int i = 0; i < 4; i++) {
        const bool on = i < ready;
        const float sx = x0 + i * pitch, k = anim(ID_SEAT + i, on ? 1.0f : 0.0f, 14); // a new player hops in
        look::buddy(on ? i : -1, {sx, c.y + 32 - (on ? 40 * k * (1 - k) : 0), bw, 78});
        text(L"P" + std::to_wstring(i + 1), {sx - 10, c.y + 114, bw + 20, 18}, F_LABEL_SMALL,
             on ? col::on_surface : col::alpha(col::on_surface_variant, 0.6f), A_CENTER);
        if (on) icon(i ? ic::game : ic::keyboard, {sx + bw / 2 - 9, c.y + 132, 18, 18}, col::on_surface_variant);
    }
    if (!frame::phone()) look::art("crates_pile", {c.r() - 260, H - frame::foot_h() - 24 - 170, 240, 170});
}

static const struct { int w, h; } kSizes[] = {{960, 720}, {1280, 960}, {1440, 1080}, {1600, 1200}, {1920, 1440},
                                              {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}};

// "1920 × 1080  (16:9)": the common shapes named, within 3%
static std::wstring size_label(int w, int h) {
    static const struct { int a, b; const wchar_t* name; } shapes[] = {
        {16, 9, L"16:9"}, {16, 10, L"16:10"}, {4, 3, L"4:3"}, {5, 4, L"5:4"}, {21, 9, L"21:9"}, {32, 9, L"32:9"}};
    std::wstring s = std::to_wstring(w) + L" × " + std::to_wstring(h);
    for (const auto& k : shapes)
        if (std::abs(w * k.b - h * k.a) * 100 <= 3 * h * k.a) return s + L"  (" + k.name + L")";
    return s;
}

// the resolutions of the main monitor (where the game opens), widest first, without the desktop's own
struct ScreenModes {
    int desk_w = 0, desk_h = 0;
    std::vector<std::pair<int, int>> sizes;
};
static const ScreenModes& screen_modes() {
    static ScreenModes m;
    static bool done;
    if (done) return m;
    done = true;
    plat::screen_modes(m.desk_w, m.desk_h, m.sizes);
    std::sort(m.sizes.begin(), m.sizes.end(), [](const auto& a, const auto& b) { return a > b; }); // widest first
    return m;
}

static int recommended_aa(); // below
static void reset_tab() {
    Settings d;
    Settings& s = g_settings;
    switch (s_tab) {
    case 0: s.scale = d.scale; s.anti_aliasing = recommended_aa(); s.frame_rate = d.frame_rate; break;
    case 1: s.display = d.display; s.window_w = d.window_w; s.window_h = d.window_h; s.fullscreen_w = d.fullscreen_w; s.fullscreen_h = d.fullscreen_h; s.aspect = d.aspect; s.bilinear = d.bilinear; s.widescreen = d.widescreen; s.vsync = d.vsync; s.show_fps = d.show_fps; s.hud_scale = d.hud_scale;
            s.launcher_size = d.launcher_size;
            plat::size_changed();
#ifndef _WIN32
            s.launcher_fullscreen = d.launcher_fullscreen;
            plat::fullscreen(s.launcher_fullscreen);
#endif
            break;
    case 2: // CPU speed and smooth sound are set in the ini only, so Reset leaves them; the language and the reports are the player's answers, not settings gone wrong
        s.volume = d.volume; s.launcher_sounds = d.launcher_sounds;
        s.check_updates = d.check_updates; s.discord = d.discord; s.online_chat = d.online_chat; break;
    case 3: s.touch_controls = d.touch_controls; s.button_icons = d.button_icons; s.vibration = d.vibration; s.analog_stick = d.analog_stick;
            s.mouse_aim = d.mouse_aim; s.aim_assist = d.aim_assist; s.move_to_aim = d.move_to_aim;
            s.view_distance = d.view_distance; s.view_distance_large = d.view_distance_large; break;
    case 4: s.bind = d.bind; break;
    case TAB_STORY: s.story_hd = d.story_hd; s.story_renderer = d.story_renderer; s.true_color = d.true_color; s.texture_filter = d.texture_filter; s.anti_aliasing = settings_aa(s); break;
    }
    save();
    static const wchar_t* names[] = {N_(L"Graphics"), N_(L"Display"), N_(L"Game"), N_(L"Controls"), N_(L"Buttons"), N_(L"Story")};
    snack(TF(L"{0}: the settings are back to their defaults.", {T(names[s_tab])}));
}

// what the picture is shown on: the window, or the screen at the Display tab's resolution (the game works the
// multiple out again from the real window, and as it resizes)
static void picture_size(const Settings& s, int& ow, int& oh) {
    ow = s.window_w;
    oh = s.window_h;
    if (s.display == DISPLAY_FULLSCREEN && s.fullscreen_w > 0) { ow = s.fullscreen_w; oh = s.fullscreen_h; }
    else if (s.display != DISPLAY_WINDOW && screen_modes().desk_w > 0) { ow = screen_modes().desk_w; oh = screen_modes().desk_h; }
}

// the monitor's rate, or the largest whole part of it up to `most`: every picture then stays up equally long. Never under 60
static int part_of_monitor(int most) {
    const int hz = monitor_hz();
    int n = 1;
    while (hz / n > most) n++;
    // from 91 to 118 Hz no whole part is both 60 or more and within 90: those keep the monitor's
    if (n == 1 || hz / n < 59) return FRAME_RATE_MONITOR;
    return std::max(hz / n, 60);
}

// enough samples for smooth edges, fewer where the resolution already has more pixels than the screen's lines need
static int recommended_aa() {
    int ow, oh;
    picture_size(g_settings, ow, oh);
    return screen_scale(g_settings, ow, oh, false) <= 6 ? AA_MSAA4 : AA_MSAA2;
}

// "Recommended": a good picture at a fair price in one click. The resolution that fills the window or screen, MSAA and V-Sync.
// The frame rate is what costs the most, as every in-between picture draws the scene again, and the HD look is a lot: 60 to 90.
static void recommend() {
    Settings& s = g_settings;
    int ow, oh;
    picture_size(s, ow, oh);
    const int fill = screen_scale(s, ow, oh, false);
    s.scale = SCALE_SCREEN;
    s.anti_aliasing = recommended_aa();
    s.aa_chosen = true;
    s.frame_rate = part_of_monitor(90);
    s.vsync = true;
    save();
    snack(TF(L"Recommended: {0}x, MSAA {1}x, {2} fps with V-Sync.", {std::to_wstring(fill), std::to_wstring(aa_samples(s.anti_aliasing)),
          std::to_wstring(s.frame_rate == FRAME_RATE_MONITOR ? monitor_hz() : s.frame_rate)}));
}

// ---------------------------------------------------------------- settings: the Buttons tab
static int s_bind_dev;            // what the Buttons tab shows: 0 = the keyboard's keys, 1 = the controller's buttons
static int s_cap_action = -1;     // the key slot waiting for its key (action, slot); -1 = none
static int s_cap_slot;

static std::wstring key_wname(int k) { // the mouse's as a player says them
    static const wchar_t* const mouse[] = {L"", N_(L"Left click"), N_(L"Wheel click"), N_(L"Right click"), N_(L"Back button"),
                                           N_(L"Fwd button"), N_(L"Wheel"), N_(L"Wheel up"), N_(L"Wheel down")};
    if (const int m = key_mouse(k)) return T(mouse[m]);
    return k >= 0 && k < KEY_COUNT ? said(std::string(key_info(k).name)) : L"";
}
static std::wstring act_name(int a) { return T(bind_action(a).does); }

static void compact_keys(int a) { // an emptied first slot takes the second's key
    int* k = g_settings.bind.key[a];
    if (k[0] < 0 && k[1] >= 0) { k[0] = k[1]; k[1] = -1; }
}

// key k onto slot i of action a. A button that had it gets a's old key there instead (a swap), so no button loses
// its key without the snackbar saying so. Fast-forward (not on the tab, only in the ini) just lets it go.
static void bind_key(int a, int i, int k) {
    Bindings& b = g_settings.bind;
    const int old = b.key[a][i];
    std::wstring msg = TF(L"{0} is {1} now", {key_wname(k), act_name(a)});
    for (int o = 0; o < BA_COUNT; o++)
        for (int j = 0; j < BIND_KEYS; j++)
            if (o != a && b.key[o][j] == k) {
                b.key[o][j] = o == BA_FAST ? -1 : old;
                compact_keys(o);
                if (o == BA_FAST) msg += L"; " + TF(L"{0} no longer fast-forwards", {key_wname(k)});
                else msg += old >= 0 ? L"; " + TF(L"{0} is {1}", {key_wname(old), act_name(o)}) : b.key[o][0] < 0 ? L"; " + TF(L"{0} has no key", {act_name(o)}) : L"";
            }
    b.key[a][i] = k;
    compact_keys(a);
    save();
    snack(msg + L".");
}

static void bind_pad(int a, int p) {
    Bindings& b = g_settings.bind;
    const int old = b.pad[a];
    std::wstring msg = p < 0 ? TF(L"{0} has no controller button now", {act_name(a)}) : TF(L"{0} is {1} now", {T(pad_info(p).name), act_name(a)});
    for (int o = 0; o < BA_COUNT && p >= 0; o++)
        if (o != a && b.pad[o] == p) {
            b.pad[o] = o == BA_FAST ? -1 : old;
            if (o != BA_FAST) msg += old >= 0 ? L"; " + TF(L"{0} is {1}", {T(pad_info(old).name), act_name(o)}) : L"; " + TF(L"{0} has none", {act_name(o)});
        }
    b.pad[a] = p;
    save();
    snack(msg + L".");
}

bool app_key_capture(int key, bool) {
    if (s_cap_action < 0) return false;
    const int a = s_cap_action, i = s_cap_slot;
    if (key < 0) snack(T(L"That key stays the game's own (F1 to F12). Press another, or click elsewhere to keep the old one."));
    else {
        s_cap_action = -1;
        if (g_settings.bind.key[a][i] != key && g_settings.bind.key[a][1 - i] != key) bind_key(a, i, key);
    }
    plat::redraw();
    return true;
}

bool app_mouse_capture(int m) {
    if (s_cap_action < 0) return false;
    app_key_capture(key_by_mouse(m), false);
    return true;
}

// the PlayStation button's own mark, small, centred on x, y
static void ps_mark(int a, float x, float y) {
    using namespace ui;
    const u32 blue = 0xFF2F68BE, red = 0xFFC93A33, pink = 0xFFB8428F, green = 0xFF1E8562, grey = col::on_surface_variant;
    switch (a) {
    case BA_UP: case BA_DOWN: case BA_LEFT: case BA_RIGHT: { // an arrow: shaft and head along (dx, dy)
        static const float dir[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        const float dx = dir[a][0], dy = dir[a][1], tx = x + dx * 7, ty = y + dy * 7;
        line(x - dx * 7, y - dy * 7, tx, ty, grey, 2);
        line(tx, ty, tx - dx * 5 - dy * 5, ty - dy * 5 - dx * 5, grey, 2);
        line(tx, ty, tx - dx * 5 + dy * 5, ty - dy * 5 + dx * 5, grey, 2);
        break;
    }
    case BA_CROSS: line(x - 6, y - 6, x + 6, y + 6, blue, 2); line(x - 6, y + 6, x + 6, y - 6, blue, 2); break;
    case BA_CIRCLE: stroke({x - 7, y - 7, 14, 14}, red, 7, 2); break;
    case BA_SQUARE: stroke({x - 6, y - 6, 12, 12}, pink, 1, 2); break;
    case BA_TRIANGLE: line(x - 7, y + 5, x, y - 7, green, 2); line(x, y - 7, x + 7, y + 5, green, 2); line(x + 7, y + 5, x - 7, y + 5, green, 2); break;
    case BA_START: line(x - 5, y - 6, x + 6, y, grey, 2); line(x + 6, y, x - 5, y + 6, grey, 2); line(x - 5, y + 6, x - 5, y - 6, grey, 2); break;
    case BA_SELECT: stroke({x - 8, y - 3, 16, 6}, grey, 3, 2); break;
    case BA_FAST: for (float d : {-6.0f, 1.0f}) { line(x + d, y - 6, x + d + 6, y, grey, 2); line(x + d + 6, y, x + d, y + 6, grey, 2); } break;
    case BA_CHAT: icon(ic::chat, {x - 10, y - 10, 20, 20}, grey); break;
    default: {
        static const wchar_t* sh[] = {L"L1", L"R1", L"L2", L"R2"};
        static const wchar_t* st[] = {L"L3", L"R3"};
        const wchar_t* t = a >= BA_L1 && a <= BA_R2 ? sh[a - BA_L1] : st[a - BA_L3];
        stroke({x - 12, y - 9, 24, 18}, grey, 5, 1);
        text(t, {x - 12, y - 9, 24, 18}, F_LABEL_SMALL, grey, A_CENTER);
    }
    }
}

// a key slot: an M3 input chip with the key and a clear button, "Add key" when empty, "Press a key" while waiting
static bool key_chip(int a, int i, Rc r) {
    using namespace ui;
    const int k = g_settings.bind.key[a][i], id = ID_BIND + a * 8 + i;
    const bool wait = s_cap_action == a && s_cap_slot == i;
    bool hit = false;
    if (wait) {
        fill(r, col::primary_container, 8);
        stroke(r, col::tertiary, 8, 2);
        text(T(L"Key or click"), r.inset(6, 0), F_LABEL_SMALL, col::on_primary_container, A_CENTER);
    } else if (k >= 0) {
        look::field(r, false, 8);
        state_layer(r, id, col::on_surface, 8);
        text(key_wname(k), {r.x + 12, r.y, r.w - 40, r.h}, F_LABEL_SMALL, col::on_surface);
    } else {
        stroke(r, col::outline_variant, 8, 2);
        state_layer(r, id, col::on_surface, 8);
        text(T(L"Add key"), r, F_LABEL_SMALL, col::on_surface_variant, A_CENTER);
    }
    if (clicked(id, r)) {
        hit = true;
        if (wait) app_mouse_capture(1); // clicked on while waiting: the left mouse button is the new key
        else { s_cap_action = a; s_cap_slot = i; }
        request_frame();
    }
    if (!wait && k >= 0) { // the clear button, drawn (and asked) after the chip so it takes its own clicks
        Rc x = {r.r() - 30, r.y + (r.h - 24) / 2, 24, 24};
        state_layer(x, id + 2, col::on_surface, 12);
        const float mx = x.x + 12, my = x.y + 12; // a small cross, the input chip's remove icon
        line(mx - 4.5f, my - 4.5f, mx + 4.5f, my + 4.5f, col::on_surface_variant, 1.5f);
        line(mx - 4.5f, my + 4.5f, mx + 4.5f, my - 4.5f, col::on_surface_variant, 1.5f);
        if (clicked(id + 2, x)) {
            g_settings.bind.key[a][i] = -1;
            compact_keys(a);
            save();
            snack(TF(L"{0} is off {1}.", {key_wname(k), act_name(a)}));
            hit = true;
        }
    }
    return hit;
}

static void tab_buttons() {
    using namespace ui;
    const float cx = content_x(), cw = content_w();
    const float high = settings_top() + 14 - s_set_page_scroll;
    std::vector<std::wstring> dev = {T(L"Keyboard"), T(L"Controller")};
    float tx = cx;
    if (frame::phone()) s_bind_dev = 1; // no keys there
    else {
        if (segmented(ID_BIND_DEV, {cx, high, segmented_width(dev), 40}, dev, s_bind_dev)) s_cap_action = -1;
        tx += segmented_width(dev) + 20;
    }
    float tw = cx + cw - tx;
    if (s_bind_dev == 0) { // the two sets of keys: Modern (WASD and the mouse) and Classic (the game's first keys)
        const float wm = text_width(T(L"Modern"), F_LABEL) + 48, wc = text_width(T(L"Classic"), F_LABEL) + 48;
        const bool modern = button_tonal(ID_BIND_MODERN, {cx + cw - wc - 8 - wm, high, wm, 40}, T(L"Modern"));
        const bool classic = button_tonal(ID_BIND_CLASSIC, {cx + cw - wc, high, wc, 40}, T(L"Classic"));
        if (modern || classic) {
            bind_keys_preset(g_settings.bind.key, classic);
            s_cap_action = -1;
            save();
            snack(classic ? T(L"Classic keys: the arrows, Z, X, A, S, Q, W, E, R.") : T(L"Modern keys: WASD, Space and the mouse."));
        }
        tw -= wm + wc + 28;
    }
    text(s_bind_dev == 0 ? T(L"Click a slot, then a key or mouse button.")
                         : T(L"Every controller plays with these; the left stick always walks."),
         {tx, high, tw, 40}, F_BODY_SMALL, col::on_surface_variant);
    // two columns: the d-pad, the face buttons and Start; Select, the shoulders and the sticks (fast-forward: ini only)
    const float y0 = high + 50, pitch = frame::phone() ? 46.0f : std::min(40.0f, std::floor((H - frame::foot_h() - 26 - y0) / 9)), colw = (cw - 32) / 2;
    static const int order[2][9] = {{BA_UP, BA_DOWN, BA_LEFT, BA_RIGHT, BA_CROSS, BA_CIRCLE, BA_SQUARE, BA_TRIANGLE, BA_START},
                                    {BA_SELECT, BA_L1, BA_R1, BA_L2, BA_R2, BA_L3, BA_R3, BA_CHAT, -1}};
    bool hit = false;
    for (int c = 0; c < 2; c++)
    for (int n = 0; n < 9 && order[c][n] >= 0; n++) {
        const int a = order[c][n];
        if (a == BA_CHAT && s_bind_dev == 1) continue; // a controller opens it from the online menu
        const float x = cx + c * (colw + 32), y = y0 + n * pitch;
        if (n > 0) line(x, y + 0.5f, x + colw, y + 0.5f, col::outline_variant);
        ps_mark(a, x + 14, y + pitch / 2);
        text(act_name(a), {x + 36, y, colw - 36, pitch}, F_BODY, col::on_surface);
        const float ch = 30, cy = y + (pitch - ch) / 2;
        if (s_bind_dev == 0) {
            const float w = 104;
            for (int i = 0; i < BIND_KEYS; i++) hit |= key_chip(a, i, {x + colw - (BIND_KEYS - i) * (w + 8) + 8, cy, w, ch});
        } else {
            // the menu in the pad's own order: face buttons, shoulders, triggers, sticks, Start, Select, d-pad, guide
            static const int menu[PI_COUNT + 1] = {-1, PI_SOUTH, PI_EAST, PI_WEST, PI_NORTH, PI_LEFT_SHOULDER,
                PI_RIGHT_SHOULDER, PI_LEFT_TRIGGER, PI_RIGHT_TRIGGER, PI_LEFT_STICK, PI_RIGHT_STICK, PI_START, PI_BACK,
                PI_DPAD_UP, PI_DPAD_DOWN, PI_DPAD_LEFT, PI_DPAD_RIGHT, PI_GUIDE};
            std::vector<std::wstring> items;
            int v = 0;
            for (int i = 0; i <= PI_COUNT; i++) {
                items.push_back(menu[i] < 0 ? T(L"None") : T(pad_info(menu[i]).name));
                if (menu[i] == g_settings.bind.pad[a]) v = i;
            }
            if (dropdown(ID_BIND + a * 8 + 4, {x + colw - 176, cy - 1, 176, ch + 2}, items, v)) bind_pad(a, menu[v]);
        }
    }
    s_row = (int)std::ceil((50 + 9 * pitch) / kPhoneRow);
    if (in.released && !hit && s_cap_action >= 0) s_cap_action = -1; // a click anywhere else: never mind
}

// The Story tab: how Story Mode is drawn, and what is for its original look alone. Its game reads the same settings file
static void tab_story() {
    using namespace ui;
    Settings& s = g_settings;
    bool hd = story_hd();
    if (toggle(ID_STORY_HD, row(T(L"HD graphics (BETA)"), hd ? T(L"The new look, still in the works. Battles always have it") : T(L"Off: as on the PlayStation. Battles are always in HD"), 52), hd)) {
        s.story_hd = hd;
        story_look_changed();
    }
    // the rest is for the original look, and most of it for the hardware renderer
    const bool original = !story_hd(), hw = original && s.story_renderer == 1;
    const std::wstring why = original ? T(L"Needs the hardware renderer") : T(L"For the original look: HD does without");
    const std::vector<std::wstring> renderers = {T(L"Hardware"), T(L"Software")};
    int renderer = s.story_renderer ? 0 : 1;
    if (segmented(ID_RENDERER, row(T(L"Renderer"), original ? std::wstring(T(L"Hardware looks sharper (uses your GPU). Software is the plain original.")) : why,
                                   segmented_width(renderers), original), renderers, renderer, original)) {
        s.story_renderer = renderer == 0;
        save();
    }
    bool super = aa_per_sample(s.anti_aliasing);   // SSAA, where battles have MSAA of as many samples (settings_aa)
    if (toggle(ID_SSAA, row(T(L"Supersampling"), hw ? std::wstring(T(L"Anti-aliasing on textures too, not only on edges. The heavy one")) : why, 52, hw), super, hw)) {
        s.anti_aliasing = !super ? settings_aa(s) : settings_aa(s) == AA_MSAA4 ? (int)AA_SSAA4 : (int)AA_SSAA2;
        s.aa_chosen = true;
        save();
    }
    const std::vector<std::wstring> filters = {T(L"Off"), T(L"Smooth"), L"xBR", L"AI"};
    static const wchar_t* const filter_sub[] = {N_(L"Chunky pixels, just like the original (F7)"),
                                                N_(L"Softens the pixels, text and small sprites stay sharp (F7)"),
                                                N_(L"Redraws pixel art with clean edges. Heavy above 4x (F7)"),
                                                N_(L"A small neural network on this PC repaints units and the ground. Nothing is sent (F7)")};
    int filter = std::clamp(s.texture_filter, 0, TEX_COUNT - 1);
    if (segmented(ID_TEXFILTER, row(T(L"Texture filtering"), hw ? std::wstring(T(filter_sub[filter])) : why, segmented_width(filters), hw), filters, filter, hw)) {
        s.texture_filter = filter;
        save();
    }
    if (toggle(ID_TRUECOLOR, row(T(L"True color"), hw ? std::wstring(T(L"Smoother shading, without the PlayStation's dotted pattern")) : why, 52, hw), s.true_color, hw))
        save();
    // the cache: pictures the AI texture filter drew, kept on disk (aicache/)
    const std::wstring kept = s_aic_bytes > 0 ? T(L"Pictures saved so they show up right away: ") + mb_text(s_aic_bytes)
                                              : T(L"Empty for now. Pictures land here once they're drawn.");
    if (button_outlined(ID_AICLEAR, row(T(L"Cache"), kept, std::ceil(text_width(T(L"Clear cache"), F_LABEL)) + 48), T(L"Clear cache"), 0, s_aic_bytes > 0 && !s_game)) aicache_clear();
}

static void page_settings() {
    using namespace ui;
    Settings& s = g_settings;
    const bool phone = frame::phone();
    page_header(T(L"Settings"), T(L"Changes save on their own. The game picks them up the next time it starts."));
    if (button_text(ID_RESET, {content_x() + content_w() - 120, frame::title_y() + 4, 120, 40}, T(L"Reset tab"), ic::reset)) reset_tab();
    if (s_tab == 0) { // one click to a good picture for this machine
        const float w = text_width(T(L"Recommended"), F_LABEL) + 26 + 48;
        if (button_tonal(ID_RECOMMEND, {content_x() + content_w() - 128 - w, frame::title_y() + 4, w, 40}, T(L"Recommended"), ic::check)) recommend();
    }
    // the tabs, on the board's edge: the chosen one is part of it
    const wchar_t* tabs[] = {T(L"Graphics"), T(L"Display"), T(L"Game"), T(L"Controls"), T(L"Buttons"), T(L"Story")};
    const int count = sizeof tabs / sizeof *tabs;
    const Rc b = {content_x() - 20, settings_top(), content_w() + 40, H - frame::foot_h() - 16 - settings_top()};
    Rc rs[count];
    float tx = content_x();
    for (int i = 0; i < count; i++) {
        rs[i] = {tx, settings_top() - 42, text_width(tabs[i], F_BUTTON) + 36, 42};
        tx += rs[i].w + 4;
        if (i == TAB_STORY && phone) break; // Story Mode is a computer's
        if (s_tab != i) {
            state_layer({rs[i].x, rs[i].y, rs[i].w, 38}, ID_TABS + i, col::on_surface, 10);
            text(tabs[i], rs[i], F_BUTTON, col::on_surface_variant, A_CENTER);
        }
        if (clicked(ID_TABS + i, rs[i]) && s_tab != i) { s_tab = i; s_set_page_scroll = 0; close_popup(); request_frame(); }
    }
    const Rc t = rs[s_tab];
    fill({t.x, t.y, t.w, 60}, kInk, 12);
    look::board(b);
    fill({t.x + 2, t.y + 2, t.w - 4, 58}, col::surface, 10);
    text(tabs[s_tab], t, F_BUTTON, col::on_surface, A_CENTER);

#ifdef _WIN32 // Display has the launcher's size after the game's 8 rows, and its full screen where it has one; Controls 8, Game 7
    s_rows = s_tab == 1 ? 9 : s_tab == 3 ? 8 : s_tab == 2 ? 8 : 6;
#else
    s_rows = s_tab == 1 ? 10 : s_tab == 3 ? 8 : s_tab == 2 ? 8 : 6;
#endif
    const Rc view = b.inset(4, 4);
    if (phone) {
        static int tall[TAB_STORY]; // the rows each tab had
        if (s_row) tall[s_rows_of] = s_row;
        s_rows_of = s_tab;
        scroll_area(view, kPhoneRow * (float)tall[s_tab] + 14, s_set_page_scroll);
        push_clip(view);
    }
    s_row = 0;
    switch (s_tab) {
    case 0: {
        // first "screen": the multiple that fills what the picture is shown on
        const bool win = s.display == DISPLAY_WINDOW;
        int ow, oh;
        picture_size(s, ow, oh);
        const int fill = screen_scale(s, ow, oh, false);
        std::vector<std::wstring> sc = {(win ? T(L"Window · ") : T(L"Screen · ")) + std::to_wstring(ow) + L" × " + std::to_wstring(oh)};
        for (int k = 1; k <= 8; k++) sc.push_back(std::to_wstring(k) + L"x · " + std::to_wstring(320 * k) + L" × " + std::to_wstring(240 * k) + (k == 1 ? T(L" (original)") : L""));
        int sv = s.scale == SCALE_SCREEN ? 0 : s.scale;
        std::wstring scsub = s.scale != SCALE_SCREEN ? T(L"Higher is sharper, and heavier to run (F2/F3 in game)")
                           : TF(win ? N_(L"Just enough to fill the window: {0}x (F2/F3 in game)") : N_(L"Just enough to fill your screen: {0}x (F2/F3 in game)"),
                                 {std::to_wstring(fill)});
        if (dropdown(ID_SCALE, row(T(L"Resolution"), scsub, 240), sc, sv)) { s.scale = sv == 0 ? SCALE_SCREEN : sv; save(); }
        std::vector<std::wstring> aa = {T(L"Off"), L"FXAA", L"MSAA 2x", L"MSAA 4x"};
        int aav = std::clamp(settings_aa(s), 0, AA_COUNT - 1);
        std::wstring aasub = aav == AA_OFF ? T(L"Takes the jaggies off edges (F1 in game)")
                           : aav == AA_FXAA ? T(L"A light blur over the whole picture. Text goes a bit soft.")
                           : T(L"Smooths 3D edges, text stays sharp");
        if (dropdown(ID_AA, row(T(L"Anti-aliasing"), aasub, 240), aa, aav)) { s.anti_aliasing = aav; s.aa_chosen = true; save(); }
        // frame rate: the game's own, fixed rates or the monitor's; a rate typed into the ini keeps an entry
        const int mhz = monitor_hz();
        std::vector<int> rv = {0, 60, 120, 144, 165, 240};
        if (s.frame_rate > 0 && std::find(rv.begin(), rv.end(), s.frame_rate) == rv.end()) { rv.push_back(s.frame_rate); std::sort(rv.begin(), rv.end()); }
        rv.push_back(FRAME_RATE_MONITOR);
        std::vector<std::wstring> fr;
        for (int r : rv) fr.push_back(r == 0 ? T(L"Original") : r == FRAME_RATE_MONITOR ? T(L"Monitor · ") + std::to_wstring(mhz) + L" Hz" : std::to_wstring(r) + L" fps");
        int fv = (int)(std::find(rv.begin(), rv.end(), s.frame_rate) - rv.begin());
        std::wstring fsub = s.frame_rate == 0 ? T(L"Just as the game shipped: 30 fps in battle")
                          : settings_vsync(s) && s.frame_rate > mhz
                                ? TF(L"V-Sync caps it at your monitor's {0} Hz", {std::to_wstring(mhz)})
                          : T(L"Adds in-between frames, the game itself runs no faster (F10)");
        if (dropdown(ID_FRAMERATE, row(T(L"Frame rate"), fsub, 240), fr, fv)) { s.frame_rate = rv[fv]; save(); }
        break;
    }
    case 1: {
        if (!phone) { // there the game has the whole screen
            std::vector<std::wstring> dm = {T(L"Window"), T(L"Borderless"), T(L"Fullscreen")};
#ifdef __APPLE__ // macOS keeps F11 for itself
            const wchar_t* const full_key = T(L"Option+Return flips it mid-game");
#else
            const wchar_t* const full_key = T(L"F11 or Alt+Enter flips it mid-game");
#endif
            if (segmented(ID_DISPLAY, row(T(L"Display"), full_key, segmented_width(dm)), dm, s.display)) save();
            if (s.display == DISPLAY_WINDOW) {
                std::vector<std::wstring> ws;
                int wv = -1;
                for (int k = 0; k < (int)(sizeof kSizes / sizeof kSizes[0]); k++) {
                    ws.push_back(size_label(kSizes[k].w, kSizes[k].h));
                    if (kSizes[k].w == s.window_w && kSizes[k].h == s.window_h) wv = k;
                }
                if (wv < 0) { ws.push_back(std::to_wstring(s.window_w) + L" × " + std::to_wstring(s.window_h) + T(L"  (your size)")); wv = (int)ws.size() - 1; }
                if (dropdown(ID_WINSIZE, row(T(L"Window size"), T(L"How big the game window opens"), 240), ws, wv) &&
                    wv < (int)(sizeof kSizes / sizeof kSizes[0])) {
                    s.window_w = kSizes[wv].w;
                    s.window_h = kSizes[wv].h;
                    save();
                }
            } else {
                // the screen's resolution: Fullscreen switches the monitor to it, Borderless keeps the desktop's
                const ScreenModes& sm = screen_modes();
                const bool ex = s.display == DISPLAY_FULLSCREEN;
                std::vector<std::wstring> rs = {sm.desk_w > 0 ? T(L"Desktop · ") + std::to_wstring(sm.desk_w) + L" × " + std::to_wstring(sm.desk_h) : T(L"Desktop")};
                std::vector<std::pair<int, int>> rv = {{0, 0}};
                for (const auto& z : sm.sizes) { rs.push_back(size_label(z.first, z.second)); rv.push_back(z); }
                int v = 0;
                if (ex && s.fullscreen_w > 0 && !(s.fullscreen_w == sm.desk_w && s.fullscreen_h == sm.desk_h)) {
                    auto it = std::find(rv.begin(), rv.end(), std::make_pair(s.fullscreen_w, s.fullscreen_h));
                    if (it != rv.end()) v = (int)(it - rv.begin());
                    else {
                        rs.push_back(std::to_wstring(s.fullscreen_w) + L" × " + std::to_wstring(s.fullscreen_h) + T(L"  (not on this screen)"));
                        rv.push_back({s.fullscreen_w, s.fullscreen_h});
                        v = (int)rv.size() - 1;
                    }
                }
                const wchar_t* fssub = ex ? T(L"Your screen switches to this while you play")
                                          : T(L"Borderless keeps your desktop's. Fullscreen can change it.");
                if (dropdown(ID_FSRES, row(T(L"Screen resolution"), fssub, 240, ex), rs, v, ex)) {
                    s.fullscreen_w = rv[v].first;
                    s.fullscreen_h = rv[v].second;
                    save();
                }
            }
        }
        std::vector<std::wstring> asp = {L"4:3", L"16:9", T(L"Wide"), T(L"Stretch")};
        static const wchar_t* asp_sub[] = {N_(L"The original shape (F6 cycles in game)"), N_(L"Always 16:9"),
                                           N_(L"Your screen's shape (with Widescreen)"),
                                           N_(L"Fills the window, whatever its shape")};
        // the buttons' order is not the setting's: Wide and Stretch swap places
        static const int asp_mode[] = {ASPECT_4_3, ASPECT_16_9, ASPECT_WIDE, ASPECT_STRETCH};
        int av = 0;
        for (int i = 0; i < (int)asp.size(); i++) if (asp_mode[i] == settings_aspect(s)) av = i;
        if (segmented(ID_ASPECT, row(T(L"Aspect"), T(asp_sub[av]), segmented_width(asp)), asp, av)) { s.aspect = asp_mode[av]; save(); }
        std::vector<std::wstring> scl = {T(L"Sharp"), T(L"Smooth")};
        int bv = s.bilinear ? 1 : 0;
        if (segmented(ID_SCALING,
                      row(T(L"Scaling"), T(L"How the picture gets blown up to fit the window (F5)"),
                          segmented_width(scl)),
                      scl, bv)) {
            s.bilinear = bv == 1;
            save();
        }
        if (toggle(ID_WIDESCREEN,
                   row(T(L"Widescreen"),
                       T(L"A wider 3D view (F4). The HUD stays in the corners; things can pop in at the edges."), 52),
                   s.widescreen))
            save();
#ifdef __APPLE__ // always on (settings_vsync): shown switched on and locked, the ini value stays as it is
        bool vs_on = true;
        toggle(ID_VSYNC, row(L"V-Sync", T(L"Always on: macOS shows every window at the monitor's rate"), 52, false), vs_on, false);
#else
        if (toggle(ID_VSYNC, row(L"V-Sync", T(L"Waits for your monitor, so the picture never tears"), 52), s.vsync))
            save();
#endif
        if (toggle(ID_SHOWFPS,
                   row(T(L"FPS counter"),
                       T(L"Frames per second in the top left, next to the game's own rate (Shift+F10)"), 52),
                   s.show_fps))
            save();
        {
            static const int hud_pct[] = {60, 75, 90, 100};
            std::vector<std::wstring> hs = {L"60%", L"75%", L"90%", L"100%"};
            int hv = 1;
            for (int i = 0; i < 4; i++) if (hud_pct[i] == s.hud_scale) hv = i;
            if (s.hud_scale != hud_pct[hv]) { hs.push_back(std::to_wstring(s.hud_scale) + L"%"); hv = 4; }
            if (segmented(ID_HUDSCALE, row(T(L"HUD size"), T(L"Health, ammo and the map, each in its corner"),
                                         segmented_width(hs)), hs, hv) && hv < 4) {
                s.hud_scale = hud_pct[hv];
                save();
            }
        }
        if (!phone) { // the launcher's own: one layout, drawn larger (window_size.h)
            const std::vector<std::wstring> sizes = {T(L"Automatic"), T(L"Normal"), T(L"Large"), T(L"Larger")};
            int v = std::clamp(s.launcher_size, 0, 3);
            const wchar_t* const sub = v == LAUNCHER_SIZE_AUTO ? T(L"Bigger by itself when the launcher fills a large screen, as a TV")
                                     : v == LAUNCHER_SIZE_NORMAL ? T(L"The launcher's own size, as it has always been")
                                     : T(L"Bigger text and buttons, for a TV or a screen far away");
            if (dropdown(ID_LAUNCHER_SIZE, row(T(L"Launcher size"), sub, 200), sizes, v)) {
                s.launcher_size = v;
                save();
                plat::size_changed();
            }
        }
#ifndef _WIN32
        if (!phone) {
#ifdef __APPLE__ // macOS keeps F11 for itself
            const wchar_t* const sub = T(L"The launcher takes the whole screen");
#else
            const wchar_t* const sub = T(L"The launcher takes the whole screen (F11)");
#endif
            bool full = s.launcher_fullscreen;
            if (toggle(ID_LAUNCHER_FULL, row(T(L"Launcher in full screen"), sub, 52), full)) app_fullscreen(full);
        }
#endif
        break;
    }
    case 2: {
        if (!phone) {
            Rc dr = row(T(L"Disc image"),
                        g_settings.disc.empty() ? T(L"Not picked yet: only Story Mode needs it") : plat::from_ini_path(g_settings.disc), 128);
            if (button_tonal(ID_DISC_ROW, {dr.x, dr.y + 4, dr.w, 40}, T(L"Choose"), ic::folder)) choose_disc();
        }
        { // the launcher's too
            static const std::vector<std::wstring> langs = {L"English", L"Italiano", L"Espa\u00F1ol"};
            int v = std::clamp(s.language, 0, 2);
            if (dropdown(ID_LANGUAGE, row(T(L"Language"), T(L"The one of the game and of the launcher"), 200), langs, v)) {
                s.language = v;
                save();
                use_language();
            }
        }
        // Story Mode's CPU speed (cpu_cycles_per_instruction) and smooth sound are set in the ini only
        Rc vr = row(T(L"Volume"), T(L"Music, voices and effects. 100% is how the game shipped."), 280);
        int vol = s.volume;
        Rc track = {vr.x + 10, vr.y, vr.w - 70, vr.h};
        if (slider(ID_VOLUME, track, vol, 0, 200)) { s.volume = vol; request_frame(); }
        // stop indicator at 100%, the original loudness (hidden under the handle)
        if (std::abs(s.volume - 100) > 6) circle(track.x + track.w / 2, track.y + track.h / 2, 2, s.volume > 100 ? col::on_primary : col::primary);
        static int saved_volume = -1;
        if (!held(ID_VOLUME) && saved_volume != s.volume) { if (saved_volume >= 0) save(); saved_volume = s.volume; } // one write per drag
        text(std::to_wstring(s.volume) + L"%", {vr.r() - 48, vr.y, 48, vr.h}, F_LABEL, col::on_surface, A_RIGHT);
        { // the launcher's own: moving, choosing, going back
            static const int kLoud[] = {0, 30, 60, 100};
            const std::vector<std::wstring> loud = {T(L"Silent"), T(L"Quiet"), T(L"Normal"), T(L"Loud")};
            int v = 0;
            for (int i = 0; i < 4; i++) if (s.launcher_sounds >= kLoud[i]) v = i;
            if (segmented(ID_LAUNCHER_SOUNDS, row(T(L"Launcher sounds"), T(L"A short sound when you move, choose and go back in the launcher"),
                                                  segmented_width(loud)), loud, v)) {
                s.launcher_sounds = kLoud[v];
                save();
            }
        }
        if (phone && music_can()) { // a computer has it in the title bar
            const Rc mr = row(T(L"Launcher music"), T(L"The song of the launcher. It stops while you play"), 196);
            music_controls({mr.x, mr.y + (mr.h - 36) / 2, mr.w, 36});
        }
        if (!phone && toggle(ID_UPDATE_AUTO,
                   row(T(L"Check for updates"), T(L"Has a look on GitHub for a new version when the launcher opens"), 52),
                   s.check_updates))
            save();
        if (!phone && toggle(ID_DISCORD,
                   row(T(L"Discord status"),
                       T(L"Shows your Discord friends what you're playing, from when the launcher opens"), 52),
                   s.discord))
            save();
        if (toggle(ID_ONLINE_CHAT,
                   row(T(L"Chat in battle"),
                       T(L"Online: read what the others write, and answer without leaving the battle"), 52),
                   s.online_chat))
            save();
        const std::wstring read = T(L"Read the last one");
        const float read_width = text_width(read, F_LABEL) + 32;
        const Rc rr = row(T(L"Problem reports"), T(L"Tells us when the game crashes, freezes or runs slowly. Never who you are"), read_width + 12 + 52);
        if (button_text(ID_REPORTS_READ, {rr.x, rr.y + 4, read_width, 40}, read)) last_report_open(problem_reports::last(), problem_reports::last_is_sent());
        bool reports = s.problem_reports == REPORTS_YES;
        if (toggle(ID_REPORTS, {rr.r() - 52, rr.y, 52, rr.h}, reports)) {
            s.problem_reports = reports ? REPORTS_YES : REPORTS_NO;
            save();
            problem_reports::answered();
        }
        break;
    }
    case 3: {
        if (phone) {
            const std::vector<std::wstring> when = {T(L"Auto"), T(L"Always"), T(L"Never")};
            static const wchar_t* does[] = {N_(L"Shown until you connect a controller, then out of the way"),
                                            N_(L"On the screen also with a controller connected"), N_(L"Never on the screen: you need a controller to play")};
            if (segmented(ID_TOUCH_CONTROLS, row(T(L"On-screen controls"), T(does[s.touch_controls]), segmented_width(when)), when, s.touch_controls)) save();
        }
        std::vector<std::wstring> icons = {T(L"Auto"), L"PlayStation", L"Xbox"};
        if (!phone) icons.push_back(T(L"Keyboard"));
        if (segmented(ID_ICONS,
                      row(T(L"Button prompts"), T(L"Auto goes with whatever you touched last"), segmented_width(icons)),
                      icons, s.button_icons))
            save();
        if (toggle(ID_VIBRATION, row(T(L"Vibration"), T(L"Rumble in your controller"), 52), s.vibration)) save();
        if (toggle(ID_ANALOG,
                   row(T(L"Analog stick"), T(L"Walk any way you like with the left stick (off: 8 directions)"), 52),
                   s.analog_stick))
            save();
        if (!phone && toggle(ID_MOUSE_AIM, row(T(L"Mouse aim"), T(L"In a battle your buddy looks where the mouse points, whichever way he walks"), 52),
                   s.mouse_aim))
            save();
        if (toggle(ID_AIM_ASSIST, row(T(L"Aim assist"), T(L"Your buddy finds a target by himself (off: he fires straight where he looks)"), 52),
                   s.aim_assist))
            save();
        if (!phone && toggle(ID_MOVE_TO_AIM,
                   row(T(L"Move towards aim"), T(L"With mouse aim: up walks to the pointer, left and right sidestep"), 52), s.move_to_aim))
            save();
        std::vector<std::wstring> distances;
        for (int percent = VIEW_NEAREST; percent <= VIEW_FARTHEST; percent += VIEW_STEP) distances.push_back(std::to_wstring(percent) + L"%");
        const auto distance_row = [&](int id, const wchar_t* name, const wchar_t* about, int& percent) {
            int v = (percent - VIEW_NEAREST) / VIEW_STEP;
            if (!segmented(id, row(name, about, segmented_width(distances)), distances, v)) return;
            percent = VIEW_NEAREST + v * VIEW_STEP;
            save();
        };
        distance_row(ID_VIEW_DISTANCE, T(L"View distance"), T(L"More of the battlefield, smaller. In a battle: Ctrl + wheel"), s.view_distance);
        distance_row(ID_VIEW_DISTANCE_LARGE, T(L"On large maps"), T(L"The view distance on maps larger than 64 x 64"), s.view_distance_large);
        break;
    }
    case 4: tab_buttons(); break;
    case TAB_STORY: tab_story(); break;
    }
    if (phone) pop_clip();
}

// a note's height in a list cw wide (the room left of its scroll bar)
static float note_h(const NoteLine& n, float cw) {
    return n.kind == 0 ? 52 : n.kind == 1 ? 34 : ui::text_height(n.text, F_BODY, n.kind == 2 ? cw - 20 : cw) + 10;
}

// notes in view, scrolled by the wheel over them (eased by anim_id), with their scroll bar: the patch notes page
// and the update pop-up. The furthest scroll, 0 if they fit.
static float notes_list(const std::vector<NoteLine>& notes, Rc view, float& scroll, int anim_id) {
    using namespace ui;
    const float cx = view.x, cw = view.w - 24;
    // measure, then draw with the scroll offset
    float total = 0;
    std::vector<float> hs(notes.size());
    for (size_t i = 0; i < notes.size(); i++) {
        hs[i] = note_h(notes[i], cw);
        total += hs[i];
    }
    const float maxs = scroll_area(view, total + 16, scroll, 72);
    float sy = anim(anim_id, scroll, 20);
    push_clip(view);
    float y = view.y - sy;
    for (size_t i = 0; i < notes.size(); i++) {
        const NoteLine& n = notes[i];
        if (y + hs[i] >= view.y && y <= view.b()) {
            if (n.kind == 0) text(n.text, {cx, y + 14, cw, 32}, F_TITLE_LARGE, col::on_surface);
            else if (n.kind == 1) text(n.text, {cx, y + 6, cw, 24}, F_BUTTON, col::tertiary);
            else if (n.kind == 2) {
                circle(cx + 6, y + 11, 2.5f, col::on_surface_variant);
                text(n.text, {cx + 20, y, cw - 20, hs[i]}, F_BODY, col::on_surface, A_LEFT, true);
            } else text(n.text, {cx, y, cw, hs[i]}, F_BODY, col::on_surface_variant, A_LEFT, true);
        }
        y += hs[i];
    }
    pop_clip();
    if (maxs > 0) { // scroll position
        float th = std::max(32.0f, view.h * view.h / (total + 16));
        float ty = view.y + (view.h - th) * (sy / maxs);
        fill({view.r() - 4, ty, 4, th}, col::alpha(col::on_surface_variant, 0.38f), 2);
    }
    return maxs;
}

// ---------------------------------------------------------------- the ONLINE page
// The server's listed rooms (online.cpp), a room code to type, Quick Match and new rooms. Each starts the game of
// the disc at hand with its room (--code, --listed, --room, --quick) and --exit-after-session: the game opens in
// the room's waiting room and, once the room or the session is left, the launcher shows again. The list needs the
// game's own fingerprints (build and disc, which the server matches): the game writes them (--online-ids) once per
// game and disc, on a thread of its own.
struct OnlineIds { int state = 0; std::wstring key; uint64_t build = 0, disc = 0; int proto = 0; } static s_ids; // 0 none, 1 asking, 2 known, 3 failed
static std::mutex s_ids_mutex;
static std::string s_code;      // the room code being typed
static bool s_list_on;          // the room list runs (online_list_start)

static void online_changed() { plat::post(MSG_ONLINE, 0); }

// the game's fingerprints: known, being asked for (false meanwhile), or failed
static bool online_ids(uint64_t& build, uint64_t& disc) {
    const std::wstring exe = s_dir + game_name();
    const plat::FileInfo fe = plat::file_info(exe);
    const std::wstring key = exe + L"|" + std::to_wstring(fe.mtime);
    std::lock_guard<std::mutex> g(s_ids_mutex);
    if (s_ids.key == key) {
        build = s_ids.build;
        disc = s_ids.disc;
        return s_ids.state == 2;
    }
    if (s_ids.state == 1 || !fe.exists) return false; // one at a time; no game: nothing to ask
    s_ids = OnlineIds();
    s_ids.state = 1;
    s_ids.key = key;
    const std::wstring dir = s_dir, file = s_dir + L"online_ids.tmp";
    std::thread([exe, dir, file, key, version = plat::to_utf8(s_version)] {
        std::string path;
        plat::to_ini_path(file, path);
        const int code = plat::run_wait(exe, dir, {"--online-ids", path, "--version", version});
        unsigned long long b = 0, d = 0;
        int proto = 0;
        bool ok = false;
        if (FILE* f = code == 0 ? plat::open_file(file, "rb") : nullptr) {
            ok = fscanf(f, "%llx %llx %d", &b, &d, &proto) >= 2;
            fclose(f);
        }
        std::remove(path.c_str());
        {
            std::lock_guard<std::mutex> g2(s_ids_mutex);
            if (s_ids.key == key) {
                s_ids.state = ok ? 2 : 3;
                s_ids.build = b;
                s_ids.disc = d;
                s_ids.proto = proto;
            }
        }
        plat::post(MSG_ONLINE, 0);
    }).detach();
    return false;
}

// what this launcher's games run, as a room says it (the online protocol: once the game has told its fingerprints)
static tbm::About my_about() {
    std::lock_guard<std::mutex> g(s_ids_mutex);
    return tbm::about_make(plat::to_utf8(s_version).c_str(), (uint16_t)s_ids.proto,
                           plat::to_utf8(kDiscCode).c_str());
}
// "Version 0.15.0  ·  European disc (SCES-02986)"
static std::wstring about_line(const tbm::About& a) {
    const std::string v = tbm::about_version(a), d = tbm::about_disc(a);
    if (!a.proto && v.empty()) return T(L"Older version");
    return (v.empty() ? std::wstring(T(L"Unknown version")) : TF(L"Version {0}", {plat::from_utf8(v)})) +
           (d.empty() ? L"" : L"  \u00B7  " + said(d));
}

// the list runs while the page is up and the game is not, and in a Quick Match waiting room (others_note)
static void online_tick() {
    const RoomView& v = s_rv;
    const bool quick_wait = s_room && v.quick && !v.between && !v.playing && (v.stage == 1 || v.stage == 4);
    const bool page = s_page == 3;
    const bool want = page && (s_room ? quick_wait : !s_game);
    uint64_t build = 0, disc = 0;
    if (want && !s_list_on && online_ids(build, disc)) {
        online_list_start(g_settings.match_server, build, disc, online_changed);
        s_list_on = true;
    } else if (!want && s_list_on) {
        online_list_stop();
        s_list_on = false;
    }
}

// Why Quick Match and the list find nobody: players wait in open rooms this game can't join (the server's OTHERS
// counts, or the rooms themselves; an older server sends none). Another version: the update check tells who is behind, when it ran.
static std::wstring others_note(const OnlineList& L) {
    const auto who = [](int n) {
        return n == 1 ? std::wstring(T(L"1 player here is")) : std::to_wstring(n) + T(L" players here are");
    };
    if (L.state != ONL_OK) return L"";
    for (const OnlineRoom& r : L.rooms) // a server that says what each room runs: the fullest of those it can't join
        if (r.told && !r.can_join)
            return (r.players == 1 ? std::wstring(T(L"1 player waits")) : std::to_wstring(r.players) + T(L" players wait")) +
                   T(L" in a room you can't join. ") + said(tbm::about_mismatch(my_about(), r.about, r.same));
    if (L.other_build > 0) {
        if (s_update == UPD_AVAILABLE)
            return who(L.other_build) + T(L" on another version, and a newer one is out: update to play with them.");
        if (s_update == UPD_LATEST)
            return who(L.other_build) + T(L" on an older version: they need to update to play with you.");
        return who(L.other_build) + T(L" on another version of the game: only the same version can play together.");
    }
    if (L.other_disc > 0)
        return who(L.other_disc) +
               T(L" with other game data: it has to be the same to play together.");
    if (L.other_both > 0 && s_update == UPD_AVAILABLE)
        return who(L.other_both) +
               T(L" on another version, or with other game data. A newer version is out: update first.");
    if (L.other_both > 0)
        return who(L.other_both) +
               T(L" with other game data or another version: you can't play together.");
    return L"";
}
static void others_banner(const std::wstring& note, Rc r) {
    using namespace ui;
    fill(r, col::tertiary_container, 10);
    icon(ic::info, {r.x + 12, r.y + (r.h - 24) / 2, 24, 24}, col::on_tertiary_container);
    const float w = r.w - 60, h = std::min(r.h, text_height(note, F_BODY_SMALL, w));
    text(note, {r.x + 48, r.y + (r.h - h) / 2, w, h + 1}, F_BODY_SMALL, col::on_tertiary_container, A_LEFT, true);
}

// the waiting room of the game started in the background: the game sends its state (launcher_link.cpp), the page
// draws it and sends START and LEAVE back; the launcher hides once the match begins and shows when the game ends
// what the room's board shows. On a computer the chat (offline: who plays and what the crates make) has a board of its own
// beside it; on a phone it is one more page of this one
enum RoomTab { ROOM_BATTLE, ROOM_RULES, ROOM_CHAT, ROOM_PLAYERS };
static int s_room_tab;
static bool s_chat_unread;       // a line came while the chat was not in sight
static int s_advice_closed; // the advice on the referee (RoomView::Advice) that the host closed in this room
static int s_advice_told;   // the one that made the chat's page say it has news: on a phone it is there
static std::string s_rules_sent; // the "rules ..." line the game has, as s_pick_sent
static unsigned long long s_rules_at;

static std::string s_chat;       // the room's chat line being typed (shared/chat_text.h; chat_section)
static void battles_known();
static void room_ended() {
    if (!s_room) return;
    s_chat.clear();
    s_pick_sent.clear(); // a new room's game hears the choice again (the choice itself stays)
    s_rules_sent.clear();
    s_room = false;
    s_room_tab = ROOM_BATTLE;
    s_chat_unread = false;
    s_advice_closed = s_advice_told = RoomView::ADVICE_NONE;
    s_rv = RoomView();
    room_link_close();
    battles_known(); // an online room's were its host's
    plat::kill_timer(TIMER_ROOM);
}

static unsigned long long s_room_at; // the room's game was started then
static bool room_silent() { return s_room && !s_rv.heard && plat::ticks_ms() - s_room_at > 20000; } // it boots in a few seconds
static void room_leave() {
    if (s_rv.heard) { room_link_send("leave"); return; }
    s_stopped = true; // it has not said where it listens: nothing sent would reach it
    plat::stop_game();
}

static std::string s_pass_sent;
static void solo_tick();
static void told_follow(const RoomView& v);
static void battle_map_follow(const RoomView& v);
static bool chat_news() {
    if (!room_chat_new()) return false;
    s_chat_unread = frame::phone() && s_room_tab != ROOM_CHAT;
    return true;
}
static void room_tick() {
    if (!s_room) return;
    online_tick();
    if (!room_link_poll(s_rv)) {
        if (room_silent()) plat::redraw();
        if (chat_news()) plat::redraw(); // a chat line came on its own
        return;
    }
    chat_news();
    told_follow(s_rv);
    if (s_rv.solo) solo_tick();
    else { // who plays here, for the match server; again now and then, a line may be lost
        static int turn;
        const std::string p = community::pass();
        if (p != s_pass_sent || turn++ % 20 == 0) room_link_send(("pass " + p).c_str());
        s_pass_sent = p;
    }
    battle_map_follow(s_rv);
    if (s_rv.playing) plat::hide_window();      // the match's window is up
    else if (s_rv.between) plat::show_window(); // a battle is over: the next one is picked here
    music_follow();
    discord_follow();
    disc_follow();
    plat::redraw();
}

static void stars_none();
static bool s_room_back; // the game goes back to a match that is on (--rejoin)
static bool room_goes_back(const RoomView& v) { return s_room_back && !v.between; } // no waiting room to show meanwhile
static void online_go(std::vector<std::string> args) {
    args.push_back("--exit-after-session");
    s_list_on = false; // start() stops it; the page asks again when the launcher shows
    const int port = room_link_open();
    if (!port) { start(args); return; } // no local link: the game shows its own waiting room
    for (const std::string& arg : room_link_args(port)) args.push_back(arg);
    s_room = true;
    s_room_at = plat::ticks_ms();
    s_pass_sent = "?"; // this game has not heard it
    stars_none(); // they were for others
    s_room_listed = std::find(args.begin(), args.end(), "--listed") != args.end();
    s_room_back = std::find(args.begin(), args.end(), "--rejoin") != args.end();
    s_rv = RoomView();
    start(args, false);
    if (!s_game) { room_ended(); return; }
    plat::set_timer(TIMER_ROOM, 100);
}

// The Offline Battle's players and computer teams
static int s_solo_humans = 1;     // the players on this PC, 1-4, as picked; solo_humans() of them can sit down now
static int s_solo_cpus = -1;      // the computer teams as picked: -1 as many as the map holds
static int solo_humans(const RoomView& v) { return std::clamp(s_solo_humans, 1, std::min(1 + v.pads, 4)); }
// a room online: the computer teams that the host picked (0 at first)
static int s_room_cpus = 0;

// The battle the host picks here (BATTLE SELECT's rows: the game's START brings it to every player). The battle types
// in BATTLE SELECT's order and the battle type their maps' records hold; a map fits a type with a record of it for at
// least the room's players (exactly that many for the Bomb Ball maps, as the game's own map choice does). The maps'
// names are pictures in the game: these are their titles; one the game has but this table not reads "Map N".
static int record_type(int type) { return (int)tbmap::BATTLE_TYPES[type].record; }
static const struct { int map; const wchar_t* name; } kMapNames[] = {
    {0, L"Battle Hill"}, {6, L"Quarrelsome Quarry"}, {8, L"Sphinx Jinx"}, {11, L"Flock Rocking Bleats"},
    {17, L"Ice Scream"}, {21, L"Chocks Wahay!"}, {25, L"Temple Tantrum"}, {31, L"Space City"},
    {34, L"Footie Loose"}, {42, L"Flog Raw"}, {43, L"Slippery Pop Shot"}, {44, L"Moon Goes Boom"},
    {35, L"Virtual Brutality"}, {36, L"A Nile-ation"}, {37, L"Chinese Burn"}, {45, L"That's Rubbish"},
    {38, L"The Running Lamb"}, {39, L"Radjy Goo Goo Choppa"}, {40, L"Hot Doggie"}, {41, L"Pork Scratchin'"},
    {46, L"Four Fords"}, {47, L"The Great Flood"}};
// the story's levels and the tutorial (the same numbering, entry 512 + n), which a new custom map can start from: the
// level editor makes them battle maps (tb_tbmap.py --new). Their names as their files have them.
static const struct { int map; const wchar_t* name; } kStoryNames[] = {
    {1, L"That's Rubbish"}, {2, L"Bow Wow Kapow"}, {3, L"Piggy in the Middle"}, {4, L"Rong Bros"}, {5, L"Countryvile"},
    {7, L"A Nile-ation"}, {9, L"Camel Strain"}, {10, L"Who'ra"}, {12, L"Camouflage Sabotage"}, {13, L"Nursery Crimes"},
    {14, L"Ewe Fiend"}, {15, L"Sub Zero Hero"}, {16, L"Herdie Birdie"}, {18, L"Kill 'Em 'n' Scarpa"}, {19, L"Chinese Burn"},
    {20, L"Return to Sender"}, {22, L"Mad Mechs"}, {23, L"Inflammable Cannibals"}, {24, L"Fumble in the Jungle"},
    {26, L"In for a Pound"}, {27, L"On Yer Bike"}, {28, L"Gangstar"}, {29, L"Lava Palaver"}, {30, L"Bossa Nova"},
    {32, L"Tutorial"}};
static bool story_level(int m) {
    for (const auto& n : kStoryNames) if (n.map == m) return true;
    return false;
}
static const int kLimitPoints = 4;   // the last of the limits: a score to reach, not a time
static const int kToysSet = 26;   // and past it: a set of the player's own (TOYS_SET; toy_sets.h)
static const int kToysMap = 25;   // the map's own toys, past the game's 25 choices (game/console/psx.h TOYS_MAP)
// buddies: the most a team can have, 0 as the map says; stars: each team's strength stars, 0 to 5, in the seats' order
struct BattlePick { int type = 0, map = 0, limit = 1, toys = kToysMap, buddies = 0; tbmap::TeamStars stars = {}; std::wstring set; };   // set: with toys kToysSet, the file of the player's own one
static BattlePick s_pick;
static bool s_toys_open;         // the toys picker: every choice with what it holds
static std::wstring s_session_set;   // the set that the session began with, which it keeps
static void stars_none() { s_pick.stars = {}; }
static bool s_map_picked;           // the player picked the map: it stays, even when it turns out too small
static int s_pick_map_buddies;     // what the map said when they were picked
static unsigned long long s_pick_at;

static std::wstring map_name(int m) {
    for (const auto& c : room_battles().custom) if (c.map == m) return plat::from_utf8(c.name);   // a custom level
    for (const auto& n : kMapNames) if (n.map == m) return n.name;
    for (const auto& n : kStoryNames) if (n.map == m) return n.name;
    return T(L"Map ") + std::to_wstring(m + 1);
}
// The bases that a map has in a battle of that type, 0: it has no such battle. A map's record says the most teams of a
// battle of its type, which is the bases it has (a custom level's may be 5 to 12)
static int bases_of(const BattleCatalog& c, int m, int type) {
    int most = 0;
    if (m >= 0 && m < (int)c.maps.size())
        for (const auto& r : c.maps[m]) if (r.first == record_type(type)) most = std::max(most, r.second);
    return std::min(most, tbmap::MOST_TEAMS);
}
// Who has the bases of the battle's map: the players first, then the computer teams (shared/battle_places.h)
struct Places {
    int players = 1, computers = 0, bases = 0;   // bases 0: not known yet
    bool full = false;                           // the map is played with every base taken
    bool too_many() const { return bases && players > bases; }
    int free() const { return std::max(0, bases - players - computers); }
};
static bool room_picks(const RoomView& v);
static Places places(const RoomView& v) {
    Places p;
    p.players = v.solo ? solo_humans(v) : std::max(1, v.between ? v.players : v.count);
    if (!v.solo && !room_picks(v)) { // as the host's game said
        p.bases = v.pick[0] ? v.bases : 0;
        p.computers = p.bases ? std::clamp(v.pick[5], 0, std::max(0, p.bases - p.players)) : 0;
        return p;
    }
    p.bases = bases_of(room_battles(), s_pick.map, s_pick.type);
    p.full = battle_places::always_full(s_pick.map);
    // a match online has two players at least, and a player alone at least one team against them
    const int humans = v.solo ? p.players : std::max(2, p.players);
    const int asked = !v.solo ? s_room_cpus : s_solo_cpus < 0 ? tbmap::MOST_TEAMS : std::max(s_solo_cpus, humans > 1 ? 0 : 1);
    p.computers = std::max(0, battle_places::computers(asked, humans, p.bases, p.full));
    return p;
}
// the host's battle to its game, again every 2 s (the game may have missed one): it goes with START
// ---------------------------------------------------------------- the maps' pictures and the map picker
// Each map from above, as the game draws it (--map-pictures, game/app/launcher_files.h: map_<n>.png, custom_<id>.png, made
// once per disc in mappics/<disc code>/ and again when a custom level has none yet), shown by the map picker: the
// game's maps and the custom levels apart, a tile each.
static bool read_all(const std::wstring& path, std::vector<unsigned char>& out, long long most);
static std::map<std::string, ui::Picture> s_pics;   // by file name without .png
static std::atomic<int> s_pics_state{0};             // 0 not asked, 1 being made, 2 made (to read)
static std::string s_battle_lines;                   // battles.txt, made with them: the battles, as a room's game tells them
static std::wstring s_pics_exe, s_pics_dir;          // for the worker
static std::wstring pics_dir() { return s_dir + L"mappics" + plat::kSep + kDiscCode + plat::kSep; }
static void pics_worker() {
    plat::run_wait(s_pics_exe, s_dir, {"--map-pictures", plat::to_utf8(s_pics_dir)});
    s_pics_state = 2;
}
// the battles there are on this PC, from the run that made the pictures. A room online has those that its game tells
static void battles_known() {
    room_battles_reset();
    for (size_t at = 0; at < s_battle_lines.size();) {
        const size_t end = std::min(s_battle_lines.find('\n', at), s_battle_lines.size());
        room_battles_feed(s_battle_lines.substr(at, end - at).c_str());
        at = end + 1;
    }
}
static const ui::Picture* map_picture(const std::string& key) {
    auto it = s_pics.find(key);
    return it == s_pics.end() ? nullptr : &it->second;
}
static std::string map_key(int m) {
    for (const auto& c : room_battles().custom) if (c.map == m) return "custom_" + c.id;
    return "map_" + std::to_string(m);
}
// its cover: the game's loading picture, its art with the map's name (a custom level's loading.png)
static std::string cover_key(int m) {
    const std::string k = map_key(m);
    return "cover_" + (k.compare(0, 4, "map_") == 0 ? k.substr(4) : k);
}
// a map's pictures in r: its cover with the map from above in a corner, or the one it has; false none
static bool map_pictures(Rc r, const std::string& cover, const std::string& mini, float radius) {
    using namespace ui;
    const Picture* cv = map_picture(cover);
    const Picture* mp = map_picture(mini);
    if (!cv && !mp) return false;
    image(cv ? *cv : *mp, r, radius);
    if (cv && mp && r.w >= 90) {   // in the corner the name (in the middle) leaves free
        const float w = r.w * 0.32f, h = w * 0.75f;
        const Rc m = {r.r() - w - 5, r.b() - h - 5, w, h};
        fill({m.x - 2, m.y - 2, m.w + 4, m.h + 4}, kInk, radius * 0.5f + 2);
        image(*mp, m, radius * 0.5f);
    }
    return true;
}
// the pictures: read when made; made once a launcher run (a custom level may have changed), after the maps change
// (maps_scan) and when a map has none (once per set of maps). A game may be running: the pictures are another run of
// it, with its own log (game/app/main.cpp).
static bool s_pics_stale = true;
static bool s_shooting;   // app_shots: the pictures earlier runs made, no game is run
static void pics_tick(const std::vector<std::string>& want) {
    if (s_pics_state == 1) return;
    if (s_pics_state == 2) {
        s_pics_state = 0;
        plat::kill_timer(TIMER_PICS);
        s_pics.clear();   // what the folder holds now (a removed level's pictures are gone)
        std::vector<unsigned char> battles;
        if (read_all(pics_dir() + L"battles.txt", battles, 65536)) s_battle_lines.assign(battles.begin(), battles.end());
        if (!s_room) battles_known();
        for (const std::wstring& f : plat::list_files(pics_dir(), L".png")) {
            std::vector<unsigned char> b;
            FILE* fp = plat::open_file(pics_dir() + f, "rb");
            if (!fp) continue;
            unsigned char buf[65536];
            size_t n;
            while ((n = fread(buf, 1, sizeof buf, fp)) > 0) b.insert(b.end(), buf, buf + n);
            fclose(fp);
            tbmap::Image img;
            if (!tbmap::png_read(b.data(), b.size(), img)) continue;
            ui::Picture& p = s_pics[plat::to_utf8(f.substr(0, f.size() - 4))];
            p.w = img.w;
            p.h = img.h;
            p.rgba = std::move(img.rgba);
            p.serial++;
        }
        ui::request_frame();
        return;
    }
    if (s_shooting) return;
    static bool s_read;
    static std::wstring s_for;   // the disc they are of: another disc, its own pictures
    if (s_for != pics_dir()) {
        s_for = pics_dir();
        s_pics.clear();
        s_read = false;
        s_pics_stale = true;
    }
    if (!s_read) { // what earlier runs made first: shown at once, while they are made again
        s_read = true;
        s_pics_state = 2;
        pics_tick(want);
    }
    static std::string s_tried_set;
    std::string missing;
    for (const std::string& k : want) if (!s_pics.count(k)) missing += k + ";";
    if (!s_pics_stale && (missing.empty() || missing == s_tried_set)) return;
    s_pics_stale = false;
    s_tried_set = missing;
    s_pics_exe = s_dir + game_name();
    s_pics_dir = pics_dir();
    plat::make_dirs(s_pics_dir);
    s_pics_state = 1;
    plat::set_timer(TIMER_PICS, 250);
    if (!plat::run_thread(pics_worker)) s_pics_state = 0;
}

// the order of the player's maps, wherever they are listed (by the Maps page): its menu, true when changed; that of a level's id
static bool maps_order_menu(int id, Rc r);
static size_t maps_place(const std::string& id);
static float maps_order_width();
static bool s_picker;                 // open
static std::vector<int> s_picker_maps;
static int* s_picker_to;              // where the pick goes
static float s_picker_scroll;
static int s_picker_players;          // who needs a base in the battle picked for; 0: no battle
static void picker_open(const std::vector<int>& maps, int* to, int players = 0) {
    s_picker_players = players;
    s_picker = true;
    s_picker_maps = maps;
    s_picker_to = to;
    s_picker_scroll = 0;
    if (!s_shooting) maps_scan();     // what was made or got since the Maps page was open
    ui::close_popup();
}

// a map's tile: its picture (or its name's first letter), its name under it; true when clicked
static bool map_tile(int id, Rc r, const std::string& cover, const std::string& key, const std::wstring& name, bool selected, const std::wstring& under, bool small) {
    using namespace ui;
    fill(r, selected ? col::on : col::surface_high, 12);
    if (!small) state_layer(r, id, col::on_surface, 12);
    const Rc pic = {r.x + 8, r.y + 8, r.w - 16, (r.w - 16) * 0.75f};
    if (!map_pictures(pic, cover, key, 8)) {
        fill(pic, col::surface_low, 8);
        text(name.substr(0, 1), pic, F_HEADLINE, col::on_surface_variant, A_CENTER);
    }
    if (small) fill(pic, col::alpha(col::surface_high, 0.62f), 8);
    text(name, {r.x + 10, pic.b() + 6, r.w - 20, 20}, F_LABEL, small ? col::on_surface_variant : selected ? col::on_secondary_container : col::on_surface, A_CENTER);
    if (!under.empty()) text(under, {r.x + 6, pic.b() + 25, r.w - 12, 18}, F_LABEL_SMALL, small ? col::error : col::on_surface_variant, A_CENTER);
    return !small && clicked(id, r);
}

static void picker_draw() {
    using namespace ui;
    if (!s_picker) return;
    look::scrim();
    const Rc p = frame::over();
    look::board(p, 20);
    text(T(L"Choose a map"), {p.x + 28, p.y + 20, p.w - 120, 36}, F_TITLE_LARGE, col::on_surface);
    if (icon_button(ID_PICK_CLOSE, {p.r() - 60, p.y + 16, 44, 44}, ic::close) || in.escape) { s_picker = false; request_frame(); return; }
    std::vector<int> game, story, custom;
    for (int m : s_picker_maps) (m >= 48 ? custom : story_level(m) ? story : game).push_back(m);
    std::map<int, size_t> place;
    for (const auto& c : room_battles().custom) place[c.map] = maps_place(c.id);
    std::stable_sort(custom.begin(), custom.end(), [&](int a, int b) { return place[a] < place[b]; });
    std::vector<std::string> keys;
    for (int m : s_picker_maps) keys.push_back(map_key(m));
    pics_tick(keys);
    const Rc view = {p.x + 20, p.y + 68, p.w - 40, p.h - 88};
    const float gap = 14;
    const int cols = std::max(1, (int)((view.w + gap) / (150 + gap)));   // tiles of about 150, filling the width
    const float tw = (view.w - (cols - 1) * gap) / cols, th = (tw - 16) * 0.75f + 48 + (s_picker_players ? 18 : 0);
    const auto rows_of = [&](size_t n) { return (int)((n + cols - 1) / cols); };
    const float own_head = 52;   // over the player's own maps, the menu of their order
    const float total = 30 + rows_of(game.size()) * (th + gap) + (story.empty() ? 0 : 40 + rows_of(story.size()) * (th + gap)) +
                        (custom.empty() ? 0 : 10 + own_head + rows_of(custom.size()) * (th + gap));
    scroll_area(view, total, s_picker_scroll);
    push_clip(view);
    float y = view.y - s_picker_scroll;
    const auto section = [&](const wchar_t* title, const std::vector<int>& maps, float head = 30) {
        text(title, {view.x, y, view.w, head - 6}, F_BUTTON, col::on_surface);
        y += head;
        for (size_t i = 0; i < maps.size(); i++) {
            const Rc t = {view.x + (i % cols) * (tw + gap), y + (i / cols) * (th + gap), tw, th};
            if (t.b() < view.y || t.y > view.b()) continue;
            const int bases = s_picker_players ? bases_of(room_battles(), maps[i], s_pick.type) : 0;
            const bool small = bases < s_picker_players;
            const std::wstring n = std::to_wstring(bases);
            const std::wstring under = !s_picker_players ? L"" : small ? TF(L"{0} bases, you are {1}", {n, std::to_wstring(s_picker_players)}) : TF(L"{0} bases", {n});
            if (map_tile(ID_PICK_TILE + maps[i], t, cover_key(maps[i]), map_key(maps[i]), map_name(maps[i]), s_picker_to && *s_picker_to == maps[i], under, small)) {
                if (s_picker_to) *s_picker_to = maps[i];
                if (s_picker_to == &s_pick.map) s_map_picked = true;
                s_picker = false;
                request_frame();
            }
        }
        y += rows_of(maps.size()) * (th + gap) + 10;
    };
    section(story.empty() ? T(L"The game's maps") : T(L"Battle maps"), game);
    if (!story.empty()) section(T(L"Story and tutorial, made into Death Match maps"), story);
    if (!custom.empty()) {
        maps_order_menu(ID_PICK_ORDER, {view.r() - maps_order_width(), y + 1, maps_order_width(), 44});
        section(T(L"Custom maps"), custom, own_head);
    }
    pop_clip();
}

// ---------------------------------------------------------------- the toys: what the crates make with each choice
// Drawn with the port's own pictures of them, which the game makes with the maps' (toy_<id>.png).

// ---------------------------------------------------------------- the player's own weapons and sets
// A weapon is a .tbweapons file (docs/TBWEAPONS_FORMAT.md) in weapons/ beside maps/, where the weapon workshop of the level
// editor saves it. It is in a battle when the crates of the battle's set build it: a set (toy_sets.h) says what each pile
// of crates builds, and is picked with the toys. A level has its own weapons and crates, from the level editor.
static bool room_picks(const RoomView& v);
static std::wstring weapons_dir();
struct OwnToy {
    std::string ref;       // what a set calls it: "FILE#TOY"
    std::wstring name;
    int kind = 2;          // as BattleCatalog::Toy
    bool fresh = false;    // a new one, of which a battle has room for four
    int row = 0;           // of s_weapon_rows
};
static const int kOwnToy = 1000;   // + its place in s_own_toys: the launcher's number for it, where the game's are 0 to 179
static std::vector<OwnToy> s_own_toys;
static std::vector<ToySet> s_sets;
static int s_set_stamp;            // another number: the game reads its set again (launcher_link.cpp "weapons")
struct WeaponRow {
    std::wstring file, name, author, err;
    std::string id;               // the workshop made it: its id there, and it can be changed
    std::vector<OwnToy> toys;     // what the crates can build of it
    bool ok = false;
    int fresh = 0, changed = 0;   // new weapons, and weapons of the game's that it changes
    long long numbers = 0;        // the bytes of its weapons.json: what an online session carries
    ui::Picture icon;             // its toy's own picture ("icon_png"), w 0 none
};
static std::vector<WeaponRow> s_weapon_rows;
static float s_weapons_scroll;
static int s_weapons_confirm = -1;   // the row whose Remove asks
static int s_weapons_tab;            // 0 the weapons, 1 the sets
const int kGameToys = 180;           // the new ones are numbered after them
const int kNewWeapons = 4;           // a battle has room for this many new ones (shared/tbmap.h NEW_TOYS)
const long long kSessionBytes = 1024 * 1024;   // game/battle/weapons/weapon_set.h WEAPON_SET_MAX_NUMBERS

static std::wstring weapons_dir() { return s_dir + L"weapons" + plat::kSep; }
static bool weapons_file(const std::wstring& path) {
    std::wstring low = path;
    std::transform(low.begin(), low.end(), low.begin(), ::towlower);
    return low.size() > 10 && low.compare(low.size() - 10, 10, L".tbweapons") == 0;
}
static bool base64_bytes(const std::string& text, std::vector<unsigned char>& out) {
    unsigned acc = 0;
    int bits = 0;
    for (const char c : text) {
        int v;
        if (c >= 'A' && c <= 'Z') v = c - 'A';
        else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
        else if (c >= '0' && c <= '9') v = c - '0' + 52;
        else if (c == '+') v = 62;
        else if (c == '/') v = 63;
        else if (c == '=') break;
        else return false;
        acc = acc << 6 | (unsigned)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back((unsigned char)(acc >> bits)); }
    }
    return !out.empty();
}
// A file read for the list. The game checks every number when a battle starts; here the file has to be a set at all.
static WeaponRow weapon_row(const std::wstring& path, const std::wstring& file) {
    WeaponRow r;
    r.file = file;
    r.name = file.substr(0, file.size() - 10);
    std::vector<unsigned char> bytes;
    std::vector<std::pair<std::string, std::vector<unsigned char>>> files;
    std::string err;
    tbmap::Json manifest, numbers;
    if (!read_all(path, bytes, kSessionBytes)) err = "can't be read, or it is over 1 MB";
    else if (tbmap::unzip(bytes, files, err)) {
        bool has_manifest = false, has_numbers = false;
        for (const auto& f : files) {
            const std::string text(f.second.begin(), f.second.end());
            if (f.first == "manifest.json") has_manifest = tbmap::json_read(text, manifest) && manifest.kind == tbmap::Json::OBJ;
            if (f.first == "weapons.json") { has_numbers = tbmap::json_read(text, numbers) && numbers.kind == tbmap::Json::OBJ; r.numbers = (long long)text.size(); }
        }
        const tbmap::Json* format = has_manifest ? manifest.get("format") : nullptr;
        if (!has_manifest || !has_numbers) err = "no manifest.json or no weapons.json";
        else if (!format || format->kind != tbmap::Json::NUM || format->num != 1) err = "a format this version does not read";
    }
    r.ok = err.empty();
    r.err = said(err);
    if (!r.ok) return r;
    if (const tbmap::Json* n = manifest.get("name"); n && n->kind == tbmap::Json::STR && !n->str.empty()) r.name = plat::from_utf8(n->str.substr(0, 64));
    if (const tbmap::Json* a = manifest.get("author"); a && a->kind == tbmap::Json::STR) r.author = plat::from_utf8(a->str.substr(0, 32));
    if (const tbmap::Json* w = numbers.get("weapons"); w && w->kind == tbmap::Json::OBJ)
        for (const auto& [key, record] : w->obj) (atoi(key.c_str()) >= 89 ? r.fresh : r.changed)++;
    if (const tbmap::Json* toys = numbers.get("toys"); toys && toys->kind == tbmap::Json::OBJ)
        for (const auto& [key, toy] : toys->obj) {
            OwnToy own;
            own.ref = plat::to_utf8(file) + "#" + key;
            own.name = r.name;
            own.fresh = atoi(key.c_str()) >= 180;
            if (const tbmap::Json* n = toy.get("name_en"); n && n->kind == tbmap::Json::STR) own.name = plat::from_utf8(n->str);
            own.kind = toy.get("vehicle") ? 1 : 2;
            if (!toy.get("powerup")) r.toys.push_back(own);
            const tbmap::Json* png = toy.kind == tbmap::Json::OBJ ? toy.get("icon_png") : nullptr;
            std::vector<unsigned char> data;
            tbmap::Image img;
            if (r.icon.w || !png || png->kind != tbmap::Json::STR || !base64_bytes(png->str, data) || !tbmap::png_read(data.data(), data.size(), img, 64)) continue;
            r.icon.w = img.w;
            r.icon.h = img.h;
            r.icon.rgba = img.rgba;
        }
    return r;
}
static void weapons_scan() {
    s_weapon_rows.clear();
    s_weapons_confirm = -1;
    for (const std::wstring& f : plat::list_files(weapons_dir(), L".tbweapons")) s_weapon_rows.push_back(weapon_row(weapons_dir() + f, f));
    std::sort(s_weapon_rows.begin(), s_weapon_rows.end(), [](const WeaponRow& a, const WeaponRow& b) { return a.name < b.name; });
    s_own_toys.clear();
    for (size_t i = 0; i < s_weapon_rows.size(); i++) {
        WeaponRow& row = s_weapon_rows[i];
        const std::wstring stem = row.file.substr(0, row.file.size() - 10);
        if (exists(weapons_dir() + L"mine" + plat::kSep + stem + L".json")) row.id = plat::to_utf8(stem);
        for (OwnToy& toy : row.toys) {
            toy.row = (int)i;
            s_own_toys.push_back(toy);
        }
    }
    s_sets = sets_read(weapons_dir());
    s_set_stamp++;
}
// Add a file, or one dropped on the window: checked, then copied into the weapons folder under its own name
static void weapons_add(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"/\\");
    const std::wstring file = slash == std::wstring::npos ? path : path.substr(slash + 1);
    const WeaponRow r = weapon_row(path, file);
    if (!r.ok) { snack(T(L"That's not a weapon file the game can read: ") + r.err); return; }
    std::vector<unsigned char> bytes;
    read_all(path, bytes, kSessionBytes);
    plat::make_dirs(weapons_dir());
    FILE* f = plat::open_file(weapons_dir() + file, "wb");
    const bool ok = f && fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f) fclose(f);
    weapons_scan();
    snack(ok ? TF(L"Added {0}. Put it in a set to play with it.", {r.name}) : T(L"Couldn't write to the weapons folder"));
    ui::request_frame();
}

// what a set calls a toy, as the launcher's number for it; -1: the map's, or a weapon whose file is gone
static int toy_of_ref(const std::string& ref) {
    if (ref.find('#') == std::string::npos) return atoi(ref.c_str());
    for (size_t i = 0; i < s_own_toys.size(); i++) if (s_own_toys[i].ref == ref) return kOwnToy + (int)i;
    return -1;
}
static std::vector<int> set_toys(const ToySet& set) {
    std::vector<int> toys;
    for (const std::string& ref : set.toys) toys.push_back(toy_of_ref(ref));
    return toys;
}
// what the crates of this map build with a set: the bigger piles only where its pads hold them, and the map's own toy
// where the set leaves it to the map
static const std::vector<int>* big_pad_map(int map) {
    const auto& maps = room_battles().map_toys;
    return map >= 0 && map < (int)maps.size() && maps[(size_t)map].own.size() > kSmallToys ? &maps[(size_t)map].own : nullptr;
}
static std::vector<int> set_on_map(std::vector<int> toys, int map) {
    const std::vector<int>* own = big_pad_map(map);
    if (toys.size() < kSmallToys) return toys;
    toys.resize(own ? own->size() : kSmallToys, -1);
    for (size_t i = kSmallToys; i < toys.size(); i++) if (toys[i] < 0) toys[i] = (*own)[i];
    return toys;
}
static const ToySet* set_of_file(const std::wstring& file) {
    for (const ToySet& set : s_sets) if (set.file == file) return &set;
    return nullptr;
}
// what the crates build with the choice that is a level's or the player's, as long as there is one: a level with weapons
// of its own is played with them, and its crates
static bool map_armed(int map) {
    const std::vector<int>& armed = room_battles().armed;
    return std::find(armed.begin(), armed.end(), map) != armed.end();
}
static int toys_picked() {
    return s_pick.toys != kToysSet || (set_of_file(s_pick.set) && !map_armed(s_pick.map)) ? s_pick.toys : kToysMap;
}
// the set of the battle shown: this player's pick, or what the game says of the host's
static const std::vector<int>& set_shown(int map) {
    static std::vector<int> shown;
    const ToySet* set = room_picks(s_rv) ? set_of_file(s_pick.set) : nullptr;
    shown = set_on_map(set ? set_toys(*set) : room_battles().set_toys, map);
    return shown;
}
static std::wstring set_shown_name() {
    const ToySet* set = room_picks(s_rv) ? set_of_file(s_pick.set) : nullptr;
    const std::string& name = set ? set->name : room_battles().set_name;
    return name.empty() ? T(L"The host's own set") : plat::from_utf8(name);
}
static std::string s_set_sent;
static unsigned long long s_set_at;
static void set_send() {   // before the battle that is played with it, and every 2 s as that is
    s_session_set = toys_picked() == kToysSet ? s_pick.set : L"";
    const std::string line = "weapons " + std::to_string(s_set_stamp) + (toys_picked() == kToysSet ? " " + plat::to_utf8(s_pick.set) : "");
    if (line == s_set_sent && plat::ticks_ms() - s_set_at <= 2000) return;
    room_link_send(line.c_str());
    s_set_sent = line;
    s_set_at = plat::ticks_ms();
}

// a toy by the launcher's number for it: the game's, the player's own (kOwnToy) or one of the host's set (kSetToy)
static int toy_kind(int id) {
    const auto& names = room_battles().toy_names;
    if (id >= kOwnToy && id < kSetToy) return s_own_toys[(size_t)(id - kOwnToy)].kind;
    return id >= 0 && id < (int)names.size() ? names[(size_t)id].kind : 2;
}
static std::wstring toy_name(int id) {
    const BattleCatalog& c = room_battles();
    if (id >= kSetToy) {
        const auto named = c.set_names.find(id);
        return named == c.set_names.end() ? L"" : plat::from_utf8(named->second);
    }
    if (id >= kOwnToy) return s_own_toys[(size_t)(id - kOwnToy)].name;
    return id >= 0 && id < (int)c.toy_names.size() ? said(c.toy_names[(size_t)id].name) : L"";
}
static void toy_draw(int id, Rc r) {
    const ui::Picture* own = id >= kOwnToy && id < kSetToy ? &s_weapon_rows[(size_t)s_own_toys[(size_t)(id - kOwnToy)].row].icon : nullptr;
    if (own && own->w) ui::image(*own, r);
    else if (id >= kOwnToy) look::art("weapons", r.inset(1, 3));
    else if (const ui::Picture* p = map_picture("toy_" + std::to_string(id))) ui::image(*p, r);
}
// the toys of a choice (kToysMap: the map's own), each pile's from normal crates, then from mega ones; empty: not told
static const std::vector<int>& toys_of(int choice, int map) {
    static const std::vector<int> none;
    if (choice == kToysSet) return set_shown(map);
    const BattleCatalog& c = room_battles();
    if (choice == kToysMap) {
        if (map < 0 || map >= (int)c.map_toys.size()) return none;
        if (!c.map_toys[map].own.empty()) return c.map_toys[map].own;
        choice = c.map_toys[map].set;
    }
    return choice >= 0 && choice < (int)c.toy_sets.size() ? c.toy_sets[choice] : none;
}
static std::wstring toys_name(int choice) {
    const BattleCatalog& c = room_battles();
    if (choice == kToysSet) return set_shown_name();
    return choice == kToysMap ? T(L"Map's default") : choice >= 0 && choice < (int)c.toys.size() ? said(c.toys[choice]) : L"";
}
// the most buddies a team can have on a map: a custom level may say more than the game has
static int map_buddies(int map) {
    for (const auto& b : room_battles().buddies) if (b.first == map) return std::clamp(b.second, tbmap::FEWEST_MEMBERS, tbmap::MOST_MEMBERS);
    return tbmap::FEWEST_MEMBERS;
}
// ... in the battle: what was picked, as long as the map does not say another number than the one it was picked on
static int pick_buddies() {
    const int own = map_buddies(s_pick.map);
    if (own != s_pick_map_buddies) { s_pick_map_buddies = own; s_pick.buddies = 0; }
    return s_pick.buddies ? s_pick.buddies : own;
}
// how long a limit is, or the score it stands for: "SHORT  5:00"
static std::wstring limit_name(int limit, int type) {
    const BattleCatalog& c = room_battles();
    if (limit < 0 || limit >= (int)c.limits.size()) return L"";
    std::wstring s = said(c.limits[limit]);
    wchar_t w[32] = L"";
    if (limit < (int)c.seconds.size() && c.seconds[limit] > 0) swprintf(w, 32, L"  %d:%02d", c.seconds[limit] / 60, c.seconds[limit] % 60);
    else if (limit == kLimitPoints && type >= 0 && type < (int)c.points.size()) swprintf(w, 32, L"  %d", c.points[type]);
    return s + w;
}
// the toys in a row: the weapons, the vehicles, the buddies, a pile's two side by side, those from mega crates on blue;
// cell: the most a picture takes; heads: a heading over each group, 18 high. Returns the toy under the mouse, -1 none
struct ToyAt { int toy = -1; bool mega = false; };
static ToyAt toys_row(Rc r, const std::vector<int>& toys, float cell, bool heads) {
    using namespace ui;
    std::vector<ToyAt> group[3];
    for (size_t i = 0; i < toys.size(); i++) {
        if (i % 2 && toys[i] == toys[i - 1]) continue; // the same from both
        if (toys[i] < 0) continue;
        const int kind = toy_kind(toys[i]);
        group[kind == 1 ? 1 : kind == 3 ? 2 : 0].push_back({toys[i], i % 2 == 1});
    }
    static const wchar_t* const kHead[] = {N_(L"Weapons"), N_(L"Vehicles"), N_(L"Buddies")};
    const float gap = cell > 32 ? 4 : 2, between = cell > 32 ? 18 : 8;
    size_t n = 0;
    int groups = 0;
    for (const auto& g : group) n += g.size(), groups += !g.empty();
    if (!n) return {};
    cell = std::min(cell, (r.w - (groups - 1) * between - (n - groups) * gap) / n);
    ToyAt over;
    float x = r.x;
    const float y = r.y + (heads ? 18 : 0);
    for (int k = 0; k < 3; k++) {
        if (group[k].empty()) continue;
        if (heads) text(T(kHead[k]), {x, r.y, 120, 16}, F_LABEL_SMALL, col::on_surface_variant);
        for (const ToyAt& t : group[k]) {
            const Rc b = {x, y, cell, cell};
            fill(b, t.mega ? 0xFFB9D6F5 : 0xFFF6CFC4, cell * 0.2f);
            toy_draw(t.toy, b.inset(cell * 0.07f, cell * 0.07f));
            if (hovered(b)) over = t;
            x += cell + gap;
        }
        x += between - gap;
    }
    return over;
}
static std::wstring toy_words(ToyAt t) {
    const std::wstring name = toy_name(t.toy);
    if (name.empty()) return L"";
    return name + (t.mega ? T(L", with mega (blue) crates") : T(L", with normal (red) crates"));
}

// ---------------------------------------------------------------- a set of the player's own, made or changed
static ToySet s_set_edit;
static float s_toys_scroll;
static int s_set_slot = -1;      // the pile whose toy is being chosen: 2 * the pile, + 1 with a mega crate
static float s_set_scroll;
static std::string s_set_find;    // what is looked for among the toys of the choice, UTF-8
static int s_set_told = -1;       // the toy of the choice that is told about: the last one pointed at
static int s_set_pads;            // the piles shown: 0 those of any pad, 1 those only a pad of 3 x 3 squares holds
struct Pile { int wide, high, deep; const wchar_t* name; int only; };   // only: the kind of toy its red crates must build, 0 any
static const Pile kPiles[12] = {
    {1, 1, 1, N_(L"1 crate"), 0}, {2, 1, 1, N_(L"2 side by side"), 0}, {1, 2, 1, N_(L"2 stacked"), 3},
    {2, 1, 2, N_(L"4 in a square"), 0}, {2, 2, 1, N_(L"4 as a wall"), 3}, {2, 2, 2, N_(L"8, a full cube"), 0},
    {3, 1, 1, N_(L"3 side by side"), 0}, {3, 2, 1, N_(L"6 as a wall"), 0}, {3, 1, 2, N_(L"6 flat"), 0},
    {3, 2, 2, N_(L"12, two layers"), 0}, {3, 1, 3, N_(L"9 flat"), 0}, {3, 2, 3, N_(L"18, two layers"), 0}};

static void set_open(const ToySet& set) {
    s_set_edit = set;
    s_set_slot = -1;
    s_set_pads = 0;
    s_set_open = true;
    ui::in.pressed = ui::in.released = false;   // the click that opened it is not one on what is under it now
    ui::close_popup();
    ui::request_frame();
}
static void set_open_new(const std::vector<int>& from) {   // starting from what these crates build
    ToySet set;
    for (int n = 1; set.name.empty() || std::any_of(s_sets.begin(), s_sets.end(), [&](const ToySet& o) { return o.name == set.name; }); n++)
        set.name = plat::to_utf8(T(L"My set")) + (n > 1 ? " " + std::to_string(n) : "");
    for (size_t i = 0; i < set.toys.size(); i++) {
        const int toy = i < from.size() ? from[i] : -1;
        set.toys[i] = toy >= kOwnToy && toy < kSetToy ? s_own_toys[(size_t)(toy - kOwnToy)].ref : std::to_string(toy);
    }
    set_open(set);
}
static int set_new_weapons(const ToySet& set) {
    std::vector<int> fresh;
    for (const int toy : set_toys(set))
        if (toy >= kOwnToy && s_own_toys[(size_t)(toy - kOwnToy)].fresh && std::find(fresh.begin(), fresh.end(), toy) == fresh.end()) fresh.push_back(toy);
    return (int)fresh.size();
}
// The new toys of the files a set names are kept at the places of four of the game's (toy_place): the game refuses a set with both
static bool set_mixes(const ToySet& set) {
    bool fresh = false, theirs = false;
    for (const int toy : set_toys(set)) {
        if (toy >= kOwnToy) {
            const std::vector<OwnToy>& of_file = s_weapon_rows[(size_t)s_own_toys[(size_t)(toy - kOwnToy)].row].toys;
            fresh |= std::any_of(of_file.begin(), of_file.end(), [](const OwnToy& o) { return o.fresh; });
        }
        for (int i = 0; i < tbmap::NEW_TOYS; i++) theirs |= toy == tbmap::toy_place(kGameToys + i);
    }
    return fresh && theirs;
}
static void pile_draw(const Pile& p, Rc r) {   // its crates, the ones behind up and to the right
    const float s = p.wide == 3 ? 12 : 15, back = p.wide == 3 ? 5 : 6;
    const float w = p.wide * s + (p.deep - 1) * back, h = p.high * s + (p.deep - 1) * back;
    for (int z = p.deep - 1; z >= 0; z--)
        for (int y = 0; y < p.high; y++)
            for (int x = 0; x < p.wide; x++) {
                const Rc b = {r.x + (r.w - w) / 2 + x * s + z * back, r.y + (r.h + h) / 2 - (y + 1) * s - z * back, s, s};
                ui::fill(b, ui::kInk, 3);
                ui::fill(b.inset(1.5f, 1.5f), z ? 0xFFA3261B : 0xFFE23B2E, 2);
                if (!z) ui::fill(b.inset(4.5f, 4.5f), 0xFFF6C22A, 1);
            }
}

// the super version of a toy of the game's, -1: it has none
static int toy_better(int toy) {
    const auto& facts = room_battles().toy_facts;
    return toy >= 0 && toy < (int)facts.size() ? facts[(size_t)toy].better : -1;
}
// ... and the toy that this one is the super version of
static int toy_plain(int toy) {
    const auto& facts = room_battles().toy_facts;
    for (int t = 0; toy >= 0 && t < (int)facts.size(); t++) if (facts[(size_t)t].better == toy) return t;
    return -1;
}

// a toy's name beside its picture: whole, on as many lines as it takes, in the middle of r's height
static void toy_name_draw(const std::wstring& name, Rc r, u32 colour) {
    using namespace ui;
    const float h = std::min(text_height(name, F_LABEL, r.w), r.h);
    text_fit(name, {r.x, r.y + (r.h - h) / 2, r.w, h}, F_LABEL, colour);
}
// looks for a toy of the choice by its name: the keys go here
static void set_find_draw(Rc r) {
    using namespace ui;
    Field find;
    find.hint = T(L"Search by name");
    find.latin = find.always = true;
    find.left = 40;
    find.right = s_set_find.empty() ? 8 : 44;
    if (text_field(ID_SET_FIND, r, s_set_find, find) & TYPED) s_set_scroll = 0;
    icon(ic::search, {r.x + 10, r.y, 24, r.h}, col::on_surface_variant);
    if (s_set_find.empty() || !icon_button(ID_SET_FIND_CLEAR, {r.r() - 42, r.y, 40, r.h}, ic::close)) return;
    s_set_find.clear();
    s_set_scroll = 0;
    request_frame();
}
// how a toy does in one thing, beside the others of its kind: so many of five
static void meter_draw(const std::wstring& name, int level, Rc r) {
    using namespace ui;
    constexpr int MOST = 5;
    constexpr float gap = 3;
    text_fit(name, {r.x, r.y, r.w, 18}, F_LABEL_SMALL, col::on_surface_variant);
    const float w = (r.w - (MOST - 1) * gap) / MOST;
    for (int i = 0; i < MOST; i++) {
        const Rc part = {r.x + (float)i * (w + gap), r.y + 22, w, 12};
        fill(part, i < level ? col::primary : col::surface_high, 4);
        stroke(part, kInk, 4, 1.5f);
    }
}
// what is special about a toy, in a line: its shots or seats first
static std::wstring toy_notes(int kind, const BattleCatalog::Facts& facts) {
    std::vector<std::wstring> notes;
    if (kind == 2) notes.push_back(facts.count < 0 ? T(L"Never runs out") : facts.count == 1 ? T(L"1 shot") : TF(L"{0} shots", {std::to_wstring(facts.count)}));
    if (kind == 1 && facts.count) notes.push_back(facts.count == 1 ? T(L"1 seat") : TF(L"{0} seats", {std::to_wstring(facts.count)}));
    static const struct { int sign; const wchar_t* words; } kSigns[] = {
        {BattleCatalog::EXPLODES, N_(L"Explodes")}, {BattleCatalog::BURNS, N_(L"Burns")}, {BattleCatalog::FREEZES, N_(L"Freezes")},
        {BattleCatalog::SEEKS, N_(L"Chases its target")}, {BattleCatalog::UNSEEN, N_(L"Can turn invisible")},
        {BattleCatalog::HEALS, N_(L"Heals the teammates it holds")}, {BattleCatalog::OWN_LASER, N_(L"Has a laser of its own")},
        {BattleCatalog::NO_VEHICLES, N_(L"Too big for vehicles")}, {BattleCatalog::STAYS, N_(L"Stays where it is built")},
        {BattleCatalog::SHOOTS_BY_ITSELF, N_(L"Shoots by itself")}};
    for (const auto& s : kSigns) if (facts.signs & s.sign) notes.push_back(T(s.words));
    std::wstring line;
    for (const std::wstring& note : notes) line += (line.empty() ? L"" : L"  \u00B7  ") + note;
    return line;
}
// what a toy of the choice is like, before it is taken
static void toy_told_draw(int toy, Rc r) {
    using namespace ui;
    static const wchar_t* const kLevels[3][3] = {{N_(L"Life"), N_(L"Speed"), N_(L"Firepower")}, {N_(L"Damage"), N_(L"Rate of fire"), N_(L"Range")},
                                                 {N_(L"Life"), N_(L"Speed"), N_(L"Strength")}};
    static const wchar_t* const kBeside[3] = {N_(L"Beside the other vehicles"), N_(L"Beside the other weapons"), N_(L"Beside the other Buddies")};
    fill({r.x, r.y, r.w, 2}, col::surface_high, 1);
    if (toy < 0) { text(T(L"Point at one to see what it is like."), r, F_BODY_SMALL, col::on_surface_variant, A_CENTER); return; }
    const float side = 60, meters = std::min(480.0f, r.w * 0.5f), gap = 16;
    const Rc pic = {r.x + 8, r.y + (r.h - side) / 2, side, side};
    toy_draw(toy, pic);
    const Rc words = {pic.r() + 14, r.y + 14, r.w - meters - side - 50, r.h - 20};
    text(toy_name(toy), {words.x, words.y, words.w, 24}, F_HEAD, col::on_surface);
    const auto& all = room_battles().toy_facts;
    const int kind = toy_kind(toy);
    const bool told = toy < (int)all.size() && kind >= 1 && kind <= 3;
    const std::wstring notes = told ? toy_notes(kind, all[(size_t)toy]) : toy >= kOwnToy ? T(L"One of your weapons: the level editor has its numbers.") : L"";
    text(notes, {words.x, words.y + 26, words.w, words.h - 26}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
    if (!told) return;
    const float x = r.r() - meters, w = (meters - 2 * gap) / 3;
    int at = 0;
    for (int i = 0; i < 3; i++)
        if (const int level = all[(size_t)toy].level[i]) meter_draw(T(kLevels[kind - 1][i]), level, {x + (float)at++ * (w + gap), r.y + 14, w, 36});
    if (at) text(T(kBeside[kind - 1]), {x, r.y + 56, meters, 18}, F_LABEL_SMALL, col::on_surface_variant);
}
// the toys a pile can build: the player's weapons first, then the game's, each once
static void set_toy_draw(Rc p) {
    using namespace ui;
    const Pile& pile = kPiles[s_set_slot / 2];
    const bool mega = s_set_slot % 2 == 1;
    const int only = mega ? 0 : pile.only;
    const bool first = &pile == kPiles;
    text(mega ? TF(L"{0}, with a mega crate", {T(pile.name)}) : TF(L"{0}, red crates", {T(pile.name)}), {p.x + 28, p.y + 16, p.w - 110, 32}, F_TITLE_LARGE, col::on_surface);
    text(first && !mega ? T(L"In Bomb Ball and Capture the Buddies start with this one if it is a weapon, or else with the map's.") : only == 3 ? T(L"Buddies only: teams start the battle with this one.") : T(L"Choose what this pile builds."),
         {p.x + 28, p.y + 48, p.w - 110, 20}, F_BODY_SMALL, col::on_surface_variant);
    if (icon_button(ID_SET_TOY_CLOSE, {p.r() - 60, p.y + 16, 44, 44}, ic::close) || in.escape) { s_set_slot = -1; in.escape = false; request_frame(); return; }
    set_find_draw({p.x + 28, p.y + 76, p.w - 56, 40});
    const std::wstring looked_for = plat::from_utf8(s_set_find);
    const auto is_found = [&](int toy) { return find_words::all_in(looked_for, toy_name(toy)); };
    // a toy and its super version stand side by side, before those that have none; either is looked for by the name of both
    struct Tile { int toy, better; };
    struct Group { const wchar_t* name; std::vector<Tile> pairs, singles; };
    std::vector<Group> groups = {{N_(L"Your weapons"), {}, {}}, {N_(L"Weapons"), {}, {}}, {N_(L"Vehicles"), {}, {}}, {N_(L"Buddies"), {}, {}}};
    for (int i = 0; i < (int)s_own_toys.size(); i++) if ((!only || toy_kind(kOwnToy + i) == only) && is_found(kOwnToy + i)) groups[0].singles.push_back({kOwnToy + i, -1});
    const auto& names = room_battles().toy_names;
    std::vector<std::pair<int, std::string>> had;
    for (int t = 0; t < (int)names.size(); t++) {
        const int kind = names[(size_t)t].kind;
        const std::pair<int, std::string> is = {kind, names[(size_t)t].name};
        if (kind < 1 || kind > 3 || (only && kind != only) || !map_picture("toy_" + std::to_string(t)) || std::find(had.begin(), had.end(), is) != had.end()) continue;
        had.push_back(is);
        if (toy_plain(t) >= 0) continue;
        const int better = toy_better(t);
        if (!is_found(t) && !(better >= 0 && is_found(better))) continue;
        Group& group = groups[kind == 2 ? 1 : kind == 1 ? 2 : 3];
        (better >= 0 ? group.pairs : group.singles).push_back({t, better});
    }
    constexpr float told_h = 88;
    const Rc view = {p.x + 20, p.y + 126, p.w - 40, p.h - 142 - told_h};
    const int across = std::max(2, (int)(view.w / 380) * 2);   // even: a pair is never split
    constexpr float gap = 8, icon_w = 38, beside = icon_w + 14, least = 50;      // beside: from a tile's left edge to its name
    const float tw = (view.w - (across - 1) * gap) / across, name_w = tw - beside - 8;
    float th = least;                // all the tiles as high as the longest name asks for
    const auto tall = [&](int toy) { return toy < 0 ? 0 : text_height(toy_name(toy), F_LABEL, name_w) + 12; };
    const auto rows_of = [&](const Group& g) { return (g.pairs.size() * 2 + g.singles.size() + across - 1) / across; };
    for (const Group& g : groups) for (const auto* tiles : {&g.pairs, &g.singles}) for (const Tile& t : *tiles) th = std::max({th, tall(t.toy), tall(t.better)});
    float total = 0;
    for (const Group& g : groups) if (rows_of(g)) total += 30 + (float)rows_of(g) * (th + gap) + 6;
    const bool may_leave = s_set_slot >= (int)kSmallToys && s_set_find.empty();   // to the map, which has toys of its own for these piles
    if (may_leave) total += least + 14;
    scroll_area(view, total, s_set_scroll);
    const int now = toy_of_ref(s_set_edit.toys[(size_t)s_set_slot]);
    float y = view.y - s_set_scroll;
    int chosen = -1;
    push_clip(view);
    if (may_leave) {
        const Rc t = {view.x, y, view.w, least};
        const bool sel = s_set_edit.toys[(size_t)s_set_slot] == kAsTheMap;
        fill(t, sel ? col::on : col::surface_high, 12);
        state_layer(t, ID_SET_AS_MAP, col::on_surface, 12);
        text(T(L"As on the map"), {t.x + 14, t.y, 160, t.h}, F_LABEL, sel ? col::on_secondary_container : col::on_surface);
        text_fit(T(L"The pile builds what the map's author chose."), {t.x + 180, t.y + (th - 20) / 2, t.w - 194, 20}, F_BODY_SMALL, sel ? col::on_secondary_container : col::on_surface_variant);
        if (clicked(ID_SET_AS_MAP, t)) { s_set_edit.toys[(size_t)s_set_slot] = kAsTheMap; s_set_slot = -1; request_frame(); }
        y += least + 14;
    }
    if (s_set_slot < 0) { pop_clip(); return; }
    if (total == 0) text(T(L"Nothing has that name here."), {view.x + 4, y, view.w - 8, 24}, F_BODY, col::on_surface_variant);
    for (const Group& g : groups) {
        if (!rows_of(g)) continue;
        text(T(g.name), {view.x + 4, y, view.w, 24}, F_HEAD, col::on_surface);
        y += 30;
        size_t place = 0;
        const auto next_place = [&] {
            const Rc r = {view.x + (float)(place % across) * (tw + gap), y + (float)(place / across) * (th + gap), tw, th};
            place++;
            return r;
        };
        const auto tile_draw = [&](int toy, Rc t) {
            if (t.b() < view.y || t.y > view.b()) return;
            const int id = ID_SET_TOY + toy;
            fill(t, toy == now ? col::on : col::surface_high, 12);
            state_layer(t, id, col::on_surface, 12);
            if (hovered(t) || selected(id)) s_set_told = toy;
            const Rc pic = {t.x + 6, t.y + (th - icon_w) / 2, icon_w, icon_w};
            fill(pic, mega ? 0xFFB9D6F5 : 0xFFF6CFC4, 8);
            toy_draw(toy, pic.inset(3, 3));
            toy_name_draw(toy_name(toy), {t.x + beside, t.y, name_w, th}, toy == now ? col::on_secondary_container : col::on_surface);
            if (clicked(id, t)) chosen = toy;
        };
        for (const Tile& pair : g.pairs) {
            const Rc plain = next_place(), super = next_place();
            fill({plain.r() - 12, plain.y + th / 2 - 3, gap + 24, 6}, col::surface_high, 0);   // what ties the two
            tile_draw(pair.toy, plain);
            tile_draw(pair.better, super);
        }
        for (const Tile& one : g.singles) tile_draw(one.toy, next_place());
        y += (float)rows_of(g) * (th + gap) + 6;
    }
    pop_clip();
    toy_told_draw(s_set_told, {p.x + 20, view.b() + 6, p.w - 40, told_h});
    if (chosen < 0) return;
    ToySet next = s_set_edit;
    next.toys[(size_t)s_set_slot] = chosen >= kOwnToy ? s_own_toys[(size_t)(chosen - kOwnToy)].ref : std::to_string(chosen);
    if (set_new_weapons(next) > kNewWeapons) snack(T(L"A battle has room for four new weapons. Take one out of another pile first."));
    else if (set_mixes(next)) snack(T(L"The pistol, the longbow, the paint gun and the snowball can't be in a set with new weapons."));
    else { s_set_edit = next; s_set_slot = -1; }
    request_frame();
}
static void set_draw() {
    using namespace ui;
    if (!s_set_open) return;
    look::scrim();
    const Rc p = frame::over();
    look::board(p, 20);
    if (s_set_slot >= 0) { set_toy_draw(p); return; }
    text(s_set_edit.file.empty() ? T(L"New set") : T(L"Change the set"), {p.x + 28, p.y + 14, 300, 32}, F_TITLE_LARGE, col::on_surface);
    if (icon_button(ID_SET_CLOSE, {p.r() - 60, p.y + 14, 44, 44}, ic::close) || in.escape) { s_set_open = false; in.escape = false; request_frame(); return; }
    text(T(L"Name"), {p.x + 28, p.y + 56, 60, 38}, F_LABEL, col::on_surface);
    Field named;   // its name takes the keys
    named.most = (int)kSetName;
    named.always = true;
    text_field(ID_SET_NAME, {p.x + 88, p.y + 56, 300, 38}, s_set_edit.name, named);
    const std::vector<std::wstring> pads = {T(L"Every pad"), T(L"3 x 3 pads")};
    const float pads_w = segmented_width(pads);
    segmented(ID_SET_PADS, {p.r() - 28 - pads_w, p.y + 57, pads_w, 36}, pads, s_set_pads);
    const float left = p.x + 28, first = left + 172, half = (p.r() - 28 - first - 10) / 2, top = p.y + 106, rows = p.b() - 92 - (top + 24), rh = std::min(64.0f, rows / 6);
    text(T(L"The pile"), {left, top, 160, 20}, F_LABEL_SMALL, col::on_surface_variant);
    text(T(L"With red crates"), {first, top, half, 20}, F_LABEL_SMALL, col::on_surface_variant);
    text(T(L"With a mega (blue) crate"), {first + half + 10, top, half, 20}, F_LABEL_SMALL, col::on_surface_variant);
    for (int i = 0; i < 6; i++) {
        const float y = top + 24 + i * rh, h = rh - 8;
        const int pile = i + 6 * s_set_pads;
        pile_draw(kPiles[pile], {left, y, 48, h});
        text(T(kPiles[pile].name), {left + 56, y, 112, h}, F_LABEL, col::on_surface);
        for (int mega = 0; mega < 2; mega++) {
            const int slot = 2 * pile + mega, toy = toy_of_ref(s_set_edit.toys[(size_t)slot]);
            const bool as_map = s_set_edit.toys[(size_t)slot] == kAsTheMap;
            const int plain = toy_plain(toy), other = plain >= 0 ? plain : toy_better(toy);   // what the Super button puts in its place
            const float super_w = text_width(T(L"Super"), F_LABEL_SMALL) + 20;
            const Rc b = {first + mega * (half + 10), y, half, h};
            look::field(b, false);
            state_layer(b, ID_SET_SLOT + slot, col::on_surface, 10);
            const Rc pic = {b.x + 6, b.y + 5, h - 10, h - 10};
            fill(pic, mega ? 0xFFB9D6F5 : 0xFFF6CFC4, 8);
            if (toy >= 0) toy_draw(toy, pic.inset(3, 3));
            else icon(as_map ? ic::map : ic::warning, pic, as_map ? col::on_surface_variant : col::error);
            toy_name_draw(toy >= 0 ? toy_name(toy) : as_map ? T(L"As on the map") : T(L"Missing: choose another"), {pic.r() + 8, b.y, b.r() - pic.r() - 34 - (other >= 0 ? super_w + 8 : 0), h}, toy >= 0 ? col::on_surface : as_map ? col::on_surface_variant : col::error);
            icon(ic::chevron, {b.r() - 28, b.y, 20, h}, col::on_surface_variant);
            const bool whole = clicked(ID_SET_SLOT + slot, b);   // the slot first: a press on Super is Super's
            if (other >= 0) {
                const Rc s = {b.r() - 32 - super_w, b.y + (h - 26) / 2, super_w, 26};
                fill(s, plain >= 0 ? col::primary : col::surface_high, 13);
                text(T(L"Super"), s, F_LABEL_SMALL, plain >= 0 ? col::on_primary : col::on_surface, A_CENTER);
                state_layer(s, ID_SET_SUPER + slot, col::on_surface, 13);
                if (clicked(ID_SET_SUPER + slot, s)) { s_set_edit.toys[(size_t)slot] = std::to_string(other); request_frame(); continue; }
            }
            if (whole) { s_set_slot = slot; s_set_told = toy; s_set_scroll = 0; s_set_find.clear(); request_frame(); }
        }
    }
    text(s_set_pads ? T(L"These piles are only on maps with 3 x 3 pads, which the level editor makes.")
                    : T(L"These piles are on every map."), {left, p.b() - 86, p.w - 56, 22}, F_BODY_SMALL, col::on_surface_variant);
    text(TF(L"New weapons: {0} of 4", {std::to_wstring(set_new_weapons(s_set_edit))}), {left, p.b() - 58, 260, 42}, F_BODY_SMALL, col::on_surface_variant);
    std::string name = s_set_edit.name;
    while (!name.empty() && name.back() == ' ') name.pop_back();
    const std::wstring save_it = T(L"Save the set");
    const float sw = text_width(save_it, F_BUTTON) + 66;
    if (button_filled(ID_SET_SAVE, {p.r() - 28 - sw, p.b() - 60, sw, 42}, save_it, ic::save, !name.empty())) {
        s_set_edit.name = name;
        const bool ok = set_write(weapons_dir(), s_set_edit);
        if (ok && s_toys_open) { s_pick.toys = kToysSet; s_pick.set = s_set_edit.file; s_toys_open = false; }   // made for this battle
        weapons_scan();
        snack(ok ? TF(L"Saved {0}. It is with the toys of your battles.", {plat::from_utf8(name)}) : T(L"Couldn't write to the weapons folder"));
        if (ok) s_set_open = false;
        request_frame();
    }
}

static void toys_draw() {
    using namespace ui;
    if (!s_toys_open || s_set_open) return;
    look::scrim();
    const Rc p = frame::over();
    look::board(p, 20);
    text(T(L"Choose the toys"), {p.x + 28, p.y + 16, 300, 32}, F_TITLE_LARGE, col::on_surface);
    if (icon_button(ID_TOYS_CLOSE, {p.r() - 60, p.y + 16, 44, 44}, ic::close) || in.escape || !room_battles().have) { s_toys_open = false; request_frame(); return; }
    const Rc view = {p.x + 20, p.y + 76, p.w - 40, p.h - 92};
    const float gap = 10, tw = (view.w - gap) / 2, th = 66, head = 34, note = 26;
    // the player's sets, then the game's: the map's own first
    const bool armed = map_armed(s_pick.map), between = s_rv.between;
    std::vector<const ToySet*> sets;
    for (const ToySet& set : s_sets) if (!between || set.file == s_session_set) sets.push_back(&set);
    const bool make = !between;   // a session keeps the set it began with
    const int mine = armed ? 0 : (int)sets.size() + make, games = 1 + (int)room_battles().toys.size();
    const bool words = armed || (between && sets.empty());
    const float mine_h = head + (words ? note : (float)((mine + 1) / 2) * (th + gap)) + 6, total = mine_h + head + (float)((games + 1) / 2) * (th + gap) - gap;
    scroll_area(view, total, s_toys_scroll);
    const float top = view.y - s_toys_scroll;
    const bool over_view = hovered(view);
    ToyAt over;
    push_clip(view);
    text(T(L"Your sets"), {view.x + 4, top, view.w, 26}, F_HEAD, col::on_surface);
    if (words) text(armed ? T(L"This level has weapons and crates of its own: your sets are for the other maps.") : T(L"The next match can start with a set of yours: this one keeps what it began with."),
                    {view.x + 4, top + head - 4, view.w - 8, 20}, F_BODY_SMALL, col::on_surface_variant);
    text(T(L"The game's"), {view.x + 4, top + mine_h, view.w, 26}, F_HEAD, col::on_surface);
    for (int i = 0; i < mine + games; i++) {
        const bool own = i < mine;
        const int at = own ? i : i - mine;
        const Rc t = {view.x + (at % 2) * (tw + gap), top + (own ? 0 : mine_h) + head + (at / 2) * (th + gap), tw, th};
        if (t.b() < view.y || t.y > view.b()) continue;
        if (own && at == (int)sets.size()) {   // one more
            stroke(t, col::on_surface_variant, 12, 1.5f);
            state_layer(t, ID_TOYS_TILE + 100 + at, col::on_surface, 12);
            text(T(L"+ New set"), {t.x + 14, t.y + 9, t.w - 28, 22}, F_LABEL, col::on_surface);
            text_fit(T(L"Your weapons and the game's, in the crates you like."), {t.x + 14, t.y + 32, t.w - 28, 20}, F_BODY_SMALL, col::on_surface_variant);
            if (clicked(ID_TOYS_TILE + 100 + at, t)) set_open_new(toys_of(toys_picked(), s_pick.map));
            continue;
        }
        const ToySet* set = own ? sets[(size_t)at] : nullptr;
        const int choice = own ? kToysSet : at ? at - 1 : kToysMap, id = ID_TOYS_TILE + (own ? 100 + at : at);
        const bool sel = toys_picked() == choice && (!own || s_pick.set == set->file);
        fill(t, sel ? col::on : col::surface_high, 12);
        state_layer(t, id, col::on_surface, 12);
        std::wstring name = own ? plat::from_utf8(set->name) : toys_name(choice);
        if (choice == kToysMap && s_pick.map >= 0 && s_pick.map < (int)room_battles().map_toys.size()) {
            const auto& m = room_battles().map_toys[s_pick.map];
            name += L"  \u00B7  " + (m.own.empty() ? toys_name(m.set) : T(L"this map's own"));
        }
        const std::vector<int> toys = own ? set_on_map(set_toys(*set), s_pick.map) : toys_of(choice, s_pick.map);
        // at its end: a set of the player's to change, one of the game's to make one from
        const std::wstring more = own ? T(L"Edit") : T(L"Copy");
        const float mw = make && !armed ? text_width(more, F_LABEL) + 24 : 0;
        const Rc m = {t.r() - mw - 6, t.y + 3, mw, 26};
        text_fit(name, {t.x + 12, t.y + 6, t.w - 24 - mw, 20}, F_LABEL, sel ? col::on_secondary_container : col::on_surface);
        if (mw) text(more, m, F_LABEL, sel ? col::on_secondary_container : col::on_surface_variant, A_CENTER);
        if (mw) state_layer(m, ID_TOYS_MORE + i, col::on_surface, 8);
        const ToyAt o = toys_row({t.x + 12, t.y + 31, t.w - 24, 28}, toys, 28, false);
        if (o.toy >= 0 && over_view) over = o;
        // the tile first: a press on the word at its end is that word's
        const bool whole = clicked(id, t);
        if (mw && clicked(ID_TOYS_MORE + i, m)) {
            if (own) set_open(*set); else set_open_new(toys);
        } else if (whole) {
            s_pick.toys = choice;
            if (own) s_pick.set = set->file;
            s_toys_open = false;
            request_frame();
        }
    }
    pop_clip();
    text(over.toy >= 0 ? toy_words(over) : T(L"What the crates make: on red with normal crates, on blue with mega ones."),
         {p.x + 28, p.y + 48, p.w - 110, 20}, F_BODY_SMALL, col::on_surface_variant);
}

// ---------------------------------------------------------------- the strength stars
// A team's handicap, 0 to 5 stars: what hits its buddies does 1 / (stars + 1) of its damage, a point at least (the game's own
// rule). The host gives them, everyone in the room sees them (tbmap.h, TeamStars)
struct StarTeam { int seat; std::wstring name; };
static bool room_picks(const RoomView& v);
static bool room_live(const RoomView& v);
// the battle's teams, as the seats show them; a room online has its computer teams after its players
static std::vector<StarTeam> star_teams(const RoomView& v) {
    std::vector<StarTeam> all;
    const Places at = places(v);
    const int humans = at.players, cpus = at.computers;
    for (int k = 0; k < humans && k < 6; k++)
        all.push_back({k, !v.solo && !v.name[k].empty() ? plat::from_utf8(v.name[k]) : TF(L"Player {0}", {std::to_wstring(k + 1)})});
    for (int k = 0; k < cpus && humans + k < tbmap::MOST_TEAMS; k++) all.push_back({humans + k, TF(L"Computer {0}", {std::to_wstring(k + 1)})});
    return all;
}
static tbmap::TeamStars stars_sent(const RoomView& v) {
    tbmap::TeamStars stars = {};
    for (const StarTeam& t : star_teams(v)) stars[t.seat] = s_pick.stars[t.seat];
    return stars;
}
static int stars_shown(const RoomView& v, int seat) { return room_picks(v) ? s_pick.stars[seat] : v.pick[0] ? v.stars[seat] : 0; }
static const wchar_t* const kStarsDo[] = {N_(L"Full damage"), N_(L"Half the damage"), N_(L"A third of the damage"), N_(L"A quarter of the damage"),
                                          N_(L"A fifth of the damage"), N_(L"A sixth of the damage")};
// n stars out of five, each size wide
static void stars_row(float x, float y, float size, int n, int most = 5) {
    using namespace ui;
    for (int i = 0; i < most; i++) {
        const Rc b = {x + i * (size + 3), y, size, size};
        fill(b, i < n ? 0xFFF2A413 : col::alpha(col::on_surface, 0.10f), size * 0.28f);
        icon(ic::star, b, i < n ? 0xFF1C1406 : col::alpha(col::on_surface, 0.35f), F_ICON);
    }
}

static bool s_stars_open; // the stars' pop-up: a line for each team, what its stars do beside them
static void stars_draw() {
    using namespace ui;
    if (!s_stars_open) return;
    const RoomView& v = s_rv;
    const std::vector<StarTeam> teams = star_teams(v);
    const bool pick = room_picks(v) && room_live(v);
    const float top = frame::phone() ? 12 : 48, bottom = 12;   // the title bar's buttons stay in reach
    const float all = std::min(168 + 58.0f * teams.size() + 68, H - top - bottom), least = frame::phone() ? 46.0f : 0.0f, rh = std::clamp((all - 138 - 68) / teams.size(), least, 58.0f), ph = all, pw = std::min(W - frame::menu_w() - 48, 780.0f);
    look::scrim();
    const Rc p = {frame::menu_w() + (W - frame::menu_w() - pw) / 2, std::max(top, (H - ph) / 2), pw, ph};
    look::board(p, 20);
    text(T(L"Strength stars"), {p.x + 28, p.y + 16, pw - 110, 32}, F_TITLE_LARGE, col::on_surface);
    if (icon_button(ID_STARS_CLOSE, {p.r() - 60, p.y + 16, 44, 44}, ic::close) || in.escape || !room_shows() || v.playing) { s_stars_open = false; request_frame(); return; }
    text(pick ? T(L"The more stars a team has, the less damage its buddies take. Their own shots stay just as strong. Give some to who is new to the game, or to the computer for a harder battle.")
              : T(L"The more stars a team has, the less damage its buddies take. Their own shots stay just as strong. The host gives them, to even out a match."),
         {p.x + 28, p.y + 54, pw - 56, 42}, F_BODY, col::on_surface_variant, A_LEFT, true);
    const float star = std::min(34.0f, rh - 12), sx = p.x + 250, dx = sx + 6 * (34 + 4) + 22;   // many teams: lower rows, smaller stars
    text(T(L"Stars"), {sx, p.y + 114, 200, 18}, F_LABEL_SMALL, col::on_surface_variant);
    text(T(L"Damage its buddies take"), {dx, p.y + 114, p.r() - dx - 20, 18}, F_LABEL_SMALL, col::on_surface_variant);
    static float scroll; // on a phone the lines keep a finger's height
    const Rc lines = {p.x + 12, p.y + 136, pw - 24, ph - 138 - 66};
    scroll_area(lines, rh * (float)teams.size(), scroll);
    push_clip(lines);
    float y = p.y + 138 - scroll;
    for (const StarTeam& t : teams) {
        const Rc row = {p.x + 20, y, pw - 40, rh - 8};
        y += rh;
        fill(row, col::surface_low, 12);
        look::buddy(t.seat, {row.x + 10, row.y + std::min(5.0f, row.h / 10), 40, row.h - 2 * std::min(5.0f, row.h / 10)});
        text_fit(t.name, {row.x + 58, row.y + (row.h - 21) / 2, sx - row.x - 70, 21}, F_LABEL, col::on_surface);
        const int had = stars_shown(v, t.seat);
        int show = had;
        for (int n = 0; n <= 5; n++) { // 0: none
            const Rc b = {sx + n * (star + 4), row.y + (row.h - star) / 2, star, star};
            if (pick && hovered(b)) show = n;
            if (pick && clicked(ID_STARS_ROW + 6 * t.seat + n, b)) { s_pick.stars[t.seat] = (tbmap::u8)(show = n); request_frame(); }
        }
        for (int n = 0; n <= 5; n++) {
            const Rc b = {sx + n * (star + 4), row.y + (row.h - star) / 2, star, star};
            const bool on = n ? n <= show : show == 0;
            fill(b, on ? (n ? 0xFFF2A413 : col::on) : 0xFFFFFFFF, 9);
            stroke(b, on ? kInk : col::alpha(col::on_surface, 0.30f), 9, 2);
            if (n) icon(ic::star, b, on ? 0xFF1C1406 : col::alpha(col::on_surface, 0.40f), F_ICON_LARGE);
            else text(L"0", b, F_LABEL, on ? 0xFF1C1406 : col::alpha(col::on_surface, 0.55f), A_CENTER);
        }
        static const int k_part[] = {100, 50, 33, 25, 20, 17};
        const bool has_bar = row.h >= 46;
        text(T(kStarsDo[show]), {dx, has_bar ? row.y + 6 : row.y + (row.h - 20) / 2, row.r() - dx - 56, 20}, F_LABEL, col::on_surface);
        if (has_bar) {
            const Rc bar = {dx, row.y + 29, row.r() - dx - 62, 12};
            fill(bar, kInk, 6);
            fill(bar.inset(2, 2), 0xFFFFFFFF, 4);
            fill({bar.x + 2, bar.y + 2, (bar.w - 4) / (float)(show + 1), bar.h - 4}, 0xFFE2553B, 4);
        }
        text(std::to_wstring(k_part[show]) + L"%", {row.r() - 56, row.y, 46, row.h}, F_LABEL, col::on_surface, A_RIGHT);
    }
    pop_clip();
    // the same in shots: a grenade does 20, an Infuntry has 80
    text(T(L"To knock out an Infuntry: 4 grenades with no stars, 8 with one, 14 with two, 27 with five. Every hit takes at least one point."),
         {p.x + 28, p.b() - 62, pw - 56 - (pick ? 280 : 130), 44}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
    bool any = false;
    for (const int n : s_pick.stars) any |= n != 0;
    if (pick && button_outlined(ID_STARS_NONE, {p.r() - 28 - 110 - 8 - 140, p.b() - 60, 140, 42}, T(L"No stars"), 0, any)) {
        stars_none();
        request_frame();
    }
    if (button_filled(ID_STARS_CLOSE + 9, {p.r() - 28 - 110, p.b() - 60, 110, 42}, T(L"Done"))) { s_stars_open = false; request_frame(); }
}
// the setting's tile in the battle: who has stars, and how many
static void stars_tile(Rc r, const RoomView& v) {
    using namespace ui;
    const std::vector<StarTeam> teams = star_teams(v);
    std::vector<StarTeam> have;
    for (const StarTeam& t : teams) if (stars_shown(v, t.seat)) have.push_back(t);
    const bool few = r.w <= 420 && have.size() > 1; // no room for their names
    if (choice_button(ID_BT_STARS, r, ic::star, T(L"Strength stars"), few ? TF(L"{0} teams", {std::to_wstring(have.size())}) : !have.empty() ? L"" : r.w > 420 ? T(L"None: weapons do full damage to everyone") : T(L"No stars"))) {
        s_stars_open = true;
        close_popup();
    }
    if (few) return;
    float x = r.x + 42;
    const float end = r.r() - 34, y = r.y + 24;
    for (size_t i = 0; i < have.size(); i++) { // as many as fit
        const std::wstring n = std::to_wstring(stars_shown(v, have[i].seat));
        const float w = text_width(have[i].name, F_LABEL) + 6 + 18 + text_width(n, F_LABEL) + 14;
        if (x + w > end - (i + 1 < have.size() ? 24 : 0)) { text(L"...", {x, y - 3, 24, 21}, F_LABEL, col::on_surface); break; }
        text(have[i].name, {x, y - 3, w, 21}, F_LABEL, 0xFF1C1406);
        const float sx = x + text_width(have[i].name, F_LABEL) + 6;
        stars_row(sx, y, 16, 1, 1);
        text(n, {sx + 20, y - 3, 20, 21}, F_LABEL, 0xFF1C1406);
        x += w;
    }
}

// The battle to the host's game, one its map is too small for too: the game tells everyone, and starts none like that
static void pick_send(const RoomView& v) {
    if (!room_battles().have) return;
    if (!v.between) set_send();   // between the battles of a session its set stays
    const Places at = places(v);
    char line[80];
    if (at.bases) snprintf(line, sizeof line, "battle %d %d %d %d %d %d %s", s_pick.type, s_pick.map, s_pick.limit, toys_picked(), v.solo ? 0 : at.computers, pick_buddies(), tbmap::stars_as_text(stars_sent(v)).c_str());
    else snprintf(line, sizeof line, "battle off"); // no map of that type here
    if (s_pick_sent != line || plat::ticks_ms() - s_pick_at > 2000) {
        room_link_send(line);
        s_pick_sent = line;
        s_pick_at = plat::ticks_ms();
    }
}
// the host's rules to its game (MatchRules: they go with START), when they change and every 2 s
static void rules_send(bool now = false) {
    char line[32];
    snprintf(line, sizeof line, "rules %d %d %d %d", std::clamp(g_settings.online_radar, 0, 2), g_settings.online_stats ? 1 : 0,
             g_settings.online_referee ? 1 : 0, g_settings.online_orders ? 1 : 0);
    if (now || s_rules_sent != line || plat::ticks_ms() - s_rules_at > 2000) {
        room_link_send(line);
        s_rules_sent = line;
        s_rules_at = plat::ticks_ms();
    }
}

// the game passes chat on from the waiting room (its stages 3, 4 and 8) and between battles
static bool chat_live(const RoomView& v) { return !v.solo && (v.stage == 4 || v.stage == 8 || v.between); }
static void chat_send() {
    if (s_chat.empty() || !chat_live(s_rv)) return; // not now: the line stays in the box
    room_link_send(("chat " + s_chat).c_str());
    s_chat.clear();
}
// ---------------------------------------------------------------- the room of a match online, and the Offline Battle's
// The same for both: what the room is and the way on at the top, everyone's seat with their buddy on its edge, then the
// battle and, beside it, the chat (offline: who plays on this PC, and what the crates make).
static void section_head(Rc r, wchar_t glyph, const std::wstring& name) {
    ui::icon(glyph, {r.x, r.y, 24, 24}, col::on_surface, F_ICON_LARGE);
    ui::text(name, {r.x + 32, r.y, r.w - 32, 24}, F_HEAD, col::on_surface);
}
static bool room_picks(const RoomView& v) { return v.between ? v.me == 0 : v.host; } // the battle is this player's to pick
static bool room_live(const RoomView& v) { return v.solo ? v.stage == 4 : (v.stage >= 1 && v.stage <= 4) || v.stage == 8 || v.between; }
// a new room the server gave no code (off, not found): the game hosts it all the same and says why, but nobody can
// come in from a launcher
static bool room_no_server(const RoomView& v) {
    return v.host && !v.solo && !v.quick && v.stage == 4 && v.count <= 1 && v.code.empty() && !v.error.empty();
}
static std::wstring host_name(const RoomView& v) { return v.name[0].empty() ? T(L"the host") : plat::from_utf8(v.name[0]); }
// What the host changed lately, for the others in the room: the tile of each has a mark for a while
enum Told { TOLD_MAP, TOLD_TYPE, TOLD_LIMIT, TOLD_BUDDIES, TOLD_COMPUTERS, TOLD_TOYS, TOLD_STARS, TOLD_RADAR, TOLD_STATS, TOLD_REFEREE, TOLD_ORDERS, TOLD_COUNT };
static const unsigned long long kToldFor = 6000;   // ms
static std::vector<std::string> s_told;            // as the host's game said it last; empty: nothing yet
static unsigned long long s_told_at[TOLD_COUNT];   // when that changed
static void told_follow(const RoomView& v) {
    if (v.solo || room_picks(v) || !v.pick[0]) { s_told.clear(); std::fill(std::begin(s_told_at), std::end(s_told_at), 0); return; }
    const auto n = [](int number) { return std::to_string(number); };
    const std::vector<std::string> now = {v.level.empty() ? n(v.pick[2]) : v.level, n(v.pick[1]), n(v.pick[3]), n(v.pick[6]), n(v.pick[5]),
                                          n(v.pick[4]) + (v.pick[4] == kToysSet ? room_battles().set_name : ""), tbmap::stars_as_text(v.stars),
                                          n(v.rules[0]), n(v.rules[1]), n(v.rules[2]), n(v.rules[3])};
    for (int i = 0; i < TOLD_COUNT && !s_told.empty(); i++) if (now[i] != s_told[i]) s_told_at[i] = plat::ticks_ms();
    s_told = now;
}
static void told_mark(Rc r, Told what) {
    using namespace ui;
    const unsigned long long age = s_told_at[what] ? plat::ticks_ms() - s_told_at[what] : kToldFor;
    if (age >= kToldFor) return;
    const float a = std::min(1.0f, (kToldFor - age) / 1000.0f);
    stroke(r.inset(-1, -1), col::alpha(col::link, a), 11, 3);
    const std::wstring word = T(L"Changed");
    const float w = text_width(word, F_LABEL_SMALL) + 16;
    const Rc b = {r.r() - w - 8, r.y - 12, w, 18};
    fill(b, col::alpha(col::link, a), 9);
    text(word, b, F_LABEL_SMALL, col::alpha(0xFFFFFFFF, a), A_CENTER);
}
// more players than the map has bases: why nothing starts, and who can do something about it
static std::wstring too_many_line(const RoomView& v, const Places& at) {
    const std::wstring bases = std::to_wstring(at.bases), you = std::to_wstring(at.players);
    if (!room_picks(v)) return TF(L"The map has {0} bases and you are {1}: {2} has to pick a bigger one.", {bases, you, host_name(v)});
    const BattleCatalog& c = room_battles();
    for (int m = 0; m < (int)c.maps.size(); m++)
        if (bases_of(c, m, s_pick.type) >= at.players) return TF(L"This map has {0} bases, you are {1}: pick a bigger one.", {bases, you});
    return TF(L"This map has {0} bases and you are {1}, and no map of this battle type has more: pick another type.", {bases, you});
}
static bool room_too_many(const RoomView& v) { return (v.between || v.stage == 4) && places(v).too_many(); }
static std::wstring room_status(const RoomView& v) {
    if (room_too_many(v)) return too_many_line(v, places(v));
    if (v.between) return v.me == 0 ? T(L"Battle over. Pick the next one, or leave.") : TF(L"Battle over. {0} picks the next one.", {host_name(v)});
    if (room_goes_back(v) && v.stage != 7 && !room_silent()) return T(L"Taking your place again: the game shows in a moment.");
    if (room_silent()) return T(L"The game doesn't answer. Go back and try again.");
    switch (v.stage) {
    case 1: return v.quick ? T(L"Looking for a room...") : T(L"Asking the server for a room...");
    case 2: return T(L"Connecting to the host...");
    case 8: return T(L"Getting the host's map: ") + std::to_wstring(v.percent) + L"%";
    case 4:
        if (v.solo) return graphics_notice_line().empty() ? T(L"Pick who plays and the battle, then start.") : graphics_notice_line();
        if (!v.host) return TF(L"Waiting for {0} to start.", {host_name(v)});
        if (v.can_start) return T(L"Everyone's ready. Start when you like.");
        if (room_no_server(v)) return TF(L"Nobody can join: {0}. Leave, and try again later.", {said(v.error)});
        if (v.count > 1) return T(L"Waiting for everyone to be ready.");
        return v.quick ? T(L"Waiting for players to join.") : s_room_listed ? T(L"Waiting for players. They find the room in the list, or send them the code.")
                                                                         : T(L"Waiting for players. Send them the code.");
    case 5: return T(L"Starting: the game shows in a moment.");
    case 6: return T(L"Leaving...");
    case 7: return v.error.empty() ? std::wstring(T(L"The room is gone.")) : said(v.error);
    }
    return !v.heard ? T(L"Starting the game in the background...") : v.playing ? T(L"Match in progress.") : T(L"Starting the match...");
}

// part of a map's picture in r, cut to its shape
static bool map_banner(Rc r, int map, float radius) {
    static ui::Picture cut;
    static std::string cut_of;
    const ui::Picture* p = map_picture(map_key(map));
    if (!p) p = map_picture(cover_key(map));
    if (!p || p->w < 2 || p->h < 2) return false;
    const int w = p->w, h = std::clamp((int)((float)w * r.h / r.w), 1, p->h), top = (p->h - h) / 2;
    const std::string of = map_key(map) + " " + std::to_string(p->serial) + " " + std::to_string(w) + " " + std::to_string(h);
    if (of != cut_of) {
        cut_of = of;
        cut.w = w;
        cut.h = h;
        cut.serial++;
        cut.rgba.assign(p->rgba.begin() + (size_t)top * w, p->rgba.begin() + (size_t)(top + h) * w);
    }
    ui::fill(r, ui::kInk, radius);
    ui::image(cut, r.inset(2, 2), radius - 2);
    return true;
}
// the battle's map: its picture with its name over it, or where there is little room the picture beside the name;
// pick: a press picks another; by: who does, where it is not this player. true: pressed
static bool battle_map(Rc r, int map, const std::wstring& name, const Places& at, bool pick, const std::wstring& by = L"") {
    using namespace ui;
    const std::wstring bases = TF(L"{0} bases", {std::to_wstring(at.bases)});
    if (r.h < 104) {
        if (pick) look::field(r, false);
        else fill(r, col::surface_low, 10);
        const float ph = std::min(r.h - 12, 90.0f), pw = ph * 4 / 3;
        const Rc pic = {r.x + 6, r.y + (r.h - ph) / 2, pw, ph};
        if (!map_pictures(pic, cover_key(map), map_key(map), 7)) {
            fill(pic, col::surface_high, 7);
            icon(ic::map, pic, col::on_surface_variant, F_ICON_LARGE);
        }
        const float x = pic.r() + 12, y = r.y + (r.h - 42) / 2;
        text(at.bases ? T(L"Map") + (L"  \u00B7  " + bases) : std::wstring(T(L"Map")), {x, y, r.r() - x - 36, 17}, F_LABEL_SMALL, at.too_many() ? col::error : col::on_surface_variant);
        text(name, {x, y + 17, r.r() - x - 36, 25}, F_HEAD, col::on_surface);
        if (pick) icon(ic::chevron, {r.r() - 30, r.y, 20, r.h}, col::on_surface);
    } else {
        const Rc low = {r.x + 2, r.b() - 46, r.w - 4, 44};
        const bool narrow = r.w < 340; // the name has a line of its own, over the rest
        const float over = narrow ? 52 : 20;
        if (!map_banner(r, map, 12)) { // not drawn yet: the game makes them the first time
            fill(r, kInk, 12);
            fill(r.inset(2, 2), col::surface_low, 10);
            icon(ic::map, {r.x, r.y, r.w, r.h - 26 - over}, col::on_surface_variant, F_ICON_LARGE);
        }
        push_clip({low.x, low.y + 20 - over, low.w, low.h + over - 20});
        fill({low.x, low.y - over, low.w, low.h + over}, 0xCC0B1230, 10);
        pop_clip();
        const std::wstring who = by.empty() ? L"" : TF(L"{0} picks", {by});
        const float w = low.w - (pick ? 150 : by.empty() ? 28 : std::min(text_width(who, F_LABEL_SMALL), 130.0f) + 40), bw = at.bases ? text_width(bases, F_LABEL) + 22 : 0;
        const float nw = narrow ? -10 : std::min(text_width(name, F_TITLE_LARGE) + 2, w - bw - 10);
        if (narrow) text(name, {low.x + 14, low.y - 30, low.w - 24, 34}, F_TITLE, 0xFFFFFFFF);
        else text(name, {low.x + 14, low.y, nw, low.h}, F_TITLE_LARGE, 0xFFFFFFFF);
        if (at.bases) {
            const Rc b = {low.x + 14 + nw + 10, low.y + 10, bw, 24};
            fill(b, at.too_many() ? 0xFFFFD9D2 : 0x33FFFFFF, 8);
            text(bases, b, F_LABEL, at.too_many() ? 0xFF8C1D18 : 0xFFFFFFFF, A_CENTER);
        }
        if (!who.empty()) {
            const float ww = std::min(text_width(who, F_LABEL_SMALL) + 2, 132.0f);
            text_fit(who, {low.r() - ww - 12, low.y + 13, ww, 18}, F_LABEL_SMALL, 0xFFFFFFFF);
        }
        if (pick) {
            const Rc b = {low.r() - 122, low.y + 7, 112, 30};
            fill(b, 0xFFFFFFFF, 9);
            text(T(L"Change map"), b, F_LABEL, 0xFF1C1406, A_CENTER);
        }
    }
    if (!pick) return false;
    state_layer(r, ID_BT_TILE, col::on_surface, 12);
    return clicked(ID_BT_TILE, r);
}

// The battle in r: the map (what height is left over), then a tile for each setting; the host's to pick, the others read
// what was picked so far. low: the tiles' height
static const float kTileH = 46, kTileGap = 8;
static void toys_tile(Rc r, int choice, int map, bool pick) {
    using namespace ui;
    const std::wstring name = toys_name(choice);
    if (pick ? choice_button(ID_BT_TOYS, r, ic::crate, T(L"Toys"), name) : (choice_fixed(r, ic::crate, T(L"Toys"), name), false)) {
        s_toys_open = true;
        s_toys_scroll = 0;
        close_popup();
    }
    const float x = r.x + 42 + std::max(text_width(name, F_LABEL), 84.0f) + 14, w = r.r() - (pick ? 32 : 10) - x;
    const std::vector<int>& toys = toys_of(choice, map);
    if (w > 120 && !toys.empty()) toys_row({x, r.y + (r.h - std::min(28.0f, (w - 38) / 12)) / 2, w, 28}, toys, 28, false);
}
// The map while the player has not picked one: the first with a base for everyone. One picked stays, and the room says when
// it is too small. When the bases leave room for fewer computer teams than before, a notice says so
static void pick_keep(const RoomView& v) {
    const BattleCatalog& c = room_battles();
    if (!c.have) return;
    // a session has only the custom level it began with, under another number: the one picked is found again by its id
    static int s_level_map = -1;
    static std::string s_level_id;
    const auto id_of = [&](int map) { for (const auto& level : c.custom) if (level.map == map) return level.id; return std::string(); };
    if (s_pick.map == s_level_map && id_of(s_pick.map) != s_level_id) {
        s_pick.map = -1;
        for (const auto& level : c.custom) if (level.id == s_level_id) s_pick.map = level.map;
    }
    const int players = places(v).players;
    if (!bases_of(c, s_pick.map, s_pick.type)) s_map_picked = false;
    if (!s_map_picked && bases_of(c, s_pick.map, s_pick.type) < players) {
        int first = -1, fits = -1;
        for (int m = 0; m < (int)c.maps.size() && fits < 0; m++) {
            const int bases = bases_of(c, m, s_pick.type);
            if (bases && first < 0) first = m;
            if (bases >= players) fits = m;
        }
        s_pick.map = fits >= 0 ? fits : first;
    }
    s_level_id = id_of(s_pick.map);
    s_level_map = s_level_id.empty() ? -1 : s_pick.map;
    static int s_seen_cpus, s_seen_asked;
    const Places now = places(v);
    const int asked = v.solo ? s_solo_cpus : s_room_cpus;
    if (asked == s_seen_asked && asked > 0 && now.computers < s_seen_cpus && !now.too_many() && !s_shooting)
        snack(now.computers ? TF(L"The map has {0} bases: computer teams are now {1}.", {std::to_wstring(now.bases), std::to_wstring(now.computers)})
                            : TF(L"The map has {0} bases: no room for computer teams now.", {std::to_wstring(now.bases)}));
    s_seen_cpus = now.computers;
    s_seen_asked = asked;
}
// How many computer teams: what the map's bases leave, and why there are no more
static void computers_tile(Rc r, const RoomView& v, const Places& at, bool live) {
    using namespace ui;
    const int humans = v.solo ? at.players : std::max(2, at.players), left = std::max(0, at.bases - humans);
    const int least = v.solo && humans == 1 ? 1 : 0;
    const auto number = [](int n) { return n ? std::to_wstring(n) : std::wstring(T(L"No teams")); };
    std::vector<std::wstring> all;
    if (v.solo) all.push_back(TF(L"All the free bases ({0})", {std::to_wstring(left)}));
    const int before = (int)all.size();
    for (int n = least; n <= left; n++) all.push_back(number(n));
    const std::wstring why = at.full ? TF(L"This map is always played by {0} teams.", {std::to_wstring(at.bases)})
        : v.solo ? TF(L"The map has {0} bases, the players take {1}.", {std::to_wstring(at.bases), std::to_wstring(humans)})
        : at.players < 2 ? TF(L"The map has {0} bases, two stay for the players.", {std::to_wstring(at.bases)})
                         : TF(L"The map has {0} bases, the players take {1}.", {std::to_wstring(at.bases), std::to_wstring(humans)});
    int i = v.solo && s_solo_cpus < 0 ? 0 : at.computers - least + before;
    const std::wstring shown = left && !at.full ? TF(L"{0} (up to {1})", {number(at.computers), std::to_wstring(left)}) : number(at.computers);
    if (at.full || !left) { choice_fixed(r, ic::robot, T(L"Computer teams"), left ? shown : at.bases && !at.too_many() ? T(L"None: no base left") : shown); return; }
    if (!choice(ID_ROOM_CPUS, r, ic::robot, T(L"Computer teams"), all, i, live, shown, why)) return;
    const int n = i < before ? -1 : i - before + least;
    (v.solo ? s_solo_cpus : s_room_cpus) = n;
}
static void battle_section(Rc r, const RoomView& v) {
    using namespace ui;
    const BattleCatalog& c = room_battles();
    const float half = (r.w - kTileGap) / 2;
    const bool low = r.h < 4 * (kTileH + kTileGap) + 104; // little room: lower tiles, closer together
    const float th = low ? 39 : kTileH, gap = low ? 5 : kTileGap, rows = 4 * (th + gap) - gap;
    const float mh = std::min(r.h - rows - gap, r.w * 0.75f);
    Rc map = {r.x, r.y, r.w, mh}, tiles = {r.x, map.b() + gap, half, th};   // tiles: the first
    float pitch = th + gap;
    if (frame::phone()) { // low and wide: the map at the left, as tall as the tiles beside it
        pitch = std::min(r.h + kTileGap, 250.0f) / 4;
        map = {r.x, r.y, std::min((4 * pitch - kTileGap) * 4 / 3, r.w * 0.38f), 4 * pitch - kTileGap};
        tiles = {map.r() + 12, r.y, (r.r() - map.r() - 12 - kTileGap) / 2, pitch - kTileGap};
    }
    const auto at = [&](int col, int row, bool wide = false) {
        return Rc{tiles.x + (tiles.w + kTileGap) * col, tiles.y + pitch * row, wide ? 2 * tiles.w + kTileGap : tiles.w, tiles.h};
    };
    const auto wait = [&](const std::wstring& s) {
        fill({r.x, r.y, r.w, r.h}, col::surface_low, 12);
        icon(ic::battle, {r.x, r.y + r.h / 2 - 34, r.w, 24}, col::on_surface_variant, F_ICON_LARGE);
        text(s, {r.x + 20, r.y + r.h / 2 - 4, r.w - 40, 24}, F_BODY, col::on_surface_variant, A_CENTER);
    };
    if (!v.heard && !v.solo) { wait(room_silent() ? T(L"Still the same? Send us teambuddies.log on Discord.") : T(L"Waiting for the game...")); return; }
    if (!room_picks(v)) { // the host's choice so far, as its game told the others'
        if (!v.pick[0] || v.pick[1] < 0 || v.pick[1] >= tbmap::BATTLE_TYPE_COUNT) { wait(TF(L"{0} is picking the battle.", {host_name(v)})); return; }
        battle_map(map, v.pick[2], v.level.empty() ? map_name(v.pick[2]) : plat::from_utf8(v.level), places(v), false, host_name(v));
        const int buddies = std::clamp(v.pick[6], tbmap::FEWEST_MEMBERS, tbmap::MOST_MEMBERS), cpus = std::max(0, v.pick[5]);
        choice_fixed(at(0, 0), ic::battle, T(L"Battle type"), said(tbmap::BATTLE_TYPES[v.pick[1]].title));
        choice_fixed(at(1, 0), ic::timer, T(L"Limit"), c.have ? limit_name(v.pick[3], v.pick[1]) : L"");
        choice_fixed(at(0, 1), ic::group_add, T(L"Max buddies"), TF(L"{0} a team", {std::to_wstring(buddies)}));
        choice_fixed(at(1, 1), ic::robot, T(L"Computer teams"), cpus ? std::to_wstring(cpus) : T(L"No teams"));
        toys_tile(at(0, 2, true), v.pick[4], v.pick[2], false);
        stars_tile(at(0, 3, true), v);
        told_mark(map, TOLD_MAP);
        told_mark(at(0, 0), TOLD_TYPE);
        told_mark(at(1, 0), TOLD_LIMIT);
        told_mark(at(0, 1), TOLD_BUDDIES);
        told_mark(at(1, 1), TOLD_COMPUTERS);
        told_mark(at(0, 2, true), TOLD_TOYS);
        told_mark(at(0, 3, true), TOLD_STARS);
        return;
    }
    if (!c.have) { // online its game tells them; offline the run that reads the disc for the maps' pictures
        if (v.solo && s_pics_state == 0) { wait(T(L"The battles couldn't be read. Install the game again.")); return; }
        const bool late = !v.solo && plat::ticks_ms() - s_room_at > 40000;
        wait(late ? T(L"Still the same? Send us teambuddies.log on Discord.") : T(L"Reading the game's battles..."));
        return;
    }
    const bool live = room_live(v);
    std::vector<std::wstring> types;
    for (const tbmap::BattleType& type : tbmap::BATTLE_TYPES) types.push_back(said(type.title));
    if (choice(ID_BT_TYPE, at(0, 0), ic::battle, T(L"Battle type"), types, s_pick.type, live)) s_map_picked = false;
    std::vector<int> maps;
    std::vector<std::string> keys;
    for (int m = 0; m < (int)c.maps.size(); m++)
        if (bases_of(c, m, s_pick.type)) {
            maps.push_back(m);
            keys.push_back(map_key(m));
        }
    pick_keep(v);
    const Places have = places(v);
    if (maps.empty()) wait(T(L"No map here has this battle type.")); // the tiles go over it
    else {
        if (battle_map(map, s_pick.map, map_name(s_pick.map), have, live)) picker_open(maps, &s_pick.map, have.players);
        pics_tick(keys);
    }
    // a Death Match has no score to reach: the game plays it SHORT
    if (s_pick.type == 0 && s_pick.limit == kLimitPoints) s_pick.limit = 1;
    std::vector<std::wstring> limits;
    for (int i = 0; i < (int)c.limits.size() - (s_pick.type == 0 ? 1 : 0); i++) limits.push_back(limit_name(i, s_pick.type));
    choice(ID_BT_LIMIT, at(1, 0), ic::timer, T(L"Limit"), limits, s_pick.limit, live);
    std::vector<std::wstring> most;
    for (int members = tbmap::FEWEST_MEMBERS; members <= tbmap::MOST_MEMBERS; members++) most.push_back(TF(L"{0} a team", {std::to_wstring(members)}));
    int mi = pick_buddies() - tbmap::FEWEST_MEMBERS;
    if (choice(ID_BT_BUDDIES, at(0, 1), ic::group_add, T(L"Max buddies"), most, mi, live)) s_pick.buddies = tbmap::FEWEST_MEMBERS + mi;
    computers_tile(at(1, 1), v, have, live);
    toys_tile(at(0, 2, true), toys_picked(), s_pick.map, live);
    stars_tile(at(0, 3, true), v);
    pick_send(v);
}

// The host's rules for the match (online_radar, online_stats, online_referee, online_orders in the ini), one a line with what it
// means; the others read them
static void rules_section(Rc r, const RoomView& v) {
    using namespace ui;
    static const int k_radar[] = {1, 2, 0}; // the order on screen: the default first
    static const wchar_t* const k_radar_sub[] = {N_(L"Shows the map and every base, not the rivals' buddies."), N_(L"Shows the rivals' buddies too."), N_(L"No radar for anyone.")};
    const bool live = v.stage >= 1 && v.stage <= 4;
    const float half = (r.w - kTileGap) / 2, pitch = std::min(76.0f, r.h / 4);
    const auto at = [&](int i) { return Rc{r.x, r.y + i * pitch, half, kTileH}; };
    std::vector<std::wstring> radar = {T(L"Map and bases"), T(L"Everything"), T(L"Off")}, stats = {T(L"Hidden"), T(L"Shown")}, referee = {T(L"Off"), T(L"On")}, orders = referee;
    const bool picks = room_picks(v);
    int rv = 0, sv = picks ? g_settings.online_stats : v.rules[1] != 0, fv = picks ? g_settings.online_referee : v.rules[2] != 0;
    int ov = picks ? g_settings.online_orders : v.rules[3] != 0;
    for (int i = 0; i < 3; i++) if (k_radar[i] == (picks ? g_settings.online_radar : v.rules[0])) rv = i;
    if (!picks) {
        choice_fixed(at(0), ic::radar, T(L"Radar"), radar[rv]);
        choice_fixed(at(1), ic::eye, T(L"Rivals' health"), stats[sv]);
        choice_fixed(at(2), ic::referee, T(L"Server referee"), referee[fv]);
        choice_fixed(at(3), ic::send, T(L"Orders with the mouse"), orders[ov]);
        for (int i = 0; i < 4; i++) told_mark(at(i), (Told)(TOLD_RADAR + i));
    }
    else if (choice(ID_BT_RADAR, at(0), ic::radar, T(L"Radar"), radar, rv, live)) { g_settings.online_radar = k_radar[rv]; save(); }
    if (picks && choice(ID_BT_STATS, at(1), ic::eye, T(L"Rivals' health"), stats, sv, live)) { g_settings.online_stats = sv == 1; save(); }
    // the match server as input referee: on by default; off, the players' games agree among themselves
    if (picks && choice(ID_BT_REFEREE, at(2), ic::referee, T(L"Server referee"), referee, fv, live)) { g_settings.online_referee = fv == 1; save(); }
    // orders with the pointer (the game's order_pointer.cpp), for every player of the match or for none
    if (picks && choice(ID_BT_ORDERS, at(3), ic::send, T(L"Orders with the mouse"), orders, ov, live)) { g_settings.online_orders = ov == 1; save(); }
    const std::wstring says[] = {T(k_radar_sub[rv]), sv ? T(L"The player list shows everyone's health and buddies.") : T(L"The player list keeps health and buddies secret."),
                                 fv ? T(L"Fair for all, but far players may be dropped.") : T(L"The players' games agree among themselves."),
                                 ov ? T(L"Everyone can send buddies with the pointer: to a crate, a rival, a place.")
                                    : T(L"Orders only with the game's own button, about what a buddy has ahead.")};
    for (int i = 0; i < 4; i++) {
        const Rc b = {r.x + half + 16, at(i).y - 6, half - 8, kTileH + 12};
        const float h = std::min(b.h, text_height(says[i], F_BODY_SMALL, b.w));
        text(says[i], {b.x, b.y + (b.h - h) / 2, b.w, h + 1}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
    }
    if (picks) rules_send();
}

// The chat in r: the last lines that fit, wrapped; the quick chat; the box to type in
static void chat_section(Rc r, const RoomView& v) {
    using namespace ui;
    const float ih = 38, lh = 18, qh = 30;
    const Rc in = {r.x, r.b() - ih, r.w - 52, ih}, log = {r.x, r.y, r.w, r.h - ih - qh - 16};
    fill(log, col::surface_low, 11);
    struct Line { std::wstring who, said; int player, kind; float x; };
    std::vector<Line> lines;
    const float w = log.w - 24;
    for (const RoomChat& c : room_chat()) {
        const int p = std::clamp(c.player, 0, 5);
        std::wstring who = (p == v.me ? T(L"You") : !v.name[p].empty() ? (v.reg[p] ? L"" : L"[GUEST]") + plat::from_utf8(v.name[p]) : TF(L"Player {0}", {std::to_wstring(p + 1)})) + L":";
        Line l = {who, L"", p, c.kind, text_width(who, F_LABEL) + 6};
        const std::wstring all = c.kind == 1 ? said(c.text) : plat::from_utf8(c.text); // 1: the quick chat's own words
        for (size_t at = 0; at < all.size();) { // word by word
            size_t end = all.find(L' ', at);
            if (end == std::wstring::npos) end = all.size();
            std::wstring word = all.substr(at, end - at);
            const std::wstring more = l.said.empty() ? word : l.said + L" " + word;
            if (l.x + text_width(more, F_BODY_SMALL) <= w) l.said = more;
            else if (!l.said.empty() || l.x > 0) { lines.push_back(l); l.who.clear(); l.x = 0; l.said.clear(); continue; }
            else { // a word longer than a line
                size_t n = word.size();
                while (n > 1 && text_width(word.substr(0, n), F_BODY_SMALL) > w) n--;
                l.said = word.substr(0, n);
                lines.push_back(l);
                l.said.clear();
                at += n;
                continue;
            }
            at = end + 1;
        }
        lines.push_back(l);
    }
    const int fit = std::max(0, (int)((log.h - 14) / lh)), first = std::max(0, (int)lines.size() - fit);
    if (lines.empty()) text(T(L"Say hi while you wait."), log.inset(12, 0), F_BODY_SMALL, col::on_surface_variant, A_CENTER);
    for (int i = first; i < (int)lines.size(); i++) {
        const Line& l = lines[i];
        const float y = log.y + 7 + (i - first) * lh;
        if (!l.who.empty()) text(l.who, {log.x + 12, y, w, lh}, F_LABEL, look::seat_ink(l.player));
        text(l.said, {log.x + 12 + l.x, y, w - l.x + 2, lh}, F_BODY_SMALL, l.kind ? col::on_surface_variant : col::on_surface);
    }
    static const wchar_t* const kEmote[] = {L"GG", N_(L"Wait"), N_(L"Go!"), N_(L"Thanks")};
    float ws[4], sum = 0;
    for (int i = 0; i < 4; i++) sum += ws[i] = text_width(T(kEmote[i]), F_BUTTON) + 16;
    const float extra = std::max(0.0f, (r.w - 3 * 6 - sum) / 4);
    float x = r.x;
    for (int i = 0; i < 4; i++) {
        if (button_tonal(ID_ONL_EMOTE + i, {x, log.b() + 8, ws[i] + extra, qh}, T(kEmote[i]), 0, v.stage == 4)) room_link_send(("emote " + std::to_string(i + 1)).c_str());
        x += ws[i] + extra + 6;
    }
    Field chat;   // the keys go to it; with a controller, things to say at once
    chat.most = (int)chat_text::LETTERS;
    chat.latin = chat.always = true;
    chat.hint = T(L"Say something");
    chat.phrases = {L"GG", T(L"Ready?"), T(L"Wait"), T(L"Thanks"), T(L"Good luck"), T(L"One more?")};
    if (text_field(ID_ONL_CHAT, in, s_chat, chat) & ENTERED) chat_send();
    if (button_tonal(ID_ONL_SEND, {in.r() + 8, in.y, 44, ih}, L"", ic::send, !s_chat.empty() && chat_live(v))) chat_send();
}

// Offline: how many play on this PC. Returns where the line under it is
static float players_part(Rc r, const RoomView& v) {
    using namespace ui;
    const int most = std::min(1 + v.pads, 4);
    section_head({r.x, r.y, r.w, 24}, ic::players, T(L"Players on this PC"));
    float y = r.y + 34;
    if (most > 1) {
        static const wchar_t* const k_n[] = {L"1", L"2", L"3", L"4"};
        const float w = (r.w - (most - 1) * 8) / most;
        for (int n = 1; n <= most; n++) { // each as wide as the others, the board's width together
            const Rc b = {r.x + (n - 1) * (w + 8), y, w, 38};
            const bool sel = solo_humans(v) == n;
            if (sel) { fill(b, kInk, 10); fill(b.inset(2, 2), col::on, 8); }
            else { look::field(b, false); state_layer(b, ID_SOLO_HUMANS + 40 + n, col::on_surface, 10); }
            text(k_n[n - 1], b, F_LABEL, col::on_surface, A_CENTER);
            if (v.stage == 4 && clicked(ID_SOLO_HUMANS + 40 + n, b)) s_solo_humans = n;
        }
        y += 46;
    }
    const std::wstring hint = most == 4 ? T(L"Split screen, one view each.") : most > 1 ? T(L"One more controller, one more player.") : T(L"Plug in a controller to play with a friend.");
    text(hint, {r.x, y, r.w, 20}, F_BODY_SMALL, col::on_surface_variant);
    return y;
}
// what the crates make with the toys picked
static void crates_part(Rc r) {
    using namespace ui;
    section_head({r.x, r.y, r.w, 24}, ic::crate, T(L"In the crates"));
    float y = r.y + 32;
    const BattleCatalog& c = room_battles();
    const std::vector<int>& toys = toys_of(toys_picked(), s_pick.map);
    if (!c.have || toys.empty()) return;
    // a line each for the weapons, the vehicles and the buddies; a pile's two stay together
    const float line = std::min(46.0f, (r.b() - 42 - y) / 3), cell = std::clamp(line - 6, 20.0f, 36.0f);
    ToyAt over;
    static const wchar_t* const kLine[] = {N_(L"Weapons"), N_(L"Vehicles"), N_(L"Buddies")};
    for (int k = 0; k < 3; k++) {
        std::vector<int> some;
        for (size_t i = 0; i + 1 < toys.size(); i += 2) {
            const int t = toys[i], kind = toy_kind(t);
            if ((kind == 1 ? 1 : kind == 3 ? 2 : 0) == k) some.insert(some.end(), {toys[i], toys[i + 1]});
        }
        if (some.empty()) continue;
        text(T(kLine[k]), {r.x, y, 68, cell}, F_LABEL_SMALL, col::on_surface_variant);
        const ToyAt o = toys_row({r.x + 70, y, r.w - 70, cell}, some, cell, false);
        if (o.toy >= 0) over = o;
        y += line;
    }
    text(over.toy >= 0 ? toy_words(over) : T(L"On red with normal crates, on blue with mega ones."), {r.x, std::min(y + 6, r.b() - 38), r.w, 38}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
}

// The seats side by side, their buddies on the board's edge: name, who they are, how they are doing
enum SeatOf { SEAT_PLAYER, SEAT_COMPUTER, SEAT_FREE, SEAT_COMPUTERS_ONLY, SEAT_NO_BASE };   // the last: a player more than the map has bases for
struct Seat {
    SeatOf of = SEAT_FREE;
    bool good = false;
    std::wstring name, tag, state;
    u32 tag_ink = 0;
    wchar_t glyph = 0;
    int stars = 0;
    int device = tbm::DEVICE_NOT_KNOWN;
    uint32_t kick = 0; // the player's id where this host can put them out
};
static uint32_t s_kick_ask; // the player the host is asked about (kick_ask_draw), 0: none
static bool can_kick(const RoomView& v, int seat) { return v.host && v.stage == 4 && v.slot[seat] > 0 && v.kick[seat] != 0; }
static std::wstring player_shown(const RoomView& v, int seat) {
    return v.name[seat].empty() ? TF(L"Player {0}", {std::to_wstring(seat + 1)}) : plat::from_utf8(v.name[seat]);
}
// What a player plays on, at the left of r: a picture, and its word where there is room. Not known: nothing. Returns the width taken
static float device_mark(Rc r, int device, u32 ink) {
    if (device != tbm::DEVICE_PC && device != tbm::DEVICE_PHONE) return 0;
    const bool phone = device == tbm::DEVICE_PHONE;
    const std::wstring word = phone ? T(L"Phone") : L"PC";
    ui::icon(phone ? ic::phone : ic::computer, {r.x, r.y, 16, r.h}, ink);
    const float w = ui::text_width(word, F_LABEL_SMALL), most = std::max(w, ui::text_width(T(L"Phone"), F_LABEL_SMALL));
    if (20 + most > r.w) return 16;   // the same for both, so that seats side by side are alike
    ui::text(word, {r.x + 20, r.y, w + 2, r.h}, F_LABEL_SMALL, ink);
    return 20 + w;
}
static Seat player_seat(const RoomView& v, const Places& at, int k) {
    Seat s;
    s.of = at.bases && k >= at.bases ? SEAT_NO_BASE : SEAT_PLAYER;
    if (v.solo) {
        // the first controller shares player 1 with the keyboard, unless every one is needed for the others (quick_seats)
        const int first = at.players > 1 && v.pads < at.players ? 1 : 0;
        s.name = TF(L"Player {0}", {std::to_wstring(k + 1)});
        s.glyph = k ? ic::game : ic::keyboard;
        s.state = k ? T(L"Pad ") + std::to_wstring(k + 1 - first) : first || !v.pads ? T(L"Keyboard") : T(L"Keys, pad 1");
    } else {
        const int st = v.between ? 3 : v.slot[k];
        s.name = player_shown(v, k);
        if (can_kick(v, k)) s.kick = v.kick[k];
        if (!v.name[k].empty()) s.tag = v.reg[k] ? T(L"Registered") : L"[GUEST]";
        s.tag_ink = v.reg[k] ? col::success : col::on_surface_variant;
        s.device = v.device[k];
        s.good = k == 0 || st == 3;
        s.glyph = k == 0 ? ic::star : st == 3 ? ic::check : st == 2 ? ic::person : ic::sync;
        s.state = st == 1 ? T(L"Joining...") : k == v.me ? k ? T(L"You") : T(L"You, host") : k == 0 ? T(L"Host") : v.ping[k] >= 0 ? std::to_wstring(v.ping[k]) + L" ms" : st == 3 ? T(L"Ready") : T(L"In");
    }
    if (s.of == SEAT_NO_BASE) { s.state = T(L"No base"); s.glyph = ic::warning; s.good = false; }
    return s;
}
// One for each base of the map: the players, the computer teams, then the free ones. A player without a base has one all the same
static std::vector<Seat> room_seats(const RoomView& v, const Places& at) {
    std::vector<Seat> all;
    for (int k = 0; k < at.players; k++) all.push_back(player_seat(v, at, k));
    const int most = v.solo ? 4 : v.between ? at.players : std::max(2, v.slots), bases = at.bases ? at.bases : most;   // who can sit down here: nobody new in a session
    for (int k = at.players; k < bases; k++) {
        Seat s;
        const bool computer = k < at.players + at.computers;
        s.of = computer ? SEAT_COMPUTER : v.solo || k - at.computers >= most ? SEAT_COMPUTERS_ONLY : SEAT_FREE;
        s.name = computer ? T(L"Computer") : s.of == SEAT_FREE ? T(L"Free seat") : v.solo ? T(L"Empty") : T(L"Computer only");
        s.glyph = ic::robot;
        all.push_back(s);
    }
    for (size_t k = 0; k < all.size(); k++) if (all[k].of != SEAT_FREE && all[k].of != SEAT_COMPUTERS_ONLY) all[k].stars = stars_shown(v, (int)k);
    return all;
}
static bool has_player(const Seat& s) { return s.of == SEAT_PLAYER || s.of == SEAT_NO_BASE; }
static bool taken(const Seat& s) { return s.of != SEAT_FREE && s.of != SEAT_COMPUTERS_ONLY; }
static void seat_card(Rc b, int team, const Seat& s) {
    if (s.of == SEAT_NO_BASE) {
        ui::fill(b, col::error, 11);
        ui::fill(b.inset(2, 2), 0xFFFFE9E4, 9);
    } else if (s.of == SEAT_COMPUTER) {
        look::seat(b, team, true);
        ui::fill({b.x + 10, b.y + 2, b.w - 12, b.h - 4}, col::surface_high, 9);
    } else look::seat(b, team, taken(s));
}
// A seat with no room for a name, in a battle of many teams: who plays it, and the team's number or its strength stars
static void small_seat(Rc b, int team, const Seat& s) {
    using namespace ui;
    const float middle = b.x + (taken(s) ? 5 : 0) + b.w / 2;   // the team's colour is on the left edge
    if (taken(s) || s.of == SEAT_COMPUTERS_ONLY)
        icon(s.glyph, {middle - 11, b.y + 9, 22, 22}, s.of == SEAT_NO_BASE ? col::error : s.good ? col::success : col::alpha(col::on_surface_variant, taken(s) ? 1.0f : 0.45f));
    if (s.stars) {
        stars_row(middle - 12, b.y + 38, 13, 1, 1);
        text(std::to_wstring(s.stars), {middle + 3, b.y + 36, 14, 20}, F_LABEL, col::on_surface);
    }
    else text(std::to_wstring(team + 1), {middle - 15, b.y + 36, 30, 20}, F_LABEL, taken(s) ? col::on_surface : col::on_surface_variant, A_CENTER);
}
// The host's button on a player's seat, beside their buddy; `over`: the mouse is on it, and the seat says what it does
static bool kick_button(int seat, Rc r, bool& over) {
    using namespace ui;
    over = hovered(r);
    circle(r.x + r.w / 2, r.y + r.h / 2, r.w / 2, kInk);
    circle(r.x + r.w / 2, r.y + r.h / 2, r.w / 2 - 2, over ? col::error : col::surface);
    icon(ic::close, r, over ? 0xFFFFFFFF : col::error);
    return clicked(ID_KICK + seat, r);
}
static void seats_strip(Rc r, const std::vector<Seat>& seats, u32 shadow) {
    using namespace ui;
    const int n = (int)seats.size();
    const float gap = n > 4 ? 6 : 10;
    // many seats: the players keep the room for their names, the others are as narrow as a number
    const float even = (r.w - (n - 1) * gap) / n, narrow = 36;
    const bool crowded = even < 84;
    int players = 0;
    for (const Seat& s : seats) players += has_player(s);
    const float wide = std::min(170.0f, (r.w - (n - 1) * gap - (n - players) * narrow) / std::max(1, players));
    const float others = players < n ? (r.w - (n - 1) * gap - players * wide) / (n - players) : 0;
    float x = r.x;
    for (int k = 0; k < n; k++) {
        const Seat& s = seats[k];
        const float w = !crowded ? even : has_player(s) ? wide : others;
        const Rc b = {x, r.y, w, r.h};
        x += w + gap;
        seat_card(b, k, s);
        const float aside = s.kick && w < 96 ? 10.0f : 0.0f;   // on a narrow seat the buddy makes room for the host's button
        look::buddy(taken(s) ? k : -1, {b.x - aside, r.y - 62, b.w, 52}, shadow);
        bool kicks = false;
        if (s.kick && kick_button(k, {b.r() - (aside ? 26 : 30), r.y - 44, 28, 28}, kicks)) s_kick_ask = s.kick;
        if (crowded && !has_player(s)) { small_seat(b, k, s); continue; }
        const Font f = text_width(s.name, F_LABEL) <= w - 20 ? F_LABEL : F_LABEL_SMALL;
        if (!taken(s)) { text(s.name, {b.x + 6, b.y, w - 12, b.h}, f, col::on_surface_variant, A_CENTER); continue; }
        if (s.of == SEAT_COMPUTER) {
            icon(s.glyph, {b.x + 14, b.y, 26, b.h - (s.stars ? 18 : 0)}, col::on_surface_variant, F_ICON_LARGE);
            text(s.name, {b.x + 42, b.y, w - 44, b.h - (s.stars ? 18 : 0)}, f, col::on_surface);
            if (s.stars) {
                stars_row(b.x + 44, b.b() - 24, 16, 1, 1);
                text(std::to_wstring(s.stars), {b.x + 64, b.b() - 26, 14, 20}, F_LABEL, col::on_surface);
            }
            continue;
        }
        const u32 quiet = s.of == SEAT_NO_BASE ? col::error : col::on_surface_variant;
        const bool tag = !s.tag.empty() && w >= 96;
        const float y = b.y + (b.h - (tag ? 58 : 42)) / 2;
        text(s.name, {b.x + 15, y, w - 18, 20}, f, col::on_surface);
        if (tag) {
            text(s.tag, {b.x + 15, y + 18, w - 18, 17}, F_LABEL_SMALL, s.tag_ink);
            const float from = b.x + 15 + text_width(s.tag, F_LABEL_SMALL) + 8;
            device_mark({from, y + 18, b.r() - 6 - from, 17}, s.device, col::on_surface);
        }
        const float low = y + (tag ? 37 : 21);
        if (kicks) {
            text(T(L"Kick out"), {b.x + 15, low, w - 18, 20}, F_LABEL_SMALL, col::error);
            continue;
        }
        icon(s.glyph, {b.x + 13, low + 1, 18, 18}, s.good ? col::success : quiet);
        float sw = w - 38 - (s.stars ? 44 : 0);
        if (!tag && device_mark({b.x + 35 + sw - 18, low, 16, 20}, s.device, col::on_surface)) sw -= 20;
        std::wstring state = s.state;
        if (state.size() > 3 && state.compare(state.size() - 3, 3, L" ms") == 0 && text_width(state, F_BODY_SMALL) > sw) state.resize(state.size() - 3);
        if (text_width(state, F_BODY_SMALL) > sw) state = state.substr(0, state.find(L','));   // "You, host": the star says the rest
        text(state, {b.x + 35, low, sw, 20}, s.of == SEAT_NO_BASE ? F_LABEL_SMALL : F_BODY_SMALL, quiet);
        if (s.stars) { // its strength stars
            stars_row(b.r() - 40, low + 2, 16, 1, 1);
            text(std::to_wstring(s.stars), {b.r() - 20, low, 14, 20}, F_LABEL, col::on_surface);
        }
    }
}
// Under the seats: the map's bases, and who has them in words
struct Count { wchar_t glyph; std::wstring words; u32 ink; };
static std::vector<Count> seat_counts(const RoomView& v, const Places& at) {
    const auto some = [](int n, const wchar_t* one, const wchar_t* many) { return n == 1 ? std::wstring(one) : TF(many, {std::to_wstring(n)}); };
    std::vector<Count> all;
    all.push_back({ic::players, some(at.players, T(L"1 player"), N_(L"{0} players")), at.too_many() ? col::error : col::on_surface});
    if (at.computers) all.push_back({ic::robot, some(at.computers, T(L"1 computer team"), N_(L"{0} computer teams")), col::on_surface});
    if (v.solo || !at.free()) return all;
    const int seats = std::min(at.free(), std::max(0, v.slots - at.players)), others = at.free() - seats;   // others: past the most players of a room
    if (seats) all.push_back({ic::group_add, some(seats, T(L"1 free seat"), N_(L"{0} free seats")), col::on_surface});
    if (others) all.push_back({ic::robot, some(others, T(L"1 for the computer only"), N_(L"{0} for computers only")), col::on_surface_variant});
    return all;
}
static void counts_row(Rc r, const RoomView& v, const Places& at) {
    using namespace ui;
    if (!at.bases) return; // no battle picked yet
    const std::wstring bases = TF(L"Map with {0} bases", {std::to_wstring(at.bases)});
    float x = r.x;
    icon(ic::map, {x, r.y, 20, r.h}, col::on_surface);
    text(bases, {x + 24, r.y, 220, r.h}, F_LABEL, col::on_surface);
    x += 24 + text_width(bases, F_LABEL) + 14;
    fill({x, r.y + 4, 2, r.h - 8}, col::outline_variant);
    x += 14;
    for (const Count& c : seat_counts(v, at)) {
        if (x + 24 + text_width(c.words, F_LABEL_SMALL) > r.r()) break;
        icon(c.glyph, {x, r.y, 20, r.h}, c.ink);
        text(c.words, {x + 24, r.y, 260, r.h}, F_LABEL_SMALL, c.ink);
        x += 24 + text_width(c.words, F_LABEL_SMALL) + 18;
    }
    const bool gives_way = !v.solo && !v.between && at.computers && !at.free() && at.players < v.slots;
    const std::wstring note = at.too_many() ? TF(L"{0} without a base", {std::to_wstring(at.players - at.bases)}) : gives_way ? T(L"Who comes in takes a computer team's place") : L"";
    if (text_width(note, F_LABEL_SMALL) < r.r() - x) text(note, {x, r.y, r.r() - x, r.h}, F_LABEL_SMALL, at.too_many() ? col::error : col::on_surface_variant, A_RIGHT);
}
static void seats_board(Rc r, const RoomView& v) {
    const Places at = places(v);
    const Rc row = {r.x + 12, r.y + 9, r.w - 24, 62};
    look::board(r);
    seats_strip(row, room_seats(v, at), v.solo ? 0xFF12330A : 0xFFFFFFFF);
    if (!frame::phone()) counts_row({row.x + 2, row.b() + 3, row.w - 4, 24}, v, at); // there beside the room's tabs
}

// the battle and the rules for the room as it is now (someone may just have come), said again whatever was said before
static void room_tell(const RoomView& v) {
    s_pick_sent.clear();
    s_set_sent.clear();
    pick_send(v);
    rules_send(true);
}

// ---------------------------------------------------------------- the Offline Battle's room and its game
// the room as long as no game runs for it
static RoomView solo_view() {
    RoomView v;
    v.heard = v.host = v.solo = v.can_start = true;
    v.stage = 4;
    v.count = 1;
    v.slot[0] = 3;
    v.pads = (int)s_pads.size();
    return v;
}
// Start battle: a game that runs unseen until the battle has loaded (--solo, game/app/launcher_link.cpp). It ends with it
static void solo_start() {
    if (!can_solo()) return;
    s_list_on = false;
    const int port = room_link_open();
    if (!port) { snack(T(L"The battle's room needs a local port, and none could be opened.")); return; }
    battles_known();
    s_room = true;
    s_room_at = plat::ticks_ms();
    s_rv.heard = s_rv.can_start = false;
    s_rv.stage = 5;
    std::vector<std::string> args = room_link_args(port);
    args.push_back("--solo");
    start(args, false);
    if (!s_game) { room_ended(); return; }
    plat::set_timer(TIMER_ROOM, 100);
}
// the game says how it is: as long as it waits (stage 4) it is told the battle, a line may be lost
static void solo_tick() {
    if (s_rv.stage != 4) return;
    room_tell(s_rv);
    room_link_send(("humans " + std::to_string(solo_humans(s_rv))).c_str());
    room_link_send(("cpus " + std::to_string(places(s_rv).computers)).c_str());
    room_link_send("start");
    s_rv.stage = 5;
    s_rv.can_start = false;
}

static void room_start(const RoomView& v) {
    if (v.solo) { solo_start(); return; }
    room_tell(v);
    room_link_send("start");
}

// Why battles can't be drawn here, and where the player goes from there
static void graphics_notice() {
    switch (graphics_notice_draw()) {
    case NOTICE_STORY: s_page = 0; break;
    case NOTICE_SETTINGS: s_page = 1; s_tab = 0; break;
    case NOTICE_FINE: snack(T(L"All good: battles can start now.")); break;
    case NOTICE_NONE: break;
    }
}

// The pop-up that asks whether to go back to the online match that the game closed in. The game keeps a file of it
// while it lasts (game/online/netplay.cpp, save_session) and writes its time again every minute: one left behind is of a
// game that closed by itself, and an old one of a match whose place is gone.
static const int BACK_ASK_SECONDS = 11 * 60; // the place is kept for ten minutes at most, and the file's time is up to one behind
static bool s_back_ask;                      // it is open
static std::string match_file() { return s_ini + ".match"; }
static void back_ask_look() {
    const plat::FileInfo file = plat::file_info(plat::from_ini_path(match_file()));
    s_back_ask = file.exists && plat::now_seconds() - file.mtime < BACK_ASK_SECONDS;
    if (s_back_ask) ui::close_popup();
}
static bool back_ask_shows() { return s_back_ask && !s_dlg && !s_game && !s_room; }
// A question on a board over the page, with its two answers, or only one when `no` is empty. id: the board's, its answers' are the next two
enum AskAnswer { ASK_WAITS, ASK_YES, ASK_NO, ASK_CLOSED }; // CLOSED: Escape
struct AskWords { std::wstring title, body, yes, no; };
static AskAnswer ask_draw(int id, bool shows, const AskWords& words) {
    using namespace ui;
    const float t = anim(id, shows ? 1.0f : 0.0f, shows ? 14.0f : 1000.0f);
    if (!shows) return ASK_WAITS;
    const auto& [title, body, yes, no] = words;
    const float pad = 24, width = std::min(520.0f, W - 48), inner = width - 2 * pad, body_h = text_height(body, F_BODY, inner);
    const float height = pad + 24 + 16 + 30 + 12 + body_h + 24 + 40 + pad;
    const Rc board = {std::round((W - width) / 2), std::round((H - height) / 2 + (1 - t) * 24), width, height};
    look::scrim(t);
    modal_drawing(true);
    look::board(board, 20);
    float y = board.y + pad;
    icon(ic::info, {board.x, y, board.w, 24}, col::tertiary, F_ICON_LARGE);
    y += 24 + 16;
    text(title, {board.x + pad, y, inner, 30}, F_TITLE_LARGE, col::on_surface, A_CENTER);
    y += 30 + 12;
    text(body, {board.x + pad, y, inner, body_h}, F_BODY, col::on_surface_variant, A_LEFT, true);
    y += body_h + 24;
    const float yes_w = text_width(yes, F_LABEL) + 48, no_w = text_width(no, F_LABEL) + 24;
    const Rc yes_at = {board.r() - pad - yes_w, y, yes_w, 40}, no_at = {yes_at.x - 8 - no_w, y, no_w, 40};
    const bool said_no = !no.empty() && button_text(id + 2, no_at, no);
    const bool said_yes = button_filled(id + 1, yes_at, yes);
    modal_drawing(false);
    if (!said_yes && !said_no && !in.escape) return ASK_WAITS;
    request_frame();
    return said_yes ? ASK_YES : said_no ? ASK_NO : ASK_CLOSED;
}
static void back_ask_draw() {
    const AskAnswer answer = ask_draw(ID_BACK_ASK, back_ask_shows(), {T(L"Go back to the match?"),
        T(L"The game closed in the middle of an online match. Your place is kept for a few minutes: the game takes you back, and you go on from where the others are now."),
        T(L"Go back"), T(L"Leave the match")});
    if (answer == ASK_WAITS) return;
    s_back_ask = false;
    if (answer == ASK_NO) file_delete(match_file()); // Escape leaves it: the launcher asks again when it is opened again
    if (answer == ASK_YES) {
        s_page = 3; // the room's page says how it goes
        online_go({"--rejoin"});
    }
}

// The pop-up that asks the host whether to put a player out of the room. It goes by itself when that player leaves or the match starts
static int kick_ask_seat() { // -1: nobody to ask about
    if (!s_kick_ask || !s_room || s_page != 3 || s_dlg) return -1;
    for (int k = 0; k < 6; k++)
        if (can_kick(s_rv, k) && s_rv.kick[k] == s_kick_ask) return k;
    return -1;
}
static void kick_ask_draw() {
    const int seat = kick_ask_seat();
    if (seat < 0 && !s_dlg) s_kick_ask = 0;
    const AskAnswer answer = ask_draw(ID_KICK_ASK, seat >= 0, {TF(L"Kick {0} out of the room?", {seat < 0 ? L"" : player_shown(s_rv, seat)}),
        T(L"They can't come back to this room, and neither can anyone on the same internet connection. In a new room everyone is welcome again."),
        T(L"Kick out"), T(L"Cancel")});
    if (answer == ASK_WAITS) return;
    if (answer == ASK_YES) room_link_send(("kick " + std::to_string(s_kick_ask)).c_str());
    s_kick_ask = 0;
}
// The pop-up of a player whom the host put out, or who tried to come back
static bool kicked_shows() { return s_room && s_page == 3 && s_rv.stage == 7 && s_rv.error == tbm::KICKED_WORDS && !s_dlg; }
static void kicked_draw() {
    if (ask_draw(ID_KICKED, kicked_shows(), {T(L"The host kicked you out"),
            T(L"You can't come back to this room. You can join another one, or create your own."), T(L"Back to Online"), L""}) != ASK_WAITS)
        room_leave();
}

// With the CD or without: asked until it is answered. The CD of an earlier version that can't be found stays in the settings: its
// drive may only be unplugged
static bool disc_question_shows() { return disc_question_is_open() && !s_dlg && !s_game && !s_room; }
static void disc_question_ask() {
    if (g_settings.disc_asked || frame::phone()) return;
    disc_question_open(s_disc.state == 1, s_disc.state == 0 ? L"" : s_disc.title + L": " + s_disc.detail);
}
// May what goes wrong be reported? After the question of the CD, and only once
static void problem_question_ask() {
    if (g_settings.problem_reports == REPORTS_ASK && !disc_question_is_open()) problem_question_open();
}
static bool problem_question_shows() { return problem_question_is_open() && !s_dlg && !s_game && !s_room; }
static void problem_question() {
    const ProblemAnswer answer = problem_question_draw();
    if (answer == PROBLEM_NONE) return;
    problem_question_close();
    g_settings.problem_reports = answer == PROBLEM_YES ? REPORTS_YES : REPORTS_NO;
    save();
}
static bool question_shows() { return disc_question_shows() || problem_question_shows(); }

static void disc_question() {
    const DiscQuestionWay way = disc_question_draw();
    if (way == DISC_WAY_NONE) return;
    if (way == DISC_WAY_CHOOSE) { choose_disc(); return; }
    disc_question_close();
    g_settings.disc_asked = true;
    save();
    problem_question_ask();
}

// What the host's game found when it measured the room: the match runs better with the referee, or without. The host decides;
// closed, it does not come back in this room unless the players who come and go turn it into its opposite
static bool advice_shown(const RoomView& v) {
    const int now = g_settings.online_referee ? RoomView::ADVICE_ON : RoomView::ADVICE_OFF;
    return v.host && !v.solo && v.stage == 4 && v.advice[0] != RoomView::ADVICE_NONE && v.advice[0] != now && v.advice[0] != s_advice_closed;
}
// In r, over the chat, as high as its words need -> how high
static float advice_banner(Rc r, const RoomView& v) {
    using namespace ui;
    const bool on = v.advice[0] == RoomView::ADVICE_ON;
    const auto about = [](int ms) { return std::to_wstring((ms + 5) / 10 * 10); };
    const std::wstring title = on ? T(L"Turn the referee on?") : T(L"Turn the referee off?");
    const std::wstring why = on ? TF(L"You'd see your rivals {0} ms sooner, and who loses the connection can come back.", {about(v.advice[1] - v.advice[2])})
                                : TF(L"You'd see your rivals {0} ms sooner. But who loses the connection can't come back.", {about(v.advice[2] - v.advice[1])});
    const float w = r.w - 24, words = text_height(why, F_BODY_SMALL, w);
    r.h = 36 + words + 8 + 36 + 10;
    fill(r, col::tertiary_container, 10);
    icon(ic::referee, {r.x + 10, r.y + 6, 24, 26}, col::on_tertiary_container, F_ICON_LARGE);
    text(title, {r.x + 40, r.y + 6, r.w - 40 - 40, 26}, F_BUTTON, col::on_tertiary_container);
    text(why, {r.x + 12, r.y + 36, w, words + 1}, F_BODY_SMALL, col::on_tertiary_container, A_LEFT, true);
    if (button_filled(ID_ADVICE_TAKE, {r.x + 12, r.b() - 46, w, 36}, on ? T(L"Turn it on") : T(L"Turn it off"))) {
        g_settings.online_referee = on;
        save();
        rules_send(true);
        snack(on ? T(L"Server referee on.") : T(L"Server referee off. You can change it in Match rules."));
    }
    if (icon_button(ID_ADVICE_CLOSE, {r.r() - 36, r.y + 4, 30, 30}, ic::close)) s_advice_closed = v.advice[0];
    return r.h;
}

// Leave and, for who picks the battle, the way on; they end at right. y: the way on's top, 48 high
static void room_actions(float right, float y, const RoomView& v) {
    using namespace ui;
    if (room_picks(v)) {
        const Rc b = {right - 168, y, 168, 48};
        const Places at = places(v);
        const bool fits = at.bases && !at.too_many(); // not before the battle can be picked, either
        if (v.between) { // the session goes on: the next battle, in every player's game at once
            if (button_hero(ID_ONL_START, b, T(L"Next battle"), ic::play, fits && s_pick_sent.compare(0, 7, "battle ") == 0)) {
                room_link_send(s_pick_sent.c_str());
                room_link_send("next");
            }
        } else if (button_hero(ID_ONL_START, b, v.solo ? T(L"Start battle") : T(L"Start match"), ic::play,
                               fits && v.can_start && v.stage == 4)) {
            room_start(v);
        }
        right -= 168 + 12;
    }
    if (v.solo && v.stage == 4) return; // no game to leave
    if (button_outlined(ID_ONL_LEAVE, {right - 112, y + 3, 112, 42}, v.solo ? T(L"Cancel") : v.stage == 7 ? T(L"Back") : T(L"Leave"), v.solo ? ic::close : ic::leave, v.stage != 6)) {
        room_leave();
    }
}

static void room_tabs(Rc r, const std::vector<RoomTab>& shown) {
    using namespace ui;
    static const struct { const wchar_t* name; wchar_t glyph; } k_tabs[] = {
        {N_(L"Battle"), ic::battle}, {N_(L"Match rules"), ic::rules}, {N_(L"Chat"), ic::chat}, {N_(L"Players"), ic::players}};
    const float gap = 6, each = (r.w - gap * (float)(shown.size() - 1)) / (float)shown.size();
    float left = r.x;
    for (const RoomTab i : shown) {
        const Rc t = {left, r.y, each, r.h};
        left += each + gap;
        const bool sel = i == s_room_tab;
        fill(t, sel ? kInk : col::surface_low, 10);
        if (sel) fill(t.inset(2, 2), col::on, 8);
        else state_layer(t, ID_ROOM_TAB + i, col::on_surface, 10);
        const float w = text_width(T(k_tabs[i].name), F_BUTTON) + 30, x = t.x + (t.w - w) / 2;
        icon(k_tabs[i].glyph, {x, t.y, 22, t.h}, col::on_surface, F_ICON_LARGE);
        text(T(k_tabs[i].name), {x + 30, t.y, w, t.h}, F_BUTTON, col::on_surface);
        if (clicked(ID_ROOM_TAB + i, t)) s_room_tab = i;
        if (sel) continue;   // its tiles have the marks
        if (i == ROOM_CHAT && s_chat_unread) circle(t.r() - 12, t.y + 12, 6, col::error);
        if (i > ROOM_RULES) continue;
        const int first = i ? TOLD_RADAR : TOLD_MAP, end = i ? TOLD_COUNT : TOLD_RADAR;
        told_mark(t, (Told)(std::max_element(s_told_at + first, s_told_at + end) - s_told_at));
    }
}

// the chat, and over it, for who is alone in a Quick Match, why nobody comes (players on another version or disc)
static void room_chat_page(Rc r, const RoomView& v) {
    if (advice_shown(v)) {
        const float h = advice_banner(r, v) + 8;
        r = {r.x, r.y + h, r.w, r.h - h};
    }
    const std::wstring note = v.quick && !v.between && v.count <= 1 && (v.stage == 1 || v.stage == 4) ? others_note(online_list()) : L"";
    if (!note.empty()) {
        const float h = ui::text_height(note, F_BODY_SMALL, r.w - 60) + 20;
        others_banner(note, {r.x, r.y, r.w, h});
        r = {r.x, r.y + h + 8, r.w, r.h - h - 8};
    }
    chat_section(r, v);
}
// the battle or the rules in r. The page not shown still tells the game its choices
static void room_battle_page(Rc r, const RoomView& v) {
    const bool picks = room_picks(v), online = !v.solo;
    if (online && s_room_tab == ROOM_RULES) rules_section({r.x, r.y + 6, r.w, r.h - 6}, v);
    else if (s_room_tab == ROOM_BATTLE) {
        battle_section(r, v);
        if (online && picks) rules_send();
        return;
    } else if (online && picks) rules_send();
    if (!picks) return;
    pick_keep(v);
    pick_send(v);
}

static void page_room() {
    using namespace ui;
    const RoomView& v = s_rv;
    const float cx = content_x() - 8, cw = content_w() + 16;
    const std::wstring code = v.code.empty() ? L"" : plat::from_utf8(v.code);
    const bool bad = v.stage == 7 || room_no_server(v) || room_too_many(v), picks = room_picks(v);
    if (v.solo) { // a custom level asked for (the Maps page's Play): picked once the maps are known
        for (const auto& c : room_battles().custom)
            if (!s_solo_want.empty() && c.id == s_solo_want) { s_pick.map = c.map; s_map_picked = true; s_solo_want.clear(); }
    }
    // what the room is; online, what everyone in here runs too: a friend who can't come in compares it with theirs
    look::use_ground();
    const bool phone = frame::phone();
    const float ty = phone ? 2.0f : 42.0f, actions = 120 + (picks ? 180 : 0);   // the title's height, and the buttons beside it
    const std::wstring kind = phone ? L"" : v.solo ? T(L"On this PC, no internet needed") : (v.quick ? T(L"Quick Match") : v.host ? T(L"Your room") : T(L"Waiting room")) + (L"  \u00B7  " + about_line(my_about()));
    text(kind, {cx, 22, W - winsize::kTitleButtons - cx, 20}, F_LABEL, col::on_surface_variant);
    const std::wstring title = v.solo ? T(L"Offline Battle") : room_goes_back(v) ? T(L"Back to the match") : v.quick ? T(L"Quick Match") : !code.empty() ? T(L"Room ") + code : room_no_server(v) ? T(L"Room without a code") : T(L"No code yet");
    text(title, {cx, ty, cw - actions, 44}, F_HEADLINE, col::on_surface);
    text_fit(room_status(v), {cx, ty + 40, cw - actions - 4, 24}, phone ? F_BODY_SMALL : F_BODY, bad ? col::error : col::on_surface_variant);
    look::use_board();
    if (!v.solo && !v.quick && !code.empty() && button_tonal(ID_ONL_COPY, {cx + text_width(title, F_HEADLINE) + 16, ty + 5, 122, 36}, T(L"Copy code"), ic::copy) &&
        plat::copy_text(v.code)) snack(T(L"Code copied. Send it to your friends."));
    room_actions(cx + cw, phone ? 8.0f : 44.0f, v);
    if (room_goes_back(v)) return;

    const Rc strip = {cx, phone ? 119.0f : 164.0f, cw, phone ? 84.0f : 108.0f};
    seats_board(strip, v);
    const float gap = phone ? 10 : 12, side = phone ? 0 : std::max(284.0f, cw * 0.39f), top = strip.b() + gap, h = std::min(H - frame::foot_h() - 16 - top, 660.0f);
    const Rc left = {cx, top, side ? cw - side - gap : cw, h}, right = {left.r() + gap, top, side, h};
    look::board(left);
    const Rc in = {left.x + 16, left.y + 12, left.w - 32, left.h - 12 - 18};
    if (phone) {
        const std::vector<RoomTab> tabs = v.solo ? std::vector<RoomTab>{ROOM_BATTLE, ROOM_PLAYERS} : std::vector<RoomTab>{ROOM_BATTLE, ROOM_RULES, ROOM_CHAT};
        if (std::find(tabs.begin(), tabs.end(), s_room_tab) == tabs.end()) s_room_tab = ROOM_BATTLE;
        if (advice_shown(v) && s_advice_told != v.advice[0]) {
            s_advice_told = v.advice[0];
            s_chat_unread = true;
        }
        const Rc row = {in.x, in.y, 150 * (float)tabs.size(), 38};
        room_tabs(row, tabs);
        counts_row({row.r() + 18, in.y, in.r() - row.r() - 18, row.h}, v, places(v));
        const Rc body = {in.x, in.y + 46, in.w, in.h - 46};
        room_battle_page(body, v);
        if (s_room_tab == ROOM_CHAT) { room_chat_page(body, v); s_chat_unread = false; }
        if (s_room_tab == ROOM_PLAYERS) {
            const float half = (body.w - 28) / 2;
            players_part({body.x, body.y, half, body.h}, v);
            crates_part({body.x + half + 28, body.y, half, body.h});
        }
        return;
    }
    if (v.solo) section_head({in.x, in.y, in.w, 24}, ic::battle, T(L"Battle"));
    else room_tabs({in.x, in.y, in.w, 36}, {ROOM_BATTLE, ROOM_RULES});
    const float down = v.solo ? 32.0f : 46.0f;
    room_battle_page({in.x, in.y + down, in.w, in.h - down}, v);
    look::board(right);
    const Rc rin = {right.x + 14, right.y + 12, right.w - 28, right.h - 12 - 18};
    if (v.solo) {
        const float y = players_part(rin, v) + 34;
        crates_part({rin.x, y, rin.w, rin.b() - y});
        return;
    }
    const float head = advice_shown(v) && rin.h <= 340 ? 0.0f : 32.0f; // in a low window the advice takes the title's place
    if (head > 0) section_head({rin.x, rin.y, rin.w, 24}, ic::chat, T(L"Chat"));
    room_chat_page({rin.x, rin.y + head, rin.w, rin.h - head}, v);
}

void app_char(wchar_t c) {   // for the text field typed in (ui.h), which knows what it takes
    ui::pad_in_use(false);
    ui::type_char(c);
    plat::redraw();
}

// the online page: three ways in, each on a board of its own, and the rooms
static void board_card(Rc r, wchar_t glyph, const wchar_t* title, const wchar_t* sub) {
    look::board(r);
    section_head({r.x + 14, r.y + 12, r.w - 28, 24}, glyph, title);
    ui::text(sub, {r.x + 14, r.y + 42, r.w - 28, 40}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
}
static float s_rooms_scroll;
// Who has the bases of an open room's map, a figure each: the players, the seats still free for
// one, and the computer teams together. Then in words. A room
// whose game does not say it: its players alone
static const float kRoomSeatsW = 312;
static void room_seats_row(Rc r, const OnlineRoom& room, u32 ink) {
    using namespace ui;
    const bool known = room.seats.bases != 0;
    const int bases = known ? std::min<int>(room.seats.bases, tbmap::MOST_TEAMS) : room.players;
    const int computers = std::clamp<int>(room.seats.computers, 0, std::max(0, bases - room.players));
    const int seats = std::max(room.players, std::min<int>(bases - computers, room.seats.players));
    float x = r.x;
    for (int i = 0; i < seats; i++, x += 20) look::buddy(i < room.players ? i : -1, {x, r.y + 8, 18, r.h - 16}, col::on_surface_variant);
    if (computers) {
        icon(ic::robot, {x + 4, r.y, 20, r.h}, ink);
        text(L"\u00D7" + std::to_wstring(computers), {x + 26, r.y, 34, r.h}, F_LABEL, ink);
    }
    const Rc words = {r.x + 184, r.y, r.w - 184, r.h};
    const std::wstring players = room.players == 1 ? std::wstring(T(L"1 player")) : TF(L"{0} players", {std::to_wstring(room.players)});
    if (!known) { text(players, words, F_BODY_SMALL, col::on_surface_variant); return; }
    const std::wstring who = computers ? players + L" + " + std::to_wstring(computers) + L" CPU" : players;
    text(who, {words.x, r.y + r.h / 2 - 18, words.w, 18}, F_LABEL_SMALL, ink);
    const int left = bases - room.players;
    text(left > 0 ? TF(L"{0} bases", {std::to_wstring(bases)}) : TF(L"{0} bases, all taken", {std::to_wstring(bases)}), {words.x, r.y + r.h / 2, words.w, 18}, F_LABEL_SMALL, left > 0 ? col::on_surface_variant : col::error);
}
// Under the name of who opened a room: what they play on, their flag, if they show it, and how far they are, which says how well it may be played
static void room_from(Rc r, const OnlineRoom& room) {
    if (const float w = device_mark({r.x, r.y, 16, r.h}, room.device, col::on_surface_variant)) r = {r.x + w + 7, r.y, r.w - w - 7, r.h};
    if (!room.country.empty()) {
        look::flag(room.country, {r.x, r.y + 2, 21, 14});
        r = {r.x + 27, r.y, r.w - 27, r.h};
    }
    if (room.how_far == tbm::FAR_NEAR) ui::text(T(L"Near you"), r, F_LABEL_SMALL, col::success);
    else if (room.how_far == tbm::FAR_MIDDLE) ui::text(T(L"Not far from you"), r, F_LABEL_SMALL, col::on_surface_variant);
    else if (room.how_far == tbm::FAR_AWAY) ui::text(T(L"Far away: it may lag"), r, F_LABEL_SMALL, col::error);
}
static void rooms_list(const OnlineList& L, Rc view, bool ready) {
    using namespace ui;
    const tbm::About mine = my_about();
    const float gap = 6;
    std::vector<std::wstring> why;
    std::vector<float> h;
    float total = -gap;
    for (const OnlineRoom& r : L.rooms) {
        why.push_back(r.can_join ? L"" : said(tbm::about_mismatch(mine, r.about, r.same)));
        h.push_back(r.can_join ? 46 : 38 + text_height(why.back(), F_BODY_SMALL, view.w - 52) + 8);
        total += h.back() + gap;
    }
    scroll_area(view, total, s_rooms_scroll);
    push_clip(view);
    float y = view.y - s_rooms_scroll;
    for (size_t k = 0; k < L.rooms.size() && k < 12; k++) {
        const OnlineRoom& r = L.rooms[k];
        const Rc row = {view.x, y, view.w, h[k]};
        y += h[k] + gap;
        if (row.b() < view.y || row.y > view.b()) continue;
        fill(row, r.can_join ? col::surface_high : col::surface_low, 10);
        const u32 ink = r.can_join ? col::on_surface : col::on_surface_variant;
        const float line = r.can_join ? 46 : 38;
        text(plat::from_utf8(r.code), {row.x + 14, row.y, 80, line}, F_HEAD, ink);
        const float px = row.r() - 100 - kRoomSeatsW;
        const bool from = r.can_join && (r.how_far != tbm::FAR_NOT_KNOWN || !r.country.empty() || r.device != tbm::DEVICE_NOT_KNOWN);
        const Rc host = {row.x + 100, row.y + (from ? 4 : 0), px - row.x - 108, from ? line / 2 - 2 : line};
        if (!r.host.empty()) player_name(r.host, r.reg, host, F_LABEL, ink);
        else text(T(L"No name yet"), host, F_BODY_SMALL, col::on_surface_variant);
        if (from) room_from({host.x, host.b(), host.w, 18}, r);
        room_seats_row({px, row.y, kRoomSeatsW, line}, r, ink);
        if (r.can_join) {
            if (button_tonal(ID_ONL_ROOM + (int)k, {row.r() - 88, row.y + 6, 78, 36}, T(L"Join"), 0, ready)) online_go({"--code", r.code});
        } else {
            // the host has a newer version, and there is one to install: from here
            if (s_update == UPD_AVAILABLE && tbm::about_newer(r.about, mine)) {
                if (button_tonal(ID_ONL_ROOM + (int)k, {row.r() - 106, row.y + 3, 96, 32}, T(L"Update"), 0, ready)) install_update();
            } else text(T(L"Can't join"), {row.r() - 94, row.y, 80, line}, F_LABEL, col::error, A_RIGHT);
            icon(ic::info, {row.x + 14, row.y + 35, 18, 20}, col::error);
            text(why[k], {row.x + 38, row.y + 35, view.w - 52, h[k] - 40}, F_BODY_SMALL, col::error, A_LEFT, true);
        }
    }
    pop_clip();
}
static void online_ways(float cx, float cw, float y, bool on) {
    using namespace ui;
    const float gap = 12, w = (cw - 2 * gap) / 3, h = 150;
    const Rc a = {cx, y, w, h}, b = {a.r() + gap, y, w, h}, c = {b.r() + gap, y, w, h};
    board_card(a, ic::bolt, T(L"Quick Match"), T(L"Straight into a battle with whoever is waiting."));
    if (button_hero(ID_ONL_QUICK, {a.x + 14, a.b() - 62, a.w - 28, 46}, T(L"Play now"), ic::play, on)) online_go({"--quick"});
    board_card(b, ic::group_add, T(L"Create a room"), T(L"Public: in the list below. Private: only with your code."));
    const float half = (b.w - 28 - 8) / 2;
    if (button_tonal(ID_ONL_PUBLIC, {b.x + 14, b.b() - 60, half, 42}, T(L"Public"), ic::globe, on)) online_go({"--listed"});
    if (button_tonal(ID_ONL_PRIVATE, {b.x + 14 + half + 8, b.b() - 60, half, 42}, T(L"Private"), ic::lock, on)) online_go({"--room"});
    board_card(c, ic::key, T(L"Join with a code"), T(L"Type the five letters your friend sent you."));
    const float jw = 64, bw = (c.w - 28 - jw - 8 - 4 * 3) / 5;
    Field code;   // typed without being chosen; Enter joins
    code.most = code.cells = 5;
    code.alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; // tbm::CODE_ALPHABET
    code.upper = code.always = true;
    code.enabled = !s_game;
    const bool enter = text_field(ID_ONL_CODE, {c.x + 14, c.b() - 60, 5 * bw + 4 * 3, 38}, s_code, code) & ENTERED;
    if ((button_filled(ID_ONL_JOIN, {c.r() - 14 - jw, c.b() - 60, jw, 42}, T(L"Join"), 0, on && s_code.size() == 5) || (enter && on)) && s_code.size() == 5) online_go({"--code", s_code});
}

static void page_online() {
    using namespace ui;
    if (s_room && !s_rv.solo) { // the waiting room of the game started from here: the chat takes the keys
        page_room();
        return;
    }
    online_tick();
    const float cx = content_x(), cw = content_w();
    const bool server = !g_settings.match_server.empty();
    const bool ready = !s_game;
    const AccountKind who = account_kind();
    if (who != ACC_GUEST && who != ACC_PLAYER) { account_ask(account_app()); return; }
    if (who == ACC_PLAYER) community::pass(); // here by the time a room opens
    const std::wstring cannot = graphics_notice_line();
    page_header(T(L"Online"), cannot.empty() ? T(L"Up to four players over the internet, up to six on custom maps with enough bases.") : cannot.c_str());
    phone_logo();

    online_ways(cx - 8, cw + 16, frame::top(), ready && server);
    // the server's listed rooms
    const float under = frame::top() + 162;
    Rc lc = {cx - 8, under, cw + 16, H - frame::foot_h() - under - 16};
    look::board(lc);
    section_head({lc.x + 16, lc.y + 12, 160, 24}, ic::globe, T(L"Open rooms"));
    const Rc show = {lc.x + 184, lc.y + 9, lc.w - 184 - 16, 30};
    text(T(L"When I host, show my country's flag to everyone"), {show.x, show.y, show.w - 64, show.h}, F_BODY_SMALL, col::on_surface_variant, A_RIGHT);
    if (toggle(ID_ONL_COUNTRY, show, g_settings.show_country, !s_game)) save();   // a game that runs has read it already
    const OnlineList L = online_list();
    std::wstring status;
    int ids_state;
    {
        std::lock_guard<std::mutex> g(s_ids_mutex);
        ids_state = s_ids.state;
    }
    if (!server) status = T(L"No matchmaking server: set match_server in teambuddies.ini.");
    else if (s_game) status = T(L"The game is running.");
    else if (!exists(s_dir + game_name())) status = game_missing();
    else if (ids_state == 3) status = T(L"The game couldn't be asked which rooms fit it.");
    else if (L.state == ONL_OFF || L.state == ONL_ASKING) status = T(L"Asking the server...");
    else if (L.state == ONL_NO_SERVER) status = T(L"The matchmaking server wasn't found. Are you online?");
    else if (L.state == ONL_NO_ANSWER) status = T(L"The matchmaking server isn't answering. Try again in a while.");
    else if (L.rooms.empty()) status = T(L"No open rooms right now. Make one, and others can find it here.");
    else if (!L.total) status = L.others == 1 ? T(L"The only open room doesn't match your game:")
                                              : TF(L"None of the {0} open rooms matches your game:", {std::to_wstring(L.others)});
    else status = TF(L"Open rooms you can join: {0}", {std::to_wstring(L.total)}) +
                  (L.others ? L". " + TF(L"You can't: {0}", {std::to_wstring(L.others)}) : L"");
    text(status, {lc.x + 20, lc.y + 38, lc.w - 40, 20}, F_BODY_SMALL, col::on_surface_variant);
    float top = lc.y + 66;
    // the rooms it can't join are in the list, each with its reason; an older server only counts their players
    const std::wstring note = server && !s_game && !L.others ? others_note(L) : L"";
    if (!note.empty()) {
        others_banner(note, {lc.x + 20, top, lc.w - 40, 48});
        top += 60;
    }
    if (L.state == ONL_OK) rooms_list(L, {lc.x + 16, top, lc.w - 32, lc.b() - 12 - top}, ready);
}

// ---------------------------------------------------------------- the Maps page
// Custom levels (.tbmap, shared/tbmap.h): the packages in the maps folder next to the game, which the game shows in
// BATTLE SELECT after its own maps. Add from file copies one in (a package with the same id is replaced: an update),
// Remove deletes it after a second click. The list is read when the page opens and after each change.
struct MapRow {
    std::wstring file;        // its name in the maps folder
    bool ok = false;
    std::wstring err;         // why the game leaves it out
    std::wstring name, author, version, id, base, modes;
    int base_map = -1;        // the game's map it plays as
    std::wstring made_from;   // the game's level it was made from (the base map's when it doesn't say)
    long long bytes = 0, level = 0;
    int pictures = 0;
    bool host = false;        // a copy from a host: <id>-<16 lower-case hex digits>.tbmap, the digits its bytes' hash
    std::filesystem::file_time_type time{};
    long long changed = 0;    // when its file was last saved or downloaded: seconds since 1970
    map_dates::Dates dates;   // when it was made or first downloaded, and last played
};
static std::vector<MapRow> s_maps;   // in the order the player chose (maps_order)
static int s_maps_confirm = -1;   // the row whose Remove waits for its second click
static float s_maps_scroll = 0;
static int s_maps_show;           // the Maps page's list: 0 made here, or added from a file; 1 downloaded

static std::wstring maps_dir() { return s_dir + L"maps" + plat::kSep; }
static bool remove_file(const std::wstring& path) {
    std::error_code ec;
#ifdef _WIN32
    return std::filesystem::remove(std::filesystem::path(path), ec);
#else
    return std::filesystem::remove(std::filesystem::path(plat::to_utf8(path)), ec);
#endif
}
static std::wstring map_name(int m);

static bool read_all(const std::wstring& path, std::vector<unsigned char>& out, long long most) {
    out.clear();
    FILE* f = plat::open_file(path, "rb");
    if (!f) return false;
    unsigned char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0 && (long long)out.size() <= most) out.insert(out.end(), buf, buf + n);
    fclose(f);
    return (long long)out.size() <= most;
}

// what one of the game's BATTLE SELECT maps is played as (each has records of one battle type)
static const wchar_t* base_type(int map) {
    if (map == 34 || (map >= 42 && map <= 44)) return T(L"Bomb Ball");
    if ((map >= 35 && map <= 37) || map == 45) return T(L"Domination");
    if (map >= 38 && map <= 41) return T(L"Capture");
    return T(L"Death Match");
}

static MapRow map_row(const std::wstring& path, const std::wstring& file) {
    MapRow r;
    r.file = file;
    std::vector<unsigned char> bytes;
    tbmap::Map m;
    std::string err;
    if (!read_all(path, bytes, tbmap::MAX_PACKAGE_BYTES)) err = "can't be read, or it is over " + std::to_string(tbmap::MAX_PACKAGE_BYTES >> 20) + " MB";
    else tbmap::parse(bytes, plat::to_utf8(file), m, err);
    r.bytes = (long long)bytes.size();
    r.changed = plat::file_info(path).mtime;
    const size_t fn = file.size();   // the game's rule (game/data/maps_folder.h)
    if (fn >= 23 && !file.compare(fn - 6, 6, L".tbmap") && file[fn - 23] == L'-' && !bytes.empty()) {
        unsigned long long h = 0;
        bool hex = true;
        for (size_t i = fn - 22; i < fn - 6; i++) {
            const wchar_t c = file[i];
            hex = hex && ((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f'));
            h = h << 4 | (unsigned long long)(c <= L'9' ? c - L'0' : c - L'a' + 10);
        }
        r.host = hex && tbmap::fnv(bytes.data(), bytes.size()) == h;
    }
    if (r.host) {
        std::error_code ec;
#ifdef _WIN32
        r.time = std::filesystem::last_write_time(std::filesystem::path(path), ec);
#else
        r.time = std::filesystem::last_write_time(std::filesystem::path(plat::to_utf8(path)), ec);
#endif
        if (ec) r.time = std::filesystem::file_time_type::min();
    }
    r.ok = err.empty();
    r.err = said(err);
    r.name = plat::from_utf8(m.name.empty() ? plat::to_utf8(file) : m.name);
    r.author = plat::from_utf8(m.author);
    r.version = plat::from_utf8(m.version);
    r.id = plat::from_utf8(m.id);
    r.level = (long long)m.level.size();
    r.pictures = (int)m.textures.size();
    r.base_map = m.base;
    if (m.base >= 0) r.base = map_name(m.base);
    r.made_from = m.made_from >= 0 ? map_name(m.made_from) : r.base;
    for (const tbmap::BattleType& type : tbmap::BATTLE_TYPES)
        if (m.modes & type.mode) r.modes += (r.modes.empty() ? L"" : L", ") + said(type.title);
    if (r.ok && r.modes.empty()) r.modes = base_type(m.base); // none asked for: the base map's
    r.dates.made = r.changed;
    return r;
}

// The player's maps in the order chosen: the latest first, or by name, capitals or not
static std::wstring lower(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), ::towlower);
    return s;
}
static void maps_order() {
    std::stable_sort(s_maps.begin(), s_maps.end(), [](const MapRow& a, const MapRow& b) { return lower(a.name) < lower(b.name); });
    const auto latest_first = [](auto date) { std::stable_sort(s_maps.begin(), s_maps.end(), [&](const MapRow& a, const MapRow& b) { return date(a) > date(b); }); };
    if (g_settings.maps_order != MAPS_BY_NAME) latest_first([](const MapRow& m) { return m.dates.made; }); // those never played too, after the others
    if (g_settings.maps_order == MAPS_BY_CHANGE) latest_first([](const MapRow& m) { return m.changed; });
    if (g_settings.maps_order == MAPS_BY_PLAY) latest_first([](const MapRow& m) { return m.dates.played; });
    s_maps_confirm = -1;   // it is a place in the list
}
static size_t maps_place(const std::string& id) {
    const std::wstring wide = plat::from_utf8(id);
    size_t i = 0;
    while (i < s_maps.size() && !(s_maps[i].ok && s_maps[i].id == wide)) i++;
    return i;
}
static std::vector<std::wstring> maps_orders() { return {T(L"Creation"), T(L"Last update"), T(L"Last played"), T(L"Name (A-Z)")}; } // as MapsOrder
static float maps_order_width() {
    float w = 0;
    for (const std::wstring& s : maps_orders()) w = std::max(w, ui::text_width(s, F_LABEL));
    return w + 76;
}
// The date that puts a map where it is: when it was made, unless the order is by another
static std::wstring map_when(const MapRow& m, bool downloaded) {
    if (g_settings.maps_order == MAPS_BY_PLAY) return m.dates.played ? TF(L"Played {0}", {ago(m.dates.played)}) : T(L"Never played");
    if (g_settings.maps_order == MAPS_BY_CHANGE) return TF(L"Updated {0}", {ago(m.changed)});
    return downloaded ? TF(L"Downloaded {0}", {ago(m.dates.made)}) : TF(L"Created {0}", {ago(m.dates.made)});
}
static bool maps_order_menu(int id, Rc r) {
    if (!ui::choice(id, r, ic::timer, T(L"Order by"), maps_orders(), g_settings.maps_order)) return false;
    save();
    maps_order();
    ui::request_frame();
    return true;
}

static void maps_scan() {
    s_maps.clear();
    s_maps_confirm = -1;
    for (const std::wstring& f : plat::list_files(maps_dir(), L".tbmap")) s_maps.push_back(map_row(maps_dir() + f, f));
    // of two packages with one id the game keeps the first (game/data/maps_folder.h): this machine's own in the
    // order of their names' UTF-8 bytes (the game's list_files, the same on every system), then the copies from a
    // host, the newest first. The other shows as left out
    std::stable_sort(s_maps.begin(), s_maps.end(), [](const MapRow& a, const MapRow& b) { return plat::to_utf8(a.file) < plat::to_utf8(b.file); });
    std::stable_sort(s_maps.begin(), s_maps.end(), [](const MapRow& a, const MapRow& b) {
        if (a.host != b.host) return b.host;
        return a.host && a.time > b.time;
    });
    for (size_t i = 0; i < s_maps.size(); i++)
        for (size_t j = 0; j < i && s_maps[i].ok; j++)
            if (s_maps[j].ok && s_maps[j].id == s_maps[i].id) {
                s_maps[i].ok = false;
                s_maps[i].err = TF(L"the same id as {0}: the game uses that one", {s_maps[j].file});
            }
    for (MapRow& m : s_maps) if (m.ok) m.dates = map_dates::of(plat::to_utf8(m.id), m.changed);
    static std::wstring s_seen;   // a level new, gone or changed: the pictures are made again (once per change)
    std::wstring seen;
    for (const MapRow& m : s_maps) seen += m.file + L"/" + m.id + L"/" + m.version + L"/" + std::to_wstring(m.bytes) + L"/" + std::to_wstring(m.level) + L";";
    if (seen != s_seen) {
        if (!s_seen.empty() || !seen.empty()) s_pics_stale = true;
        s_seen = seen;
    }
    maps_order();
}

// A battle on one of the player's maps has begun, alone or online: it was played now. The game knows a level that the host has just sent by
// its number a little later, and until then by its name
static void battle_map_follow(const RoomView& v) {
    static bool s_told;
    if (!v.playing) s_told = false;
    if (!v.playing || s_told) return;
    const int map = room_picks(v) ? s_pick.map : v.pick[2];
    for (const auto& c : room_battles().custom)
        if (c.map == map || (map < 0 && !v.level.empty() && c.name == v.level)) {
            map_dates::played_now(c.id);
            s_told = true;
            if (s_page == 4) maps_scan();
            return;
        }
    s_told = map >= 0 && map < 48;   // one of the game's
}

// the launcher in the settings' language from now on, with what it had already put in words made again
static void use_language() {
    words_language(g_settings.language);
    refresh_all();
    maps_scan();
    ui::request_frame();
}

// Add from file: the package checked, then copied into the maps folder (under its own id when it has one, so the
// same level added again, or a newer version of it, replaces the one there)
static bool weapons_file(const std::wstring& path);
static void weapons_add(const std::wstring& path);
void app_map_chosen(const std::wstring& path) {
    size_t slash = path.find_last_of(L"/\\");
    const std::wstring file = slash == std::wstring::npos ? path : path.substr(slash + 1);
    if (weapons_file(path)) { weapons_add(path); return; }   // the Weapons page's Add a file
    MapRow r = map_row(path, file);
    if (!r.ok) { snack(T(L"That's not a map the game can read: ") + r.err); return; }
    std::vector<unsigned char> bytes;
    read_all(path, bytes, tbmap::MAX_PACKAGE_BYTES);
    plat::make_dirs(maps_dir());
    for (const MapRow& o : s_maps) // the same id under another file name: that one goes
        if (o.ok && o.id == r.id && o.file != r.id + L".tbmap") remove_file(maps_dir() + o.file);
    const std::wstring dst = maps_dir() + r.id + L".tbmap";
    FILE* f = plat::open_file(dst, "wb");
    const bool ok = f && fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f) fclose(f);
    maps_scan();
    snack(ok ? TF(L"Added {0}: it's in BATTLE SELECT after the game's maps", {r.name}) : T(L"Couldn't write to the maps folder"));
    ui::request_frame();
}

static std::filesystem::path fs_path(const std::wstring& p) {
#ifdef _WIN32
    return std::filesystem::path(p);
#else
    return std::filesystem::path(plat::to_utf8(p));
#endif
}
static std::wstring wide_path(const std::filesystem::path& p) {
#ifdef _WIN32
    return p.wstring();
#else
    return plat::from_utf8(p.string());
#endif
}

static community::Files community_files() {
    const std::filesystem::path earlier = earlier_install_folder(fs_path(s_dir));
    return {s_dir, maps_dir(), earlier.empty() ? std::wstring() : wide_path(earlier / "maps") + plat::kSep, s_disc.state == 1 ? s_disc.track : std::wstring(), plat::to_utf8(s_version)};
}

// a file dragged onto the window: a custom level, one to be checked, or the disc
void app_file_dropped(const std::wstring& path) {
    std::wstring low = path;
    std::transform(low.begin(), low.end(), low.begin(), ::towlower);
    if (low.size() > 9 && low.compare(low.size() - 9, 9, L".tbreview") == 0) { // from the maps server's panel, to be checked
        if (!s_room) s_page = 6;
        maps_scan();
        community::files(community_files());
        community::review_open(path);
        return;
    }
    if (weapons_file(path)) {
        if (!s_room) s_page = 8;
        weapons_add(path);
        return;
    }
    if (low.size() <= 6 || low.compare(low.size() - 6, 6, L".tbmap") != 0) { app_disc_chosen(path); return; }
    if (!s_room) s_page = 4;
    maps_scan(); // the list app_map_chosen looks for the same id in
    app_map_chosen(path);
}

// ---------------------------------------------------------------- the level editor
// The level editor (upd::kEditorRepo) runs in the browser from a small Python server. Its release for this system
// (editor_download, update.cpp) holds the editor and a Python of its own with numpy and Pillow, so nothing is to be
// installed: the launcher unpacks it into leveleditor/ (editor/, python/), has the game give the files that the editor
// reads (--editor-data, game/app/launcher_files.h) into leveleditor/data/, the disc's or without one its own (ed_choose_data), runs the editor's prepare.py
// (once it unpacks the levels and draws their terrain; then it only looks), and starts editor_server.py on a local
// port with TB_EDITOR_DATA (that folder) and TB_PORT_MAPS (the maps folder: Export .tbmap lands there), then opens
// the browser. The Maps page's Edit puts a custom level back into the editor (tb_tbmap.py --import) and opens it.
enum EdState { ED_IDLE, ED_INSTALLING, ED_PREPARING, ED_STARTING, ED_RUNNING, ED_FAILED };
static int s_ed = ED_IDLE;
static bool level_editor_open() { return s_ed == ED_RUNNING && s_page == 4; } // its page has been opened, and the player has not gone on to another here
static std::atomic<int> s_ed_work{0};       // the worker: 1 running, 2 done, 3 failed
static std::mutex s_ed_mutex;                // s_ed_step, s_ed_err while the worker runs
static std::wstring s_ed_step, s_ed_err;
static bool s_ed_need_install;               // for the worker: download and unpack first
static UpdateProgress s_ed_progress;
static float s_ed_share = -1;                // prepare.py's share done, -1 none
static bool s_ed_ready;                      // prepare.py done in this run of the launcher: opening a map needs only the map
static long long s_ed_server, s_ed_job;      // editor_server.py; prepare.py or an import
static int s_ed_port, s_ed_tries;
static std::string s_ed_token;               // editor_server.py's token for this start (TB_EDITOR_TOKEN): no other page
                                             // or program on this machine talks to it without it; never in an address
// the page's keys (TB_EDITOR_KEYS_FILE): one line added each time the page is opened; the server reads the file at
// each ?key=, takes a key once and swaps it for the token's cookie. The server and its token stay as they are
static std::wstring ed_keys_file();
static unsigned long long s_ed_since;
static std::string s_ed_open;                // the page to open once the server is up: its address after the server's, "" the map's
static std::vector<std::string> s_ed_map;    // tb_tbmap.py's arguments for the map to open: --import <file> or --new ...
static bool s_ed_importing;                  // s_ed_job is that (else prepare.py)
static std::string s_ed_entry;               // the open map's base map entry (0512-0557): the only level it changes
static std::wstring s_ed_map_name;           // the open map's name
static std::atomic<int> s_ed_latest_state{0}; // the newest release for this launcher: 0 not asked, 1 asking, 2 known
static std::wstring s_ed_latest;
static const int kEdPort = 8790;             // the first port tried
// The oldest editor this launcher runs: older ones had no token (v0.1.2, anyone could post to it), let a request
// name a level outside the data folder (v0.1.3) or another level than the open map (v0.1.4, which also has no keys
// file), or opened a black page on Windows (v0.1.5), needed the disc (v0.4.3), or cannot generate a map
// at random and had no page of its own for the weapon workshop (v0.5.0). An older one installed is replaced before a map opens.
static const wchar_t* const kEditorMin = L"v0.6.0";

static std::wstring ed_root() { return s_dir + L"leveleditor" + plat::kSep; }
static std::wstring ed_keys_file() { return ed_root() + L"keys.txt"; }
static std::wstring ed_work() { return ed_root() + L"work"; }   // the open custom map's edit: made again at each open
// The game's maps, models and tables, which the game itself gives the editor: the disc's, as they are, or without one those that battles
// are played with, which the editor draws in HD only. Whoever once had them from the disc keeps them
static std::wstring ed_data_of_disc() { return ed_root() + L"data" + plat::kSep + kDiscCode; }
static bool ed_has_disc_files() { return plat::file_info(ed_data_of_disc() + plat::kSep + L"estratto" + plat::kSep + L"BUDDIES.DAT.orig").exists; }
// Ours are there even beside a disc's: a random map is made from them, for the same seed to give the same map on every PC
static std::wstring ed_data_of_game() { return ed_root() + L"data" + plat::kSep + L"game"; }
static std::wstring s_ed_data;               // the one in use, since the last time that the editor was made ready
static const std::wstring& ed_data() { return s_ed_data; }
static void ed_choose_data() {
    const std::wstring data = ed_has_disc_files() || s_disc.state == 1 ? ed_data_of_disc() : ed_data_of_game();
    if (data != s_ed_data) s_ed_ready = false;
    s_ed_data = data;
}
static std::wstring ed_tool(const wchar_t* name) {
    return ed_root() + L"editor" + plat::kSep + L"tools" + plat::kSep + name;
}
static std::wstring ed_python() {
#ifdef _WIN32
    return ed_root() + L"python\\python.exe";
#else
    return ed_root() + L"python/bin/python3";
#endif
}
static std::string read_text(const std::wstring& path, size_t most) {
    std::string s;
    if (FILE* f = plat::open_file(path, "rb")) {
        char b[4096];
        size_t n;
        while (s.size() < most && (n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
        fclose(f);
    }
    return s;
}
// the installed editor's version ("" none)
static std::wstring ed_version() {
    std::string v = read_text(ed_root() + L"editor" + plat::kSep + L"VERSION", 64);
    while (!v.empty() && (v.back() == '\n' || v.back() == '\r' || v.back() == ' ')) v.pop_back();
    return plat::file_info(ed_python()).exists ? plat::from_utf8(v) : L"";
}
static void ed_set_step(const std::wstring& s) { std::lock_guard<std::mutex> l(s_ed_mutex); s_ed_step = s; }

// a name in the editor's zip: under editor/ or python/, no way out of the folder
static bool ed_safe_name(const std::string& n) {
    if (n.empty() || n[0] == '/' || n.find('\\') != std::string::npos || n.find(':') != std::string::npos) return false;
    if (n.compare(0, 7, "editor/") != 0 && n.compare(0, 7, "python/") != 0) return false;
    size_t a = 0;
    while (a <= n.size()) {
        size_t b = n.find('/', a);
        if (b == std::string::npos) b = n.size();
        const std::string part = n.substr(a, b - a);
        if (part.empty() || part == "." || part == "..") return false;
        a = b + 1;
    }
    return true;
}

// the downloaded zip into root: unpacked beside (root/new/), then editor/ and python/ swapped in; data/ is kept
static bool ed_unpack(const std::wstring& zip, const std::wstring& root, std::wstring& err) {
    std::vector<unsigned char> bytes;
    FILE* f = plat::open_file(zip, "rb");
    if (!f) { err = T(L"can't read the download"); return false; }
    unsigned char buf[1 << 16];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) bytes.insert(bytes.end(), buf, buf + n);
    fclose(f);
    namespace fs = std::filesystem;
    std::error_code ec;
    const std::wstring stage = root + L"new" + plat::kSep;
    fs::remove_all(fs_path(stage), ec);
    plat::make_dirs(stage);
    std::vector<std::pair<std::wstring, std::string>> links; // made after every file is there
    std::string e;
    long long done = 0;
    const bool ok = tbmap::unzip_each(bytes, 65535, 512u << 20, [&](const std::string& name, uint32_t mode, std::vector<uint8_t>& data) {
        if (!ed_safe_name(name)) { e = "an unexpected file: " + name; return false; }
        std::wstring path = stage + plat::from_utf8(name);
        for (wchar_t& c : path) if (c == L'/') c = plat::kSep;
        plat::make_dirs(path.substr(0, path.find_last_of(plat::kSep) + 1));
        if ((mode & 0170000) == 0120000) { links.emplace_back(path, std::string(data.begin(), data.end())); return true; }
        FILE* o = plat::open_file(path, "wb");
        const bool w = o && fwrite(data.data(), 1, data.size(), o) == data.size();
        if (o && fclose(o) != 0) { e = "couldn't write " + name; return false; }
        if (!w) { e = "couldn't write " + name; return false; }
#ifndef _WIN32
        if (mode & 0111) chmod(plat::to_utf8(path).c_str(), 0755);
#endif
        s_ed_progress.done = done += (long long)data.size();
        return true;
    }, e);
    if (!ok) { err = plat::from_utf8(e); fs::remove_all(fs_path(stage), ec); return false; }
    for (const auto& l : links) { // a link stays inside python/ (the shared libraries' short names)
#ifdef _WIN32
        err = T(L"the package holds links");
        return false;
#else
        const std::string& t = l.second;
        const fs::path at = fs::path(plat::to_utf8(l.first)), to = (at.parent_path() / t).lexically_normal();
        const std::string base = fs::path(plat::to_utf8(stage)).lexically_normal().string();
        if (t.empty() || t[0] == '/' || to.string().compare(0, base.size(), base) != 0) { err = T(L"the package holds a link out of it"); return false; }
        if (symlink(t.c_str(), at.c_str()) != 0) { err = T(L"couldn't make a link in the editor's folder"); return false; }
#endif
    }
    // the ones in use are moved aside before any is removed: Windows moves no folder a program runs from (an AI app runs the
    // editor's python for its map tools), and then the editor that is here stays whole
    const wchar_t* const parts[] = {L"python", L"editor"};
    const auto old = [&](const wchar_t* part) { return fs_path(root + L"old-" + part); };
    int moved = 0;
    for (const wchar_t* part : parts) {
        fs::remove_all(old(part), ec);
        ec.clear();
        if (fs::exists(fs_path(root + part), ec)) fs::rename(fs_path(root + part), old(part), ec);
        if (ec) break;
        moved++;
    }
    for (int i = 0; !ec && i < 2; i++) fs::rename(fs_path(stage + parts[i]), fs_path(root + parts[i]), ec);
    if (ec) {
        std::error_code back;
        for (int i = 0; i < moved; i++) {
            if (!fs::exists(old(parts[i]), back)) continue;
            fs::remove_all(fs_path(root + parts[i]), back);
            fs::rename(old(parts[i]), fs_path(root + parts[i]), back);
        }
        fs::remove_all(fs_path(stage), back);
        err = T(L"the level editor is in use: close it, and quit your AI app if it makes maps, then try again");
        return false;
    }
    for (const wchar_t* part : parts) fs::remove_all(old(part), ec);
    fs::remove_all(fs_path(stage), ec);
    return true;
}

// The game writes into data the files that what asks for (--editor-data, --editor-data-ours)
static bool ed_ask_game(const char* what, const std::wstring& data, const std::wstring& step, std::wstring& err) {
    const std::wstring game = s_dir + game_name();
    if (!exists(game)) { err = game_missing(); return false; } // what Play says: only this step needs the game
    ed_set_step(step);
    s_ed_progress.phase = UPH_REPLACE;
    plat::make_dirs(data + plat::kSep);
    const int rc = plat::run_wait(game, s_dir, {what, plat::to_utf8(data)});
    if (rc != 0) err = TF(L"the game couldn't give the editor its files (exit code {0})", {std::to_wstring(rc)});
    return rc == 0;
}
// The game's files for the editor, when they are not there. Those of the disc never change; ours can with every game
static bool ed_get_files(std::wstring& err) {
    if (ed_data() == ed_data_of_disc() && !ed_has_disc_files() &&
        !ed_ask_game("--editor-data", ed_data(), T(L"Copying the disc's levels for the editor"), err)) return false;
    const std::wstring data = ed_data_of_game(), made_by = data + plat::kSep + L"made_by.txt";
    const std::string its = plat::to_utf8(s_version) + " " + std::to_string(plat::file_info(s_dir + game_name()).mtime) + "\n";
    if (read_text(made_by, 256) == its) return true;
    std::error_code ec;
    std::filesystem::remove_all(fs_path(data), ec);
    if (!ed_ask_game("--editor-data-ours", data, T(L"Getting the game's maps for the editor"), err)) return false;
    FILE* const f = plat::open_file(made_by, "wb");
    const bool written = f && fputs(its.c_str(), f) >= 0;
    if ((f && fclose(f) != 0) || !written) { err = T(L"couldn't write in the editor's folder"); return false; }
    return true;
}

// the worker: the editor downloaded and unpacked (s_ed_need_install), then the game's files for it
static void ed_worker() {
    auto fail = [](const std::wstring& e) { { std::lock_guard<std::mutex> l(s_ed_mutex); s_ed_err = e; } s_ed_work = 3; };
    const std::wstring root = ed_root();
    plat::make_dirs(root);
    if (s_ed_need_install) {
        std::wstring tag, err;
        ed_set_step(T(L"Asking GitHub for the level editor"));
        if (!editor_newest(kEditorMin, tag, err)) return fail(err);
        if (tag.empty()) return fail(T(L"the level editor has no release for this launcher yet"));
        const std::wstring zip = root + L"download.zip";
        ed_set_step(T(L"Downloading the level editor ") + tag);
        if (!editor_download(tag, zip, s_ed_progress, err)) return fail(err);
        ed_set_step(T(L"Unpacking the level editor ") + tag);
        s_ed_progress.phase = UPH_CHECK;
        s_ed_progress.done = 0;
        if (!ed_unpack(zip, root, err)) return fail(err);
        remove_file(zip);
        { std::lock_guard<std::mutex> l(s_ed_mutex); s_ed_latest = tag; }
        s_ed_latest_state = 2;
    }
    std::wstring err;
    if (!ed_get_files(err)) return fail(err);
    s_ed_work = 2;
}

static void ed_fail(const std::wstring& e) {
    s_ed = ED_FAILED;
    s_ed_err = e;
    update_log(L"editor: %ls", e.c_str());
    ui::request_frame();
}
static void ed_timer(bool on) { if (on) plat::set_timer(TIMER_EDITOR, 200); else plat::kill_timer(TIMER_EDITOR); }
// the last line of a log, and the PROGRESS line prepare.py printed last
static std::wstring ed_log_tail(const std::wstring& log, float* share = nullptr) {
    const std::string t = read_text(log, 1 << 20);
    std::string last, prog;
    size_t a = 0;
    while (a < t.size()) {
        size_t b = t.find('\n', a);
        if (b == std::string::npos) b = t.size();
        std::string line = t.substr(a, b - a);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) (line.compare(0, 9, "PROGRESS ") == 0 ? prog : last) = line;
        a = b + 1;
    }
    if (share) {
        int i = 0, m = 0, k = 0;
        *share = -1;
        if (sscanf(prog.c_str(), "PROGRESS %d %d %n", &i, &m, &k) == 2 && m > 0) {
            *share = (float)i / (float)m;
            last = prog.substr(k);
            if (!last.empty()) last[0] = (char)toupper((unsigned char)last[0]);
        }
    }
    return plat::from_utf8(last.substr(0, 200));
}
static bool s_ed_test; // test harness (TB_EDITOR_TEST): the address goes to the update log, not to a browser
static std::string ed_new_token();
// the keys file, opened to add a key. fresh: a new, empty file. POSIX: the old one (or a link in its place) is removed
// and a new one made 0600, so nothing that had the old file open sees a new key; it is set to 0600 again before any
// key goes in and never opened through a link. Windows: the folder's own rights
static FILE* ed_keys_open(bool fresh) {
#ifdef _WIN32
    return plat::open_file(ed_keys_file(), fresh ? "wb" : "ab");
#else
    const std::string path = plat::to_utf8(ed_keys_file());
    if (fresh && unlink(path.c_str()) != 0 && errno != ENOENT) return nullptr;
    const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_CLOEXEC | O_NOFOLLOW | (fresh ? O_EXCL : O_APPEND), 0600);
    if (fd < 0) return nullptr;
    FILE* f = fchmod(fd, 0600) == 0 ? fdopen(fd, fresh ? "wb" : "ab") : nullptr;
    if (!f) close(fd);
    return f;
#endif
}
static void ed_open_browser() {
    // a new key, good once, in the address (not the token): the server swaps it for its cookie, so the address left
    // in the browser's history opens nothing
    const std::string key = ed_new_token();
    FILE* f = ed_keys_open(false);
    const bool ok = f && fputs((key + "\n").c_str(), f) >= 0;
    if (f && fclose(f) != 0) { snack(T(L"Couldn't write the editor's key")); return; }
    if (!ok) { snack(T(L"Couldn't write the editor's key")); return; }
    const std::string q = s_ed_open + (s_ed_open.find('?') == std::string::npos ? "?" : "&") + "key=" + key;
    const std::wstring url = L"http://127.0.0.1:" + std::to_wstring(s_ed_port) + L"/" + plat::from_utf8(q);
    if (s_ed_test) update_log(L"editor: open %ls", url.c_str());
    else plat::open_url(url);
    s_ed_open.clear();
}
// 128 random bits as hex, new at each start of the server
static std::string ed_new_token() {
    std::random_device rd; // the system's random source (/dev/urandom, BCryptGenRandom)
    std::string t;
    for (int i = 0; i < 4; i++) {
        char h[9];
        snprintf(h, sizeof h, "%08x", (unsigned)rd());
        t += h;
    }
    return t;
}
// the server, for the one custom map in the work folder: TB_EDIT_LEVEL is the only level it lets the page change
static bool s_ed_weapons;   // the editor is open on the weapon workshop alone, with no map (the Weapons page)
// what the workshop's "Try it in the game" starts: this game, with these settings (JSON: args, ini, cwd)
static std::string ed_game_run() {
    const auto quoted = [](const std::string& s) {
        std::string o = "\"";
        for (const char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; }
        return o + "\"";
    };
    return "{\"args\":[" + quoted(plat::to_utf8(s_dir + game_name())) + "],\"ini\":" + quoted(s_ini) + ",\"cwd\":" + quoted(plat::to_utf8(s_dir)) + "}";
}
static void ed_start_server() {
    s_ed = ED_STARTING;
    s_ed_since = plat::ticks_ms();
    s_ed_token = ed_new_token();
    // empty: an earlier server's keys open nothing; no keys file, no page
    FILE* kf = ed_keys_open(true);
    if (!kf || fclose(kf) != 0) { ed_fail(T(L"couldn't write the editor's key file")); return; }
    s_ed_server = plat::bg_start(ed_python(), ed_root(), {plat::to_utf8(ed_tool(L"editor_server.py")), std::to_string(s_ed_port)},
                                 {"TB_EDITOR_DATA=" + plat::to_utf8(ed_data()), "TB_GAME_DATA=" + plat::to_utf8(ed_data_of_game()),
                                  "TB_PORT_MAPS=" + plat::to_utf8(maps_dir()), "TB_EDITOR_WORK=" + plat::to_utf8(ed_work()), "TB_EDIT_LEVEL=" + s_ed_entry,
                                  "TB_EDITOR_TOKEN=" + s_ed_token, "TB_EDITOR_KEYS_FILE=" + plat::to_utf8(ed_keys_file()),
                                  "TB_EDITOR_WEAPONS=" + std::string(s_ed_weapons ? "1" : ""), "TB_GAME_RUN=" + ed_game_run()},
                                 ed_root() + L"server.log");
    if (!s_ed_server) ed_fail(T(L"couldn't start the editor's Python"));
}
// the entry the import printed (its line of 4 digits; notes go to the same log), "" none
static std::string ed_import_entry() {
    const std::string t = read_text(ed_root() + L"import.log", 1 << 16);
    for (size_t a = 0; a + 4 <= t.size();) {
        size_t b = t.find('\n', a);
        if (b == std::string::npos) b = t.size();
        std::string line = t.substr(a, b - a);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.size() == 4 && std::all_of(line.begin(), line.end(), [](char c) { return c >= '0' && c <= '9'; })) return line;
        a = b + 1;
    }
    return "";
}
// the map into an empty work folder: a custom map's package (--import), or a copy of one of the game's maps that
// becomes a new custom map in the maps folder (--new). The disc's files the editor reads are never written.
static void ed_start_map() {
    std::error_code ec;
#ifdef _WIN32
    std::filesystem::remove_all(std::filesystem::path(ed_work()), ec);
#else
    std::filesystem::remove_all(std::filesystem::path(plat::to_utf8(ed_work())), ec);
#endif
    plat::make_dirs(ed_work());
    plat::make_dirs(maps_dir());
    remove_file(ed_root() + L"import.log");
    std::vector<std::string> args = {plat::to_utf8(ed_tool(L"tb_tbmap.py"))};
    args.insert(args.end(), s_ed_map.begin(), s_ed_map.end());
    s_ed_job = plat::bg_start(ed_python(), ed_root(), args,
                              {"TB_EDITOR_DATA=" + plat::to_utf8(ed_data()), "TB_EDITOR_WORK=" + plat::to_utf8(ed_work()),
                               "TB_PORT_MAPS=" + plat::to_utf8(maps_dir())},
                              ed_root() + L"import.log");
    s_ed_map.clear();
    s_ed_importing = s_ed_job != 0;
    if (!s_ed_job) ed_fail(T(L"couldn't start the editor's Python"));
}

static void ed_tick() {
    int code = -1;
    if (s_ed == ED_INSTALLING) {
        const int w = s_ed_work;
        if (w == 1) { ui::request_frame(); return; }
        s_ed_work = 0;
        if (w == 3) { std::lock_guard<std::mutex> l(s_ed_mutex); ed_fail(s_ed_err); return; }
        s_ed = ED_PREPARING;
        s_ed_share = -1;
        s_ed_step = T(L"Getting the levels ready");
        s_ed_importing = false;
        remove_file(ed_root() + L"prepare.log");
        s_ed_job = plat::bg_start(ed_python(), ed_root(), {plat::to_utf8(ed_tool(L"prepare.py"))},
                                  {"TB_EDITOR_DATA=" + plat::to_utf8(ed_data())}, ed_root() + L"prepare.log");
        if (!s_ed_job) ed_fail(T(L"couldn't start the editor's Python"));
    } else if (s_ed == ED_PREPARING) {
        const bool importing = s_ed_importing;
        if (plat::bg_running(s_ed_job, &code)) {
            if (!importing) {
                const std::wstring t = ed_log_tail(ed_root() + L"prepare.log", &s_ed_share);
                if (!t.empty()) s_ed_step = t;
            }
            ui::request_frame();
            return;
        }
        s_ed_job = 0;
        s_ed_importing = false;
        if (code != 0) { ed_fail(importing ? TF(L"The map couldn't be opened: {0}", {ed_log_tail(ed_root() + L"import.log")})
                                      : TF(L"The editor couldn't get the levels ready: {0}", {ed_log_tail(ed_root() + L"prepare.log")})); return; }
        if (!importing) { // the levels are ready: now the map
            s_ed_ready = true;
            if (s_ed_weapons) { // the workshop needs no map: straight to the server
                s_ed_port = kEdPort;
                s_ed_tries = 0;
                ed_start_server();
                return;
            }
            if (s_ed_map.empty()) { // an update: nothing to open yet
                s_ed = ED_IDLE;
                ed_timer(false);
                snack(TF(L"The level editor {0} is ready", {ed_version()}));
                ui::request_frame();
                return;
            }
            s_ed_step = T(L"Opening ") + s_ed_map_name;
            s_ed_share = -1;
            ed_start_map();
            return;
        }
        s_ed_entry = ed_import_entry();
        if (s_ed_entry.empty()) { ed_fail(TF(L"The map couldn't be opened: {0}", {ed_log_tail(ed_root() + L"import.log")})); return; }
        maps_scan(); // a new map is in the maps folder already
        s_ed_port = kEdPort;
        s_ed_tries = 0;
        ed_start_server();
    } else if (s_ed == ED_STARTING) {
        if (!plat::bg_running(s_ed_server, &code)) { // the port is taken (another program, an editor left running): the next
            s_ed_server = 0;
            if (++s_ed_tries >= 10) { ed_fail(TF(L"The editor couldn't start: {0}", {ed_log_tail(ed_root() + L"server.log")})); return; }
            s_ed_port++;
            ed_start_server();
            return;
        }
        if (plat::ticks_ms() - s_ed_since < 1200) return;
        s_ed = ED_RUNNING;
        ed_open_browser();
        ui::request_frame();
    } else if (s_ed == ED_RUNNING) {
        if (!plat::bg_running(s_ed_server, &code)) {
            s_ed_server = 0;
            s_ed = ED_IDLE;
            ed_timer(false);
            snack(T(L"The level editor stopped"));
            ui::request_frame();
        }
    } else ed_timer(false);
}
static void ed_stop() {
    plat::bg_stop(s_ed_job);
    plat::bg_stop(s_ed_server);
    s_ed_job = s_ed_server = 0;
    if (s_ed != ED_INSTALLING) s_ed = ED_IDLE;
    ed_timer(false);
}
static std::string workshop_address() { return s_ed_weapon.empty() ? "weapons" : "weapons?weapon=" + s_ed_weapon; }
// A custom map in the editor: args are tb_tbmap.py's (--import <file>: one of yours; --new <entry> --name ...: a new
// one from one of the game's maps). The editor installed the first time and its levels made ready, then the map put in
// an empty work folder and the server started on it alone (a map open before is closed: one at a time).
static void ed_open(const std::vector<std::string>& args, const std::wstring& name) {
    if (s_game) return;
    if (s_ed == ED_INSTALLING || s_ed == ED_PREPARING || s_ed == ED_STARTING) return;
    ed_choose_data();
    const bool workshop = args.empty();   // no map: the weapon workshop alone
    s_ed_weapons = workshop;
    s_ed_map = args;
    s_ed_map_name = name;
    s_ed_open = workshop ? workshop_address() : "";
    s_ed_entry.clear();
    if (s_ed_ready && (s_ed == ED_RUNNING || s_ed == ED_IDLE)) {
        ed_stop(); // the editor is there and its levels are ready: straight to the map
        if (workshop) {
            s_ed_port = kEdPort;
            s_ed_tries = 0;
            ed_start_server();
            if (s_ed == ED_STARTING) ed_timer(true);
            return;
        }
        s_ed = ED_PREPARING;
        s_ed_step = T(L"Opening ") + name;
        s_ed_share = -1;
        ed_start_map();
        if (s_ed == ED_PREPARING) ed_timer(true);
        return;
    }
    s_ed = ED_INSTALLING;
    const std::wstring have = ed_version();
    s_ed_need_install = have.empty() || update_newer(kEditorMin, have); // none, or older than this launcher runs
    s_ed_step = have.empty() ? T(L"Getting the level editor") : s_ed_need_install ? T(L"Updating the level editor") : T(L"Getting the levels ready");
    s_ed_progress.phase = UPH_DOWNLOAD;
    s_ed_progress.done = s_ed_progress.total = 0;
    s_ed_work = 1;
    if (!plat::run_thread(ed_worker)) { s_ed_work = 0; ed_fail(T(L"couldn't start")); return; }
    ed_timer(true);
}
// the workshop, on this weapon of the player's (its id there), or on the last one: a page of its own, which a server that is up
// already has too, the one of an open map included, so the map stays open
static void ed_open_weapons(const std::string& id = "") {
    s_ed_weapon = id;
    if (s_ed == ED_RUNNING) {
        s_ed_open = workshop_address();
        ed_open_browser();
        return;
    }
    ed_open({}, T(L"The weapon workshop"));
}
static void ed_edit_map(const MapRow& m) { ed_open({"--import", plat::to_utf8(maps_dir() + m.file)}, m.name); }
// a new map's name: name, or name with the first number that no map in the list has yet
static std::wstring ed_new_name(const std::wstring& name) {
    const auto taken = [](const std::wstring& n) { return std::any_of(s_maps.begin(), s_maps.end(), [&](const MapRow& m) { return m.name == n; }); };
    std::wstring n = name;
    for (int i = 2; taken(n); i++) n = name + L" " + std::to_wstring(i);
    return n;
}
// A flat, bare map with 4 pads (tb_tbmap.py --new-empty). section: the editor's that it opens on, whose map takes this one's place, and its name
static void ed_new_empty(const wchar_t* called = L"Empty map", const char* section = nullptr) {
    const std::wstring name = ed_new_name(called);
    std::vector<std::string> args = {"--new-empty", "--name", plat::to_utf8(name)};
    const std::string nick = settings_nickname(g_settings.nickname);
    if (!nick.empty()) { args.push_back("--author"); args.push_back(nick); }
    ed_open(args, name);
    if (section) s_ed_open = std::string("?go=") + section;
}
// the editor knows these names for ones to replace (its tb_mapdesk.py: UNNAMED)
static void ed_new_random() { ed_new_empty(L"Random map", "random"); }
static void ed_new_ai() { ed_new_empty(L"AI map", "ai"); }
static void ed_new_map(int base) { // named after the game's map
    const std::wstring name = ed_new_name(map_name(base) + L" custom");
    std::vector<std::string> args = {"--new", std::to_string(512 + base), "--name", plat::to_utf8(name)};
    const std::string nick = settings_nickname(g_settings.nickname);
    if (!nick.empty()) { args.push_back("--author"); args.push_back(nick); }
    ed_open(args, name);
}
static void ed_update() { // a newer release: the running editor stops, the new one goes in its place
    ed_stop();
    ed_choose_data();
    s_ed_weapons = false;
    s_ed = ED_INSTALLING;
    s_ed_need_install = true;
    s_ed_step = T(L"Getting the level editor");
    s_ed_progress.phase = UPH_DOWNLOAD;
    s_ed_progress.done = s_ed_progress.total = 0;
    s_ed_work = 1;
    if (!plat::run_thread(ed_worker)) { s_ed_work = 0; ed_fail(T(L"couldn't start")); return; }
    ed_timer(true);
}
static void ed_latest_worker() {
    std::wstring tag, err;
    editor_newest(kEditorMin, tag, err);
    { std::lock_guard<std::mutex> l(s_ed_mutex); s_ed_latest = tag; }
    s_ed_latest_state = 2;
    plat::post(MSG_ONLINE, 0); // a redraw
}

static int s_ed_new = -1;     // the map picker's choice for New map (-1 none yet)

// a way to make a map: a tile that is a button
static bool map_card(int id, Rc r, const wchar_t* title, const wchar_t* sub, const char* art, bool enabled) {
    using namespace ui;
    const float a = enabled ? 1.0f : 0.5f;
    if (enabled) look::field(r, false);
    else fill(r, col::surface_low, 10);
    if (enabled) state_layer(r, id, col::on_surface, 10);
    look::art(art, {r.x + 8, r.y + (r.h - 46) / 2, 46, 46}, a);
    text(title, {r.x + 64, r.y + 9, r.w - 68, 22}, F_BUTTON, col::alpha(col::on_surface, a));
    text(sub, {r.x + 64, r.y + 31, r.w - 70, 20}, F_BODY_SMALL, col::alpha(col::on_surface_variant, a));
    return enabled && clicked(id, r);
}

// what the level editor is doing, in a strip over the list: working (with a way out, should a step hang), open on a
// map, what went wrong, a newer version; nothing to say: no strip (false)
static bool editor_strip(Rc r) {
    using namespace ui;
    look::use_board();
    const u32 ink = col::on_surface, ink2 = col::on_surface_variant;
    const float tx = r.x + 48;
    float right = r.r() - 12;
    // the buttons, from the right
    const auto btn = [&](int id, const wchar_t* label, bool filled) {
        const float w = text_width(label, F_LABEL) + (filled ? 48 : 32);
        right -= w;
        const Rc b = {right, r.y + 7, w, 38};
        right -= 8;
        return filled ? button_tertiary(id, b, label) : button_text(id, b, label);
    };
    const auto strip = [&](wchar_t glyph, u32 fore) {
        look::board(r);
        icon(glyph, {r.x + 16, r.y, 20, r.h - 5}, fore);
    };
    if (s_ed == ED_INSTALLING || s_ed == ED_PREPARING || s_ed == ED_STARTING) {
        strip(ic::edit, ink);
        std::wstring step;
        { std::lock_guard<std::mutex> l(s_ed_mutex); step = s_ed == ED_STARTING ? T(L"Starting the editor") : s_ed_step; }
        const long long done = s_ed_progress.done, total = s_ed_progress.total;
        float share = -1;
        if (s_ed == ED_INSTALLING && s_ed_progress.phase == UPH_DOWNLOAD && total > 0) {
            share = (float)std::min(1.0, (double)done / (double)total);
            step += L"  \u00B7  " + mb_of(done, total);
        } else if (s_ed == ED_PREPARING && s_ed_share >= 0) {
            share = s_ed_share;
            step += T(L"  \u00B7  the first time takes a minute");
        }
        const bool cancel = s_ed != ED_INSTALLING && btn(ID_ED_STOP, T(L"Cancel"), false); // its worker has the files
        text(step, {tx, r.y + 6, right - tx, 22}, F_LABEL, ink);
        const Rc bar = {tx, r.y + 31, right - tx, 14};
        if (share >= 0) look::bar(bar, 0, anim(ID_ED_BAR, share, 12));
        else {
            const float t = (float)(plat::ticks_ms() % 1400) / 1400.0f;
            look::bar(bar, 0.75f * t, 0.75f * t + 0.25f);
            request_frame();
        }
        if (cancel) { ed_stop(); s_ed = ED_IDLE; request_frame(); }
        return true;
    }
    if (s_ed == ED_RUNNING) {
        strip(ic::edit, ink);
        const bool stop = btn(ID_ED_STOP, T(L"Close"), false), open = btn(ID_ED_OPEN, s_ed_weapons ? T(L"Back to the workshop") : T(L"Back to the editor"), true);
        text(s_ed_weapons ? T(L"The weapon workshop is open") : TF(L"{0} is open in the editor", {s_ed_map_name}), {tx, r.y + 8, right - tx, 22}, F_LABEL, ink);
        text(T(L"It works in your browser. What you save there shows up here."), {tx, r.y + 29, right - tx, 20}, F_BODY_SMALL, ink2);
        if (open) { s_ed_open.clear(); ed_open_browser(); }
        if (stop) { ed_stop(); request_frame(); }
        return true;
    }
    if (s_ed == ED_FAILED) {
        strip(ic::warning, col::error);
        const bool dismiss = btn(ID_ED_STOP, T(L"Close"), false);
        text_fit(T(L"It didn't work: ") + s_ed_err, {tx, r.y + 10, right - tx, 40}, F_BODY_SMALL, col::error);
        if (dismiss) { s_ed = ED_IDLE; request_frame(); }
        return true;
    }
    // idle: a newer version (asked once a launcher run, when the editor is here)
    const std::wstring ver = ed_version();
    if (ver.empty()) return false;
    if (s_ed_latest_state == 0) {
        s_ed_latest_state = 1;
        if (!plat::run_thread(ed_latest_worker)) s_ed_latest_state = 2;
    }
    std::wstring latest;
    if (s_ed_latest_state == 2) { std::lock_guard<std::mutex> l(s_ed_mutex); latest = s_ed_latest; }
    if (latest.empty() || !update_newer(latest, ver)) return false;
    strip(ic::download, col::tertiary);
    const bool update = !s_game && btn(ID_ED_UPDATE, T(L"Update"), true);
    text(TF(L"Level editor {0} is out", {latest}), {tx, r.y + 8, right - tx, 22}, F_LABEL, col::on_surface);
    text(TF(L"You have {0}", {ver}), {tx, r.y + 29, right - tx, 20}, F_BODY_SMALL, col::on_surface_variant);
    if (update) ed_update();
    return true;
}

// Every custom map in one place: made (the level editor, from one of the game's maps or from an empty one), added from
// a file, played, changed, removed.
// from the Community, or from the host of a room; the others were made here, or added from a file
static bool map_downloaded(const MapRow& m) { return m.host || (m.ok && !community::got(plat::to_utf8(m.id)).empty()); }
static void community_go(const std::string& share) { // a map's id: to send it
    s_page = 6;
    community_open(share);
    ui::request_frame();
}
static void map_remove(const std::wstring file, const std::wstring name) { // copies: the scan drops the list they are in
    const bool gone = remove_file(maps_dir() + file);
    if (gone) for (const MapRow& m : s_maps) if (m.ok && m.file == file) map_dates::forget(plat::to_utf8(m.id));
    maps_scan();
    snack(gone ? TF(L"Removed {0}", {name}) : TF(L"Couldn't remove {0}", {name}));
}
// The ways to make a map, all in the level editor: by hand on the left, and on the right those that make it whole, as its Generate
// section. The editor is a computer's: a phone plays the maps, and gets them from a file or from the Community
static bool can_make() { return !frame::phone(); }
static void maps_make(Rc r, bool can_edit) {
    using namespace ui;
    const float x = r.x, y = r.y, w = r.w;
    look::board(r);
    section_head({x + 16, y + 12, 200, 24}, ic::edit, T(L"Make a map"));
    text(T(L"In the level editor, which opens in your browser"), {x + 200, y + 12, w - 216, 24}, F_BODY_SMALL, col::on_surface_variant, A_RIGHT);
    const float half = (w - 32 - 16) / 2;
    const auto place = [&](int col, int row) { return Rc{x + 16 + (float)col * (half + 16), y + 62 + (float)row * 70, half, 62}; };
    text(T(L"By hand"), {place(0, 0).x + 2, y + 40, half, 18}, F_LABEL, col::on_surface_variant);
    text(T(L"Generated for you"), {place(1, 0).x + 2, y + 40, half, 18}, F_LABEL, col::on_surface_variant);
    if (map_card(ID_ED_NEW, place(0, 0), T(L"From a game map"), T(L"Pick one of the game's and change it."), "maps", can_edit)) {
        std::vector<int> maps;
        for (const auto& n : kMapNames) if (n.map <= 45) maps.push_back(n.map);
        for (const auto& n : kStoryNames) maps.push_back(n.map);
        picker_open(maps, &s_ed_new);
    }
    if (map_card(ID_ED_EMPTY, place(0, 1), T(L"From scratch"), T(L"Flat ground and four bases."), "empty", can_edit)) ed_new_empty();
    if (map_card(ID_ED_RANDOM, place(1, 0), T(L"Random"), T(L"Calm or crazy, from a seed. No AI, free."), "random", can_edit)) ed_new_random();
    if (map_card(ID_ED_AI, place(1, 1), T(L"With AI"), T(L"In your words. Needs an AI app or a key."), "ai", can_edit)) ed_new_ai();
}
static void page_maps() {
    using namespace ui;
    page_header(T(L"Maps"), can_make() ? T(L"Make your own maps, and play them alone or online.") : T(L"Your maps, to play alone or online."));
    phone_logo();
    const float x = content_x(), w = content_w();
    if (s_ed_new >= 0) { const int m = s_ed_new; s_ed_new = -1; ed_new_map(m); } // picked in the map picker
    const bool busy = s_ed == ED_INSTALLING || s_ed == ED_PREPARING || s_ed == ED_STARTING;
    const bool can_edit = !s_game && !busy;
    const bool can_play = !s_game;
    float y = frame::top();
    if (can_make()) {
        maps_make({x, y, w, 212}, can_edit);
        y += 224;
        if (editor_strip({x, y, w, 56})) y += 66;
    }
    look::use_ground();
    const float order_w = maps_order_width();
    std::vector<int> shown[2]; // where each is in s_maps
    for (size_t i = 0; i < s_maps.size(); i++) shown[map_downloaded(s_maps[i])].push_back((int)i);
    const auto name = [&](const wchar_t* n, int k) { return n + (shown[k].empty() ? std::wstring() : L"  \u00B7  " + std::to_wstring(shown[k].size())); };
    const std::vector<std::wstring> which = {name(T(L"Yours"), 0), name(T(L"Downloaded"), 1)};
    if (segmented(ID_MAPS_WHICH, {x, y - 1, segmented_width(which), 40}, which, s_maps_show)) {
        s_maps_scroll = 0;
        s_maps_confirm = -1;
    }
    look::use_board();
    if (maps_order_menu(ID_MAPS_ORDER, {x + segmented_width(which) + 10, y - 3, order_w, 44})) {
        s_maps_scroll = 0;
        return;   // the rows are in other places now: the next frame has them
    }
    const std::vector<int>& list = shown[s_maps_show];
    look::use_ground();
    // what is left beside the menu of the order: in a narrow window shorter words, and the folder without any
    const std::wstring folder = T(L"Open folder");
    const float room = w - segmented_width(which) - 10 - order_w - 6, fw = text_width(folder, F_LABEL) + 18 + 8 + 32;
    const auto add_width = [](const std::wstring& s) { return text_width(s, F_BUTTON) + 18 + 8 + 40; };
    std::wstring add = T(L"Add a .tbmap file");
    if (add_width(add) + 6 + 40 > room) add = T(L"Add a file");
    const float aw = add_width(add);
    if (button_tonal(ID_MAPS_ADD, {x + w - aw, y - 1, aw, 38}, add, ic::add_file)) plat::choose_map();
    if (frame::phone()) {} // no folders to look into
    else if (aw + 6 + fw <= room ? button_text(ID_MAPS_FOLDER, {x + w - aw - 6 - fw, y, fw, 36}, folder, ic::folder)
                            : icon_button(ID_MAPS_FOLDER, {x + w - aw - 6 - 40, y - 2, 40, 40}, ic::folder)) {
        plat::make_dirs(maps_dir());
        plat::open_folder(maps_dir());
    }
    y += 46;
    const Rc view = {x, y, w, H - frame::foot_h() - y - 16};
    if (list.empty()) {
        const Rc r = {x, y, w, s_maps_show ? 146.0f : 94.0f};
        look::board(r);
        text(s_maps_show ? T(L"Nothing downloaded yet") : T(L"No maps yet"), {r.x, r.y + 18, r.w, 26}, F_HEAD, col::on_surface, A_CENTER);
        text(s_maps_show ? T(L"Maps from the Community, and from the rooms you play in, show here.") : can_make() ? T(L"Make one above, or drop a .tbmap file here.") : T(L"Add one from a .tbmap file, or get some from the Community."), {r.x, r.y + 46, r.w, 22}, F_BODY, col::on_surface_variant, A_CENTER);
        if (s_maps_show && button_tonal(ID_MAPS, {r.x + r.w / 2 - 110, r.y + 82, 220, 40}, T(L"See the Community"), ic::globe)) community_go("");
        return;
    }
    std::vector<std::string> keys;
    for (const MapRow& m : s_maps) if (m.ok) keys.push_back("custom_" + plat::to_utf8(m.id));
    pics_tick(keys);
    const float row_h = 88;
    const float total = row_h * (float)list.size();
    scroll_area(view, total, s_maps_scroll);
    push_clip(view);
    for (size_t k = 0; k < list.size(); k++) {
        const int i = list[k];
        const MapRow& m = s_maps[i];
        const Rc r = {x, view.y + row_h * (float)k - s_maps_scroll, w, row_h - 8};
        if (r.y + r.h < view.y || r.y > view.y + view.h) continue;
        look::board(r);
        const bool open = m.ok && s_ed == ED_RUNNING && m.name == s_ed_map_name, confirm = s_maps_confirm == (int)i, share = m.ok && !map_downloaded(m);
        const std::string id = plat::to_utf8(m.id);
        // the buttons, from the right; removing asks in their place, with the way back under the pointer
        float right = r.r() - 12;
        const auto place = [&](float bw) { right -= bw; const Rc b = {right, r.y + (r.h - 4 - 40) / 2, bw, 40}; right -= 6; return b; };
        enum { NOTHING, REMOVE, ASK, KEEP, PLAY, SHARE, EDIT } act = NOTHING;
        if (confirm) {
            if (button_text(ID_MAPS_ROW + 4 * (int)i, place(text_width(T(L"Keep it"), F_LABEL) + 32), T(L"Keep it"))) act = KEEP;
            if (button_tonal(ID_MAPS_ROW + 4 * (int)i + 1, place(text_width(T(L"Remove for good"), F_BUTTON) + 66), T(L"Remove for good"), ic::remove)) act = REMOVE;
        } else {
            if (icon_button(ID_MAPS_ROW + 4 * (int)i, place(40), ic::remove)) act = ASK;
            if (m.ok) {
                if (button_tonal(ID_MAPS_ROW + 4 * (int)i + 2, place(104), T(L"Play"), ic::play, can_play)) act = PLAY;
                if (share && button_text(ID_MAPS_SHARE + (int)i, place(98), T(L"Share"), ic::upload)) act = SHARE;
                if (can_make() && button_text(ID_MAPS_ROW + 4 * (int)i + 3, place(open ? 98.0f : 88.0f), open ? T(L"Open") : T(L"Edit"), ic::edit, open || can_edit)) act = EDIT;
            }
        }
        // its pictures: its cover with its map from above in a corner, or the one it has
        const float ph = r.h - 20, tx = r.x + 12 + ph * 4 / 3 + 16, tw = right - tx;
        const Rc pic = {r.x + 12, r.y + 8, ph * 4 / 3, ph};
        if (!m.ok || (!map_pictures(pic, "cover_custom_" + id, "custom_" + id, 8) &&
                      !map_pictures(pic, "cover_" + std::to_string(m.base_map), "map_" + std::to_string(m.base_map), 8))) {
            fill(pic, col::surface_low, 8);
            icon(m.ok ? ic::map : ic::warning, pic, m.ok ? col::on_surface_variant : col::error, F_ICON_LARGE);
        }
        text_fit(m.name, {tx, r.y + 5, tw, 24}, F_TITLE, col::on_surface);
        if (m.ok) {
            text_fit(m.modes + (m.author.empty() ? L"" : T(L"  \u00B7  by ") + m.author), {tx, r.y + 29, tw, 19}, F_BODY_SMALL, col::on_surface_variant);
            const std::wstring from = m.host ? T(L"From a room you played in") : !share ? T(L"From the Community") : TF(L"Based on {0}", {m.made_from});
            text_fit(map_when(m, map_downloaded(m)) + L"  \u00B7  " + from, {tx, r.y + 48, tw, 19}, F_BODY_SMALL, col::on_surface_variant);
        } else text_fit(T(L"Can't be played: ") + m.err, {tx, r.y + 29, tw, 38}, F_BODY_SMALL, col::error);
        if (act == NOTHING) continue;
        if (act == PLAY) solo_open(id);
        else if (act == SHARE) community_go(id);
        else if (act == EDIT) {
            if (open) { s_ed_open.clear(); ed_open_browser(); }
            else ed_edit_map(m);
        } else if (act == REMOVE) {
            map_remove(m.file, m.name);
        } else s_maps_confirm = act == ASK ? (int)i : -1;
        request_frame();
        break;
    }
    pop_clip();
}

// ---------------------------------------------------------------- the Weapons page
// the Weapons page: the player's weapons, to make and change in the workshop, and the sets that bring them into battles
static void weapons_list(Rc view, bool can_edit) {
    using namespace ui;
    if (s_weapon_rows.empty()) {
        const Rc r = {view.x, view.y, view.w, 94};
        look::board(r);
        text(T(L"No weapons yet"), {r.x, r.y + 18, r.w, 26}, F_HEAD, col::on_surface, A_CENTER);
        text(can_make() ? T(L"Make one in the workshop, or drop a .tbweapons file here.") : T(L"Add one from a .tbweapons file: they are made in the workshop, on a computer."), {r.x, r.y + 46, r.w, 22}, F_BODY, col::on_surface_variant, A_CENTER);
        return;
    }
    const float row_h = 88, total = row_h * (float)s_weapon_rows.size();
    scroll_area(view, total, s_weapons_scroll);
    push_clip(view);
    for (size_t i = 0; i < s_weapon_rows.size(); i++) {
        const WeaponRow& m = s_weapon_rows[i];
        const Rc r = {view.x, view.y + row_h * (float)i - s_weapons_scroll, view.w, row_h - 8};
        if (r.y + r.h < view.y || r.y > view.y + view.h) continue;
        look::board(r);
        const bool confirm = s_weapons_confirm == (int)i;
        float right = r.r() - 12;
        const auto place = [&](float bw, float bh = 40) { right -= bw; const Rc b = {right, r.y + (r.h - 4 - bh) / 2, bw, bh}; right -= 6; return b; };
        enum { NOTHING, REMOVE, ASK, KEEP } act = NOTHING;
        if (confirm) {
            if (button_text(ID_WPN_ROW + 4 * (int)i + 2, place(text_width(T(L"Keep it"), F_LABEL) + 32), T(L"Keep it"))) act = KEEP;
            if (button_tonal(ID_WPN_ROW + 4 * (int)i + 3, place(text_width(T(L"Remove for good"), F_BUTTON) + 66), T(L"Remove for good"), ic::remove)) act = REMOVE;
        } else {
            if (icon_button(ID_WPN_ROW + 4 * (int)i + 1, place(40), ic::remove)) act = ASK;
            if (can_make() && !m.id.empty() && button_tonal(ID_WPN_ROW + 4 * (int)i, place(text_width(T(L"Edit"), F_BUTTON) + 58), T(L"Edit"), ic::edit, can_edit)) ed_open_weapons(m.id);
        }
        const float ph = r.h - 20, tx = r.x + 12 + ph + 16, tw = right - tx;
        const Rc pic = {r.x + 12, r.y + 8, ph, ph};
        fill(pic, m.ok ? 0xFFF6CFC4 : col::surface_low, 12);   // the red of a toy's tile (toys_row)
        if (m.ok && m.icon.w) image(m.icon, pic.inset(5, 5));
        else if (m.ok) look::art("weapons", pic.inset(6, 12));
        else icon(ic::warning, pic, col::error, F_ICON_LARGE);
        text_fit(m.name, {tx, r.y + 5, tw, 24}, F_TITLE, col::on_surface);
        if (m.ok) {
            std::wstring what = m.fresh == 1 ? T(L"A new weapon") : m.fresh > 1 ? TF(L"{0} new weapons", {std::to_wstring(m.fresh)}) : L"";
            if (m.changed) what += (what.empty() ? L"" : L"  \u00B7  ") + (m.changed == 1 ? T(L"Changes one of the game's weapons") : TF(L"Changes {0} of the game's weapons", {std::to_wstring(m.changed)}));
            if (!m.author.empty()) what += T(L"  \u00B7  by ") + m.author;
            if (m.id.empty()) what += T(L"  \u00B7  not made in this workshop");
            text_fit(what, {tx, r.y + 29, tw, 19}, F_BODY_SMALL, col::on_surface_variant);
            std::wstring where;
            for (const ToySet& set : s_sets)
                if (std::any_of(set.toys.begin(), set.toys.end(), [&](const std::string& toy) { return toy.compare(0, toy.rfind('#') + 1, plat::to_utf8(m.file) + "#") == 0; }))
                    where += (where.empty() ? L"" : L", ") + plat::from_utf8(set.name);
            text_fit(where.empty() ? T(L"In none of your sets yet") : TF(L"In your sets: {0}", {where}), {tx, r.y + 48, tw, 19}, F_BODY_SMALL, where.empty() ? col::on_surface_variant : col::on_surface);
        } else text_fit(T(L"Can't be used: ") + m.err, {tx, r.y + 29, tw, 38}, F_BODY_SMALL, col::error);
        if (act == NOTHING) continue;
        if (act == REMOVE) {   // with what the workshop has of it
            const bool gone = remove_file(weapons_dir() + m.file);
            if (gone && !m.id.empty()) remove_file(weapons_dir() + L"mine" + plat::kSep + plat::from_utf8(m.id) + L".json");
            const std::wstring name = m.name;
            weapons_scan();
            snack(gone ? TF(L"Removed {0}", {name}) : TF(L"Couldn't remove {0}", {name}));
        } else s_weapons_confirm = act == ASK ? (int)i : -1;
        request_frame();
        break;
    }
    pop_clip();
}

static void sets_list(Rc view) {
    using namespace ui;
    if (s_sets.empty()) {
        const Rc r = {view.x, view.y, view.w, 94};
        look::board(r);
        text(T(L"No sets yet"), {r.x, r.y + 18, r.w, 26}, F_HEAD, col::on_surface, A_CENTER);
        text(T(L"A set says what each pile of crates builds: your weapons and the game's."), {r.x, r.y + 46, r.w, 22}, F_BODY, col::on_surface_variant, A_CENTER);
        return;
    }
    const float row_h = 88, total = row_h * (float)s_sets.size();
    scroll_area(view, total, s_weapons_scroll);
    push_clip(view);
    for (size_t i = 0; i < s_sets.size(); i++) {
        const ToySet& set = s_sets[i];
        const Rc r = {view.x, view.y + row_h * (float)i - s_weapons_scroll, view.w, row_h - 8};
        if (r.b() < view.y || r.y > view.b()) continue;
        look::board(r);
        const int id = ID_SET_ROW + 4 * (int)i;
        const bool confirm = s_weapons_confirm == (int)i;
        float right = r.r() - 12;
        const auto place = [&](float bw) { right -= bw; const Rc b = {right, r.y + (r.h - 44) / 2, bw, 40}; right -= 6; return b; };
        bool done = false;
        if (confirm) {
            if (button_text(id + 2, place(text_width(T(L"Keep it"), F_LABEL) + 32), T(L"Keep it"))) { s_weapons_confirm = -1; done = true; }
            if (button_tonal(id + 3, place(text_width(T(L"Remove for good"), F_BUTTON) + 66), T(L"Remove for good"), ic::remove)) {
                const std::wstring name = plat::from_utf8(set.name);
                const bool gone = remove_file(weapons_dir() + set.file);
                weapons_scan();
                snack(gone ? TF(L"Removed {0}", {name}) : TF(L"Couldn't remove {0}", {name}));
                done = true;
            }
        } else {
            if (icon_button(id + 1, place(40), ic::remove)) { s_weapons_confirm = (int)i; done = true; }
            if (button_tonal(id, place(text_width(T(L"Edit"), F_BUTTON) + 58), T(L"Edit"), ic::edit, !room_battles().toy_names.empty())) { set_open(set); done = true; }
            if (!done && button_filled(id + 2, place(text_width(T(L"Play"), F_BUTTON) + 58), T(L"Play"), ic::play, can_solo())) {
                s_pick.toys = kToysSet;
                s_pick.set = set.file;
                solo_open();
                done = true;
            }
        }
        if (done) { request_frame(); break; }
        text_fit(plat::from_utf8(set.name), {r.x + 18, r.y + 8, right - r.x - 26, 24}, F_TITLE, col::on_surface);
        toys_row({r.x + 18, r.y + 38, right - r.x - 26, 30}, set_toys(set), 30, false);
    }
    pop_clip();
}

static void page_weapons() {
    using namespace ui;
    pics_tick({});
    page_header(T(L"Weapons"), can_make() ? T(L"Make your own weapons, and bring them into your battles.") : T(L"Your weapons, and the sets that bring them into your battles."));
    phone_logo();
    const float x = content_x(), w = content_w();
    const bool busy = s_ed == ED_INSTALLING || s_ed == ED_PREPARING || s_ed == ED_STARTING, running = s_ed == ED_RUNNING;
    const bool can_edit = (!s_game && !busy) || running, open_now = running && s_ed_weapons;
    float y = frame::top();
    if (can_make()) {
        // the one way to make one: the workshop
        const Rc make = {x, y, w, 112};
        look::board(make);
        look::art("weapons", {x + 18, y + 20, 84, 62});
        text(T(L"The weapon workshop"), {x + 118, y + 12, w - 400, 24}, F_TITLE, col::on_surface);
        text(T(L"Start from one of the game's weapons and change its shape, its colours, what it fires and how hard it hits. It opens in your browser."),
             {x + 118, y + 38, w - 400, 62}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
        // while the editor is open the strip below has the way back: one button for one thing
        const std::wstring open = T(L"Open the workshop");
        const float ow = text_width(open, F_BUTTON) + 66;
        if (!open_now && button_filled(ID_WPN_OPEN, {x + w - 16 - ow, y + 32, ow, 44}, open, ic::edit, can_edit)) ed_open_weapons();
        y += 124;
        if (editor_strip({x, y, w, 56})) y += 66;
    }
    look::use_ground();
    const std::vector<std::wstring> tabs = {T(L"Your weapons"), T(L"Your sets")};
    int tab = s_weapons_tab;
    if (segmented(ID_WPN_TAB, {x, y, segmented_width(tabs), 38}, tabs, tab) && tab != s_weapons_tab) {
        s_weapons_tab = tab;
        s_weapons_scroll = 0;
        s_weapons_confirm = -1;
    }
    if (s_weapons_tab == 0) {
        const std::wstring folder = T(L"Open folder"), add = T(L"Add a file");
        const float aw = text_width(add, F_BUTTON) + 18 + 8 + 40, fw = text_width(folder, F_LABEL) + 18 + 8 + 32;
        if (button_tonal(ID_WPN_ADD, {x + w - aw, y - 1, aw, 38}, add, ic::add_file)) plat::choose_map();
        if (!frame::phone() && button_text(ID_WPN_FOLDER, {x + w - aw - 6 - fw, y, fw, 36}, folder, ic::folder)) {
            plat::make_dirs(weapons_dir());
            plat::open_folder(weapons_dir());
        }
    } else {
        const std::wstring fresh = T(L"New set");
        const float nw = text_width(fresh, F_BUTTON) + 40;
        const auto& sets = room_battles().toy_sets;
        if (button_tonal(ID_SET_NEW, {x + w - nw, y - 1, nw, 38}, fresh, 0, !room_battles().toy_names.empty() && !sets.empty())) set_open_new(sets[0]);
    }
    y += 46;
    look::use_ground();
    const std::wstring say = s_weapons_tab == 0 ? T(L"Always here for you. To play with one, put it in a set, or in the crates of a level of yours in the level editor.")
                           : room_battles().toy_names.empty() ? T(L"One moment: the launcher is reading what the crates can build.")
                                                              : T(L"Pick one in Offline Battle or in a room you host, under Toys. Everyone in the room plays with it.");
    text(say, {x, y, w, 40}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
    y += text_height(say, F_BODY_SMALL, w) + 10;
    const Rc view = {x, y, w, H - frame::foot_h() - y - 16};
    if (s_weapons_tab == 0) weapons_list(view, can_edit);
    else sets_list(view);
}

static void page_notes() {
    using namespace ui;
    page_header(T(L"Patch notes"), T(L"Everything new or fixed in this port, newest first."));
    if (frame::phone()) { // the project's pages, which a computer's menu has
        float right = content_x() + content_w();
        const auto link = [&](int id, const wchar_t* name, const wchar_t* url) {
            const float w = text_width(name, F_LABEL) + 58;
            right -= w;
            if (button_text(id, {right, frame::title_y() + 2, w, 40}, name, ic::external)) plat::open_url(url);
        };
        link(ID_DISCORD_LINK, L"Discord", kDiscordUrl);
        link(ID_SITE_LINK, T(L"Website"), kSiteUrl);
    }
    const Rc b = {content_x() - 20, frame::top(), content_w() + 40, H - frame::foot_h() - frame::top() - 16};
    look::board(b);
    notes_list(s_notes, {b.x + 22, b.y + 6, b.w - 34, b.h - 16}, s_notes_scroll, ID_NAV + 30);
}

// ---------------------------------------------------------------- the update pop-up
// The check at start found a newer release: its version, its notes from GitHub (plain text: release_notes) and
// Update now / Later / Skip this version, over the window, which takes no input until it closes (but for the
// title bar's minimize and close). Keyboard: Tab and the arrows move the focus, Enter or Space choose, Up / Down /
// Page Up / Page Down scroll the notes, Esc is Later. A controller the same: d-pad, A / Cross, B / Circle.
// Update now hands over to the side bar's card, which shows the download; Later asks again the next time the
// launcher opens; Skip this version keeps its tag in the ini (update_skip): no pop-up until a newer one.
enum { DLG_SKIP, DLG_LATER, DLG_UPDATE }; // the buttons, left to right
static float s_dlg_scroll;         // the notes' offset
static Uint64 s_dlg_since;          // when it opened: a key or click in its first half second is not taken (a
                                    // press meant for the window behind, Enter to play)
static std::vector<NoteLine> s_dlg_notes;
static int s_dlg_test = -1;         // test harness (TB_UPDATE_POPUP, a test server only): the button it presses

static void update_dialog_open() {
    update_log(L"popup: shown for %ls", s_update_raw_tag.c_str());
    s_dlg = true;
    s_dlg_scroll = 0;
    s_dlg_since = SDL_GetTicks();
    s_dlg_notes.clear();
    parse_notes(s_update_notes, s_dlg_notes, false);
    // a first heading that only names the version ("## 0.4.0 - 2026-12-01") says what the pop-up already does;
    // the CHANGELOG's version headings stay when there are several (0.8.1 and 0.9.0 for a player on 0.8.0)
    int versions = 0;
    for (const NoteLine& n : s_dlg_notes) versions += n.kind == 0;
    if (!s_dlg_notes.empty() && (s_dlg_notes[0].kind == 1 || (s_dlg_notes[0].kind == 0 && versions == 1)) &&
        !s_update_tag.empty() &&
        (s_dlg_notes[0].text.rfind(s_update_tag, 0) == 0 || s_dlg_notes[0].text.rfind(L"v" + s_update_tag, 0) == 0))
        s_dlg_notes.erase(s_dlg_notes.begin());
    s_cap_action = -1; // a key slot waiting on the Buttons tab gives way (Esc is the pop-up's)
    ui::close_popup();
    plat::set_timer(TIMER_DLG_TEST, 50);
    plat::redraw();
}

static void dlg_close() {
    s_dlg = false;
    plat::kill_timer(TIMER_DLG_TEST);
    plat::redraw();
}

static void dlg_choose(int which) {
    if (SDL_GetTicks() - s_dlg_since < 500) return;
    update_log(L"popup: %ls %ls", which == DLG_UPDATE ? L"update" : which == DLG_SKIP ? L"skip" : L"later", s_update_raw_tag.c_str());
    dlg_close();
    if (which == DLG_UPDATE) install_update(); // the side bar's card shows the download
    else if (which == DLG_SKIP) {
        g_settings.update_skip = plat::to_utf8(s_update_raw_tag); // valid_tag: plain ASCII, no line break
        save();
        snack(TF(L"Skipped version {0}. The side bar still has it if you change your mind.", {s_update_tag}));
    }
}

// test harness: TB_UPDATE_POPUP's button, pressed once on the pop-up's timer as soon as it takes input
static void dlg_test() {
    if (!s_dlg || s_dlg_test < 0 || SDL_GetTicks() - s_dlg_since < 500) return;
    const int which = s_dlg_test;
    s_dlg_test = -1;
    update_log(L"popup: pressed by TB_UPDATE_POPUP");
    dlg_choose(which);
}


static void update_dialog() {
    using namespace ui;
    const float t = anim(ID_DLG, s_dlg ? 1.0f : 0.0f, s_dlg ? 14.0f : 1000.0f); // M3: fades and rises in
    if (!s_dlg) return;
    if (s_update != UPD_AVAILABLE) { dlg_close(); return; }
    const float pad = 24, dw = std::min(560.0f, W - 48), nw = dw - 2 * pad;
    float total = 0;
    for (const NoteLine& n : s_dlg_notes) total += note_h(n, nw - 24);
    const float nh = s_dlg_notes.empty() ? 0 : std::min(total + 16, 240.0f);
    const float dh = pad + 24 + 16 + 30 + 8 + 20 + (nh > 0 ? 16 + nh : 0) + 24 + 40 + pad;
    const Rc d = {std::round((W - dw) / 2), std::round((H - dh) / 2 + (1 - t) * 24), dw, dh};
    look::scrim(t);
    modal_drawing(true);
    look::board(d, 20);
    float y = d.y + pad;
    icon(ic::download, {d.x, y, d.w, 24}, col::tertiary, F_ICON_LARGE); // the side bar card's blue
    y += 24 + 16;
    text(T(L"Update available"), {d.x + pad, y, nw, 30}, F_TITLE_LARGE, col::on_surface, A_CENTER);
    y += 30 + 8;
    text(L"v" + s_update_tag + (s_version.empty() ? L"" : L" (" + TF(L"you have {0}", {L"v" + s_version}) + L")"), {d.x + pad, y, nw, 20}, F_BODY,
         col::on_surface_variant, A_CENTER);
    y += 20;
    if (nh > 0) {
        y += 16;
        const Rc view = {d.x + pad, y, nw, nh};
        if (notes_list(s_dlg_notes, view, s_dlg_scroll, ID_DLG_NOTES) > 0) { // it scrolls: dividers mark its edges
            line(view.x, view.y, view.r(), view.y, col::outline_variant);
            line(view.x, view.b(), view.r(), view.b(), col::outline_variant);
        }
        y += nh;
    }
    y += 24;
    const std::wstring skip = T(L"Skip this version"), later = T(L"Later"), update = T(L"Update now");
    const Rc ru = {d.r() - pad - (text_width(update, F_LABEL) + 18 + 8 + 48), y, text_width(update, F_LABEL) + 18 + 8 + 48, 40};
    const Rc rl = {ru.x - 8 - (text_width(later, F_LABEL) + 24), y, text_width(later, F_LABEL) + 24, 40};
    const Rc rs = {d.x + pad - 12, y, text_width(skip, F_LABEL) + 24, 40}; // a text button: its label on the edge
    int chosen = -1;
    if (button_text(ID_DLG_SKIP, rs, skip)) chosen = DLG_SKIP;
    if (button_text(ID_DLG_LATER, rl, later)) chosen = DLG_LATER;
    if (button_filled(ID_DLG_UPDATE, ru, update, ic::download)) chosen = DLG_UPDATE;
    select_first(ID_DLG_UPDATE);
    modal_drawing(false);
    if (chosen < 0 && in.escape) chosen = DLG_LATER;
    if (chosen >= 0) dlg_choose(chosen);
}

// ---------------------------------------------------------------- the Community page (community_page.cpp)
static CommunityApp community_app() {
    CommunityApp a;
    a.page = {content_x(), 0, content_w(), ui::H - frame::foot_h()};
    for (const MapRow& m : s_maps)
        if (m.ok) a.maps.push_back({plat::to_utf8(m.id), m.file, m.name, m.modes + T(L"  \u00B7  based on ") + m.made_from, m.base_map, m.host});
    a.can_play = !s_game;
    a.map_name = map_name;
    a.base_type = base_type;
    a.header = page_header;
    a.fit = text_fit;
    a.pictures = [](Rc r, int base, const std::string& id, float radius) {
        if (!id.empty() && map_pictures(r, "cover_custom_" + id, "custom_" + id, radius)) return true;
        return base >= 0 && map_pictures(r, "cover_" + std::to_string(base), "map_" + std::to_string(base), radius);
    };
    a.play = solo_open;
    a.make = [] { s_page = 4; community_leave(); ui::request_frame(); };
    a.update_game = [] {
        if (frame::phone()) plat::open_url(kSiteUrl);
        else if (s_update == UPD_AVAILABLE) update_dialog_open();
        else check_updates(); // the menu's foot says how it goes
    };
    a.remove = [](const std::wstring& file, const std::wstring& name) { map_remove(file, name); };
    return a;
}
static AccountApp account_app() {
    AccountApp a;
    a.page = {content_x(), 0, content_w(), ui::H - frame::foot_h()};
    a.header = [](const wchar_t* title, const wchar_t* sub) { page_header(title, sub); phone_logo(); };
    a.fit = text_fit;
    a.save = save;
    return a;
}
// what its worker threads left: a line to say, levels that came or went
static void community_news() {
    if (community::take_maps_changed()) maps_scan();
    account_keep(account_app());
    const std::wstring n = community::take_news();
    if (!n.empty()) snack(n);
}

static void draw() {
    music_follow();
    discord_follow();
    if (!s_shooting) { disc_follow(); graphics_follow(); }
    if (!ui::begin_frame()) return;
    pics_tick({});   // the maps' pictures, made once a launcher run
    const bool asks = s_page == 6 && community_modal();
    if (!s_room) s_rv = solo_here() ? solo_view() : RoomView();
    if ((s_page == 3 || s_page == 5) && !s_game && !s_dlg && !question_shows()) graphics_notice_battles();
    ui::set_modal(s_dlg || question_shows() || last_report_is_open() || graphics_notice_shows() || back_ask_shows() || kick_ask_seat() >= 0 || kicked_shows() || s_picker || s_toys_open || s_set_open || s_stars_open || asks || (s_page == 7 && account_modal()));
    if (s_page != 3 && !s_room) online_tick(); // the ONLINE page was left: its list and its typing stop
    if (s_page != 1 || s_tab != 4) s_cap_action = -1; // the Buttons tab was left while a key slot waited
    look::set_ground(page_ground());
    nav();
    look::use_ground();
    if (s_page == 0) page_story();
    else if (s_page == 1) page_settings();
    else if (s_page == 3) page_online();
    else if (s_page == 4) page_maps();
    else if (s_page == 5) page_solo();
    else if (s_page == 7) account_draw(account_app());
    else if (s_page == 8) page_weapons();
    else if (s_page == 6) {
        community::files(community_files()); // the disc may have been changed
        community_draw(community_app());
    }
    else page_notes();
    footer();
    ui::modal_drawing(true);
    picker_draw();
    toys_draw();
    set_draw();
    stars_draw();
    if (asks && !s_dlg) community_dialog(community_app());
    if (s_page == 7 && account_modal() && !s_dlg) account_dialog(account_app());
    ui::modal_drawing(false);
    if (!s_dlg) graphics_notice();
    if (!graphics_notice_shows()) back_ask_draw();
    kick_ask_draw();
    kicked_draw();
    last_report_draw();
    if (disc_question_shows()) disc_question();
    else if (problem_question_shows()) problem_question();
    update_dialog();
    keyboard_draw();         // a controller's keys, for the text field it chose
    ui::modal_drawing(true); // the title bar's minimize and close work under the pop-up too
    ui::selection_off(true); // its buttons are the mouse's
    title_bar();
    ui::selection_off(false);
    ui::modal_drawing(false);
    ui::selection_ring();
    ui::popups();
    snackbar();
    ui::end_frame();
    text_input(ui::typing());
    // one sound for what the selection did, whatever page it was on
    const float kSoundsLoudest = 0.75f; // of the files as they are: under the song, also at 100%
    static const bool pictures = getenv("TB_LAUNCHER_SHOTS") != nullptr; // a run of snapshots is silent
    const ui::Heard heard = ui::heard();
    if (heard != ui::HEARD_NOTHING && !pictures)
        sound_play(heard == ui::HEARD_MOVE ? SOUND_MOVE : heard == ui::HEARD_BACK ? SOUND_BACK : SOUND_CHOOSE, g_settings.launcher_sounds / 100.0f * kSoundsLoudest);
}

// ---------------------------------------------------------------- test harness snapshots
// the mouse moves: the selection that the keys of a picture before brought is gone
// TB_LAUNCHER_SHOTS_KEYS=ddrc: a picture again after those moves of the selection (l r u d, n next, c choose, b back, m main)
static void shots_keys(const std::wstring& dir, const std::wstring& name) {
    const char* keys = getenv("TB_LAUNCHER_SHOTS_KEYS");
    if (!keys) return;
    int count = 0;
    for (const char* k = keys; *k; k++)
        if (const char* at = strchr("lrudn...cbm", *k)) { ui::move((ui::Move)(at - "lrudn...cbm")); count++; }
    ui::snapshot(dir + L"launcher_" + name + L"_keys.png", draw, count + 2);
    ui::mouse_in_use();
}
// the on-screen keyboard of a text field of the page just drawn, as a controller's A on it opens it, and after these moves
static void shots_keyboard(const std::wstring& dir, const wchar_t* name, int field, const char* keys = "") {
    const std::wstring file = dir + L"launcher_keyboard_" + name + L".png";
    ui::snapshot(file, draw, 1); // the mouse's last move is taken: it would put the controller aside
    s_pad_last = true;
    ui::pad_in_use(true);
    ui::select(field);
    ui::move(ui::MV_CHOOSE);
    int count = 1;
    for (const char* k = keys; *k; k++)
        if (const char* at = strchr("lrudn...cbm", *k)) { ui::move((ui::Move)(at - "lrudn...cbm")); count++; }
    ui::snapshot(file, draw, count + 2);
    ui::type_in(0);
    s_pad_last = false;
    ui::mouse_in_use();
}
// the seats of a room online: every way the players, the computer teams and the map's bases can be
static void seat_shots(const std::wstring& dir, float w, float h) {
    const std::wstring tail = L"_" + std::to_wstring((int)w) + L".png";
    const float was_w = ui::W, was_h = ui::H;
    ui::W = w; ui::H = h;
    s_page = 3; s_room = true; s_rv = RoomView();
    s_rv.heard = s_rv.host = s_rv.can_start = true; s_rv.stage = 4; s_rv.code = "KQ7RM"; s_rv.slots = 6;
    const char* const names[] = {"Mattia", "LuckyLuca_ITA99", "Snowy", "MoonwalkerWWW15", "Nomescelto", "BuddyMaster2000"};
    for (int k = 0; k < 6; k++) { s_rv.name[k] = names[k]; s_rv.reg[k] = k % 3 != 1; s_rv.ping[k] = k ? 20 + 31 * k : -1; s_rv.device[k] = k == 3 ? tbm::DEVICE_NOT_KNOWN : k % 2 ? tbm::DEVICE_PHONE : tbm::DEVICE_PC; }
    s_pick.type = 0; s_pick.toys = kToysMap; s_pick.stars = {};
    static const struct { const wchar_t* name; int map, people, cpus; bool host; } k_cases[] = {
        {L"4_bases", 6, 2, 1, true}, {L"4_bases_full", 6, 2, 2, true}, {L"2_bases", 0, 2, 0, true}, {L"6_bases", 49, 3, 2, true},
        {L"12_bases", 50, 2, 3, true}, {L"12_bases_full", 50, 6, 6, true}, {L"too_many_host", 6, 6, 0, true}, {L"too_many_guest", 6, 6, 0, false}, {L"host_alone", 6, 1, 0, true}};
    for (const auto& c : k_cases) {
        s_pick.map = c.map; s_map_picked = true; s_room_cpus = c.cpus;
        s_rv.count = c.people; s_rv.host = c.host; s_rv.me = c.host ? 0 : 2;
        for (int k = 0; k < 6; k++) s_rv.slot[k] = k < c.people ? 3 : 0;
        const int told[] = {1, 0, c.map, 1, kToysMap, c.cpus, 6};
        std::copy(std::begin(told), std::end(told), s_rv.pick);
        s_rv.bases = bases_of(room_battles(), c.map, 0);
        ui::snapshot(dir + L"launcher_seats_" + c.name + tail, draw, 2);
    }
    s_rv.host = true; s_rv.me = 0;
    std::vector<int> all;
    for (int m : {0, 6, 8, 11, 17, 21, 25, 31, 46, 47, 48, 49, 50}) all.push_back(m);
    picker_open(all, &s_pick.map, 6);
    ui::snapshot(dir + L"launcher_seats_map_picker" + tail, draw, 2);
    s_picker = false;
    s_page = 5; s_room_cpus = 0; s_map_picked = false; s_rv = RoomView(); s_rv.heard = s_rv.host = s_rv.can_start = s_rv.solo = true; s_rv.stage = 4; s_rv.count = 1; s_pick.map = 49;
    ui::W = was_w; ui::H = was_h;
}
// a full room: six players, long names, registered and guests, a chat; the host's side, a guest's, between two battles,
// and what else it can show. h: the window's height. The battles must have been fed (room_battles_feed)
static void room_shots(const std::wstring& dir, float w, float h) {
    const std::wstring tail = L"_" + std::to_wstring((int)w) + L"x" + std::to_wstring((int)h) + L".png";
    const float was_w = ui::W, was_h = ui::H;
    const BattlePick pick = s_pick;
    const DiscInfo disc = s_disc;
    ui::W = w;
    ui::H = h;
    s_disc.state = 1;
    s_disc.title = L"Team Buddies (Europe)";
    s_disc.detail = L"Team Buddies.cue \u00B7 " + std::wstring(kDiscCode);
    s_page = 3;
    s_pick.type = 0;
    s_pick.map = 6;
    s_pick.toys = kToysMap;
    s_pick.limit = 1;
    s_room = true;
    s_rv = RoomView();
    s_rv.heard = s_rv.host = s_rv.can_start = true;
    s_rv.stage = 4;
    s_rv.code = "KQ7RM";
    s_rv.count = s_rv.slots = 4;
    const char* const names[] = {"Mattia", "LuckyLuca_ITA99", "Snowy", "MoonwalkerWWW15", "Nomescelto", "BuddyMaster2000"};
    for (int k = 0; k < 6; k++) { s_rv.name[k] = names[k]; s_rv.reg[k] = k % 3 != 1; s_rv.ping[k] = k ? 20 + 31 * k : -1; s_rv.device[k] = k == 3 ? tbm::DEVICE_NOT_KNOWN : k % 2 ? tbm::DEVICE_PHONE : tbm::DEVICE_PC; }
    for (int k = 0; k < 4; k++) s_rv.slot[k] = 3;
    room_chat_feed(1, 0, "hi all! ready when you are");
    room_chat_feed(2, 0, "one sec, plugging the pad in");
    room_chat_feed(3, 1, "Wait");
    room_chat_feed(0, 0, "ok, quarry or sphinx?");
    room_chat_feed(4, 0, "quarry please, with the big mega crates in the middle this time");
    room_chat_feed(2, 1, "Go!");
    ui::snapshot(dir + L"launcher_room_host" + tail, draw, 2);
    s_room_tab = 1;
    ui::snapshot(dir + L"launcher_room_host_rules" + tail, draw, 2);
    s_room_tab = 0;
    const bool referee = g_settings.online_referee;
    for (const int advice : {RoomView::ADVICE_OFF, RoomView::ADVICE_ON}) {
        const bool on = advice == RoomView::ADVICE_ON;
        const int ms[] = {advice, on ? 430 : 50, on ? 220 : 390}; // Advice, late without, late with
        std::copy(std::begin(ms), std::end(ms), s_rv.advice);
        g_settings.online_referee = !on;
        if (frame::phone()) s_room_tab = ROOM_CHAT;
        ui::snapshot(dir + (on ? L"launcher_room_advice_on" : L"launcher_room_advice_off") + tail, draw, 2);
    }
    g_settings.online_referee = referee;
    s_rv.advice[0] = RoomView::ADVICE_NONE;
    s_room_tab = ROOM_BATTLE;
    s_pick.map = 49;
    s_rv.count = s_rv.slots = 6;
    s_rv.slot[4] = 3;
    s_rv.slot[5] = 1;
    s_rv.can_start = false;
    s_pick.stars[1] = 2;
    s_pick.stars[4] = 5;
    for (int k = 1; k < 6; k++) s_rv.kick[k] = k;
    ui::snapshot(dir + L"launcher_room_host_six" + tail, draw, 2);
    s_kick_ask = 4;
    ui::snapshot(dir + L"launcher_room_kick" + tail, draw, 20);
    s_kick_ask = 0;
    s_stars_open = true;
    ui::snapshot(dir + L"launcher_room_stars_six" + tail, draw, 2);
    s_stars_open = false;
    s_rv.slot[5] = 3;
    s_rv.host = false;
    s_rv.me = 1;
    const int told[] = {1, 0, 6, 1, kToysMap, 0, 6, 1};
    std::copy(std::begin(told), std::end(told), s_rv.pick);
    s_rv.stars[1] = 2;
    s_rv.stars[4] = 5;
    ui::snapshot(dir + L"launcher_room_guest_six" + tail, draw, 2);
    s_stars_open = true;
    ui::snapshot(dir + L"launcher_room_guest_stars" + tail, draw, 2);
    s_stars_open = false;
    s_rv.pick[0] = 0;
    ui::snapshot(dir + L"launcher_room_guest_wait" + tail, draw, 2);
    s_rv.stage = 7;
    s_rv.error = tbm::KICKED_WORDS;
    ui::snapshot(dir + L"launcher_room_kicked" + tail, draw, 20);
    s_rv.stage = 4;
    s_rv.error.clear();
    s_rv.me = 0;
    s_rv.host = s_rv.between = true;
    s_rv.stage = 0;
    s_rv.players = 6;
    ui::snapshot(dir + L"launcher_room_between" + tail, draw, 2);
    room_chat_feed(-1, 0, "");
    s_room = false;
    s_rv = RoomView();
    community::View me;
    me.signed_in = me.asked = true;
    me.who = L"Mattia";
    me.nick = "Mattia";
    community::feed(me);
    OnlineList l;
    l.state = ONL_OK;
    const struct { const char* code; int players; const char* host; bool reg, can; tbm::Seats seats; uint8_t how_far; const char* country; uint8_t device; } rooms[] = {
        {"KQ7RM", 3, "PlayerOne", true, true, {6, 4, 1}, tbm::FAR_NEAR, "IT", tbm::DEVICE_PC}, {"W2HTC", 2, "LuckyLuca_ITA99", false, true, {4, 2, 0}, tbm::FAR_MIDDLE, "", tbm::DEVICE_PHONE},
        {"B9XNP", 1, "MoonwalkerWWW15", true, true, {6, 12, 5}, tbm::FAR_AWAY, "BR", tbm::DEVICE_PHONE}, {"M4VDJ", 5, "Snowy", true, true, {6, 6, 0}, tbm::FAR_NOT_KNOWN, "", tbm::DEVICE_NOT_KNOWN}, {"H8TWC", 2, "Nomescelto", false, false, {}, tbm::FAR_NOT_KNOWN, "", tbm::DEVICE_NOT_KNOWN}};   // the last: a game that does not say its seats
    for (const auto& r : rooms) {
        OnlineRoom o;
        o.code = r.code;
        o.players = r.players;
        o.seats = r.seats;
        o.how_far = r.how_far;
        o.country = r.country;
        o.device = r.device;
        o.host = r.host;
        o.reg = r.reg;
        o.told = true;
        o.can_join = r.can;
        o.same = r.can ? tbm::SAME_BUILD | tbm::SAME_DISC : tbm::SAME_DISC;
        o.about = tbm::about_make(r.can ? "0.18.1" : "0.17.0", r.can ? 36 : 33, "SCES-02986");
        (r.can ? l.total : l.others)++;
        l.rooms.push_back(o);
    }
    online_list_feed(l);
    s_list_on = true;
    s_ids.proto = 36;
    s_ids.state = 2;
    ui::snapshot(dir + L"launcher_room_list" + tail, draw, 2);
    s_list_on = false;
    s_ids.proto = s_ids.state = 0;
    online_list_feed(OnlineList());
    community::feed(community::View());
    s_pick = pick;
    s_disc = disc;
    ui::W = was_w;
    ui::H = was_h;
}

// TB_LAUNCHER_SHOTS=<dir>: render every page/tab (and an open menu) to PNGs, then exit
void app_shots(const std::wstring& dir) { // dir ends in the separator
    s_shooting = true;
    s_pics_state = 2; // the pictures earlier runs made
    pics_tick({});
    ui::W = kWinW;
    ui::H = kWinH;
    int w = 0, h = 0; // TB_LAUNCHER_SHOTS_SIZE=1600x1000: in a window of that size
    if (const char* z = getenv("TB_LAUNCHER_SHOTS_SIZE"); z && sscanf(z, "%dx%d", &w, &h) == 2) {
        // as a window that fills a screen of that size: with the zoom of the launcher's size (launcher_size), so a 1920x1080
        // TV's picture comes out as on the TV, 1280 x 720 DIPs drawn 1.5 times larger
        if (frame::phone()) { // a phone's, in its own units: 915x412
            const float fit = winsize::phone_zoom((float)w - frame::edges().left - frame::edges().right, (float)h);
            ui::W = (float)w / fit;
            ui::H = (float)h / fit;
        } else {
        float zoom = winsize::fit((float)w, (float)h, 0, 0, g_settings.launcher_size).zoom;
        if (g_settings.launcher_size == LAUNCHER_SIZE_AUTO) zoom = winsize::filled_zoom((float)w, (float)h, zoom);
        ui::W = std::max(kWinW, std::floor((float)w / zoom));
        ui::H = std::max(kWinH, std::floor((float)h / zoom));
        }
    }
    struct S { int page, tab; const wchar_t* name; } list[] = {
        {0, 0, L"story"}, {1, 0, L"settings_graphics"}, {1, 1, L"settings_display"}, {1, 2, L"settings_game"}, {1, 3, L"settings_controls"}, {1, 4, L"settings_buttons"}, {1, TAB_STORY, L"settings_story"},
        {2, 0, L"patch_notes"}, {3, 0, L"online"}, {4, 0, L"maps"}, {5, 0, L"vs_computer"}, {8, 0, L"weapons"}};
    for (auto& s : list) {
        s_page = s.page;
        s_tab = s.tab;
        if (s.page == 4) maps_scan();
        if (s.page == 8) weapons_scan();
        ui::snapshot(dir + L"launcher_" + s.name + L".png", draw, 2);
        shots_keys(dir, s.name);
        ui::close_popup();
        s_picker = s_toys_open = s_stars_open = false;
    }
    { // Story Mode while its game is being made, waiting to be, failed and ready
        const struct { StoryState state; int pct; const wchar_t *error, *name; } story[] = {
            {STORY_MAKING, 42, L"", L"making"}, {STORY_WAITS, 42, L"", L"waits"}, {STORY_FAILED, 0, L"SPACE", L"failed_space"},
            {STORY_FAILED, 0, L"TOOLS", L"failed_tools"}, {STORY_FAILED, 0, L"BUILD", L"failed_build"}, {STORY_READY, 100, L"", L"ready"}};
        const int disc_was = s_disc.state;
        s_disc.state = 1;
        s_page = 0;
        for (const auto& s : story) {
            story_game_pretend(s.state, s.pct, s.error);
            ui::snapshot(dir + L"launcher_story_" + s.name + L".png", draw, 12);
        }
        s_disc.state = disc_was;
    }
    account_shots(dir, draw, s_page);
    { // a registered player's rooms and waiting room
        community::View me;
        me.signed_in = me.asked = true;
        me.who = L"Mattia";
        me.nick = "Mattia";
        community::feed(me);
        s_page = 3;
        OnlineList l;
        l.state = ONL_OK;
        const int disc_was = s_disc.state;
        const auto room = [&](const char* code, int players, const char* host, bool reg, bool can) {
            OnlineRoom r;
            r.code = code;
            r.players = players;
            r.host = host;
            r.reg = reg;
            r.told = true;
            r.can_join = can;
            r.same = can ? tbm::SAME_BUILD | tbm::SAME_DISC : 0;
            r.about = tbm::about_make(can ? "0.18.0" : "0.17.0", can ? 34 : 33, "SCES-02986");
            (can ? l.total : l.others)++;
            l.rooms.push_back(r);
        };
        room("KQ7RM", 3, "PlayerOne", true, true);
        room("W2HTC", 2, "Lucky Luca", false, true);
        room("B9XNP", 1, "Snowy", true, true);
        room("H8TWC", 2, "", false, false);
        online_list_feed(l);
        const std::wstring ver_was = s_version, title_was = s_disc.title;
        s_disc.state = 1;
        s_disc.title = L"Team Buddies";
        s_version = L"0.18.0";
        s_ids.proto = 34;
        ui::snapshot(dir + L"launcher_account_rooms.png", draw, 2);
        s_code = "KQ7";
        shots_keyboard(dir, L"code", ID_ONL_CODE, "dr");
        s_code.clear();
        s_room = true;
        s_rv = RoomView();
        s_rv.heard = s_rv.host = s_rv.can_start = true;
        s_rv.stage = 4;
        s_rv.code = "KQ7RM";
        s_rv.count = 4;
        s_rv.slots = 6;
        const char* const names[] = {"Mattia", "Lucky Luca", "Snowy", "Nomescelto"};
        for (int k = 0; k < 4; k++) { s_rv.slot[k] = 3; s_rv.name[k] = names[k]; s_rv.reg[k] = k == 0 || k == 2; s_rv.ping[k] = k ? 20 + 14 * k : -1; }
        ui::snapshot(dir + L"launcher_account_room6.png", draw, 2);
        s_rv.slots = 4;
        ui::snapshot(dir + L"launcher_account_room4.png", draw, 2);
        s_chat = "See you on the bridge";
        shots_keyboard(dir, L"chat", ID_ONL_CHAT, "ddr");
        shots_keyboard(dir, L"chat_signs", ID_ONL_CHAT, "ddddrc");
        s_chat.clear();
        s_room = false;
        s_rv = RoomView();
        s_disc.state = disc_was;
        s_disc.title = title_was;
        s_version = ver_was;
        s_ids.proto = 0;
        online_list_feed(OnlineList());
        community::feed(community::View());
    }
    s_page = 6;
    { // with two maps made here and two got from there
        const std::vector<MapRow> maps = s_maps;
        const int disc_was = s_disc.state;
        s_disc.state = 1;
        for (const auto& [id, n, base] : {std::tuple{L"Red Quarry", L"Red Quarry", 6}, {L"snow-fort", L"Snow Fort", 17}, {L"pyramid-rush", L"Pyramid Rush", 8}, {L"lava-lanes", L"Lava Lanes", 0}}) {
            MapRow m;
            m.ok = true;
            m.id = id;
            m.name = n;
            m.author = base == 8 ? L"Alan" : base ? L"Buddy" : L"Marta";
            m.modes = L"Death Match";
            m.made_from = map_name(base);
            m.base_map = base;
            m.changed = m.dates.made = plat::now_seconds() - (base + 1) * 7000;
            s_maps.push_back(m);
        }
        maps_order();
        for (const char* k : {"pyramid-rush", "lava-lanes"}) community::feed_got(k);
        community_shots(dir, draw);
        s_page = 4;
        s_maps_show = 1;
        ui::snapshot(dir + L"launcher_maps_downloaded.png", draw, 2);
        s_maps_show = 0;
        s_maps = maps;
        s_disc.state = disc_was;
    }
    { // the ONLINE page's waiting room, as a game in the background would send it
        s_page = 3;
        s_room = true;
        s_rv = RoomView();
        s_rv.heard = true;
        s_rv.stage = 4;
        s_rv.host = true;
        s_rv.can_start = true;
        s_rv.code = "XNBH7";
        s_rv.count = 3;
        s_rv.slots = 6;
        s_rv.slot[0] = 3; s_rv.slot[1] = 3; s_rv.slot[2] = 1;
        s_rv.ping[1] = 34; s_rv.ping[2] = 81;
        ui::snapshot(dir + L"launcher_online_room.png", draw, 2);
        s_rv.code.clear(); // the same without the match server
        s_rv.error = "the matchmaking server did not answer";
        s_rv.count = 1;
        s_rv.can_start = false;
        s_rv.slot[1] = s_rv.slot[2] = 0;
        ui::snapshot(dir + L"launcher_online_room_no_server.png", draw, 2);
        s_room = false;
        s_rv = RoomView();
    }
    { // players the server says this game can't meet (OTHERS): the list's note, then alone in a Quick Match
        const int update = s_update;
        const std::wstring tag = s_update_tag;
        s_update_tag = L"0.13.0";
        OnlineList l;
        l.state = ONL_OK;
        struct N { const wchar_t* name; int build, disc, both, upd; } notes[] = {
            {L"version", 2, 0, 0, UPD_IDLE}, {L"version_newer", 1, 0, 0, UPD_AVAILABLE},
            {L"version_older", 3, 0, 0, UPD_LATEST},
            {L"disc", 0, 1, 0, UPD_IDLE}, {L"region", 0, 0, 2, UPD_IDLE}, {L"region_newer", 0, 0, 2, UPD_AVAILABLE}};
        s_page = 3;
        for (const N& n : notes) {
            l.other_build = n.build;
            l.other_disc = n.disc;
            l.other_both = n.both;
            s_update = n.upd;
            online_list_feed(l);
            s_list_on = true; // the page leaves the fed list alone
            ui::snapshot(dir + L"launcher_online_others_" + n.name + L".png", draw, 2);
        }
        l.total = 1;
        l.rooms.push_back({"KQ7RM", 2});
        l.other_build = 2;
        l.other_disc = l.other_both = 0;
        s_update = UPD_IDLE;
        online_list_feed(l);
        ui::snapshot(dir + L"launcher_online_others_rooms.png", draw, 2);
        { // a server that says what each room runs
            const uint8_t none = 0, build = tbm::SAME_BUILD, disc = tbm::SAME_DISC;
            const auto room = [&](const char* code, int players, uint8_t same, const char* v, int proto, const char* d) {
                OnlineRoom r;
                r.code = code;
                r.players = players;
                r.told = true;
                r.same = same;
                r.can_join = same == (build | disc);
                r.about = tbm::about_make(v, (uint16_t)proto, d);
                (r.can_join ? l.total : l.others)++;
                l.rooms.push_back(r);
            };
            const std::wstring had = s_version;
            s_version = L"0.16.0";
            s_ids.proto = 32;
            const std::string here = plat::to_utf8(kDiscCode);
            const char* const there = "SLUS-00869"; // a 0.17.0 host's
            l = OnlineList();
            l.state = ONL_OK;
            room("KQ7RM", 3, build | disc, "0.16.0", 32, here.c_str());
            room("B2XNP", 4, none, "0.16.0", 32, there);
            room("H8TWC", 2, disc, "0.17.0", 33, here.c_str());
            room("M4VDJ", 1, none, "0.17.0", 33, there);
            room("R9ESA", 1, disc, "", 0, "");
            online_list_feed(l);
            ui::snapshot(dir + L"launcher_online_rooms_all.png", draw, 2);
            s_rooms_scroll = 1000;
            ui::snapshot(dir + L"launcher_online_rooms_all_end.png", draw, 2);
            s_rooms_scroll = 0;
            { // hosts of the version after this one, which is out, and of the one before
                const OnlineList all = l;
                const std::wstring tag = s_update_tag;
                s_version = L"0.20.0-beta3";
                s_ids.proto = 175;
                s_update = UPD_AVAILABLE;
                s_update_tag = L"0.20.0-beta4";
                l = OnlineList();
                l.state = ONL_OK;
                room("KQ7RM", 3, build | disc, "0.20.0-beta3", 175, here.c_str());
                room("H8TWC", 2, disc, "0.20.0-beta4", 175, here.c_str());
                room("R9ESA", 1, disc, "0.19.1", 37, here.c_str());
                online_list_feed(l);
                ui::snapshot(dir + L"launcher_online_rooms_update.png", draw, 2);
                l = all;
                s_update = UPD_IDLE;
                s_update_tag = tag;
                s_version = L"0.16.0";
                s_ids.proto = 32;
            }
            l.rooms.erase(l.rooms.begin(), l.rooms.begin() + 3);
            l.total = 0;
            l.others = 2;
            online_list_feed(l);
            ui::snapshot(dir + L"launcher_online_rooms_none.png", draw, 2);
            s_room = true;
            s_rv = RoomView();
            s_rv.heard = s_rv.quick = s_rv.host = true;
            s_rv.stage = 4;
            s_rv.count = 1;
            s_rv.slot[0] = 2;
            ui::snapshot(dir + L"launcher_online_quick_rooms.png", draw, 2);
            s_room = false;
            s_version = had;
        }
        s_room = true;
        s_rv = RoomView();
        s_rv.heard = true;
        s_rv.stage = 4;
        s_rv.host = true;
        s_rv.quick = true;
        s_rv.code = "TW4HB";
        s_rv.count = 1;
        s_rv.slots = 6;
        s_rv.slot[0] = 2;
        ui::snapshot(dir + L"launcher_online_quick_others.png", draw, 2);
        l = OnlineList();
        l.state = ONL_OK;
        online_list_feed(l);
        ui::snapshot(dir + L"launcher_online_quick_alone.png", draw, 2);
        online_list_stop();
        s_list_on = false;
        s_room = false;
        s_rv = RoomView();
        s_update = update;
        s_update_tag = tag;
    }
    { // the solo room before its game has told the battles, then with them, and the map picker
        s_page = 5;
        s_room = true;
        s_rv = RoomView();
        s_rv.heard = s_rv.host = s_rv.can_start = s_rv.solo = true;
        s_rv.stage = 4;
        s_rv.count = 1;
        s_pics_state = 1;
        ui::snapshot(dir + L"launcher_solo_reading.png", draw, 2);
        room_battles_feed("TBMAPS 1 0:0/2,1/2;6:0/4,1/4;8:0/4,1/4;11:0/4,1/4;17:0/4,1/4;21:0/3,1/3;25:0/4,1/4;31:0/4,1/4;"
                          "34:4/2;35:3/4;36:3/4;37:3/4;38:2/4;39:2/4;40:2/4;41:2/4;42:4/2;43:4/2;44:4/2;45:3/4;46:1/4;47:1/4;48:1/4;49:1/6;50:1/12;");
        room_battles_feed("TBTEXT 1 limits=INFINITE|SHORT|MEDIUM|LONG|POINTS toys=WORLD1|WORLD2|WORLD3|WORLD4|WORLD5|WORLD6|WORLD7|"
                          "WORLD8|FLAME|LIGHTNING|GRENADES1|GRENADES2|HEAVY1|HEAVY2|ROCKETS|HOMING|LASERS|BEAMS|MINES|"
                          "DEATH_RAY|SPECIAL|ALL|NONE|BRAWL|SHOTGUNS seconds=0|300|600|900|0 points=0|3|100|5");
        { // toys made up here, not a disc's
            std::string sets, names;
            for (int i = 0; i < 25; i++) {
                for (int t : {37 + i % 7, 112 + i % 7, 38 + i % 5, 120 + i % 9, 28, 104, 46 + i % 3, 126, 33, 108, 2 + i % 3, 14}) sets += std::to_string(t) + ",";
                sets.back() = i < 24 ? '|' : ';';
            }
            for (int t = 0; t < 180; t++) names += (t ? "|" : "") + std::string(t < 28 ? "1" : t < 36 || (t > 103 && t < 112) ? "3" : "2") + "TOY " + std::to_string(t);
            room_battles_feed(("TBTOYS 1 " + sets + "0:0;6:1;48:1;49:42,117,39,113,28,104,40,114,30,106,9,26").c_str());
            room_battles_feed(("TBNAMES 1 " + names).c_str());
            for (const char* real : {"TBNAMES 1 ", "TBFACTS 1 "})   // the real ones, if a game has made the pictures here
                if (const size_t at = s_battle_lines.find(real); at != std::string::npos)
                    room_battles_feed(s_battle_lines.substr(at, s_battle_lines.find('\n', at) - at).c_str());
        }
        room_battles_feed("TBBUDDIES 1 49:5;");
        room_battles_feed("TBPACKS 1 48=Flat_Quarry/test.big-flat-quarry|49=Red_Quarry/test.red-quarry|50=Twelve_Forts/test.twelve-forts|");
        s_page = 5;
        s_room = true;
        s_rv = RoomView();
        s_rv.heard = true;
        s_rv.stage = 4;
        s_rv.host = true;
        s_rv.can_start = true;
        s_rv.solo = true;
        s_rv.count = 1;
        s_pick.map = 49;
        s_pics_state = 2; // the pictures earlier runs made (no game is run here)
        pics_tick({});
        seat_shots(dir, 1100, 760);
        ui::snapshot(dir + L"launcher_solo.png", draw, 2);
        shots_keys(dir, L"solo");
        s_rv.pads = 1;
        s_solo_humans = 2;
        s_solo_cpus = 0;
        ui::snapshot(dir + L"launcher_solo_friend.png", draw, 2);
        s_solo_cpus = 4;
        s_pick.map = 49;
        s_rv.pads = 4;
        ui::snapshot(dir + L"launcher_solo_six.png", draw, 2);
        s_solo_cpus = 10;
        s_pick.map = 50;
        s_pick.stars[2] = 1;
        s_pick.stars[11] = 4;
        ui::snapshot(dir + L"launcher_solo_twelve.png", draw, 2);
        s_stars_open = true;
        ui::snapshot(dir + L"launcher_stars_twelve.png", draw, 2);
        s_stars_open = false;
        stars_none();
        s_pick.map = 49;
        s_rv.pads = 4;
        s_solo_humans = 3;
        s_solo_cpus = -1;
        ui::snapshot(dir + L"launcher_solo_three.png", draw, 2);
        const bool was_room = s_room;
        const RoomView was_view = s_rv;
        s_room = false;
        s_back_ask = true;
        ui::snapshot(dir + L"launcher_go_back.png", draw, 12);
        s_back_ask = false;
        const int was_page = s_page;
        s_page = 3;
        s_room = s_room_back = true;
        s_rv = RoomView();
        s_rv.heard = true;
        s_rv.stage = 1;
        ui::snapshot(dir + L"launcher_going_back.png", draw, 2);
        s_rv.stage = 7;
        s_rv.error = "The match is over, or your place in it is gone.";
        ui::snapshot(dir + L"launcher_going_back_over.png", draw, 2);
        s_room_back = false;
        s_rv = was_view;
        s_page = was_page;
        s_room = was_room;
        s_solo_humans = 1;
        std::vector<int> all;
        for (int m : {0, 6, 8, 11, 17, 21, 25, 31, 46, 47, 48, 49, 50}) all.push_back(m);
        picker_open(all, &s_pick.map);
        ui::snapshot(dir + L"launcher_map_picker.png", draw, 2);
        shots_keys(dir, L"map_picker");
        { // further down, the player's own: the newest first, then by name
            const std::vector<MapRow> maps = s_maps;
            const int had = g_settings.maps_order;
            s_maps.clear();
            for (const auto& [id, n, hours] : {std::tuple{L"test.big-flat-quarry", L"Flat Quarry", 50}, {L"test.red-quarry", L"Red Quarry", 1}, {L"test.twelve-forts", L"Twelve Forts", 9}}) {
                MapRow m;
                m.ok = true;
                m.id = id;
                m.name = n;
                m.changed = m.dates.made = plat::now_seconds() - hours * 3600;
                s_maps.push_back(m);
            }
            for (const bool by_name : {false, true}) {
                g_settings.maps_order = by_name ? MAPS_BY_NAME : MAPS_BY_CREATION;
                maps_order();
                s_picker_scroll = 10000;
                ui::snapshot(dir + (by_name ? L"launcher_map_picker_by_name.png" : L"launcher_map_picker_newest.png"), draw, 2);
            }
            g_settings.maps_order = had;
            s_maps = maps;
        }
        s_picker = false;
        s_toys_open = true;
        ui::snapshot(dir + L"launcher_toys_picker.png", draw, 2);
        shots_keys(dir, L"toys_picker");
        set_open_new(toys_of(0, s_pick.map));   // a set of the player's own, and what one of its piles can build
        ui::snapshot(dir + L"launcher_toys_set.png", draw, 2);
        s_set_slot = 2;
        ui::snapshot(dir + L"launcher_toys_set_choose.png", draw, 2);
        s_set_scroll = 0;
        s_set_told = 121;
        ui::snapshot(dir + L"launcher_toys_set_told.png", draw, 2);
        s_set_told = 105;
        s_set_find = "AUT";
        ui::snapshot(dir + L"launcher_toys_set_find.png", draw, 2);
        s_set_find.clear();
        s_set_slot = -1;
        s_set_pads = 1;
        ui::snapshot(dir + L"launcher_toys_set_big.png", draw, 2);
        s_set_slot = 12;
        ui::snapshot(dir + L"launcher_toys_set_big_choose.png", draw, 2);
        s_set_open = false;
        s_toys_open = false;
        s_page = 8;
        for (s_weapons_tab = 0; s_weapons_tab < 2; s_weapons_tab++)
            ui::snapshot(dir + (s_weapons_tab ? L"launcher_weapons_sets.png" : L"launcher_weapons_list.png"), draw, 2);
        s_weapons_tab = 0;
        s_page = 5;
        s_pick.stars[1] = 3;
        s_stars_open = true;
        ui::snapshot(dir + L"launcher_stars_solo.png", draw, 2);
        s_stars_open = false;
        s_pick.stars[1] = 0;
        s_page = 3; // a room online with computer teams beside its players, as its host sees it
        s_rv.solo = false;
        s_rv.code = "XNBH7";
        s_rv.count = 3;
        s_rv.slots = 4;
        s_rv.slot[0] = s_rv.slot[1] = s_rv.slot[2] = 3;
        s_room_cpus = 1;
        ui::snapshot(dir + L"launcher_online_room_cpus.png", draw, 2);
        s_room_cpus = 0;
        s_room = false;
        s_rv = RoomView();
        room_shots(dir, ui::W, ui::H);
        if (!w) room_shots(dir, winsize::kOpenW, winsize::kOpenH);
    }
    s_notes_scroll = 400; // the patch notes further down (snapshots step a whole second, so the scroll is there)
    ui::snapshot(dir + L"launcher_patch_notes_scrolled.png", draw, 2);
    s_notes_scroll = 0;
    { // the Maps page: three maps and one left out, the editor at work, open, failed; no maps
        const DiscInfo disc = s_disc;
        const std::vector<MapRow> maps = s_maps;
        s_disc = DiscInfo();
        s_disc.state = 1;
        s_disc.title = L"Team Buddies (Europe)";
        s_disc.detail = L"Team Buddies.cue \u00B7 " + std::wstring(kDiscCode);
        s_page = 4;
        s_maps.clear();
        ui::snapshot(dir + L"launcher_maps_none.png", draw, 2);
        for (const wchar_t* n : {L"Red Quarry", L"Flat Quarry", L"Big Flat Quarry"}) {
            MapRow m;
            m.ok = true;
            m.name = n;
            m.author = L"Buddy";
            m.modes = L"Death Match";
            m.made_from = L"Quarrelsome Quarry";
            m.dates.made = plat::now_seconds() - 200 - 40000 * (long long)s_maps.size();
            m.changed = m.dates.made + (s_maps.size() == 1 ? 40100 : 100);
            m.dates.played = s_maps.size() == 2 ? plat::now_seconds() - 5000 : 0;
            s_maps.push_back(m);
        }
        MapRow bad;
        bad.name = L"broken.tbmap";
        bad.err = L"not a .tbmap package";
        s_maps.push_back(bad);
        s_maps[1].host = true;
        ui::snapshot(dir + L"launcher_maps_list.png", draw, 2);
        {
            const int had = g_settings.maps_order;
            for (const auto& [order, name] : {std::pair{MAPS_BY_CHANGE, L"change"}, {MAPS_BY_PLAY, L"play"}, {MAPS_BY_NAME, L"name"}}) {
                g_settings.maps_order = order;
                maps_order();
                ui::snapshot(dir + L"launcher_maps_by_" + name + L".png", draw, 2);
            }
            g_settings.maps_order = had;
            maps_order();
        }
        s_maps_confirm = 0;
        ui::snapshot(dir + L"launcher_maps_remove.png", draw, 2);
        s_maps_confirm = -1;
        s_ed_map_name = L"Red Quarry";
        s_ed = ED_RUNNING;
        ui::snapshot(dir + L"launcher_maps_editor_open.png", draw, 2);
        s_ed = ED_INSTALLING;
        s_ed_step = L"Getting the level editor";
        s_ed_progress.phase = UPH_DOWNLOAD;
        s_ed_progress.done = 19084083;
        s_ed_progress.total = 42047897;
        ui::snapshot(dir + L"launcher_maps_editor_download.png", draw, 12);
        s_ed = ED_PREPARING;
        s_ed_share = 0.4f;
        s_ed_step = L"Getting the levels ready";
        ui::snapshot(dir + L"launcher_maps_editor_prepare.png", draw, 12);
        s_ed = ED_FAILED;
        s_ed_err = L"The editor couldn't get the levels ready: No space left on device";
        ui::snapshot(dir + L"launcher_maps_editor_failed.png", draw, 2);
        s_ed = ED_IDLE;
        s_ed_share = -1;
        s_page = 0;
        ui::snapshot(dir + L"launcher_story_disc.png", draw, 2);
        s_page = 5;
        ui::snapshot(dir + L"launcher_vs_computer_disc.png", draw, 2);
        { // a PC that can't draw the battles: said on their page, after another try, then in the page's head; and a card that stopped
            graphics_check_set(GRAPHICS_MISSING);
            ui::snapshot(dir + L"launcher_no_graphics.png", draw, 12);
            graphics_notice_close();
            ui::snapshot(dir + L"launcher_no_graphics_offline.png", draw, 2);
            const Settings had = g_settings;
            const int page = s_page;
            g_settings.guest = true;
            g_settings.nickname = "Marco";
            s_page = 3;
            ui::snapshot(dir + L"launcher_no_graphics_online.png", draw, 2);
            s_page = page;
            g_settings = had;
            graphics_check_set(GRAPHICS_FINE);
            graphics_notice_game_ended(EXIT_GRAPHICS_LOST);
            ui::snapshot(dir + L"launcher_graphics_lost.png", draw, 12);
            graphics_notice_close();
        }
        { // the story in HD: its page, and its tab without what is for the original look
            const Settings had = g_settings;
            const int tab = s_tab;
            g_settings.story_hd = true;
            s_page = 0;
            ui::snapshot(dir + L"launcher_story_hd.png", draw, 60);
            s_page = 1;
            s_tab = TAB_STORY;
            ui::snapshot(dir + L"launcher_settings_story_hd.png", draw, 60);
            s_tab = tab;
            g_settings = had;
        }
        s_page = 3;
        ui::snapshot(dir + L"launcher_online_disc.png", draw, 2);
        s_maps = maps;
        s_disc = disc;
    }
    { // with the CD or without: the question, after a CD that is gone, the files to look for, one that isn't it, the CD there
        const DiscInfo disc = s_disc;
        disc_question_open(false, L"");
        ui::snapshot(dir + L"launcher_cd_ask.png", draw, 2);
        ui::move(ui::MV_NEXT);
        ui::move(ui::MV_RIGHT);
        ui::snapshot(dir + L"launcher_cd_ask_keys.png", draw, 4);
        ui::mouse_in_use();
        disc_question_open(false, T(L"Disc image not found") + std::wstring(L": D:\\Games\\Team Buddies\\Team Buddies.cue"));
        ui::snapshot(dir + L"launcher_cd_ask_gone.png", draw, 2);
        disc_question_refused(L"", L"");
        ui::snapshot(dir + L"launcher_cd_find.png", draw, 2);
        s_disc.state = 2;
        disc_problem(T(kOldDiscTitle), old_disc_detail(k_old_discs[0]) + L".");
        ui::snapshot(dir + L"launcher_cd_find_refused.png", draw, 2);
        disc_question_found();
        ui::snapshot(dir + L"launcher_cd_found.png", draw, 2);
        disc_question_open(true, L"");
        ui::snapshot(dir + L"launcher_cd_already.png", draw, 2);
        disc_question_close();
        s_disc = disc;
    }
    { // the problem reports: the question, the last report, none yet
        problem_question_open();
        ui::snapshot(dir + L"launcher_reports_ask.png", draw, 2);
        ui::move(ui::MV_NEXT);
        ui::snapshot(dir + L"launcher_reports_ask_keys.png", draw, 3);
        ui::mouse_in_use();
        problem_question_close();
        last_report_open(R"json({"format": 1, "kind": "slow", "where": "Example Graphics 600", "version": "0.20.0", "game": "battles", "system": "Windows 11 (26100)",
            "cpu": "Example Processor 5", "threads": 12, "ram_mb": 16087, "gpu": "Example Graphics 600", "gpu_driver": "32.0.15", "gpu_api": "DX12", "vram_mb": 4096,
            "window": "1920x1080", "map": "8", "fps": 31.5, "fps_wanted": 60, "low_seconds": 48, "log": "starting game\npace: 49.7520 Hz (the game's own rate)\nquit\n"})json", true);
        ui::snapshot(dir + L"launcher_reports_last.png", draw, 2);
        last_report_open("", true);
        ui::snapshot(dir + L"launcher_reports_none.png", draw, 2);
        last_report_close();
    }
    { // the Story Mode page's other faces: no disc, another game, the game running, a controller
        const DiscInfo disc = s_disc;
        const std::vector<std::wstring> pads = s_pads;
        s_page = 0;
        s_disc = DiscInfo();
        ui::snapshot(dir + L"launcher_story_nodisc.png", draw, 2);
        s_disc.state = 2;
        s_disc.title = L"Not Team Buddies";
        s_disc.detail = L"Other Game.cue \u00B7 the port needs SCES-02986";
        ui::snapshot(dir + L"launcher_story_othergame.png", draw, 2);
        s_disc.old = true;
        s_disc.title = T(kOldDiscTitle);
        for (const OldDisc& d : k_old_discs) {
            s_disc.detail = old_disc_detail(d);
            ui::snapshot(dir + (&d == k_old_discs ? L"launcher_story_usa.png" : L"launcher_story_sces01923.png"), draw, 2);
        }
        s_disc = disc;
        s_game = true;
        ui::snapshot(dir + L"launcher_story_running.png", draw, 2);
        s_game = false;
        s_pads = {L"Xbox Wireless Controller"};
        ui::snapshot(dir + L"launcher_story_pad1.png", draw, 2);
        s_page = 5; // and Offline Battle with three
        s_pads = {L"Xbox Wireless Controller", L"DualSense Wireless Controller", L"8BitDo Pro 2"};
        ui::snapshot(dir + L"launcher_offline_pad3.png", draw, 2);
        s_page = 0;
        s_pads = pads;
    }
    // the update check's answers (no network here: the states are set directly)
    s_page = 0;
    s_update_tag = L"9.9.9";
    s_update_error = L"The release's signature is not valid";
    struct U { int state, phase; const wchar_t* name; } updates[] = {
        {UPD_CHECKING, 0, L"update_checking"}, {UPD_LATEST, 0, L"update_latest"}, {UPD_FAILED, 0, L"update_failed"},
        {UPD_AVAILABLE, 0, L"update_available"}, {UPD_INSTALLING, UPH_DOWNLOAD, L"update_downloading"},
        {UPD_INSTALLING, UPH_CHECK, L"update_installing"}, {UPD_RESTARTING, 0, L"update_restarting"}, {UPD_INSTALL_FAILED, 0, L"update_install_failed"}};
    for (auto& u : updates) {
        s_update = u.state;
        s_progress.phase = u.phase;
        s_progress.done = 4404019;
        s_progress.total = 9856000;
        ui::snapshot(dir + L"launcher_" + u.name + L".png", draw, 12); // the progress bar eases in
    }
    // the pop-up: notes from a sample release, its focus ring, the notes scrolled to
    // the end, none at all
    s_update = UPD_AVAILABLE;
    s_update_raw_tag = L"v9.9.9";
    const std::string release =
        "## 9.9.9 - 2026-12-01\r\n\r\n"
        "### Added\r\n- **Four Fords**, a new Death Match map: four islands and two streams, for 2-6 players "
        "online ([how to play](https://example.invalid/fords)).\r\n- Custom buttons: any key or controller "
        "button on each `PlayStation` button.\xe2\x80\x8b\r\n  The game's prompts show the keys you chose.\r\n"
        "- Capture with 5 or 6 players online.<br>\r\n\r\n### Fixed\r\n- Online: the radar map is back, "
        "without the other players' buddies.\r\n- The launcher asks when a new version is out.\r\n"
        "- A \"quoted\" note, a backslash \\ and \xc3\xa9t\xc3\xa9 \xe2\x80\x94 all as text.\r\n\r\n---\r\n"
        "\r\n> Thanks to everyone who tested the online party screens.\r\n";
    s_update_notes = plat::from_utf8(upd::release_notes(release, 4096));
    update_dialog_open();
    ui::snapshot(dir + L"launcher_update_dialog.png", draw, 3);
    ui::move(ui::MV_NEXT);
    ui::move(ui::MV_LEFT);
    ui::snapshot(dir + L"launcher_update_dialog_focus.png", draw, 4);
    ui::mouse_in_use();
    s_dlg_scroll = 10000;
    ui::snapshot(dir + L"launcher_update_dialog_scrolled.png", draw, 3);
    s_update_notes.clear();
    update_dialog_open();
    ui::snapshot(dir + L"launcher_update_dialog_plain.png", draw, 3);
    // the CHANGELOG at the release's tag: the versions since this one (9.9.7 here), Unreleased left out
    const std::wstring had = s_version;
    s_version = L"9.9.7";
    const std::string changelog =
        "# Changelog\r\n\r\n## Unreleased\r\n\r\n### Added\r\n- Not out yet.\r\n\r\n"
        "## 9.9.9 - 2026-12-01\r\n\r\n### Added\r\n- **Four Fords**, a new Death Match map: four islands and two "
        "streams.\r\n- Custom buttons: any key or controller button on each `PlayStation` button.\r\n\r\n"
        "### Fixed\r\n- Online: the radar map is back, without the other players' buddies.\r\n\r\n"
        "## 9.9.8 - 2026-11-28\r\n\r\n### Fixed\r\n- The launcher asks when a new version is out.\r\n"
        "- Capture with 5 or 6 players online.\r\n\r\n"
        "## 9.9.7 - 2026-11-25\r\n\r\n### Added\r\n- Installed already: not shown.\r\n";
    s_update_notes =
        plat::from_utf8(upd::changelog_notes(changelog, s_version, s_update_raw_tag, upd::kChangelogBytes));
    update_dialog_open();
    ui::snapshot(dir + L"launcher_update_dialog_changelog.png", draw, 3);
    s_version = had;
    dlg_close();
    s_update_raw_tag.clear();
    s_update_notes.clear();
    s_update = UPD_IDLE;
    // TB_UPDATE_LIVE: also ask GitHub for real (the same request the launcher makes when it opens)
    if (getenv("TB_UPDATE_LIVE")) {
        update_checked(run_check()); // on this thread: the answer goes straight in
        ui::snapshot(dir + L"launcher_update_live.png", draw, 2);
    }
    // Display set to Fullscreen: the screen's resolutions
    s_page = 1;
    s_tab = 1;
    const int display = g_settings.display;
    g_settings.display = DISPLAY_FULLSCREEN;
    ui::close_popup();
    ui::snapshot(dir + L"launcher_settings_display_fullscreen.png", draw, 2);
    // Resolution set to the screen's (Display still Fullscreen)
    const int scale = g_settings.scale;
    g_settings.scale = SCALE_SCREEN;
    s_tab = 0;
    ui::snapshot(dir + L"launcher_settings_graphics_screen.png", draw, 2);
    // the menus open: press and release on the field, then draw the menu
    static int step, menu_id;
    struct M { int tab, id; const wchar_t* name; bool screen; } menus[] = {
        {0, ID_SCALE, L"menu"}, {0, ID_AA, L"menu_aa"}, {0, ID_FRAMERATE, L"menu_framerate"}, {1, ID_FSRES, L"menu_screen_res"}, {1, ID_LAUNCHER_SIZE, L"menu_launcher_size"},
        {0, ID_SCALE, L"menu_scale_screen", true}};
    for (auto& m : menus) {
        ui::close_popup();
        g_settings.scale = m.screen ? SCALE_SCREEN : scale;
        s_tab = m.tab;
        step = 0;
        menu_id = m.id;
        ui::snapshot(dir + L"launcher_" + m.name + L".png", [] {
            Rc r = ui::last_rect(menu_id);
            ui::in.mx = r.x + r.w / 2;
            ui::in.my = r.y + r.h / 2;
            ui::in.pressed = step == 1;
            ui::in.down = step == 1;
            ui::in.released = step == 2;
            step++;
            draw();
        }, 4);
    }
    g_settings.scale = scale;
    g_settings.display = display;
    // the Buttons tab: a key slot waiting for its key, then the controller's side with a menu open
    ui::close_popup();
    s_page = 1;
    s_tab = 4;
    s_bind_dev = 0;
    s_cap_action = BA_CIRCLE;
    s_cap_slot = 1;
    ui::snapshot(dir + L"launcher_settings_buttons_wait.png", draw, 2);
    s_cap_action = -1;
    s_bind_dev = 1;
    ui::snapshot(dir + L"launcher_settings_buttons_pad.png", draw, 2);
    step = 0;
    menu_id = ID_BIND + BA_START * 8 + 4;
    ui::snapshot(dir + L"launcher_settings_buttons_pad_menu.png", [] {
        Rc r = ui::last_rect(menu_id);
        ui::in.mx = r.x + r.w / 2;
        ui::in.my = r.y + r.h / 2;
        ui::in.pressed = step == 1;
        ui::in.down = step == 1;
        ui::in.released = step == 2;
        step++;
        draw();
    }, 4);
    ui::close_popup();
    s_bind_dev = 0;
}

// ---------------------------------------------------------------- the platform layer's calls
static std::wstring folder(std::wstring d) {
    while (d.size() > 1 && (d.back() == L'/' || d.back() == L'\\')) d.pop_back();
    return d + plat::kSep;
}

// the one of the player's computer, of those the game has: Settings::language
static int system_language() {
    int language = 0, count = 0;
    if (SDL_Locale** locales = SDL_GetPreferredLocales(&count)) {
        const std::string first = count ? locales[0]->language : "";
        language = first == "it" ? 1 : first == "es" ? 2 : 0;
        SDL_free(locales);
    }
    return language;
}

static EarlierInstall s_taken_over; // for app_start, once there is a window to say it in

void app_init(const AppStart& st) {
    s_dir = st.dir;
    s_ini = st.ini;
    s_saves_root = st.card_dir.empty() ? s_dir + L"savedata" + plat::kSep : folder(st.card_dir);
    s_saves = s_saves_root + kDiscCode + plat::kSep;
    s_legacy = st.card_dir.empty() ? s_dir + L"memcards" + plat::kSep : folder(st.card_dir);
    s_cleanup_tries = st.updated ? 8 : 0;
    s_taken_over = earlier_install_take_over(fs_path(st.dir));
    settings_load(s_ini);
    if (!g_settings.language_chosen) g_settings.language = system_language();
    if (!g_settings.aa_chosen) { // once: the HD look's shapes are all edges
        if (g_settings.anti_aliasing == AA_OFF) g_settings.anti_aliasing = recommended_aa();
        g_settings.aa_chosen = true;
    }
    load_notes();
    // test harness: pretend to be another version; install what the check finds, then close
    if (const char* v = getenv("TB_UPDATE_VERSION")) s_version = plat::from_utf8(v);
    s_update_auto = getenv("TB_UPDATE_AUTO") != nullptr;
    // test harness: TB_UPDATE_POPUP=update|later|skip answers the pop-up once; only against a test server
    // (TB_UPDATE_SERVER=http://127.0.0.1:<port>, the update code's rule), so a real check never acts on it
    if (const char* p = getenv("TB_UPDATE_POPUP")) {
        const char* srv = getenv("TB_UPDATE_SERVER");
        const std::string pre = "http://127.0.0.1:";
        const int port = srv && std::string(srv).rfind(pre, 0) == 0 ? atoi(srv + pre.size()) : 0;
        const std::string v = p;
        const int which = v == "update" ? DLG_UPDATE : v == "later" ? DLG_LATER : v == "skip" ? DLG_SKIP : -1;
        if (port > 0 && port <= 65535 && which >= 0) s_dlg_test = which;
        else update_log(L"popup: TB_UPDATE_POPUP ignored (update, later or skip, with TB_UPDATE_SERVER)");
    }
    pads_have(true);
    buddy_voices_init(s_dir);
    story_game_init(s_dir);
    graphics_check_init(online_changed);
    map_dates::load(maps_dir());
    use_language();
    community::init(community_files(), [] { plat::post(MSG_ONLINE, 0); });
    problem_reports::init(s_dir, plat::to_utf8(s_version), [] { plat::post(MSG_ONLINE, 0); });
}

void app_start() {
    back_ask_look();
    disc_question_ask();
    problem_question_ask();
    problem_reports::look_back(); // before another game writes over what this one left
    if (s_taken_over == EARLIER_COPIED) snack(T(L"Your saves, maps and settings are here too. The version you had stays as it was."));
    if (s_taken_over == EARLIER_FAILED) snack(T(L"Some saves or maps couldn't be copied from the version you had. Free disk space, then open this again."));
    if (frame::phone()) {} // its Discord takes no status from other apps
    else if (getenv("TB_DISCORD_PIPE") || !(getenv("TB_INI") || getenv("TB_HIDDEN"))) { // as the game: test runs leave the real one alone
        s_since = plat::now_seconds();
        discord_ipc_start(s_since);
        discord_follow();
    }
    plat::set_timer(TIMER_MUSIC, 300);
    plat::set_timer(TIMER_PAD, 33);
    plat::set_timer(TIMER_POLL, 1500); // controllers and memory cards (and the files an update left)
    // test harness: TB_EDITOR_TEST=new:<map> (the Maps page's From a game map on one of the game's maps), empty (From scratch), random (Random), ai (With AI) or a .tbmap
    // (Edit on it)
    if (const char* t = getenv("TB_EDITOR_TEST")) {
        s_ed_test = true;
        s_page = 4;
        const std::string a = t;
        if (a.compare(0, 4, "new:") == 0) ed_new_map(atoi(a.c_str() + 4));
        else if (a == "empty") ed_new_empty();
        else if (a == "random") ed_new_random();
        else if (a == "ai") ed_new_ai();
        else ed_open({"--import", a}, plat::from_utf8(a));
    }
    if (s_cleanup_tries) { // started by the launcher that installed this one
        update_log(L"started after the update: %ls", s_version.c_str());
        snack(TF(L"Updated to version {0}.", {s_version}));
        cleanup_tick();
    } else {
        update_cleanup(s_dir); // what an interrupted install left
        if (!frame::phone() && (g_settings.check_updates || s_update_auto)) check_updates(true); // an app is updated by installing the new one
    }
}

void app_draw() { draw(); }

#ifndef _WIN32
void app_fullscreen(bool on) {
    if (g_settings.launcher_fullscreen != on) {
        g_settings.launcher_fullscreen = on;
        save();
    }
    plat::fullscreen(on);
}
#endif

void app_window_size(int w, int h, bool maximized) {
    Settings& s = g_settings;
    if (maximized) { w = s.launcher_width; h = s.launcher_height; }
    if (s.launcher_width == w && s.launcher_height == h && s.launcher_maximized == maximized) return;
    s.launcher_width = w;
    s.launcher_height = h;
    s.launcher_maximized = maximized;
    save();
}

// TIMER_PAD: what the controllers pressed, as the keyboard's keys
static void pad_tick() {
    static std::vector<PadPress> presses;
    presses.clear();
    // the game has the controllers while it shows; a room's game that waits unseen behind the launcher shares them
    pads_have(!s_game || (s_room && !s_rv.playing));
    pad_presses(presses);
    if (presses.empty()) return;
    const bool over = s_dlg || question_shows() || ui::popup_open() || ui::keyboard_open(); // something is over the page: the sections wait
    for (const PadPress p : presses) {
        static const ui::Move moves[PAD_PRESSES] = {ui::MV_LEFT, ui::MV_RIGHT, ui::MV_UP, ui::MV_DOWN, ui::MV_CHOOSE, ui::MV_BACK, ui::MV_CHOOSE, ui::MV_CHOOSE,
                                                    ui::MV_MAIN, ui::MV_SCROLL_UP, ui::MV_SCROLL_DOWN, ui::MV_ERASE, ui::MV_SPACE};
        if (p == PAD_SECTION_BEFORE || p == PAD_SECTION_AFTER) { if (!over && !s_room) go_section(p == PAD_SECTION_BEFORE ? -1 : 1); }
        else ui::move(moves[p]);
    }
    s_pad_last = true;
    ui::pad_in_use(true);
    plat::redraw();
}

void app_timer(int id) {
    if (id == TIMER_DLG_TEST) { dlg_test(); return; }
    if (id == TIMER_PAD) { pad_tick(); return; } // draws only on a press
    if (id == TIMER_POLL) { check_pads(); check_saves(); cleanup_tick(); }
    if (id == TIMER_MUSIC) { plat::kill_timer(TIMER_MUSIC); s_music_ready = true; }
    if (id == TIMER_SNACK) plat::kill_timer(TIMER_SNACK); // the snackbar's time is up: draw it away
    if (id == TIMER_ROOM) { room_tick(); return; }
    if (id == TIMER_PICS) { plat::redraw(); return; } // the map pictures are being made: read them when they are
    if (id == TIMER_EDITOR) { ed_tick(); return; }     // the level editor's next step
    if (id == TIMER_COMMUNITY) { community_timer(); return; } // the search box: the typing stopped
    if (id == TIMER_VOICES) { buddy_voices_tick(); return; }
    if (id == TIMER_STORY) { story_game_tick(); return; }
    plat::redraw();
}

void app_message(int msg, int arg) {
    if (msg == MSG_GAME_EXITED) game_exited(arg);
    else if (msg == MSG_UPDATE_CHECKED) update_checked(arg);
    else if (msg == MSG_UPDATE_INSTALLED) update_installed(arg != 0);
    else if (msg == MSG_ONLINE) { community_news(); plat::redraw(); }
}

void app_activated() {
    check_disc();
    community::files(community_files());
    if (s_page == 4 || s_page == 6) maps_scan(); // back from the level editor: its saves are there
    if (s_page == 8 || s_page == 5 || (s_room && !s_rv.playing)) weapons_scan();   // and those of the workshop
    aicache_scan();
    plat::redraw();
}

// The keys that move the selection (ui.h), the keyboard's here and a controller's in pad_tick()
bool app_key_nav(int key) {
    if (key == NK_CHOOSE && s_text_input) return false; // Space is a letter of what is being typed
    static const ui::Move moves[] = {ui::MV_NEXT, ui::MV_PREV, ui::MV_LEFT, ui::MV_RIGHT, ui::MV_UP, ui::MV_DOWN, ui::MV_PAGE_UP, ui::MV_PAGE_DOWN, ui::MV_CHOOSE, ui::MV_BACK};
    s_pad_last = false;
    ui::pad_in_use(false);
    ui::move(moves[key]);
    plat::redraw();
    return true;
}

bool app_back() {
    if (ui::typing() && !ui::keyboard_open()) ui::type_in(0); // the phone's own keyboard goes with it
    else if (ui::popup_open() || ui::dialog_open() || ui::keyboard_open() || (s_page == 6 && community_map_is_open())) ui::move(ui::MV_BACK);
    else if (s_page != 3) go_page(3);
    else return false;
    return true;
}

void app_key_enter() {
    if (s_kick_ask || kicked_shows()) return;
    if (s_dlg || question_shows() || ui::popup_open()) { app_key_nav(NK_CHOOSE); return; } // the pop-up's selected button
    ui::pad_in_use(false);
    // Enter is the text field's, if one is typed in (it says so to its page: text_field()); else a click on what is selected
    if (ui::type_enter()) { plat::redraw(); return; }
    if (ui::selection_shows()) { s_pad_last = false; ui::move(ui::MV_CHOOSE); plat::redraw(); return; }
    if (s_page == 0 && !ui::popup_open()) { if (story_has_disc()) play_story(); else if (may_start()) choose_disc(); }
}

// not while files are being swapped (a second or so). Closing claims the gate, so an install that reaches the
// swap afterwards stops instead of being cut off inside it.
bool app_can_close() {
    int gate = UPG_IDLE;
    return s_progress.gate.compare_exchange_strong(gate, UPG_CLOSING) || gate == UPG_CLOSING;
}

void app_shutdown() {
    if (s_room && !s_rv.playing) room_leave(); // a room's game waits unseen: without the launcher nobody could end it
    ed_stop(); // the editor's server goes with the launcher
    music_stop();
    sounds_stop();
    buddy_voices_stop(); // and what is being made of the disc: the next start goes on with it
    story_game_stop();
    SDL_Quit();
}
