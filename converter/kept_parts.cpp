// kept_parts.cpp - see kept_parts.h. A "BIND" is its name, how many files there are, a row for each (its name, where it begins, how many
// bytes) and then the files, each from a whole word on and with a word that is 0 after it.
#include "kept_parts.h"
#include "bytes.h"
#include "disc_image.h"
#include <cstring>

namespace converter {
namespace {

constexpr char MARK[] = "BIND";
constexpr size_t COUNT = 4, ROWS = 8, ROW = 40;        // where they are
constexpr size_t NAME = 32, BEGINS = 32, BYTES = 36;   // of a row

} // namespace

std::vector<uint8_t> with_parts(const std::vector<uint8_t>& file, const std::function<bool(const std::string& name)>& is_kept) {
    const DiscError damaged("a file of several is not as it has to be");
    if (file.size() < ROWS || memcmp(file.data(), MARK, COUNT) != 0) throw damaged;
    const uint32_t count = number_at(file, COUNT);
    if ((file.size() - ROWS) / ROW < count) throw damaged;

    std::vector<size_t> kept;                          // their rows
    for (uint32_t place = 0; place < count; place++) {
        const size_t row = ROWS + place * ROW;
        const std::string name((const char*)&file[row], NAME);
        if (is_kept(name.substr(0, name.find('\0')))) kept.push_back(row);
    }
    std::vector<uint8_t> made(file.begin(), file.begin() + ROWS), content;
    put_number(made, COUNT, (uint32_t)kept.size());
    for (const size_t row : kept) {
        const size_t begins = number_at(file, row + BEGINS), bytes = number_at(file, row + BYTES);
        if (begins > file.size() || file.size() - begins < bytes) throw damaged;
        const size_t its_row = made.size();
        made.insert(made.end(), file.begin() + (std::ptrdiff_t)row, file.begin() + (std::ptrdiff_t)(row + ROW));
        put_number(made, its_row + BEGINS, (uint32_t)(ROWS + kept.size() * ROW + content.size()));
        content.insert(content.end(), file.begin() + (std::ptrdiff_t)begins, file.begin() + (std::ptrdiff_t)(begins + bytes));
        content.resize((content.size() + 3) / 4 * 4 + 4);
    }
    made.insert(made.end(), content.begin(), content.end());
    return made;
}

} // namespace converter
