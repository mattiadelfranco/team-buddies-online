// make_game.cpp - makes a game ready on the player's own PC, from the player's own disc. The launcher runs it the first time
// (launcher/services/buddy_voices.cpp); it comes in the package with all it needs, in one folder:
//   maker/make_game                       this program
//   maker/bin/                            convert_disc; and, for the story, LLVM's clang and lld (nothing of the system's: no SDK, no compiler)
//   maker/story.tar.xz or .zip            Story Mode's game, for the system
// usage: make_game <disc .cue> <the launcher's folder> TeamBuddiesEU | story
// TeamBuddiesEU is the battles' game, this version's: it only needs its data files, which convert_disc makes. story is Story Mode's, the
// 0.19 engine (the branch stable-0.19): its program, with a recompiler and sources of its own, is unpacked into <folder>/story/
// (tools/package_story.sh there makes the archive), and its code library, story/<game>.code, is made from the disc.
// It works in <folder>/making/ (making-story/) and keeps what is done there, so a stopped run goes on where it was. Output, for the
// launcher: "PROGRESS <percent> <step>" and, before it fails (exit 1), "ERROR <DISC, SPACE, WRITE, TOOLS or BUILD> <text>".
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
namespace fs = std::filesystem;

typedef std::chrono::steady_clock Clock;
typedef std::vector<fs::path> Args; // paths, so that every name survives on Windows (plain words are paths too)

static void progress(int pct, const char* step) {
    printf("PROGRESS %d %s\n", pct, step);
    fflush(stdout);
}
[[noreturn]] static void fail(const char* kind, const std::string& text) {
    printf("ERROR %s %s\n", kind, text.c_str());
    fflush(stdout);
    std::_Exit(1);
}

static std::string read_all(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}
static bool write_all(const fs::path& p, const std::string& s) {
    std::ofstream f(p, std::ios::binary);
    f << s;
    f.close();
    return !f.fail();
}
static std::string hash_text(const std::string& s) {
    uint64_t h = 1469598103934665603ull;
    for (unsigned char c : s) h = (h ^ c) * 1099511628211ull;
    char b[17];
    snprintf(b, sizeof b, "%016llx", (unsigned long long)h);
    return b;
}

// runs a program in dir, its output in log; its exit code, or -1 if it did not start or crashed
static int run(const Args& a, const fs::path& dir, const fs::path& log) {
#ifdef _WIN32
    static std::mutex one; // a handle made inheritable for one program must not reach another started meanwhile
    std::wstring cmd;
    for (const fs::path& p : a) {
        std::wstring q;
        size_t back = 0;
        for (wchar_t c : p.wstring()) { // the C runtime's rule: backslashes count double before a quote
            if (c == L'"') q.append(back + 1, L'\\');
            back = c == L'\\' ? back + 1 : 0;
            q += c;
        }
        q.append(back, L'\\');
        cmd += (cmd.empty() ? L"\"" : L" \"") + q + L"\"";
    }
    PROCESS_INFORMATION pi = {};
    {
        std::lock_guard<std::mutex> lock(one);
        SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
        HANDLE out = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE) return -1;
        STARTUPINFOW si = {};
        si.cb = sizeof si;
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = si.hStdError = out;
        const BOOL ok = CreateProcessW(a[0].c_str(), &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS,
                                       nullptr, dir.c_str(), &si, &pi);
        CloseHandle(out);
        if (!ok) return -1;
    }
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = (DWORD)-1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return code > 255 ? -1 : (int)code; // more: Windows ended it (a missing DLL, a crash)
#else
    std::vector<char*> v;
    for (const fs::path& p : a) v.push_back(const_cast<char*>(p.c_str()));
    v.push_back(nullptr);
    const pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        const int fd = open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0 || dup2(fd, 1) < 0 || dup2(fd, 2) < 0 || chdir(dir.c_str()) != 0) _exit(126);
        execv(v[0], v.data());
        _exit(126);
    }
    int st = 0;
    while (waitpid(pid, &st, 0) < 0)
        if (errno != EINTR) return -1;
    return WIFEXITED(st) && WEXITSTATUS(st) != 126 ? WEXITSTATUS(st) : -1;
#endif
}

static const std::string GAME = "TeamBuddiesEU"; // the program's name, of either game: its library is GAME.code
static const unsigned CODE_ROOM = 300;           // MB that making the story's code takes on the disk, most of them only meanwhile
static const unsigned DATA_ROOM = 950;           // and the battles' data files, which stay

static void need_room(const fs::path& folder, unsigned megabytes) {
    std::error_code e;
    const fs::space_info room = fs::space(folder, e);
    if (!e && room.available < (uint64_t)megabytes << 20) fail("SPACE", "less than " + std::to_string(megabytes) + " MB free");
}

// Hands on how far a program has got: while this lives, each new line "PROGRESS <percent>" of the program's log is told to the launcher
class FollowedLog {
public:
    explicit FollowedLog(const fs::path& log) : log_(log), follower_([this] { follow(); }) {}
    ~FollowedLog() {
        over_ = true;
        follower_.join();
    }

private:
    void follow() {
        const std::string mark = "PROGRESS ";
        int told = 0;
        while (!over_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            const std::string text = read_all(log_);
            const size_t last = text.rfind(mark);
            const int percent = last == std::string::npos ? 0 : atoi(text.c_str() + last + mark.size());
            if (percent > told) progress(told = percent, "Making the game");
        }
    }

    const fs::path log_;
    std::atomic<bool> over_{false};
    std::thread follower_;                           // last: it begins once the rest is there
};

// The game's data files, <dest>/game_data/ (converter/game_data.h): converter/convert_disc.cpp makes them
static void make_data(const fs::path& maker, const fs::path& cue, const fs::path& dest, const fs::path& work) {
#ifdef _WIN32
    const fs::path converter = maker / "bin" / "convert_disc.exe";
#else
    const fs::path converter = maker / "bin" / "convert_disc";
#endif
    std::error_code e;
    if (!fs::exists(converter, e)) fail("TOOLS", "missing maker/bin/convert_disc");
    progress(1, "Reading the game's data from your disc");
    fs::create_directories(work, e);
    if (!fs::exists(work, e)) fail("WRITE", "can't write in the game's folder");
    need_room(work, DATA_ROOM);
    enum { DONE = 0, DISC_FAILED = 3, WRITE_FAILED = 4 }; // convert_disc's endings
    int ending;
    {
        const FollowedLog followed(work / "convert.log");
        ending = run({converter, cue, dest}, work, work / "convert.log");
    }
    switch (ending) {
    case DONE: break;
    case DISC_FAILED: fail("DISC", "the disc image can't be read, or was changed");
    case WRITE_FAILED: fail("WRITE", "can't write the game's data files");
    default: fail("TOOLS", "the disc's converter stopped");
    }
    fs::remove_all(work, e);
    // what the versions up to 0.19 made of the disc for this game: a library of its code
    for (const char* old : {".code", ".code.id"}) fs::remove(dest / (GAME + old), e);
}

// The header the story's recompiler has just written says which of its kit's own files, in src/, the code includes.
static void need_included(const fs::path& header, const fs::path& src, const fs::path& release) {
    const std::string begins = "#include \"";
    std::ifstream f(header);
    std::error_code e;
    for (std::string line; std::getline(f, line);) {
        if (line.rfind(begins, 0) != 0) continue;
        const fs::path file = src / line.substr(begins.size(), line.find('"', begins.size()) - begins.size());
        if (!fs::exists(file, e)) fail("TOOLS", "missing " + file.lexically_relative(release).generic_string());
    }
}

// The story's code library, <dest>/<GAME>.code. tools: the release's maker/, with the compiler; kit: the folder with the
// story's own recompiler, sources and id.txt; work: where the pieces are made.
static void make_code(const fs::path& tools, const fs::path& kit, const fs::path& cue, const fs::path& dest, const fs::path& work) {
    const fs::path src = kit / "src", gen = work / "code", obj = work / "obj";
#ifdef _WIN32
    const std::string exe = ".exe", linker = "lld-link.exe";
    const Args target = {"--target=x86_64-pc-windows-msvc"};
#elif defined __APPLE__
    const std::string exe, linker = "ld64.lld";
    const Args target = {"--target=arm64-apple-macos26.0"};
#else
    const std::string exe, linker = "ld.lld";
    const Args target = {"--target=x86_64-unknown-linux-gnu", "-fPIC", "-fno-semantic-interposition"};
#endif
    const fs::path clang = tools / "bin" / ("clang" + exe), lld = tools / "bin" / linker, recomp = kit / ("recomp" + exe);
    std::error_code e;
    for (const fs::path& p : {clang, lld, recomp, src / "module.cpp", src / "extra_seeds_pal.txt", kit / "id.txt"})
        if (!fs::exists(p, e)) fail("TOOLS", "missing " + p.lexically_relative(tools.parent_path()).generic_string());
    const std::string id = read_all(kit / "id.txt");

    progress(1, "Getting ready");
    fs::create_directories(gen, e);
    fs::create_directories(obj, e);
    if (!write_all(work / "probe", "x")) fail("WRITE", "can't write in the game's folder");
    fs::remove(work / "probe", e);
    need_room(work, CODE_ROOM);
    const std::string was = read_all(work / "game.txt"), now = GAME + "\n" + id;
    if (was != now) { // another disc's or another version's half-done work
        for (const fs::path& d : {gen, obj}) { fs::remove_all(d, e); fs::create_directories(d, e); }
        write_all(work / "game.txt", now);
    }

    progress(3, "Reading the game from your disc");
    for (const fs::directory_entry& f : fs::directory_iterator(gen, e))
        if (f.path().extension() == ".cpp") fs::remove(f.path(), e);
    e.clear();
    // relative names for the recompiler's own files: it opens them in the system's code page
    int rc = run({recomp, cue, "code", src / "extra_seeds_pal.txt"}, work, work / "recomp.log");
    if (rc != 0 || !fs::exists(gen / "rec_table.cpp", e))
        fail(rc < 0 ? "TOOLS" : "DISC", rc < 0 ? "the recompiler didn't start" : "the disc image can't be read, or was changed");
    need_included(gen / "rec_funcs.h", src, tools.parent_path());

    struct Job { fs::path src, obj; uint64_t size; };
    std::vector<Job> jobs;
    uint64_t total = 0;
    for (const fs::directory_entry& f : fs::directory_iterator(gen, e))
        if (f.path().extension() == ".cpp") jobs.push_back({f.path(), obj / f.path().stem(), (uint64_t)f.file_size(e) + 1});
    jobs.push_back({src / "module.cpp", obj / "module", 1});
    for (Job& j : jobs) { j.obj += ".o"; total += j.size; }
    std::sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) { return a.size != b.size ? a.size > b.size : a.src < b.src; });

    // the switches of tools/build_module.sh, which every PC must share: online play needs the same code everywhere
    Args flags = target;
    for (const char* f : {"-DTB_MODULE", "-std=c++17", "-O2", "-w", "-fwrapv", "-fno-strict-aliasing", "-ffp-contract=off", "-ffreestanding",
                          "-nostdinc", "-fexceptions", "-funwind-tables", "-fno-stack-protector"})
        flags.push_back(f);
    const unsigned cores = std::clamp(std::thread::hardware_concurrency(), 1u, 16u);
    std::atomic<size_t> next{0};
    std::atomic<uint64_t> done{0};
    std::atomic<int> bad{0};
    // the largest files go first, so what is running counts too, by how long its size should take: a guess for this
    // game's code (35 s of one core) until the first ones are done
    struct Running { uint64_t size = 0; Clock::time_point since; };
    std::mutex say; // running, worked_s, worked_size
    std::vector<Running> running(cores);
    double worked_s = 0;
    uint64_t worked_size = 0;
    int shown = 6;
    const auto tell = [&] { // with say held
        const double each = worked_size ? worked_s / worked_size : 35.0 / total;
        double sum = (double)done;
        for (const Running& r : running)
            if (r.size) sum += r.size * std::min(0.9, std::chrono::duration<double>(Clock::now() - r.since).count() / (each * r.size));
        const int pct = 6 + (int)(90 * std::min(1.0, sum / total));
        if (pct > shown) progress(shown = pct, "Making the game");
    };
    const std::string headers = read_all(gen / "rec_funcs.h") + now;
    progress(6, "Making the game");
    const auto worker = [&](unsigned me) {
        for (size_t i; !bad && (i = next++) < jobs.size();) {
            const Job& j = jobs[i];
            std::error_code ec;
            fs::path mark = j.obj, log = j.obj;
            mark += ".done";
            log += ".log";
            const std::string want = hash_text(read_all(j.src) + headers);
            if (!fs::exists(j.obj, ec) || read_all(mark) != want) {
                fs::remove(mark, ec);
                Args a = {clang};
                a.insert(a.end(), flags.begin(), flags.end());
                for (const fs::path& p : {fs::path("-I"), src / "include", fs::path("-I"), src, fs::path("-I"), gen, fs::path("-c"), j.src, fs::path("-o"), j.obj})
                    a.push_back(p);
                const Clock::time_point since = Clock::now();
                {
                    std::lock_guard<std::mutex> lock(say);
                    running[me] = {j.size, since};
                }
                const int r = run(a, work, log);
                {
                    std::lock_guard<std::mutex> lock(say);
                    running[me].size = 0;
                    worked_s += std::chrono::duration<double>(Clock::now() - since).count();
                    worked_size += j.size;
                    if (r == 0) done += j.size;
                    tell();
                }
                if (r != 0) { bad = r < 0 ? 2 : 1; return; }
                write_all(mark, want);
            } else {
                std::lock_guard<std::mutex> lock(say);
                done += j.size;
                tell();
            }
        }
    };
    std::vector<std::thread> threads;
    for (unsigned i = 0; i < cores; i++) threads.emplace_back(worker, i);
    std::atomic<bool> over{false};
    std::thread clock([&] {
        for (int n = 0; !over; n++) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::lock_guard<std::mutex> lock(say);
            if (n % 10 == 9 && !bad) tell();
        }
    });
    for (std::thread& t : threads) t.join();
    over = true;
    clock.join();
    if (bad) fail(bad == 2 ? "TOOLS" : "BUILD", bad == 2 ? "the compiler didn't start" : "the compiler stopped");

    progress(97, "Putting it together");
    const fs::path out = work / (GAME + ".code");
    Args a = {lld};
#ifdef _WIN32
    for (const char* f : {"/nologo", "/dll", "/noentry", "/nodefaultlib", "/machine:x64", "/Brepro"}) a.push_back(f);
    a.push_back(L"/out:" + out.wstring());
    a.push_back(L"/implib:" + (work / "module.lib").wstring());
#elif defined __APPLE__
    for (const char* f : {"-arch", "arm64", "-platform_version", "macos", "26.0", "26.0", "-dylib", "-undefined", "dynamic_lookup", "-adhoc_codesign", "-install_name"})
        a.push_back(f);
    for (const fs::path& p : {fs::path(GAME + ".code"), fs::path("-o"), out}) a.push_back(p);
#else
    for (const char* f : {"-shared", "-Bsymbolic", "--eh-frame-hdr", "--build-id=none", "-soname"}) a.push_back(f);
    for (const fs::path& p : {fs::path(GAME + ".code"), fs::path("-o"), out}) a.push_back(p);
#endif
    std::sort(jobs.begin(), jobs.end(), [](const Job& x, const Job& y) { return x.obj < y.obj; });
    for (const Job& j : jobs) a.push_back(j.obj);
#ifdef _WIN32
    a.push_back(src / (GAME + ".lib"));
#elif defined __APPLE__
    a.push_back(src / "libSystem.tbd");
#endif
    rc = run(a, work, work / "link.log");
    if (rc != 0) fail(rc < 0 ? "TOOLS" : "BUILD", "the linker stopped");

    // the id goes away first and comes back last: a library with its id is a whole one
    const fs::path final = dest / (GAME + ".code"), final_id = dest / (GAME + ".code.id");
    fs::remove(final_id, e);
    fs::rename(out, final, e);
    if (e || !write_all(final_id, id)) fail("WRITE", "can't put the game in its folder");
    fs::remove_all(work, e);
}

#ifdef _WIN32
static const char* const STORY_ARCHIVE = "story.zip";
#else
static const char* const STORY_ARCHIVE = "story.tar.xz";
#endif

// Unpacks an archive with the system's own tar, as the updater does (launcher/windows/update.cpp, launcher/sdl/update_linux.cpp).
static void unpack(const fs::path& archive, const fs::path& folder, const fs::path& log) {
#ifdef _WIN32
    wchar_t system[MAX_PATH];
    GetSystemDirectoryW(system, MAX_PATH);
    const fs::path tar = fs::path(system) / "tar.exe";
#else
    const fs::path tar = fs::exists("/usr/bin/tar") ? "/usr/bin/tar" : "/bin/tar";
#endif
    const int rc = run({tar, "-xf", archive, "-C", folder}, folder, log);
    if (rc != 0) fail(rc < 0 ? "TOOLS" : "WRITE", "the story's files couldn't be unpacked");
}

// Story Mode's game, <dest>/story/. The archive's id comes last into the folder, as pack.id: with it all of it is there.
static void make_story(const fs::path& maker, const fs::path& cue, const fs::path& dest) {
    const fs::path archive = maker / STORY_ARCHIVE, story = dest / "story", work = dest / "making-story";
    const std::string pack = read_all(maker / "story.id"), code = GAME + ".code", code_id = code + ".id";
    std::error_code e;
    if (pack.empty() || !fs::exists(archive, e)) fail("TOOLS", std::string("missing maker/") + STORY_ARCHIVE);
#ifndef _WIN32
    if (nice(10) < 0) {} // it works behind the player's back: whatever else runs goes first (on Windows run() sees to it)
#endif

    if (read_all(work / "pack.id") != pack) { // not unpacked yet by a run that was stopped
        progress(1, "Unpacking the story's game");
        const fs::path fresh = dest / "story.new";
        fs::remove_all(fresh, e);
        fs::create_directories(fresh, e);
        if (!fs::exists(fresh, e)) fail("WRITE", "can't write in the game's folder");
        need_room(fresh, CODE_ROOM);
        unpack(archive, fresh, dest / "story-unpack.log");
        fs::remove(dest / "story-unpack.log", e);
        // a correction that leaves the game's code alone: the code made before is still good
        if (read_all(story / code_id) == read_all(fresh / "maker" / "id.txt")) {
            fs::rename(story / code, fresh / code, e);
            if (!e) fs::rename(story / code_id, fresh / code_id, e);
        }
        fs::remove_all(story, e); // nothing of the player's is in it: saves and settings are in dest
        fs::rename(fresh, story, e);
        if (e) fail("WRITE", "can't put the story's game in its folder");
        fs::create_directories(work, e);
        if (!write_all(work / "pack.id", pack)) fail("WRITE", "can't write in the game's folder");
    }
    if (read_all(story / code_id) != read_all(story / "maker" / "id.txt")) make_code(maker, story / "maker", cue, story, work);
    if (!write_all(story / "pack.id", pack)) fail("WRITE", "can't write in the story's folder");
    fs::remove_all(work, e);
}

static int make(const fs::path& maker, const fs::path& cue, const fs::path& dest, const std::string& game) {
    if (game == "story") make_story(maker, cue, dest);
    else if (game == GAME) make_data(maker, cue, dest, dest / "making");
    else fail("BUILD", "unknown game " + game);
    progress(100, "Ready");
    return 0;
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    wchar_t me[32768];
    const fs::path self(std::wstring(me, GetModuleFileNameW(nullptr, me, 32768)));
#else
int main(int argc, char** argv) {
    const fs::path self = fs::absolute(argv[0]);
#endif
    if (argc != 4) { fprintf(stderr, "usage: make_game <disc .cue> <the launcher's folder> TeamBuddiesEU | story\n"); return 2; }
    try {
        return make(self.parent_path(), fs::absolute(argv[1]), fs::absolute(argv[2]), fs::path(argv[3]).string());
    } catch (const std::exception& x) { // a file that went away, a full disk
        fail("WRITE", x.what());
    }
}
