// game_maker.cpp - see game_maker.h.
#include "game_maker.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/words.h"
#include <algorithm>
#include <cmath>

#ifdef _WIN32
static const wchar_t* const kProgram = L"make_game.exe";
#else
static const wchar_t* const kProgram = L"make_game";
#endif

static bool exists(const std::wstring& p) { return plat::file_info(p).exists; }
static std::wstring program(const std::wstring& dir) { return dir + L"maker" + plat::kSep + kProgram; }

bool maker_there(const std::wstring& dir) { return exists(program(dir)); }

std::string maker_text(const std::wstring& path, size_t most) {
    std::string s;
    if (FILE* f = plat::open_file(path, "rb")) {
        char b[4096];
        for (size_t n; s.size() < most && (n = fread(b, 1, sizeof b, f)) > 0;) s.append(b, n);
        fclose(f);
    }
    return s;
}

void GameMaker::fail(const std::wstring& kind, const std::wstring& text) {
    error = kind;
    error_text = text;
}

void GameMaker::start(const std::wstring& launcher_dir, const std::wstring& disc_cue) {
    if (job) return;
    dir = launcher_dir;
    cue = disc_cue;
    pct = 0;
    since = 0;
    done = false;
    error.clear();
    error_text.clear();
    job = plat::bg_start(program(dir), dir, {plat::to_utf8(cue), plat::to_utf8(dir.substr(0, dir.size() - 1)), which}, {}, dir + log);
    if (!job) fail(exists(dir + log) ? L"TOOLS" : L"WRITE", L"make_game didn't start");
}

void GameMaker::stop() {
    if (!job) return;
    plat::bg_stop(job);
    job = 0;
}

bool GameMaker::poll() {
    if (!job) return false;
    int code = -1;
    const bool alive = plat::bg_running(job, &code); // asked first: the log is whole once it has ended
    const std::string all = maker_text(dir + log, 1 << 20);
    std::wstring kind = L"BUILD", why = L"make_game ended with " + std::to_wstring(code);
    for (size_t at = 0; at < all.size();) {
        size_t end = all.find('\n', at);
        if (end == std::string::npos) end = all.size();
        std::string l = all.substr(at, end - at);
        at = end + 1;
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.rfind("PROGRESS ", 0) == 0) pct = std::clamp(atoi(l.c_str() + 9), 0, 100);
        else if (l.rfind("ERROR ", 0) == 0) {
            const size_t sp = std::min(l.find(' ', 6), l.size());
            kind = plat::from_utf8(l.substr(6, sp - 6));
            why = plat::from_utf8(l.substr(std::min(sp + 1, l.size())));
        }
    }
    if (!since && pct >= 6) { since = plat::ticks_ms(); since_pct = pct; }
    if (alive) return false;
    stop();
    done = code == 0;
    if (!done) fail(all.empty() ? L"TOOLS" : kind, why);
    return true;
}

bool GameMaker::begun() const { return plat::file_info(dir + work).dir; }

std::wstring GameMaker::time_left() const {
    if (!since || pct <= since_pct + 3) return L"";
    const double secs = (double)(plat::ticks_ms() - since) / 1000 / (pct - since_pct) * (100 - pct);
    if (secs < 20 && pct >= 70) return T(L"Almost there");
    if (secs < 40) return T(L"Less than a minute left");
    if (secs < 75) return T(L"About a minute left");
    return TF(L"About {0} minutes left", {std::to_wstring((int)std::ceil(secs / 60))});
}

bool GameMaker::copy_report() {
    std::string s = "Team Buddies: the game could not be made\n" + plat::to_utf8(plat::kSystem) + ", " + which + ", " +
                    plat::to_utf8(error + L" " + error_text) + "\n";
    const std::wstring in = dir + work + plat::kSep, obj = in + L"obj" + plat::kSep;
    std::vector<std::wstring> logs = {dir + log, in + L"convert.log", in + L"recomp.log", in + L"link.log"};
    for (const std::wstring& n : plat::list_files(obj, L".log")) logs.push_back(obj + n.substr(n.find_last_of(L"\\/") + 1));
    for (const std::wstring& l : logs) {
        const std::string t = maker_text(l, 1 << 20);
        if (t.empty()) continue;
        s += "\n== " + plat::to_utf8(l.substr(dir.size())) + "\n" + t.substr(t.size() > 1500 ? t.size() - 1500 : 0);
    }
    // it gets pasted in public: the folders, which often name the player, stay out
    for (const std::wstring& path : {cue, dir}) {
        const std::string folder = plat::to_utf8(path.substr(0, path.find_last_of(L"\\/") + 1));
        for (size_t at = 0; folder.size() > 1 && (at = s.find(folder, at)) != std::string::npos;) s.erase(at, folder.size());
    }
    return plat::copy_text(s);
}

MakerWords maker_words(const std::wstring& error) {
    if (error == L"DISC")
        return {T(L"This copy of the disc can't be used"), T(L"The game's files on it are damaged or were changed. Make a new copy of your disc, or choose another one."), true};
    if (error == L"SPACE")
        return {T(L"Not enough room on the disk"), T(L"Making the game needs about 300 MB, most of it only for a few minutes. Free some space, then try again."), false};
    if (error == L"WRITE")
        return {T(L"This folder can't be written to"), T(L"Move the whole Team Buddies folder somewhere of yours, like Documents or the desktop, and open the launcher there."), false};
    if (error == L"TOOLS")
        return {T(L"A part of Team Buddies is missing or blocked"), T(L"An antivirus may have stopped it, or the folder wasn't unpacked whole. Unpack the download again; if it happens again, "
                                                                 L"allow this folder in your antivirus."), false};
    return {T(L"The game couldn't be made"), T(L"Try again: it goes on from where it stopped. If it stops again, copy the report and paste it on our Discord."), false};
}
