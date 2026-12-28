// discord_ipc.cpp - the connection of discord_ipc.h: Discord's local IPC, a named pipe on Windows, a Unix socket
// elsewhere, carrying frames of {u32 opcode, u32 length, JSON}. A worker thread owns it, so nothing ever waits on
// Discord; while Discord is closed it retries with a growing delay.
#include "discord_ipc.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <cerrno>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>
#include "platform_compat.h"
#endif

// the project's Discord application (discord.com/developers/applications), the one the launcher's sign-in uses too: its
// name is what Discord shows where it does not look at the activity's own
static const char k_app_id[] = "1585370043951353889";
static const char k_name[] = "Team Buddies Online";
static const char k_site[] = "https://www.tbonline.it";
static const char k_server[] = "https://discord.gg/WtsFn2d9ad"; // README.md and the launcher have it too
static const char k_picture[] = "https://raw.githubusercontent.com/mattiadelfranco/team-buddies-online/main/docs/images/discord.png";

namespace {
using Clock = std::chrono::steady_clock;
using std::chrono::seconds;
enum : uint32_t { OP_HANDSHAKE = 0, OP_FRAME = 1, OP_CLOSE = 2, OP_PING = 3, OP_PONG = 4 };

// shared by the program's thread and the worker; never freed, so a worker still running at exit touches nothing gone
struct Shared {
    std::mutex m;
    bool shown = false;         // this program's status shows: the connection is up only then
    std::string details, state; // what the player is doing
    unsigned version = 0;       // bumped with every change of the two
    std::string log;            // lines for the program's thread to log
    long long since = 0;        // seconds since 1970
    unsigned long pid = 0;
};
Shared* s_sh;

bool shown() {
    std::lock_guard<std::mutex> l(s_sh->m);
    return s_sh->shown;
}

void worker_log(const std::string& line) {
    std::lock_guard<std::mutex> l(s_sh->m);
    if (s_sh->log.size() < 2048) s_sh->log += "discord: " + line + "\n";
}

#ifdef _WIN32
struct Ipc {
    HANDLE h = INVALID_HANDLE_VALUE;
    bool denied = false; // Discord is there but refuses us: it runs as administrator (its pipe then only lets us read)
    bool open() {
        const char* test = getenv("TB_DISCORD_PIPE");
        denied = false;
        for (int i = 0; i < 10; i++) { // discord-ipc-0..9: one per Discord running (stable, PTB, Canary)
            std::string name = test ? std::string(test) : "\\\\.\\pipe\\discord-ipc-" + std::to_string(i);
            h = CreateFileA(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED) denied = true;
            if (h != INVALID_HANDLE_VALUE || test) break;
        }
        return h != INVALID_HANDLE_VALUE;
    }
    void close() {
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        h = INVALID_HANDLE_VALUE;
    }
    bool write(const void* p, size_t n) {
        DWORD w = 0;
        return WriteFile(h, p, (DWORD)n, &w, nullptr) && w == n;
    }
    int readable() { // -1 = gone, 0 = nothing yet, 1 = data waiting
        DWORD a = 0;
        if (!PeekNamedPipe(h, nullptr, 0, nullptr, &a, nullptr)) return -1;
        return a > 0;
    }
    bool read(void* p, size_t n) {
        char* c = (char*)p;
        while (n) {
            DWORD got = 0;
            if (!ReadFile(h, c, (DWORD)n, &got, nullptr) && GetLastError() != ERROR_MORE_DATA) return false;
            if (!got) return false;
            c += got;
            n -= got;
        }
        return true;
    }
};
#else
struct Ipc {
    int fd = -1;
    bool denied = false; // a socket that refuses us (permission denied)
    bool open() {
        denied = false;
        std::vector<std::string> paths;
        if (const char* test = getenv("TB_DISCORD_PIPE")) paths.push_back(test);
        else {
            std::vector<std::string> dirs;
            for (const char* e : {"XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP"})
                if (const char* v = getenv(e))
                    if (*v) dirs.push_back(v);
            dirs.push_back("/tmp");
            // the plain install, then the Flatpak and Snap packages and Vesktop's Flatpak
            for (const std::string& d : dirs)
                for (const char* sub : {"", "/app/com.discordapp.Discord", "/snap.discord", "/.flatpak/dev.vencord.Vesktop/xdg-run"})
                    for (int i = 0; i < 10; i++) paths.push_back(d + sub + "/discord-ipc-" + std::to_string(i));
        }
        for (const std::string& p : paths) {
            sockaddr_un a = {};
            a.sun_family = AF_UNIX;
            if (p.size() >= sizeof a.sun_path) continue;
            memcpy(a.sun_path, p.c_str(), p.size() + 1);
            int s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
            if (s < 0) return false;
            fcntl(s, F_SETFD, FD_CLOEXEC);
            if (connect(s, (sockaddr*)&a, sizeof a) == 0) {
                fd = s;
                return true;
            }
            if (errno == EACCES) denied = true;
            ::close(s);
        }
        return false;
    }
    void close() {
        if (fd >= 0) ::close(fd);
        fd = -1;
    }
    bool write(const void* p, size_t n) {
        const char* c = (const char*)p;
        while (n) {
            ssize_t w = send(fd, c, n, MSG_NOSIGNAL);
            if (w < 0 && errno == EINTR) continue;
            if (w <= 0) return false;
            c += w;
            n -= (size_t)w;
        }
        return true;
    }
    int readable() {
        pollfd q = {fd, POLLIN, 0};
        int r = poll(&q, 1, 0);
        if (r < 0) return errno == EINTR ? 0 : -1;
        if (q.revents & POLLIN) return 1;
        return q.revents & (POLLERR | POLLHUP | POLLNVAL) ? -1 : 0;
    }
    bool read(void* p, size_t n) {
        char* c = (char*)p;
        while (n) {
            ssize_t r = recv(fd, c, n, 0);
            if (r < 0 && errno == EINTR) continue;
            if (r <= 0) return false;
            c += r;
            n -= (size_t)r;
        }
        return true;
    }
};
#endif

bool send_frame(Ipc& c, uint32_t op, const std::string& json) {
    std::string b(8 + json.size(), '\0');
    uint32_t len = (uint32_t)json.size();
    memcpy(&b[0], &op, 4);
    memcpy(&b[4], &len, 4);
    memcpy(&b[8], json.data(), json.size());
    return c.write(b.data(), b.size());
}

bool recv_frame(Ipc& c, uint32_t& op, std::string& json) {
    uint32_t hd[2];
    if (!c.read(hd, sizeof hd) || hd[1] > 64 * 1024) return false; // Discord's replies are a few KB
    op = hd[0];
    json.assign(hd[1], '\0');
    return hd[1] == 0 || c.read(&json[0], hd[1]);
}

// the first value of "key" in a JSON text: a string's contents or a bare token ("" if absent)
std::string json_field(const std::string& j, const char* key) {
    const std::string k = std::string("\"") + key + "\"";
    size_t p = j.find(k);
    if (p == std::string::npos) return "";
    p = j.find_first_not_of(" \t\r\n:", p + k.size());
    if (p == std::string::npos) return "";
    if (j[p] == '"') {
        size_t e = j.find('"', p + 1);
        return e == std::string::npos ? "" : j.substr(p + 1, e - p - 1);
    }
    return j.substr(p, j.find_first_of(",}] \t\r\n", p) - p);
}

std::string esc(const std::string& s) {
    std::string o;
    for (char ch : s) {
        if (ch == '"' || ch == '\\') o += '\\';
        o += (unsigned char)ch < 0x20 ? ' ' : ch;
    }
    return o;
}

// the activity's JSON. plain: only the fields every Discord knows, for one that refused the full one
std::string activity(const std::string& details, const std::string& state, bool plain) {
    std::string a = "{\"details\":\"" + esc(details) + "\"";
    if (!state.empty()) a += ",\"state\":\"" + esc(state) + "\"";
    a += ",\"timestamps\":{\"start\":" + std::to_string(s_sh->since) + "}";
    if (plain) return a + "}";
    // the player does not see the buttons on their own status, only the others do; the picture's link everyone sees
    return a + ",\"name\":\"" + k_name + "\",\"assets\":{\"large_image\":\"" + k_picture + "\",\"large_text\":\"" + k_name +
           "\",\"large_url\":\"" + k_site + "\"},\"buttons\":[{\"label\":\"Website\",\"url\":\"" + k_site +
           "\"},{\"label\":\"Join our Discord\",\"url\":\"" + k_server + "\"}]}";
}

// handshake, then wait up to 5 s for READY; refused = Discord turned the application down (do not keep asking)
bool handshake(Ipc& c, std::string& why, bool& refused) {
    if (!send_frame(c, OP_HANDSHAKE, "{\"v\":1,\"client_id\":\"" + std::string(k_app_id) + "\"}")) { why = "the connection broke"; return false; }
    for (auto end = Clock::now() + seconds(5); Clock::now() < end && shown();) {
        int r = c.readable();
        if (r < 0) { why = "the connection broke"; return false; }
        if (r == 0) { std::this_thread::sleep_for(std::chrono::milliseconds(20)); continue; }
        uint32_t op;
        std::string j;
        if (!recv_frame(c, op, j)) { why = "the connection broke"; return false; }
        if (op == OP_FRAME && json_field(j, "evt") == "READY") return true;
        if (op == OP_CLOSE) {
            why = "refused: " + json_field(j, "message");
            refused = true;
            return false;
        }
    }
    why = "no answer";
    return false;
}

void worker() {
    Ipc c;
    bool up = false;
    unsigned sent = 0;
    long nonce = 0;
    int delay = 2; // seconds before trying again while Discord is closed: doubles up to a minute
    bool told_denied = false;
    bool plain = false, was_shown = true;
    auto retry_at = Clock::now(), send_at = Clock::now();
    for (;; std::this_thread::sleep_for(std::chrono::milliseconds(250))) {
        auto now = Clock::now();
        if (!shown()) { // Discord takes the status away when the connection closes
            if (up) worker_log("status off");
            c.close();
            up = was_shown = false;
            continue;
        }
        if (!was_shown) { // the other program (launcher or game) had it: time for its connection to close
            was_shown = true;
            delay = 2;
            retry_at = now + std::chrono::milliseconds(500);
        }
        if (!up) {
            if (now < retry_at) continue;
            if (!c.open()) {
                if (c.denied && !told_denied) {
#ifdef _WIN32
                    worker_log("Discord runs as administrator and refuses other programs; start it normally to show your status");
#else
                    worker_log("Discord's socket refuses this program (permission denied)");
#endif
                    told_denied = true;
                }
                retry_at = now + seconds(delay);
                delay = std::min(delay * 2, 60);
                continue;
            }
            std::string why;
            bool refused = false;
            if (!handshake(c, why, refused)) {
                c.close();
                if (!shown()) continue;
                worker_log(why);
                retry_at = Clock::now() + seconds(refused ? 600 : delay);
                delay = std::min(delay * 2, 60);
                continue;
            }
            up = true;
            delay = 2;
            sent = 0;
            send_at = now;
            worker_log("connected");
        }
        // Discord's replies and pings
        bool lost = false;
        for (int r; !lost && (r = c.readable()) != 0;) {
            uint32_t op;
            std::string j;
            if (r < 0 || !recv_frame(c, op, j)) lost = true;
            else if (op == OP_PING) lost = !send_frame(c, OP_PONG, j);
            else if (op == OP_CLOSE) lost = true;
            else if (op == OP_FRAME && json_field(j, "evt") == "ERROR") {
                worker_log("error: " + json_field(j, "message"));
                if (!plain) sent = 0; // once more without what it may not know
                plain = true;
            }
        }
        if (!lost && now >= send_at) {
            std::string act;
            unsigned ver;
            {
                std::lock_guard<std::mutex> l(s_sh->m);
                act = activity(s_sh->details, s_sh->state, plain);
                ver = s_sh->version;
            }
            if (ver != sent) {
                std::string msg = "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(s_sh->pid) + ",\"activity\":" + act +
                                  "},\"nonce\":\"" + std::to_string(++nonce) + "\"}";
                if (!send_frame(c, OP_FRAME, msg)) lost = true;
                sent = ver;
                send_at = now + seconds(4); // Discord takes at most 5 updates per 20 s
            }
        }
        if (lost) {
            c.close();
            up = false;
            retry_at = now + seconds(5);
            worker_log("disconnected");
        }
    }
}
} // namespace

void discord_ipc_start(long long since) {
    if (s_sh) return;
    s_sh = new Shared;
    s_sh->since = since;
#ifdef _WIN32
    s_sh->pid = GetCurrentProcessId();
#else
    s_sh->pid = (unsigned long)getpid();
#endif
    std::thread(worker).detach();
}

void discord_ipc_show(const std::string& details, const std::string& state) {
    if (!s_sh) return;
    std::lock_guard<std::mutex> l(s_sh->m);
    s_sh->shown = true;
    if (s_sh->version && s_sh->details == details && s_sh->state == state) return;
    s_sh->details = details;
    s_sh->state = state;
    s_sh->version++;
}

void discord_ipc_hide() {
    if (!s_sh) return;
    std::lock_guard<std::mutex> l(s_sh->m);
    s_sh->shown = false;
}

std::string discord_ipc_log() {
    std::string log;
    if (!s_sh) return log;
    std::lock_guard<std::mutex> l(s_sh->m);
    log.swap(s_sh->log);
    return log;
}
