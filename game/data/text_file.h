// text_file.h - what the readers of our texts (level_text.h, rules_text.h) share: a text cut into sections, lines and words, its
// numbers checked, and the bytes of the file that is made of it.
#pragma once
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace text_file {

// The text is not as it has to be: what() says on which line, and what is wrong
struct Error : std::runtime_error {
    Error(int line, const std::string& what) : std::runtime_error("line " + std::to_string(line) + ": " + what) {}
};

struct Line {
    int number = 0;                                    // in the text, for what is wrong with it
    std::vector<std::string_view> words;

    [[noreturn]] void wrong(const std::string& what) const { throw Error(number, what); }
    void expect(size_t count) const;                   // of words
    int whole(std::string_view word, int least, int most) const;
    int whole(size_t word, int least, int most) const { return whole(words.at(word), least, most); }
    int s16(size_t word) const { return whole(word, INT16_MIN, INT16_MAX); }
    int u16(size_t word) const { return whole(word, 0, UINT16_MAX); }
    int u8(size_t word) const { return whole(word, 0, UINT8_MAX); }
};
using Lines = std::vector<Line>;

struct Sections {
    Lines heading;                                     // before the first section
    std::map<std::string, Lines> named;
    int last_line = 0;

    const Lines& section(const char* called) const;    // without lines when the text has none of that name
};

// The lines of a text that has no sections. What follows a # is left out, and so are lines without words
Lines lines_of(std::string_view all);

// FNV-1a, 64 bits, of what lines say: remarks and spaces do not count. before: that of the texts before this one
uint64_t hash_of(const Lines& lines, uint64_t before = 14695981039346656037ull);

// Lines that are empty or begin with # are left out. The first word has to be `mark`. The words are parts of `all`, which has to stay
Sections read(std::string_view all, const char* mark, const std::vector<const char*>& names);

using Bytes = std::vector<uint8_t>;
struct File {
    Bytes bytes;

    void u8(int value) { bytes.push_back((uint8_t)value); }
    void u16(int value) { u8(value); u8(value >> 8); }   // or s16
    void u32(uint32_t value) { u16((int)(value & 0xFFFF)); u16((int)(value >> 16)); }
    void nothing(size_t count) { bytes.insert(bytes.end(), count, 0); }
    void add(const Bytes& others) { bytes.insert(bytes.end(), others.begin(), others.end()); }
};

} // namespace text_file
