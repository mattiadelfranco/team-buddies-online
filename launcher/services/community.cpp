// community.cpp - see community.h.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX // windows.h, which this brings in, would take std::min
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
typedef int socklen_t;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
typedef int SOCKET;
static const SOCKET INVALID_SOCKET = -1;
static void closesocket(SOCKET s) { close(s); }
#endif
#include "community.h"
#include "http.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/words.h"
#include "map_needs.h"
#include "recipe.h"
#include "shared/settings.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <random>
#include <thread>

namespace community {
namespace {
typedef tbmap::u8 u8;
typedef std::vector<u8> Bytes;
typedef tbmap::Json Json;

const char* const kServer = "https://maps.tbonline.it";
const size_t kAnswer = 4u << 20;              // a JSON answer, at most
const int kSignInSeconds = 300;               // how long the browser may take
const wchar_t* const kNoAnswer = N_(L"The maps server isn't answering. Try again in a while.");

std::mutex s_mutex;                           // what follows
View s_view;
Files s_files;
std::string s_token;
std::string s_pass;                           // for the match server (server/pass.h), hex
std::chrono::steady_clock::time_point s_pass_at, s_pass_asked;   // when it came, when it was asked for
std::wstring s_news;
bool s_maps_changed;
std::map<std::string, std::string> s_got;     // level id -> SHA-256 of the package put in maps/ (maps/community.txt)
Ask s_ask;
int s_page, s_list_run;                       // s_list_run: an older list's answer is dropped
std::vector<std::pair<std::string, Bytes>> s_share_media;   // the level made ready: its files by SHA-256, its recipe
Bytes s_share_recipe, s_review_package;
enum Lane { ASKS, JOBS };                     // questions, and what takes longer (a download), side by side
std::deque<std::function<void()>> s_queue[2];
bool s_working[2];

void (*s_changed)();
bool s_revoked_asked;                         // window thread
std::atomic<long long> s_done{0};
std::atomic<int> s_sign_run{0};               // a cancelled sign-in's thread ends by itself

typedef std::lock_guard<std::mutex> Lock;

// test harness: TB_MAPS_SERVER=http://127.0.0.1:<port> answers in the server's place (this machine only)
std::string server() {
    const char* s = getenv("TB_MAPS_SERVER");
    const std::string pre = "http://127.0.0.1:";
    if (!s || std::string(s).rfind(pre, 0) != 0) return kServer;
    const int port = atoi(s + pre.size());
    return port > 0 && port <= 65535 ? pre + std::to_string(port) : kServer;
}
std::string api(const std::string& path) { return server() + "/api/v1/" + path; }
// what the server has to know to choose for this launcher: the newest recipes it reads, and its version. It gives older maps without
std::string reads() {
    const std::string recipes = "recipe=" + std::to_string(recipe::VERSION);
    Lock l(s_mutex);
    return s_files.version.empty() ? recipes : recipes + "&launcher=" + s_files.version;
}

void changed() { if (s_changed) s_changed(); }
void news(const std::wstring& s) { { Lock l(s_mutex); s_news = s; } changed(); }

template <Lane L> void worker() {
    for (;;) {
        std::function<void()> f;
        {
            Lock lock(s_mutex);
            if (s_queue[L].empty()) { s_working[L] = false; return; }
            f = std::move(s_queue[L].front());
            s_queue[L].pop_front();
        }
        f();
        changed();
    }
}
void queue(Lane n, std::function<void()> f) {
    {
        Lock l(s_mutex);
        s_queue[n].push_back(std::move(f));
        if (s_working[n]) return;
        s_working[n] = true;
    }
    if (!plat::run_thread(n == JOBS ? worker<JOBS> : worker<ASKS>)) { Lock l(s_mutex); s_working[n] = false; }
}

// ---------------------------------------------------------------- what the server says
// a text to draw: without control characters and the invisible ones that turn or hide what is around them
std::wstring plain(const Json* j, size_t most, bool lines = false) {
    std::wstring out;
    if (!j || j->kind != Json::STR) return out;
    for (wchar_t c : plat::from_utf8(j->str)) {
        const unsigned u = (unsigned)c;
        if (lines && c == L'\n') { out += c; continue; }
        if (u < 32 || (u >= 0x7F && u < 0xA0) || (u >= 0x200B && u <= 0x200F) || (u >= 0x2028 && u <= 0x202E) || (u >= 0x2060 && u <= 0x206F) || u == 0xFEFF) continue;
        out += c;
        if (out.size() >= most) break;
    }
    return out;
}
long long number(const Json* j, long long lo, long long hi) {
    if (!j || j->kind != Json::NUM || !(j->num >= (double)lo) || !(j->num <= (double)hi)) return lo;
    return (long long)j->num;
}
bool yes(const Json* j) { return j && j->kind == Json::BOOL && j->b; }
std::string word(const Json* j, const char* chars, size_t least, size_t most) { // only of these characters, or ""
    if (!j || j->kind != Json::STR || j->str.size() < least || j->str.size() > most) return "";
    return j->str.find_first_not_of(chars) == std::string::npos ? j->str : "";
}
const char* const kHex = "0123456789abcdef";
const char* const kId = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
const char* const kKey = "abcdefghijklmnopqrstuvwxyz0123456789.-_";
const char* const kLower = "abcdefghijklmnopqrstuvwxyz";

// a recipe of the disc, or one that a later launcher made: this one can't use it
Barred barred(long long recipe_version, const std::string& needs) {
    if (recipe_version == recipe::VERSION_OF_DISC) return BY_AUTHOR;
    Lock l(s_mutex);
    return recipe_version > recipe::VERSION || map_needs::newer(needs, s_files.version) ? BY_VERSION : FREE;
}

bool entry(const Json& j, Entry& e) {
    e.id = word(j.get("id"), kId, 1, 40);
    e.key = word(j.get("key"), kKey, 1, 128);
    e.package = word(j.get("package_sha256"), kHex, 64, 64);
    e.recipe = word(j.get("recipe_sha256"), kHex, 64, 64);
    e.name = plain(j.get("name"), 100);
    e.author = plain(j.get("author"), 64);
    e.description = plain(j.get("description"), 2000, true);
    e.label = plain(j.get("label"), 32);
    const Json* d = j.get("published_at");
    if (d && d->kind == Json::STR && d->str.size() >= 10 && d->str.substr(0, 10).find_first_not_of("0123456789-") == std::string::npos) e.date = d->str.substr(0, 10);
    if (const Json* m = j.get("modes"))
        for (const Json& x : m->arr) {
            const std::string w = word(&x, kLower, 1, 16);
            if (!w.empty() && e.modes.size() < 4) e.modes.push_back(w);
        }
    e.hd = word(j.get("graphics"), kLower, 1, 2) == "hd";
    e.base = (int)number(j.get("base"), -1, 45);
    e.downloads = (int)number(j.get("downloads"), 0, 1000000000);
    e.version = (int)number(j.get("version"), 0, 1000000);
    e.needs = word(j.get("needs"), "0123456789.-beta", 5, 24);
    e.barred = barred(number(j.get("recipe_version"), recipe::VERSION_OF_DISC, 100), e.needs);
    e.recipe_size = number(j.get("recipe_size"), 0, recipe::MAX_RECIPE_BYTES);
    e.media_size = number(j.get("media_size"), 0, tbmap::MAX_PACKAGE_BYTES);
    return !e.id.empty() && !e.key.empty() && !e.package.empty() && !e.recipe.empty() && e.version > 0;
}

// A map's files, one after the other: the server takes ten requests a second from one address, and a map may have hundreds of
// files. So no faster than that, and when it still says to wait, wait: its longest count is a minute.
bool send_file(const char* method, const std::string& url, const std::string& token, const std::string& body, size_t cap, http::Reply& r,
               std::atomic<long long>* done) {
    typedef std::chrono::steady_clock Clock;
    static std::atomic<long long> next{0};    // ms
    for (int tries = 0;; tries++) {
        const auto now = [] { return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); };
        const long long t = now(), early = next.load() - t;
        next = (early > 0 ? t + early : t) + 110;
        if (early > 0) std::this_thread::sleep_for(std::chrono::milliseconds(early));
        r = http::Reply();
        const bool whole = http::send(method, url, token, body, false, cap, r, done);
        if ((r.status != 429 && r.status != 503) || tries == 25) return whole;
        std::this_thread::sleep_for(std::chrono::seconds(3));
    }
}

// a request; json: the answer when it is JSON. False: err says why, in the server's words when it gave some
bool ask(const char* method, const std::string& url, const std::string& token, const std::string& body, bool body_json, Json& json,
         int& status, std::wstring& err) {
    http::Reply r;
    json = Json();
    const bool whole = !strcmp(method, "PUT") ? send_file(method, url, token, body, kAnswer, r, nullptr) : http::send(method, url, token, body, body_json, kAnswer, r);
    status = r.status;
    if (!whole || !tbmap::json_read(r.body, json)) { status = 0; err = T(kNoAnswer); return false; }
    if (status >= 200 && status < 300) return true;
    err = status == 429 ? T(L"Too many requests. Wait a minute and try again.") : status >= 500 ? T(L"The maps server has a problem. Try again in a while.") : said(plain(json.get("message"), 200));
    if (err.empty()) err = T(kNoAnswer);
    return false;
}

std::string token() { Lock l(s_mutex); return s_token; }
std::wstring token_path() { Lock l(s_mutex); return s_files.dir + L"community.key"; }
std::filesystem::path fs(const std::wstring& p) {
#ifdef _WIN32
    return std::filesystem::path(p);
#else
    return std::filesystem::path(plat::to_utf8(p));
#endif
}
void forget_sign_in() {
    std::error_code ec;
    std::filesystem::remove(fs(token_path()), ec);
    Lock l(s_mutex);
    s_token.clear();
    s_view.signed_in = false;
    s_view.who.clear();
    s_view.nick.clear();
    s_view.nick_error.clear();
    s_view.nick_known = false;
    s_pass.clear();
    s_view.mine.clear();
    s_view.mine_error.clear();
}
// ask() as the author; a sign-in the server no longer knows is forgotten
bool ask_signed(const char* method, const std::string& path, const std::string& body, Json& json, int& status, std::wstring& err, bool body_json = false) {
    const std::string t = token();
    if (t.empty()) { err = T(L"Sign in first."); return false; }
    if (ask(method, api(path), t, body, body_json, json, status, err)) return true;
    if (status == 401) { forget_sign_in(); err = T(L"You were signed out. Sign in again."); }
    return false;
}

// the nickname in an answer; s_mutex is held
void take_nick(const Json& j) {
    const Json* n = j.get("nick");
    s_view.nick = n && n->kind == Json::STR && n->str.size() <= 15 ? settings_nickname(n->str) : "";
    if (!s_view.nick_known) s_pass_asked = {}; // pass() waited for it
    s_view.nick_known = true;
}

// ---------------------------------------------------------------- files
bool read_file(const std::wstring& path, Bytes& out, size_t most) {
    out.clear();
    FILE* f = plat::open_file(path, "rb");
    if (!f) return false;
    unsigned char b[65536];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0 && out.size() <= most) out.insert(out.end(), b, b + n);
    fclose(f);
    return out.size() <= most;
}
bool write_file(const std::wstring& path, const void* p, size_t n) { // whole or not at all
    const std::wstring part = path + L".part";
    FILE* f = plat::open_file(part, "wb");
    if (!f) return false;
    const bool wrote = fwrite(p, 1, n, f) == n;
    const bool ok = fclose(f) == 0 && wrote;
    std::error_code ec;
    if (ok) std::filesystem::rename(fs(part), fs(path), ec);
    if (ok && !ec) return true;
    std::filesystem::remove(fs(part), ec);
    return false;
}
std::string hex(const recipe::Sha& s) {
    std::string o;
    for (u8 b : s) { o += kHex[b >> 4]; o += kHex[b & 15]; }
    return o;
}
std::string sha(const void* p, size_t n) { return hex(recipe::sha256((const u8*)p, n)); }

// maps/community.txt: a line per level that came from here, "<id> <SHA-256 of its package>"
void got_load() {
    std::wstring dir;
    { Lock l(s_mutex); dir = s_files.maps; s_got.clear(); }
    Bytes b;
    if (!read_file(dir + L"community.txt", b, 1u << 20)) return;
    const std::string t(b.begin(), b.end());
    Lock l(s_mutex);
    for (size_t a = 0; a < t.size();) {
        const size_t e = std::min(t.find('\n', a), t.size());
        const std::string line = t.substr(a, e - a);
        const size_t sp = line.find(' ');
        if (sp != std::string::npos && line.size() - sp - 1 == 64 && line.find_first_not_of(kHex, sp + 1) == std::string::npos)
            s_got[line.substr(0, sp)] = line.substr(sp + 1);
        a = e + 1;
    }
}
void got_set(const std::string& key, const std::string& package) { // package "": gone
    std::string t;
    std::wstring dir;
    {
        Lock l(s_mutex);
        if (package.empty()) s_got.erase(key);
        else s_got[key] = package;
        for (const auto& g : s_got) t += g.first + " " + g.second + "\n";
        dir = s_files.maps;
    }
    write_file(dir + L"community.txt", t.data(), t.size());
}
// a package into maps/ under its own id; the player's own file with that id (instead_of), or one from here that was
// changed since, is kept as .bak
bool put(const Bytes& package, const std::string& key, const std::wstring& instead_of, std::wstring& err) {
    std::wstring dir;
    { Lock l(s_mutex); dir = s_files.maps; }
    plat::make_dirs(dir);
    const std::wstring file = plat::from_utf8(key) + L".tbmap";
    std::error_code ec;
    Bytes old;
    if (instead_of.empty() && read_file(dir + file, old, tbmap::MAX_PACKAGE_BYTES)) {
        const std::string was = sha(old.data(), old.size());
        if (was != got(key) && was != sha(package.data(), package.size())) std::filesystem::rename(fs(dir + file), fs(dir + file + L".bak"), ec);
    }
    if (!instead_of.empty()) std::filesystem::rename(fs(dir + instead_of), fs(dir + instead_of + L".bak"), ec);
    if (ec || !write_file(dir + file, package.data(), package.size())) {
        err = T(L"Couldn't write to the maps folder");
        return false;
    }
    got_set(key, sha(package.data(), package.size()));
    Lock l(s_mutex);
    s_maps_changed = true;
    return true;
}

struct Track { // the disc, open while a level is made
    FILE* f = nullptr;
    recipe::Disc disc{nullptr};
    recipe::Source source;
    bool open(std::wstring& err) {
        std::wstring path;
        { Lock l(s_mutex); path = s_files.track; }
        f = path.empty() ? nullptr : plat::open_file(path, "rb");
        std::string e;
        disc = recipe::Disc(f);
        if (!f || !disc.open(e)) { err = T(L"Choose your Team Buddies disc first, down in the corner"); return false; }
        source = [this](recipe::u32 n, Bytes& out) { return disc.read(n, out); };
        return true;
    }
    ~Track() { if (f) fclose(f); }
};

bool job_start(Job j, const std::string& key, long long total = 0) { // false: another is on
    Lock l(s_mutex);
    if (s_view.job != NONE) return false;
    s_view.job = j;
    s_view.job_key = key;
    s_view.total = total;
    s_done = 0;
    return true;
}
void job_end(const std::wstring& say) {
    Lock l(s_mutex);
    s_view.job = NONE;
    s_view.job_key.clear();
    if (!say.empty()) s_news = say;
}

// ---------------------------------------------------------------- the catalogue
std::string escaped(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (isalnum(c)) { o += (char)c; continue; }
        o += '%';
        o += "0123456789ABCDEF"[c >> 4];
        o += "0123456789ABCDEF"[c & 15];
    }
    return o;
}
void list_page(int page) {
    Ask a;
    int run;
    {
        Lock l(s_mutex);
        a = s_ask;
        run = ++s_list_run;
        s_view.loading = s_view.asked = true;
        s_view.error.clear();
    }
    changed();
    queue(ASKS, [a, page, run] {
        { Lock l(s_mutex); if (run != s_list_run) return; }
        std::string url = api("maps?page=" + std::to_string(page) + "&sort=" + (a.popular ? "popular" : "new") + "&" + reads());
        if (!a.text.empty()) url += "&q=" + escaped(a.text);
        if (!a.mode.empty()) url += "&mode=" + a.mode;
        if (!a.graphics.empty()) url += "&graphics=" + a.graphics;
        Json j;
        int status;
        std::wstring err;
        const bool ok = ask("GET", url, "", "", false, j, status, err);
        std::vector<Entry> came;
        if (const Json* m = j.get("maps"))
            for (const Json& x : m->arr) {
                Entry e;
                if (entry(x, e)) came.push_back(std::move(e));
            }
        Lock l(s_mutex);
        if (run != s_list_run) return; // something else was asked meanwhile
        s_view.loading = false;
        if (!ok) { s_view.error = err; return; }
        if (page == 1) s_view.maps.clear();
        for (Entry& e : came) {
            const auto same = [&](const Entry& o) { return o.id == e.id; };
            if (s_view.maps.size() < 5000 && std::none_of(s_view.maps.begin(), s_view.maps.end(), same)) s_view.maps.push_back(std::move(e));
        }
        s_view.more = yes(j.get("more"));
        s_page = page;
    });
}

// a published recipe, whole; false: it did not come so, and err says it
bool take_recipe(const std::string& map, int version, const std::string& its_sha, Bytes& recipe, std::wstring& err) {
    http::Reply r;
    const std::string url = api("maps/" + map + "/versions/" + std::to_string(version) + "/recipe");
    if (!send_file("GET", url, "", "", recipe::MAX_RECIPE_BYTES, r, &s_done) || r.status != 200) { err = T(kNoAnswer); return false; }
    if (!its_sha.empty() && sha(r.body.data(), r.body.size()) != its_sha) { err = T(L"The map didn't arrive whole. Try again."); return false; }
    recipe.assign(r.body.begin(), r.body.end());
    return true;
}
// the pictures and the music beside it, asked for one by one; answered: false when one did not come
recipe::Fetch from_server(bool& answered) {
    return [&answered](const recipe::Media& m, Bytes& out) {
        http::Reply f;
        answered = send_file("GET", api("media/" + hex(m.sha)), "", "", m.size, f, &s_done) && f.status == 200;
        out.assign(f.body.begin(), f.body.end());
        return answered;
    };
}
std::wstring not_put_together(bool answered, const std::string& why) {
    return answered ? TF(L"The map couldn't be put together: {0}", {said(why)}) : std::wstring(T(kNoAnswer));
}

std::wstring do_get(const Entry& want, const std::wstring& instead_of) { // what to say
    Json j;
    int status;
    std::wstring err;
    if (!ask("GET", api("maps/" + want.id + "?" + reads()), "", "", false, j, status, err)) return status == 404 ? T(L"This map is no longer in the catalogue") : err;
    Entry e; // as it is now: a newer version may be out
    if (!entry(j, e) || e.key != want.key) return T(kNoAnswer);
    if (e.barred == BY_AUTHOR) return T(L"This map was made with 0.19: its author has to update it first");
    if (e.barred == BY_VERSION) return T(L"This map needs a newer version of the game: update it first");
    { Lock l(s_mutex); s_view.total = e.recipe_size + e.media_size; }
    Bytes rec, package;
    if (!take_recipe(e.id, e.version, e.recipe, rec, err)) return err;
    bool answered = true;
    std::string why;
    if (!recipe::build(rec, nullptr, from_server(answered), package, why)) return not_put_together(answered, why);
    tbmap::Map m;
    if (sha(package.data(), package.size()) != e.package || !tbmap::parse(package, "", m, why) || m.id != e.key)
        return T(L"The map is not the one that was approved: it was left out");
    if (!put(package, e.key, instead_of, err)) return err;
    return TF(L"Got {0}: play it here, or from Maps", {e.name});
}

// ---------------------------------------------------------------- the account
std::string base64url(const u8* p, size_t n) {
    static const char* const k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string o;
    for (size_t i = 0; i < n; i += 3) {
        const unsigned v = (unsigned)p[i] << 16 | (i + 1 < n ? (unsigned)p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
        for (int b = 0; b < 4 && i + (size_t)b <= n; b++) o += k[v >> (18 - 6 * b) & 63];
    }
    return o;
}

struct Listener { // 127.0.0.1, any port: the browser brings the sign-in's code to it (RFC 8252)
    SOCKET s = INVALID_SOCKET;
    int port = 0;
#ifdef _WIN32
    bool wsa = false;
#endif
    bool open() {
#ifdef _WIN32
        WSADATA wd;
        if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) return false;
        wsa = true;
#endif
        s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == INVALID_SOCKET) return false;
        sockaddr_in a = {};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t n = sizeof a;
        if (bind(s, (const sockaddr*)&a, sizeof a) != 0 || listen(s, 4) != 0 || getsockname(s, (sockaddr*)&a, &n) != 0) return false;
        port = ntohs(a.sin_port);
        return true;
    }
    ~Listener() {
        if (s != INVALID_SOCKET) closesocket(s);
#ifdef _WIN32
        if (wsa) WSACleanup();
#endif
    }
    static bool ready(SOCKET c, int ms) {
#ifndef _WIN32
        if (c >= FD_SETSIZE) return false;
#endif
        fd_set r;
        FD_ZERO(&r);
        FD_SET(c, &r);
        timeval t = {ms / 1000, (ms % 1000) * 1000};
        return select((int)c + 1, &r, nullptr, nullptr, &t) > 0;
    }
    // a request's query, for "/" alone ("" for anything else); the browser is told to go back to the launcher
    std::string query() {
        const SOCKET c = accept(s, nullptr, nullptr);
        if (c == INVALID_SOCKET) return "";
        std::string in;
        char b[2048];
        while (in.size() < 8192 && in.find("\r\n\r\n") == std::string::npos && ready(c, 2000)) {
            const int n = (int)recv(c, b, sizeof b, 0);
            if (n <= 0) break;
            in.append(b, (size_t)n);
        }
        std::string q;
        const size_t end = in.find(" HTTP/1.");
        if (in.rfind("GET /?", 0) == 0 && end != std::string::npos && end < 1024) q = in.substr(6, end - 6);
        const std::string page = q.empty() ? "" :
            "<!doctype html><meta charset=utf-8><title>Team Buddies Online</title><body style=\"background:#121318;color:#e3e1e9;"
            "font:18px sans-serif;text-align:center;padding-top:20vh\"><h1>Back to the launcher</h1><p>You can close this page.";
        const std::string out = std::string(q.empty() ? "HTTP/1.1 404 Not Found" : "HTTP/1.1 200 OK") +
            "\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\nContent-Length: " +
            std::to_string(page.size()) + "\r\n\r\n" + page;
        send(c, out.data(), (int)out.size(), 0); // SIGPIPE is ignored (main_linux.cpp)
        closesocket(c);
        return q;
    }
};

std::wstring do_sign_in(int run) { // what to say when it did not work; "" signed in, or cancelled
    Listener in;
    if (!in.open()) return T(L"Couldn't start the sign-in");
    std::random_device rd; // the system's generator on every platform the launcher runs on
    u8 secret[32];
    for (int i = 0; i < 32; i += 4) { const unsigned v = rd(); memcpy(secret + i, &v, 4); }
    const std::string verifier = base64url(secret, 32);
    const recipe::Sha h = recipe::sha256((const u8*)verifier.data(), verifier.size());
    const std::string url = server() + "/api/auth/discord?port=" + std::to_string(in.port) + "&challenge=" + base64url(h.data(), 32);
    if (const char* f = getenv("TB_MAPS_SIGN_IN")) { // test harness: the address to a file, no browser
        if (FILE* o = fopen(f, "w")) { fputs(url.c_str(), o); fclose(o); }
    } else plat::open_url(plat::from_utf8(url));
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(kSignInSeconds);
    std::string code;
    while (code.empty()) {
        if (s_sign_run != run) return L"";
        if (std::chrono::steady_clock::now() > until) return T(L"The sign-in took too long. Try again.");
        if (!Listener::ready(in.s, 250)) continue;
        const std::string q = in.query();
        if (q == "error=blocked") return T(L"This account is blocked");
        if (q == "error=cancelled") return L"";
        if (q.rfind("error=", 0) == 0) return T(L"Discord didn't answer. Try again.");
        if (q.rfind("code=", 0) == 0 && q.size() == 5 + 48 && q.find_first_not_of(kId, 5) == std::string::npos) code = q.substr(5);
    }
    Json j;
    int status;
    std::wstring err;
    if (!ask("POST", api("auth/token"), "", "{\"code\":\"" + code + "\",\"verifier\":\"" + verifier + "\"}", true, j, status, err)) return err;
    const Json* t = j.get("token");
    if (!t || t->kind != Json::STR || t->str.empty() || t->str.size() > 256 ||
        std::any_of(t->str.begin(), t->str.end(), [](char c) { return c <= ' ' || c > '~'; })) return T(kNoAnswer);
    if (s_sign_run != run) return L"";
    const bool kept = plat::write_secret(token_path(), t->str);
    {
        Lock l(s_mutex);
        s_token = t->str;
        s_view.signed_in = true;
        s_view.who = plain(j.get("name"), 64);
        take_nick(j);
        if (!kept) s_news = T(L"Signed in, until the launcher closes: the sign-in couldn't be saved");
    }
    refresh_mine();
    return L"";
}
void sign_in_thread() {
    const int run = s_sign_run;
    const std::wstring say = do_sign_in(run);
    {
        Lock l(s_mutex);
        if (s_sign_run == run) s_view.signing_in = false;
        if (!say.empty()) s_news = say;
    }
    changed();
}

void do_mine() {
    Json j;
    int status;
    std::wstring err;
    const bool ok = ask_signed("GET", "me", "", j, status, err);
    Lock l(s_mutex);
    s_view.mine_loading = false;
    s_view.mine_error = ok ? L"" : err;
    if (!ok) return;
    s_view.who = plain(j.get("name"), 64);
    take_nick(j);
    s_view.mine.clear();
    const Json* maps = j.get("maps");
    if (!maps) return;
    for (const Json& x : maps->arr) {
        Mine m;
        m.id = word(x.get("id"), kId, 1, 40);
        m.key = word(x.get("key"), kKey, 1, 128);
        m.withdrawn = yes(x.get("withdrawn"));
        m.downloads = (int)number(x.get("downloads"), 0, 1000000000);
        const Json* v = x.get("versions"); // the newest first
        if (m.id.empty() || m.key.empty() || !v || v->arr.empty()) continue;
        const Json& last = v->arr[0];
        m.name = plain(last.get("name"), 100);
        m.reason = plain(last.get("reason"), 300);
        m.state = word(last.get("state"), kLower, 1, 16);
        m.hd = word(last.get("graphics"), kLower, 1, 2) == "hd";
        m.base = (int)number(last.get("base"), -1, 45);
        m.version = (int)number(last.get("version"), 0, 1000000);
        const auto up = std::find_if(v->arr.begin(), v->arr.end(), [](const Json& o) { return word(o.get("state"), kLower, 1, 16) == "approved"; });
        m.published = up != v->arr.end() && !m.withdrawn;
        if (m.published && number(up->get("recipe_version"), 0, 100) == recipe::VERSION_OF_DISC) {
            m.only_for_019 = (int)number(up->get("version"), 0, 1000000);
            m.package_for_019 = word(up->get("package_sha256"), kHex, 64, 64);
        }
        s_view.mine.push_back(m);
    }
}

// ---------------------------------------------------------------- sharing
// a level's recipe and its files, kept until the author says to send them
std::wstring make_ready(const Bytes& b, const std::wstring& name, Share::What what) {
    recipe::Made made;
    tbmap::Map m;
    std::string why;
    if (!tbmap::parse(b, "", m, why) || !recipe::make(b, made, why)) return TF(L"This map can't be shared: {0}", {said(why)});
    Share s;
    s.what = what;
    s.key = m.id;
    s.needs = map_needs::oldest_game(m);
    s.name = name;
    s.left_out = made.left_out;
    s.bytes = (long long)made.recipe.size();
    std::vector<std::pair<std::string, Bytes>> media;
    for (auto& f : made.media) {
        if (f.first.name == "music.mp3") s.song = true;
        else s.pictures++;
        s.bytes += (long long)f.second.size();
        media.emplace_back(hex(f.first.sha), std::move(f.second));
    }
    Lock l(s_mutex);
    s_share_recipe = std::move(made.recipe);
    s_share_media = std::move(media);
    s_view.share = s;
    s_view.share_ready = true;
    return L"";
}

std::wstring do_make(const std::wstring& file, const std::wstring& name) {
    std::wstring dir;
    { Lock l(s_mutex); dir = s_files.maps; }
    Bytes b;
    if (!read_file(dir + file, b, tbmap::MAX_PACKAGE_BYTES)) return T(L"The map can't be read");
    return make_ready(b, name, Share::MAP);
}

// A map that only 0.19 gets, made anew. Its package is looked for here, in this version's maps and in 0.19's, and known by the
// SHA-256 that it was published with; or it is made from what was published, with the disc. Else the author's own
// file with its id, changed since, can go in its place
std::wstring do_update(const Mine& mine) {
    std::wstring maps, earlier;
    { Lock l(s_mutex); maps = s_files.maps; earlier = s_files.earlier_maps; }
    Bytes changed_since;
    for (const std::wstring& dir : {maps, earlier}) {
        if (dir.empty()) continue;
        for (const std::wstring& file : plat::list_files(dir, L".tbmap")) {
            Bytes b, published;
            tbmap::Map m;
            std::string why;
            if (!read_file(dir + file, b, tbmap::MAX_PACKAGE_BYTES) || !tbmap::parse(b, "", m, why) || m.id != mine.key) continue;
            if (recipe::package_with_disc(b, published, why) && sha(published.data(), published.size()) == mine.package_for_019)
                return make_ready(published, mine.name, Share::UPDATE);
            if (changed_since.empty()) changed_since = std::move(b);
        }
    }
    Track disc;
    std::wstring err;
    if (disc.open(err)) {
        Bytes rec, published;
        bool answered = true;
        std::string why;
        if (!take_recipe(mine.id, mine.only_for_019, "", rec, err)) return err;
        if (!recipe::build(rec, disc.source, from_server(answered), published, why)) return not_put_together(answered, why);
        return make_ready(published, mine.name, Share::UPDATE);
    }
    if (!changed_since.empty()) return make_ready(changed_since, mine.name, Share::UPDATE_CHANGED);
    Lock l(s_mutex);
    s_view.share = Share();
    s_view.share.what = Share::UPDATE_NOT_HERE;
    s_view.share.name = mine.name;
    s_view.share_ready = true;
    return L"";
}

std::wstring do_send() {
    Bytes rec;
    std::vector<std::pair<std::string, Bytes>> media;
    std::string key, path = "maps";
    std::wstring name;
    {
        Lock l(s_mutex);
        rec.swap(s_share_recipe);
        media.swap(s_share_media);
        key = s_view.share.key;
        name = s_view.share.name;
        for (const Mine& m : s_view.mine) if (m.key == key) path = "maps/" + m.id + "/versions";
        path += "?needs=" + s_view.share.needs;
    }
    const std::string body(rec.begin(), rec.end());
    for (int turn = 0; turn < 3; turn++) { // the server says which files it has not
        Json j;
        int status = 0;
        std::wstring err;
        if (ask_signed("POST", path, body, j, status, err)) return TF(L"{0} was sent: you'll see here when it's checked", {name});
        const Json* missing = j.get("missing");
        if (status != 409 || !missing) return err;
        for (const Json& x : missing->arr) {
            const std::string s = word(&x, kHex, 64, 64);
            const auto f = std::find_if(media.begin(), media.end(), [&](const auto& m) { return m.first == s; });
            if (f == media.end()) return T(kNoAnswer);
            Json a;
            if (!ask_signed("PUT", "media/" + s, std::string(f->second.begin(), f->second.end()), a, status, err)) return err;
            s_done += (long long)f->second.size();
            changed();
        }
    }
    return T(kNoAnswer);
}

// ---------------------------------------------------------------- who approves
// a .tbreview: a zip of recipe.tbrecipe and media/<SHA-256>
std::wstring do_review(const std::wstring& path) {
    Bytes b;
    std::vector<std::pair<std::string, Bytes>> files;
    std::string why;
    std::wstring err;
    if (!read_file(path, b, tbmap::MAX_PACKAGE_BYTES + (1u << 20)) || !tbmap::unzip(b, files, why)) return T(L"This file to check can't be read");
    const auto find = [&](const std::string& n) -> const Bytes* {
        for (const auto& f : files) if (f.first == n) return &f.second;
        return nullptr;
    };
    const Bytes* rec = find("recipe.tbrecipe");
    if (!rec) return T(L"This file to check can't be read");
    Track disc;
    const bool needs_disc = recipe::needs_disc(*rec);
    if (needs_disc && !disc.open(err)) return err;
    const recipe::Fetch fetch = [&](const recipe::Media& m, Bytes& out) {
        const Bytes* f = find("media/" + hex(m.sha));
        if (f) out = *f;
        return f != nullptr;
    };
    Review r;
    Bytes package;
    tbmap::Map m;
    if (recipe::build(*rec, disc.source, fetch, package, why) && tbmap::parse(package, "", m, why)) {
        r.playable = true;
        r.name = plat::from_utf8(m.name);
        r.author = plat::from_utf8(m.author);
        r.key = m.id;
        recipe::Made anew;
        const std::wstring beside = path.substr(0, path.size() - wcslen(L".tbreview")) + L".tbrecipe";
        if (needs_disc && recipe::make(package, anew, why) && write_file(beside, anew.recipe.data(), anew.recipe.size())) r.made_anew = beside;
        else if (!recipe::is_clean(*rec, fetch, why)) r.problem = TF(L"It holds data of the disc, or it wasn't made by the launcher: {0}", {said(why)});
    } else r.problem = TF(L"It can't be put together: {0}", {said(why)});
    Lock l(s_mutex);
    s_review_package = std::move(package);
    s_view.review = r;
    s_view.review_ready = true;
    return L"";
}

// levels taken back for being harmful leave maps/, copies from a host too (they stay beside it as .off)
void do_revoked() {
    Json j;
    int status;
    std::wstring err, dir;
    if (!ask("GET", api("revoked"), "", "", false, j, status, err)) return;
    std::vector<std::string> bad;
    if (const Json* p = j.get("packages"))
        for (const Json& x : p->arr) bad.push_back(word(&x, kHex, 64, 64));
    if (bad.empty()) return;
    { Lock l(s_mutex); dir = s_files.maps; }
    for (const std::wstring& f : plat::list_files(dir, L".tbmap")) {
        Bytes b;
        if (!read_file(dir + f, b, tbmap::MAX_PACKAGE_BYTES)) continue;
        const std::string s = sha(b.data(), b.size());
        if (std::find(bad.begin(), bad.end(), s) == bad.end()) continue;
        std::error_code ec;
        std::filesystem::rename(fs(dir + f), fs(dir + f + L".off"), ec);
        if (ec) continue;
        std::string key;
        { Lock l(s_mutex); for (const auto& g : s_got) if (g.second == s) key = g.first; s_maps_changed = true; }
        if (!key.empty()) got_set(key, "");
        news(TF(L"A map was taken down from the community and turned off: {0}", {f}));
    }
}
} // namespace

// ---------------------------------------------------------------- community.h
void init(const Files& f, void (*on_change)()) {
    s_changed = on_change;
    files(f);
    got_load();
    const std::string t = plat::read_secret(token_path());
    bool any;
    {
        Lock l(s_mutex);
        s_token = t;
        s_view.signed_in = !t.empty();
        any = !s_got.empty();
    }
    if (any) check_revoked();
    refresh_mine(); // the nickname
}
void files(const Files& f) { Lock l(s_mutex); s_files = f; }
View view() {
    Lock l(s_mutex);
    View v = s_view;
    v.done = s_done;
    return v;
}
std::wstring take_news() { Lock l(s_mutex); std::wstring n; n.swap(s_news); return n; }
bool take_maps_changed() { Lock l(s_mutex); const bool c = s_maps_changed; s_maps_changed = false; return c; }

void list(const Ask& a) {
    { Lock l(s_mutex); s_ask = a; }
    list_page(1);
}
void list_more() {
    int next;
    { Lock l(s_mutex); if (s_view.loading) return; next = s_page + 1; }
    list_page(next);
}
std::string got(const std::string& key) {
    Lock l(s_mutex);
    const auto g = s_got.find(key);
    return g == s_got.end() ? "" : g->second;
}
void get(const Entry& e, const std::wstring& instead_of) {
    if (job_start(GETTING, e.key, e.recipe_size + e.media_size)) queue(JOBS, [e, instead_of] { job_end(do_get(e, instead_of)); });
}
void report(const std::string& id, const std::string& reason) {
    queue(ASKS, [id, reason] {
        Json j;
        int status;
        std::wstring err;
        news(ask("POST", api("maps/" + id + "/reports"), "", "{\"reason\":\"" + reason + "\"}", true, j, status, err) ? T(L"Thank you: someone will look at it") : err);
    });
}

void sign_in() {
    {
        Lock l(s_mutex);
        if (s_view.signing_in) return;
        s_view.signing_in = true;
    }
    s_sign_run++;
    if (!plat::run_thread(sign_in_thread)) sign_in_cancel();
}
void sign_in_cancel() {
    s_sign_run++;
    Lock l(s_mutex);
    s_view.signing_in = false;
}
void sign_out() {
    const std::string t = token();
    forget_sign_in();
    queue(ASKS, [t] {
        Json j;
        int status;
        std::wstring err;
        ask("POST", api("logout"), t, "", false, j, status, err);
    });
}
void delete_account() {
    if (!job_start(WORKING, "")) return;
    queue(JOBS, [] {
        Json j;
        int status;
        std::wstring err;
        const bool ok = ask_signed("DELETE", "me", "", j, status, err);
        if (ok) forget_sign_in();
        job_end(ok ? T(L"Your account and its maps are gone from the server") : err);
    });
}
void set_nick(const std::string& nick) { // settings_nickname's letters, and of those the page's: nothing to escape
    {
        Lock l(s_mutex);
        if (s_view.nick_busy) return;
        s_view.nick_busy = true;
        s_view.nick_error.clear();
    }
    queue(ASKS, [nick] {
        Json j;
        int status;
        std::wstring err;
        const bool ok = ask_signed("POST", "me/nick", "{\"nick\":\"" + nick + "\"}", j, status, err, true);
        Lock l(s_mutex);
        s_view.nick_busy = false;
        s_view.nick_error = ok ? L"" : err;
        if (!ok) return;
        take_nick(j);
        s_pass.clear();
        s_pass_asked = {};
    });
}
std::string pass() {
    using namespace std::chrono;
    const auto now = steady_clock::now();
    bool who = false, ask_it = false;
    std::string p;
    {
        Lock l(s_mutex);
        if (s_token.empty()) return "";
        const bool have = !s_pass.empty(), waited = s_pass_asked == steady_clock::time_point() || now - s_pass_asked > seconds(30);
        if (have && now - s_pass_at < minutes(14)) p = s_pass; // it is good for 15
        if (waited && (!have || now - s_pass_at > minutes(5))) {
            s_pass_asked = now;
            who = !s_view.nick_known;
            ask_it = !who && !s_view.nick.empty();
        }
    }
    if (who) refresh_mine();
    if (ask_it) queue(ASKS, [] {
        Json j;
        int status;
        std::wstring err;
        if (!ask_signed("POST", "match/pass", "", j, status, err)) return;
        Lock l(s_mutex);
        if (s_token.empty()) return;
        s_pass = word(j.get("pass"), kHex, 82, 82);
        s_pass_at = steady_clock::now();
    });
    return p;
}
void refresh_mine() {
    {
        Lock l(s_mutex);
        if (s_token.empty() || s_view.mine_loading) return;
        s_view.mine_loading = true;
    }
    queue(ASKS, do_mine);
}
void share_make(const std::wstring& file, const std::wstring& name) {
    if (job_start(READYING, "")) queue(JOBS, [file, name] { job_end(do_make(file, name)); });
}
void update_make(const Mine& m) {
    if (job_start(READYING, m.key)) queue(JOBS, [m] { job_end(do_update(m)); });
}
int waiting_for_update() {
    Lock l(s_mutex);
    return (int)std::count_if(s_view.mine.begin(), s_view.mine.end(), [](const Mine& m) { return m.to_update(); });
}
void share_send() {
    std::string key;
    long long total;
    { Lock l(s_mutex); key = s_view.share.key; total = s_view.share.bytes; s_view.share_ready = false; }
    if (job_start(SENDING, key, total)) queue(JOBS, [] { job_end(do_send()); refresh_mine(); });
}
void share_drop() {
    Lock l(s_mutex);
    s_view.share_ready = false;
    s_share_recipe.clear();
    s_share_media.clear();
}
void withdraw(const std::string& id) {
    if (!job_start(WORKING, "")) return;
    queue(JOBS, [id] {
        Json j;
        int status;
        std::wstring err;
        const bool ok = ask_signed("DELETE", "maps/" + id, "", j, status, err);
        job_end(ok ? T(L"The map is no longer in the catalogue") : err);
        refresh_mine();
    });
}

void review_open(const std::wstring& path) {
    if (job_start(WORKING, "")) queue(JOBS, [path] { job_end(do_review(path)); });
}
void review_try(const std::wstring& instead_of) {
    Bytes package;
    std::string key;
    std::wstring name, err;
    {
        Lock l(s_mutex);
        package.swap(s_review_package);
        key = s_view.review.key;
        name = s_view.review.name;
        s_view.review_ready = false;
    }
    news(put(package, key, instead_of, err) ? TF(L"{0} is in Maps: play it from there", {name}) : err);
}
void review_drop() {
    Lock l(s_mutex);
    s_view.review_ready = false;
    s_review_package.clear();
}
void check_revoked() {
    if (s_revoked_asked) return;
    s_revoked_asked = true;
    queue(JOBS, do_revoked);
}
void feed_got(const std::string& key) { Lock l(s_mutex); s_got[key] = "test"; }
void feed(const View& v) { s_revoked_asked = true; Lock l(s_mutex); s_view = v; s_done = v.done; }
} // namespace community
