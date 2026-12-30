// problem_reports.cpp - see problem_reports.h
//
// In reports/: a file for each report that waits, named after when it was made; last.json, the newest one, to be read in the
// settings; today.txt, the day and what was reported in it.
#include "problem_reports.h"
#include "http.h"
#include "launcher/ui/plat.h"
#include "problem_text.h"
#include "server_address.h"
#include "shared/files.h"
#include "shared/settings.h"
#include <atomic>
#include <cstdlib>
#include <mutex>
#include <vector>

namespace problem_reports {
namespace {

constexpr int MOST_A_DAY = 5;
constexpr long long A_DAY = 24 * 60 * 60, KEPT_FOR = 14 * A_DAY; // seconds
constexpr long long MOST_READ = 4 << 20;                          // bytes of a log, its end
const wchar_t kSuffix[] = L".json", kLast[] = L"last.json", kToday[] = L"today.txt";

std::wstring s_folder;
std::string s_version;
void (*s_changed)();
std::mutex s_mutex;                                               // the files of reports/
std::atomic<bool> s_sending{false}, s_again{false};

typedef std::lock_guard<std::mutex> Lock;

bool allowed() { return g_settings.problem_reports == REPORTS_YES; }
std::wstring reports(const std::wstring& name) { return s_folder + L"reports" + plat::kSep + name; }

std::string read(const std::wstring& path) {
    std::string text;
    const long long size = plat::file_info(path).size;
    FILE* const file = plat::open_file(path, "rb");
    if (!file) return text;
    if (size > MOST_READ) fseek(file, (long)(size - MOST_READ), SEEK_SET);
    char part[16384];
    for (size_t n; (n = fread(part, 1, sizeof part, file)) > 0;) text.append(part, n);
    fclose(file);
    return text;
}

bool write(const std::wstring& path, const std::string& text) {
    FILE* const file = plat::open_file(path, "wb");
    if (!file) return false;
    const bool whole = fwrite(text.data(), 1, text.size(), file) == text.size();
    return (fclose(file) == 0) & whole;
}

void remove(const std::wstring& path) {
    std::string there;
    if (plat::to_ini_path(path, there)) file_delete(there);
}

// The reports that wait, the oldest first; the ones that waited too long are dropped
std::vector<std::wstring> waiting() {
    std::vector<std::wstring> names;
    for (const std::wstring& name : plat::list_files(reports(L""), kSuffix)) {
        if (name == kLast) continue;
        if (plat::now_seconds() - wcstoll(name.c_str(), nullptr, 10) > KEPT_FOR) remove(reports(name));
        else names.push_back(name);
    }
    return names;
}

// ---------------------------------------------------------------- made
// Whether one more may be made today, and no equal one was. Then it is written down
bool one_more_today(const problem_text::Report& report) {
    const std::string day = std::to_string(plat::now_seconds() / A_DAY), what = s_version + " " + report.kind + " " + report.where;
    std::string kept = read(reports(kToday));
    if (kept.substr(0, kept.find('\n')) != day) kept = day + "\n";
    int made = -1;                                                // the first line is the day
    for (const char c : kept) made += c == '\n';
    if (made >= MOST_A_DAY || kept.find("\n" + what + "\n") != std::string::npos) return false;
    return write(reports(kToday), kept + what + "\n");
}

std::vector<std::string> names_of_player() {
    std::vector<std::string> names = {g_settings.nickname};
    for (const char* variable : {"USER", "USERNAME", "LOGNAME"}) if (const char* name = getenv(variable)) names.push_back(name);
    return names;
}

void make(problem_text::Run run, const std::string& version) {
    run.names = names_of_player();
    const std::vector<problem_text::Report> made = problem_text::reports_of(run);
    if (made.empty()) return;
    Lock lock(s_mutex);
    plat::make_dirs(reports(L""));
    int which = 0;
    for (const problem_text::Report& report : made) {
        if (!one_more_today(report)) continue;
        const std::string json = problem_text::to_json(report, version);
        write(reports(std::to_wstring(plat::now_seconds()) + L"-" + std::to_wstring(which++) + kSuffix), json);
        write(reports(kLast), json);
    }
}

// What the battles' game left, if anything; then it is taken away, so that it is looked at once
void look_at_battles(int code, bool code_known) {
    const std::wstring path = s_folder + plat::from_utf8(session_facts::FILE_NAME);
    problem_text::Run run;
    run.facts = session_facts::read(read(path));
    if (run.facts.empty()) return;
    remove(path);
    const auto ended = run.facts.find("ended"), version = run.facts.find("version");
    run.code_known = code_known || ended != run.facts.end();
    run.code = code_known ? code : run.code_known ? atoi(ended->second.c_str()) : 0;
    run.log = read(s_folder + L"teambuddies.log");
    if (allowed()) make(run, version == run.facts.end() ? s_version : version->second);
}

// ---------------------------------------------------------------- sent
// false: the server can't be reached or has no time, so this one and those after it wait
bool send_one(const std::wstring& name) {
    std::string json;
    { Lock lock(s_mutex); json = read(reports(name)); }
    http::Reply reply;
    constexpr size_t MOST_ANSWER = 4096;
    if (!http::send("POST", server_address() + "/api/v1/problems", "", json, true, MOST_ANSWER, reply)) return false;
    const bool later = reply.status == 408 || reply.status == 429 || reply.status >= 500;
    if (later) return false;
    Lock lock(s_mutex);
    remove(reports(name));                                        // taken, or refused: it would be again
    return true;
}

void send_all() {
    do {
        s_again = false;
        std::vector<std::wstring> names;
        { Lock lock(s_mutex); names = waiting(); }
        for (const std::wstring& name : names) if (!allowed() || !send_one(name)) break;
    } while (s_again);
    s_sending = false;
    if (s_changed) s_changed();
}

void send() {
    const bool test = getenv("TB_INI") || getenv("TB_HIDDEN");    // test runs leave the real server alone
    if (!allowed() || (test && !server_is_a_test())) return;
    s_again = true;
    if (!s_sending.exchange(true) && !plat::run_thread(send_all)) s_sending = false;
}

} // namespace

void init(const std::wstring& folder, const std::string& version, void (*changed)()) {
    s_folder = folder;
    s_version = version;
    s_changed = changed;
}

void look_back() {
    look_at_battles(0, false);
    send();
}

void game_ended(bool story, int code, bool stopped) {
    if (!story) look_at_battles(stopped ? 0 : code, true);
    else if (allowed()) {
        problem_text::Run run;
        run.story = true;
        run.code = stopped ? 0 : code;
        run.code_known = true;
        run.log = read(s_folder + L"story" + plat::kSep + L"teambuddies.log");
        make(run, s_version);
    }
    send();
}

void answered() {
    if (allowed()) { send(); return; }
    Lock lock(s_mutex);
    for (const std::wstring& name : waiting()) remove(reports(name));
}

std::string last() {
    Lock lock(s_mutex);
    return read(reports(kLast));
}

bool last_is_sent() {
    Lock lock(s_mutex);
    return waiting().empty();
}

} // namespace problem_reports
