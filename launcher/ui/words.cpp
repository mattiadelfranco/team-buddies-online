// words.cpp - see words.h.
#include "words.h"
#include "frame.h"
#include "plat.h"
#include <atomic>
#include <cstring>
#include <string_view>
#include <unordered_map>

namespace {
struct Row { const wchar_t* in[3]; }; // English, Italian, Spanish
const Row k_words[] = {
#define W(en, it, es) {{en, it, es}},
#define SAID(en, it, es)
#define PHONE(code, en, it, es)
#include "words.inc"
#undef W
#undef SAID
#undef PHONE
};
const Row k_said[] = {
#define W(en, it, es)
#define SAID(en, it, es) {{en, it, es}},
#define PHONE(code, en, it, es)
#include "words.inc"
#undef W
#undef SAID
#undef PHONE
};
const struct { const wchar_t* code; Row says; } k_phone[] = { // what a phone says in place of the code's words
#define W(en, it, es)
#define SAID(en, it, es)
#define PHONE(code, en, it, es) {code, {{en, it, es}}},
#include "words.inc"
#undef W
#undef SAID
#undef PHONE
};
std::atomic<int> s_language{0}; // the editor's and the updates' threads write sentences too

const wchar_t* find(const std::wstring_view en, int language) { // nullptr: not in the table
    static const auto rows = [] {
        std::unordered_map<std::wstring_view, const Row*> m;
        for (const Row& r : k_words) m[r.in[0]] = &r;
        for (const Row& r : k_said) m[r.in[0]] = &r;
        if (frame::phone())
            for (const auto& p : k_phone) m[p.code] = &p.says;
        return m;
    }();
    const auto at = rows.find(en);
    return at == rows.end() ? nullptr : at->second->in[language];
}
std::wstring put_in(const wchar_t* text, const std::vector<std::wstring>& parts) {
    std::wstring s;
    for (const wchar_t* c = text; *c; c++) {
        if (c[0] == L'{' && c[1] >= L'0' && c[1] <= L'9' && c[2] == L'}' && (size_t)(c[1] - L'0') < parts.size()) {
            s += parts[(size_t)(c[1] - L'0')];
            c += 2;
        } else s += *c;
    }
    return s;
}
// s is the pattern with something in place of its {0}, {1}... (in this order): what they are
bool match(const wchar_t* pattern, const std::wstring& s, std::vector<std::wstring>& parts) {
    parts.clear();
    size_t at = 0;
    for (const wchar_t* p = pattern; *p;) {
        if (*p != L'{') {
            if (at >= s.size() || s[at] != *p) return false;
            at++, p++;
            continue;
        }
        p += 3;
        const wchar_t* const next = wcschr(p, L'{');
        const std::wstring lit = next ? std::wstring(p, next) : std::wstring(p);
        const size_t end = !lit.empty() && next ? s.find(lit, at) : s.size() >= at + lit.size() ? s.size() - lit.size() : std::wstring::npos;
        if (end == std::wstring::npos || end == at) return false;
        parts.push_back(s.substr(at, end - at));
        at = end;
    }
    return at == s.size();
}
} // namespace

void words_language(int language) { s_language = language >= 0 && language < 3 ? language : 0; }

const wchar_t* T(const wchar_t* english) {
    const int l = s_language;
    const wchar_t* const w = l || frame::phone() ? find(english, l) : nullptr;
    return w ? w : english;
}

std::wstring TF(const wchar_t* english, std::initializer_list<std::wstring> parts) { return put_in(T(english), parts); }

std::vector<std::wstring> TV(const std::vector<const wchar_t*>& english) {
    std::vector<std::wstring> v;
    for (const wchar_t* e : english) v.push_back(T(e));
    return v;
}

std::wstring said(const std::wstring& english) {
    const int l = s_language;
    if (!l || english.empty()) return english;
    if (const wchar_t* const w = find(english, l)) return w;
    std::vector<std::wstring> parts;
    for (const Row& r : k_said) {
        if (!wcschr(r.in[0], L'{') || !match(r.in[0], english, parts)) continue;
        for (std::wstring& p : parts) p = said(p);
        return put_in(r.in[l], parts);
    }
    const size_t stop = english.find(L". "); // more sentences than one
    return stop == std::wstring::npos ? english : said(english.substr(0, stop + 1)) + L" " + said(english.substr(stop + 2));
}
std::wstring said(const std::string& english) { return said(plat::from_utf8(english)); }
