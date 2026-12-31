// problem_text.cpp - see problem_text.h
#include "problem_text.h"
#include "shared/game_exit.h"
#include "shared/pc_facts.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <regex>

namespace problem_text {
namespace {

constexpr size_t MOST_LOG = 32 * 1024, MOST_TEXT = 200;
constexpr int LONG_HANG = 6;            // seconds without a picture, for a game that went on by itself afterwards

bool begins(const std::string& text, const char* with) { return text.rfind(with, 0) == 0; }

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        lines.push_back(text.substr(at, end - at));
        if (!lines.back().empty() && lines.back().back() == '\r') lines.back().pop_back();
        at = end + 1;
    }
    return lines;
}

// ---------------------------------------------------------------- where the program was
struct Frame {
    std::string module, symbol, offset;  // the program or library, without its folder; the routine; both may be ""
    bool from_module = false;            // offset is from where the module begins, not the routine
    bool of_game() const { return module.empty() || begins(module, "TeamBuddies"); }
    std::string place() const { return symbol.empty() ? module + "+0x" + offset : symbol; }
    std::string line() const { return "  " + (from_module ? module + "+0x" + offset + (symbol.empty() ? "" : " " + symbol) : module + " " + symbol + "+0x" + offset); }
};

// One line of a stack, as each system writes it
bool read_frame(const std::string& line, Frame& frame) {
    static const std::regex windows("^  ([^ +]+\\.[A-Za-z]{3})\\+0x([0-9A-Fa-f]+)(?: (.+)\\+0x[0-9A-Fa-f]+)?$");
    static const std::regex windows_story("^  ([^ ].*)\\+0x([0-9A-Fa-f]+)$");
    static const std::regex linux_one("^([^ ].*)\\((.*)\\+0x([0-9a-f]+)\\) ?\\[0x[0-9a-f]+\\]$");
    static const std::regex mac("^[0-9]+ +([^ ].*[^ ]) +0x[0-9a-f]+ (.+) \\+ ([0-9]+)$");
    std::smatch m;
    if (std::regex_match(line, m, windows)) frame = {m[1], m[3], m[2], true};
    else if (std::regex_match(line, m, windows_story)) frame = {"", m[1], m[2], false};
    else if (std::regex_match(line, m, linux_one)) frame = {m[1], m[2], m[3], m[2].length() == 0};
    else if (std::regex_match(line, m, mac)) {
        char offset[32];
        snprintf(offset, sizeof offset, "%llx", strtoull(m[3].str().c_str(), nullptr, 10));
        frame = {m[1], m[2], offset, false};
    } else return false;
    frame.module.erase(0, frame.module.find_last_of("/\\") + 1);
    return true;
}

// Where the stack that begins after lines[at] was, in the game itself; "" if it cannot be told. Not on Windows, the stack
// begins with the game's own answer to the signal: what matters comes after the system's frame that called it
std::string place_after(const std::vector<std::string>& lines, size_t at) {
    std::vector<Frame> stack;
    Frame frame;
    for (size_t i = at + 1; i < lines.size() && read_frame(lines[i], frame); i++) stack.push_back(frame);
    size_t first = 0;
    const bool windows = std::any_of(stack.begin(), stack.end(), [](const Frame& f) { return f.module.empty() || f.module.find(".exe") != std::string::npos; });
    if (!windows) while (first < stack.size() && stack[first].of_game()) first++;
    for (size_t i = first; i < stack.size(); i++) if (stack[i].of_game()) return stack[i].place();
    return "";
}

// ---------------------------------------------------------------- the log, without what is the player's
const char* const k_known_lines[] = {
    "CRASH:", "FATAL:", "watchdog:", "  cpu:", "gpu:", "sdl:", "display:", "audio:", "hardware renderer:", "pace:", "hd:", "hd arms:", "hd backdrop:",
    "restart:", "starting game", "soft reset", "quit", "icons:", "fast loading", "quick battle: map ", "quick battle: started", "launcher: the match begins",
    "launcher: the solo battle", "launcher: the battle is over", "cd: 0", "cd: 1", "cd: the .cue", "cd: cannot open", "disc:", "voices:", "aspect", "anti-aliasing", "frame rate:", "internal resolution",
    "netplay: PROTO", "netplay: started as player", "netplay: session ended", "netplay: frame ", "netplay: fingerprints", "netplay: the fingerprints",
    "netplay: steps:", "netplay: sync ", "netplay: input ", "netplay: the input ", "netplay: in step", "netplay: deciding", "netplay: a tie",
    "netplay: this machine's seat", "netplay: the battle plays on", "netplay: the battle is over", "netplay: the session is over",
};

// From where a path begins, the rest of the line is dropped: folders have spaces in their names
void cut_path(std::string& line) {
    size_t at = line.find('\\');
    for (size_t i = 0; i + 1 < line.size() && i < at; i++) {
        const bool alone = i == 0 || strchr(" (\"'=", line[i - 1]) != nullptr;
        if (line[i] == '/' && alone && line[i + 1] != ' ') at = i;
    }
    if (at == std::string::npos) return;
    while (at > 0 && !strchr(" (\"'=", line[at - 1])) at--;
    line = line.substr(0, at) + "<path>";
}

void hide_all(std::string& line, const std::string& name) {
    if (name.size() < 2) return;
    const auto same = [](char a, char b) { return std::tolower((unsigned char)a) == std::tolower((unsigned char)b); };
    for (auto at = line.begin(); (at = std::search(at, line.end(), name.begin(), name.end(), same)) != line.end();) {
        const size_t place = (size_t)(at - line.begin());
        line.replace(place, name.size(), "<name>");
        at = line.begin() + (long)place + 6;
    }
}

// false: the line stays here
bool clean_line(std::string& line, const std::vector<std::string>& names) {
    Frame frame;
    if (read_frame(line, frame)) { line = frame.line(); return true; }
    if (std::none_of(std::begin(k_known_lines), std::end(k_known_lines), [&](const char* known) { return begins(line, known); })) return false;
    static const std::regex address("\\b(25[0-5]|2[0-4][0-9]|1?[0-9]?[0-9])(\\.(25[0-5]|2[0-4][0-9]|1?[0-9]?[0-9])){3}\\b(:[0-9]+)?");
    static const std::regex address_6("\\[?[0-9A-Fa-f]{0,4}(:[0-9A-Fa-f]{0,4}){3,7}\\]?");
    cut_path(line);
    line = std::regex_replace(line, address, "<address>");
    line = std::regex_replace(line, address_6, "<address>");
    for (const std::string& name : names) hide_all(line, name);
    for (char& c : line) if (c < ' ' || c > '~') c = '?';
    return true;
}

// ---------------------------------------------------------------- what went wrong
std::string without_numbers(const std::string& text) { return std::regex_replace(text, std::regex("[0-9]+"), "#"); }

struct Found { std::string kind, where, facts; }; // facts: the group of the battle's to report

std::vector<Found> problems_of(const Run& run) {
    const std::vector<std::string> lines = lines_of(run.log);
    const auto fact = [&](const char* name) { const auto it = run.facts.find(name); return it == run.facts.end() ? std::string() : it->second; };
    const std::string battle = fact("battle.runs") == "1" ? "battle." : "";
    std::vector<Found> found;
    int hung_at = -1;
    bool quit = false;
    std::string ended;                                              // it says itself why it could not go on
    for (size_t i = 0; i < lines.size(); i++) {
        std::string line = lines[i];
        if (begins(line, "CRASH:")) {
            const std::string where = place_after(lines, i);
            line.erase(std::min(line.find(" at "), line.size()));    // an address that changes at each start
            return {{"crash", where.empty() ? line.substr(7) : where, battle}};
        }
        if (begins(line, "FATAL:") || begins(line, "gpu: the game ends")) {
            clean_line(line, run.names);
            ended = without_numbers(line.substr(line.find(": ") + 2));
        }
        if (begins(line, "watchdog: no frame")) { hung_at = (int)i; quit = false; }
        if (begins(line, "watchdog: frames again after ") && atoi(line.c_str() + 29) < LONG_HANG) hung_at = -1;
        if (line == "quit") quit = true;
    }
    // 1 is also what the system gives for a game somebody ended; and 128 more than a signal: asked to stop, by the player or the system
    const bool stopped = run.code == 0 || run.code == 1 || run.code == 128 + 2 || run.code == 128 + 9 || run.code == 128 + 15;
    const bool went_on = run.story && quit;                         // Story Mode's log does not say when the pictures came back
    if (!ended.empty()) found.push_back({"error", ended, battle});
    else if (hung_at >= 0 && !went_on) {
        const std::string where = place_after(lines, (size_t)hung_at);
        found.push_back({"hang", where.empty() ? "unknown" : where, battle});
    } else if (run.code_known && !stopped) found.push_back({"crash", "exit code " + std::to_string((unsigned)run.code), battle});
    if (!fact("apart.map").empty()) found.push_back({"apart", "map " + fact("apart.map"), "apart."});
    if (!fact("slow.map").empty()) found.push_back({"slow", fact("gpu").empty() ? "unknown" : fact("gpu"), "slow."});
    return found;
}

std::string card_in_log(const std::string& log) { // Story Mode's game leaves no facts
    static const std::regex card("^gpu: (.+) \\((?:vulkan|direct3d12|metal|D3D)[^)]*.*\\)$");
    std::smatch m;
    for (const std::string& line : lines_of(log)) if (std::regex_match(line, m, card)) return m[1];
    return "";
}

std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        if (c == '\n') out += "\\n";
        else out += c >= ' ' && c <= '~' ? c : '?';
    }
    return out + "\"";
}

std::string number(double value) {
    char text[32];
    snprintf(text, sizeof text, std::floor(value) == value ? "%.0f" : "%.1f", value);
    return text;
}

} // namespace

std::string clean_log(const std::string& log, const std::vector<std::string>& names) {
    std::string clean;
    for (std::string& line : lines_of(log)) if (clean_line(line, names)) clean += line.substr(0, 400) + "\n";
    if (clean.size() <= MOST_LOG) return clean;
    clean.erase(0, clean.size() - MOST_LOG);
    return clean.substr(clean.find('\n') + 1);
}

std::vector<Report> reports_of(const Run& run) {
    std::vector<Report> reports;
    for (const Found& found : problems_of(run)) {
        Report r;
        r.kind = found.kind;
        r.where = found.where.substr(0, MOST_TEXT);
        const auto fact = [&](const std::string& name) { const auto it = run.facts.find(name); return it == run.facts.end() ? std::string() : it->second; };
        const auto text = [&](const char* name, const std::string& value) { if (!value.empty()) r.texts.emplace_back(name, value.substr(0, MOST_TEXT)); };
        const auto known = [&](const char* name, const std::string& value) { if (!value.empty()) r.numbers.emplace_back(name, atof(value.c_str())); };
        text("game", run.story ? "story" : "battles");
        text("system", pc_facts::system() + " " + pc_facts::system_version());
        text("cpu", pc_facts::processor());
        r.numbers.emplace_back("threads", pc_facts::threads());
        if (const int mb = pc_facts::memory_mb()) r.numbers.emplace_back("ram_mb", mb);
        text("gpu", run.story ? card_in_log(run.log) : fact("gpu"));
        text("gpu_driver", fact("gpu_driver"));
        text("gpu_api", fact("gpu_api"));
        known("vram_mb", fact("vram_mb"));
        known("refresh_hz", fact("refresh_hz"));
        for (const char* name : {"window", "resolution", "anti_aliasing", "frame_rate", "vsync"}) text(name, fact(name));
        if (!found.facts.empty()) {
            text("map", fact(found.facts + "map"));
            for (const char* name : {"type", "teams", "buddies", "players", "seconds", "fps", "fps_wanted", "fps_low", "low_seconds", "worst_ms", "steps_hz", "card_wait",
                                     "ping_ms", "ping_most_ms", "waits"})
                known(name, fact(found.facts + name));
        }
        if (run.code_known) r.numbers.emplace_back("exit_code", (unsigned)run.code);
        r.log = clean_log(run.log, run.names);
        reports.push_back(r);
    }
    return reports;
}

std::string to_json(const Report& report, const std::string& version) {
    std::string json = "{\"format\": 1, \"kind\": " + quoted(report.kind) + ", \"where\": " + quoted(report.where) + ", \"version\": " + quoted(version);
    for (const auto& text : report.texts) json += ", " + quoted(text.first) + ": " + quoted(text.second);
    for (const auto& known : report.numbers) json += ", " + quoted(known.first) + ": " + number(known.second);
    return json + ", \"log\": " + quoted(report.log) + "}";
}

} // namespace problem_text
