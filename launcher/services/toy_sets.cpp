// toy_sets.cpp - the player's own sets, read and written (toy_sets.h)
#include "toy_sets.h"
#include <algorithm>
#include <cstdio>
#include "launcher/ui/plat.h"
#include "shared/tbmap.h"

static bool read_set(const std::wstring& path, ToySet& set) {
    FILE* f = plat::open_file(path, "rb");
    if (!f) return false;
    char buf[8192];
    const std::string text(buf, fread(buf, 1, sizeof buf, f));
    fclose(f);
    tbmap::Json j;
    if (!tbmap::json_read(text, j)) return false;
    const tbmap::Json *format = j.get("format"), *name = j.get("name"), *crates = j.get("crates");
    if (!format || format->num != 1 || !name || name->kind != tbmap::Json::STR || !crates || (crates->arr.size() != 6 && crates->arr.size() != 12)) return false;
    set.name = name->str.substr(0, kSetName);
    set.toys.fill(kAsTheMap);
    for (size_t i = 0; i < 2 * crates->arr.size(); i++) {
        const tbmap::Json& pair = crates->arr[i / 2];
        if (pair.arr.size() != 2) return false;
        const tbmap::Json& toy = pair.arr[i % 2];
        set.toys[i] = toy.kind == tbmap::Json::STR ? toy.str : std::to_string((int)toy.num);
    }
    return true;
}

std::vector<ToySet> sets_read(const std::wstring& dir) {
    std::vector<ToySet> all;
    for (const std::wstring& file : plat::list_files(dir, kSetEnding)) {
        ToySet set;
        set.file = file;
        if (read_set(dir + file, set)) all.push_back(set);
    }
    std::sort(all.begin(), all.end(), [](const ToySet& a, const ToySet& b) { return a.name < b.name; });
    return all;
}

static std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (const char ch : text) {
        if (ch == '"' || ch == '\\') out += '\\';
        out += ch;
    }
    return out + "\"";
}

bool set_write(const std::wstring& dir, ToySet& set) {
    if (set.file.empty()) {
        std::wstring stem;
        for (const char ch : set.name) {
            const bool plain = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9'), capital = ch >= 'A' && ch <= 'Z';
            if (plain || capital) stem += (wchar_t)(capital ? ch + 32 : ch);
            else if (!stem.empty() && stem.back() != L'-') stem += L'-';
        }
        while (!stem.empty() && stem.back() == L'-') stem.pop_back();
        if (stem.empty()) stem = L"set";
        const std::vector<std::wstring> had = plat::list_files(dir, kSetEnding);
        std::wstring file = stem + kSetEnding;
        for (int n = 2; std::find(had.begin(), had.end(), file) != had.end(); n++) file = stem + L"-" + std::to_wstring(n) + kSetEnding;
        set.file = file;
    }
    std::string text = "{\"format\": 1, \"name\": " + quoted(set.name) + ", \"crates\": [";
    for (size_t i = 0; i < set.toys.size(); i++) {
        const std::string& toy = set.toys[i];
        const std::string word = toy.find('#') == std::string::npos ? toy : quoted(toy);
        text += (i % 2 ? ", " : i ? ", [" : "[") + word + (i % 2 ? "]" : "");
    }
    text += "]}\n";
    plat::make_dirs(dir);
    FILE* f = plat::open_file(dir + set.file, "wb");
    const bool ok = f && fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f) fclose(f);
    return ok;
}
