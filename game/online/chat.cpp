// chat.cpp - the conversation of a room and of its battles (chat.h)
#include "chat.h"
#include "game/platform/platform_common.h"
#include <algorithm>
#include <cstdio>
#include <mutex>
#include <random>
#include <set>

namespace chat {

const char* const PHRASE[PHRASES] = {"GG", "WAIT", "GO", "THANKS"};

namespace {

const size_t LINES_KEPT = 40, NUMBERS_KEPT = 64;

std::mutex s_mutex;               // of all below
std::deque<Line> s_said;
std::deque<std::string> s_for_launcher;
std::set<std::string> s_muted;

std::string words_for_launcher(const Line& line) {
    std::string words = std::to_string(line.player) + " " + std::to_string((int)line.kind) + " ";
    char hex[3];
    for (const char byte : line.text) {
        snprintf(hex, sizeof hex, "%02x", (u8)byte);
        words += hex;
    }
    return words;
}

template <class T> void keep_last(std::deque<T>& list, size_t most) {
    while (list.size() > most) list.pop_front();
}

} // namespace

void forget() {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_said.clear();
    s_for_launcher.clear();
    s_muted.clear();
}

void hear(Line line) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!line.mine && s_muted.count(line.who)) return;
    line.at = plat_ticks();
    s_for_launcher.push_back(words_for_launcher(line));
    keep_last(s_for_launcher, LINES_KEPT);
    s_said.push_back(std::move(line));
    keep_last(s_said, LINES_KEPT);
}

std::vector<Line> said() {
    std::lock_guard<std::mutex> lock(s_mutex);
    return {s_said.begin(), s_said.end()};
}

bool next_for_launcher(std::string& line) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_for_launcher.empty()) return false;
    line = s_for_launcher.front();
    s_for_launcher.pop_front();
    return true;
}

bool is_muted(const std::string& who) {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_muted.count(who) != 0;
}

void mute(const std::string& who, bool is_on) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (is_on) s_muted.insert(who);
    else s_muted.erase(who);
}

bool Pace::allows(u32 now) {
    if (left >= most) since = now;
    else {
        const u32 gained = (now - since) / each;
        left = (int)std::min<u32>((u32)most, (u32)left + gained);
        since += gained * each;
    }
    if (left <= 0) return false;
    left--;
    return true;
}

u32 new_number() {
    static std::mutex own;
    static std::mt19937 chance{std::random_device{}()};
    std::lock_guard<std::mutex> lock(own);
    return (u32)chance();
}

bool Seen::is_new(u32 number) {
    if (std::find(numbers.begin(), numbers.end(), number) != numbers.end()) return false;
    numbers.push_back(number);
    keep_last(numbers, NUMBERS_KEPT);
    return true;
}

} // namespace chat
