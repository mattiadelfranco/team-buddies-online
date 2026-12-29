// disc_programs.cpp - see disc_programs.h.
#include "disc_programs.h"
#include <algorithm>
#include <array>
#include <cstring>

namespace converter {
namespace {

// The main program, a PlayStation executable: a head, then the bytes of the memory from an address on
constexpr char MAIN_PROGRAM[] = "SCES_029.86";
constexpr uint32_t HEAD_BYTES = 2048, HEAD_ADDRESS = 24;

// The others are files that hold the bytes alone. OVERLAY.DAT has a row for each of them:
constexpr char LIST_OF_PROGRAMS[] = "OVERLAY.DAT";
constexpr uint32_t ROW_BYTES = 48, ROWS_BYTES = 8 * ROW_BYTES;
constexpr uint32_t ROW_NAME = 0, NAME_BYTES = 16; // as "\ENG.BIN;1"
constexpr uint32_t ROW_ADDRESS = 32, ROW_LOADED = 36;

// Those in memory during a battle: what the menus share with it, the battle's own drawing and units, its rules
constexpr std::array<const char*, 3> OF_A_BATTLE = {"SYS", "ENG", "GAME"};

struct FileName {
    std::string whole, before_dot;
};

FileName name_of_row(const uint8_t* row) {
    const char* letters = reinterpret_cast<const char*>(row + ROW_NAME);
    std::string name(letters, std::find(letters, letters + NAME_BYTES, '\0'));
    name.erase(0, std::min(name.find_first_not_of('\\'), name.size()));
    name = name.substr(0, name.find(';'));        // the version
    return {name, name.substr(0, name.find('.'))};
}

} // namespace

DiscPrograms::DiscPrograms(DiscImage& disc) {
    const std::vector<uint8_t> list = disc.read(disc.find(LIST_OF_PROGRAMS));
    for (uint32_t at = 0; at + ROW_BYTES <= std::min<size_t>(list.size(), ROWS_BYTES); at += ROW_BYTES) {
        const FileName name = name_of_row(&list[at]);
        if (std::find(OF_A_BATTLE.begin(), OF_A_BATTLE.end(), name.before_dot) == OF_A_BATTLE.end()) continue;
        std::vector<uint8_t> bytes = disc.read(disc.find(name.whole));
        bytes.resize(std::min<size_t>(bytes.size(), little_endian_32(&list[at + ROW_LOADED])));
        programs_.push_back({little_endian_32(&list[at + ROW_ADDRESS]), std::move(bytes)});
    }
    if (programs_.size() != OF_A_BATTLE.size()) throw DiscError("the disc's list of programs can't be read");

    const std::vector<uint8_t> main = disc.read(disc.find(MAIN_PROGRAM));
    if (main.size() <= HEAD_BYTES) throw DiscError("the disc's main program can't be read");
    programs_.push_back({little_endian_32(&main[HEAD_ADDRESS]), {main.begin() + HEAD_BYTES, main.end()}});
}

const uint8_t* DiscPrograms::bytes_at(uint32_t address, uint32_t count) const {
    for (const Program& program : programs_) {
        const uint32_t place = address - program.begins;   // past the end when the address is before it
        if (place < program.bytes.size() && count <= program.bytes.size() - place) return &program.bytes[place];
    }
    throw DiscError("a program of the disc is shorter than it should be");
}

} // namespace converter
