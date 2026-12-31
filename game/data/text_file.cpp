// text_file.cpp - see text_file.h
#include "text_file.h"
#include <algorithm>
#include <charconv>

namespace text_file {
namespace {

std::vector<std::string_view> words_of(std::string_view line) {
    std::vector<std::string_view> words;
    for (size_t at = 0; (at = line.find_first_not_of(" \t\r", at)) != line.npos;) {
        const size_t end = std::min(line.find_first_of(" \t\r", at), line.size());
        words.push_back(line.substr(at, end - at));
        at = end;
    }
    return words;
}

} // namespace

void Line::expect(size_t count) const {
    if (words.size() != count) wrong("has " + std::to_string(words.size()) + " words, not " + std::to_string(count));
}

int Line::whole(std::string_view word, int least, int most) const {
    int value = 0;
    const char* const end = word.data() + word.size();
    const auto read = std::from_chars(word.data(), end, value);
    if (read.ec != std::errc() || read.ptr != end || value < least || value > most)
        wrong("\"" + std::string(word) + "\" is not a whole number from " + std::to_string(least) + " to " + std::to_string(most));
    return value;
}

const Lines& Sections::section(const char* called) const {
    static const Lines NONE;
    const auto found = named.find(called);
    return found == named.end() ? NONE : found->second;
}

Lines lines_of(std::string_view all) {
    Lines lines;
    int number = 0;
    for (size_t at = 0; at < all.size();) {
        const size_t end = std::min(all.find('\n', at), all.size());
        const std::string_view written = all.substr(at, end - at);
        at = end + 1;
        const Line line = {++number, words_of(written.substr(0, written.find('#')))};
        if (!line.words.empty()) lines.push_back(line);
    }
    return lines;
}

uint64_t hash_of(const Lines& lines, uint64_t before) {
    uint64_t hash = before;
    const auto add = [&](char letter) { hash = (hash ^ (uint8_t)letter) * 1099511628211ull; };
    for (const Line& line : lines) {
        for (const std::string_view word : line.words) {
            for (const char letter : word) add(letter);
            add(' ');
        }
        add('\n');
    }
    return hash;
}

Sections read(std::string_view all, const char* mark, const std::vector<const char*>& names) {
    Sections text;
    Lines* section = &text.heading;
    const std::string beginning = std::string(mark) + " ";
    if (all.substr(0, beginning.size()) != beginning) throw Error(1, std::string("does not begin with ") + mark);
    for (size_t at = 0; at < all.size();) {
        const size_t end = std::min(all.find('\n', at), all.size());
        const std::string_view written = all.substr(at, end - at);
        at = end + 1;
        const Line line = {++text.last_line, words_of(written)};
        if (line.words.empty() || line.words[0][0] == '#') continue;
        if (line.words[0][0] != '[') {
            section->push_back(line);
            continue;
        }
        const size_t close = written.find(']');
        const std::string name(written.substr(1, close == written.npos ? close : close - 1));
        if (std::none_of(names.begin(), names.end(), [&](const char* one) { return name == one; }))
            line.wrong("there is no section [" + name + "]");
        if (text.named.count(name)) line.wrong("the section [" + name + "] is there twice");
        section = &text.named[name];
    }
    return text;
}

} // namespace text_file
