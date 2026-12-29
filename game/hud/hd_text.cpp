// hd_text.cpp - the language that is shown while the game runs in English.
//
// Online every machine runs the European disc in English (rt_language), so the match is computed alike everywhere; the
// player's own language is only shown: a line of words the HUD shows (hd_words.cpp) that is a line of the
// game's English text is drawn in that language's line. Nothing the peers compute or send changes: no PROTO bump.
// The two texts come from the disc (disc_texts), line for line; an entry's pieces (its lines, "\n", and the parts
// around a button picture, "_" and a letter) go piece by piece when both languages have as many; a piece with a number
// or a name in it ("%d", "%s") keeps what the game wrote there.
#include "game/console/psx.h"
#include "game/data/disc_texts.h"
#include "game_text.h"
#include <cctype>
#include <cstdlib>
#include <unordered_map>

int hd_text_language() {
    static const char* test = getenv("TB_LANG_SHOWN"); // test harness: the language shown while the game runs English
    if (test) return atoi(test);
    return netplay_active() && g_settings.language > 0 ? g_settings.language : 0;
}

namespace {
struct LangPattern { std::string pre, post, local; }; // letters before and after the "%" piece; the local piece
struct LangTable {
    int lang = -1;
    std::unordered_map<std::string, std::string> line; // English letters (no spaces) -> the local piece
    std::vector<LangPattern> patterns;
};

std::vector<std::string> pieces(const std::string& s) {
    std::vector<std::string> out(1);
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { out.emplace_back(); i++; }
        else if (s[i] == '_' && i + 1 < s.size()) { out.emplace_back(); i++; } // a button's picture
        else out.back() += s[i];
    }
    for (std::string& p : out) {
        while (!p.empty() && p.front() == ' ') p.erase(p.begin());
        while (!p.empty() && p.back() == ' ') p.pop_back();
    }
    return out;
}

std::string letters_of(const std::string& s) {
    std::string k;
    for (char c : s) if (c != ' ') k += c;
    return k;
}

// the "%" piece of a line: where it starts and its length ("%d", "%2d", "%s"), or false
bool format_at(const std::string& s, size_t& at, size_t& len) {
    at = s.find('%');
    if (at == std::string::npos) return false;
    size_t e = at + 1;
    while (e < s.size() && isdigit((unsigned char)s[e])) e++;
    if (e >= s.size() || !isalpha((unsigned char)s[e])) return false;
    len = e + 1 - at;
    return true;
}

const LangTable& lang_table(int lang) {
    static LangTable t;
    if (t.lang == lang) return t;
    t = LangTable();
    t.lang = lang;
    const std::vector<std::string> en = disc_texts::lines(0), lo = disc_texts::lines(lang);
    if (en.empty() || lo.size() != en.size()) return t;
    for (size_t i = 0; i < en.size(); i++) {
        const auto a = pieces(en[i]), b = pieces(lo[i]);
        if (a.size() != b.size()) continue;
        for (size_t k = 0; k < a.size(); k++) {
            if (a[k].empty() || a[k] == b[k]) continue;
            size_t at, len, bat, blen;
            if (format_at(a[k], at, len)) {
                if (format_at(b[k], bat, blen))
                    t.patterns.push_back({letters_of(a[k].substr(0, at)), letters_of(a[k].substr(at + len)), b[k]});
                continue;
            }
            t.line.emplace(letters_of(a[k]), b[k]); // the first entry with these letters wins
        }
    }
    plog("text: language %d shown over English: %zu lines, %zu with a number or a name\n", lang, t.line.size(), t.patterns.size());
    return t;
}
} // namespace

const std::string* hd_text_translate(const std::string& letters) {
    const int lang = hd_text_language();
    if (lang <= 0 || letters.empty()) return nullptr;
    const LangTable& t = lang_table(lang);
    if (auto it = t.line.find(letters); it != t.line.end()) return &it->second;
    static std::string made;
    for (const LangPattern& p : t.patterns)
        if (letters.size() > p.pre.size() + p.post.size() && letters.compare(0, p.pre.size(), p.pre) == 0 &&
            letters.compare(letters.size() - p.post.size(), p.post.size(), p.post) == 0) {
            size_t at, len;
            if (!format_at(p.local, at, len)) continue;
            made = p.local;
            made.replace(at, len, letters.substr(p.pre.size(), letters.size() - p.pre.size() - p.post.size()));
            return &made;
        }
    return nullptr;
}
