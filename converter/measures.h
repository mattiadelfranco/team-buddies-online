// measures.h - what the battles need of the disc's models and pictures: their measures. Where the parts of a model lie, how large
// they are and what they are called is what the rules go by; how they look is the port's own drawings, which are found by a number.
// So the faces of a model and the dots of a picture are left out, and that number is in their place.
//
// The converter takes the measures of all that is on the disc, once. A level that somebody made brings models as the disc has them,
// and the game takes their measures by the same code as it loads one (game/data/level_shapes.h): this header is for both.
#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace measures {

using Bytes = std::vector<uint8_t>;

// A file is not as the disc's are: a level that somebody made can bring any
struct NotAsExpected : std::runtime_error {
    using std::runtime_error::runtime_error;
};

inline uint32_t word(const Bytes& bytes, size_t at) {
    if (at > bytes.size() || bytes.size() - at < 4) throw NotAsExpected("a file ends too early");
    return bytes[at] | (uint32_t)bytes[at + 1] << 8 | (uint32_t)bytes[at + 2] << 16 | (uint32_t)bytes[at + 3] << 24;
}
inline uint32_t half(const Bytes& bytes, size_t at) { return word(bytes, at & ~(size_t)3) >> 8 * (at & 2) & 0xFFFF; }
inline void add_word(Bytes& bytes, uint32_t value) {
    for (int byte = 0; byte < 4; byte++) bytes.push_back((uint8_t)(value >> 8 * byte));
}
inline void put_half(Bytes& bytes, size_t at, uint32_t value) {
    bytes.at(at) = (uint8_t)value;
    bytes.at(at + 1) = (uint8_t)(value >> 8);
}

// ---------------------------------------------------------------- a model
// The file of a model: its name, how many meshes, a mark, and the meshes one after the other. A mesh is its head and its parts; a
// part is its head, how many bytes its faces are, and the faces. Each head begins with its own length, and a length has a mark in
// its lowest bit. In the measures of a model the number of its shape is in the place of a part's faces and of their length.
namespace model {
constexpr size_t MESH_COUNT = 32, MARK = 34, MESHES = 36;       // where they are,
constexpr size_t PART_COUNT = 6;                                // and in a mesh's head
constexpr uint32_t OF_DISC = 0x8000, MEASURED = 0x8001;         // marks
}

// What is drawn of a part: groups of corners and faces between them, up to a word that is 0. The highest two bits of the first word
// of each say what it is
struct Shape {
    uint32_t number = 0;                             // by which the port's drawings know it (hd/*.dat): FNV-1a of its words. 0: there is nothing
    std::vector<uint32_t> words;
};

inline Shape shape_at(const Bytes& file, size_t at, size_t end) {
    constexpr uint32_t IS_FACE = 1u << 31, HAS_PICTURE = 1u << 30;
    constexpr size_t CORNERS = 10, FACE = 1, FACE_WITH_PICTURE = 3;   // how many words each has
    Shape shape;
    if (at == end || !word(file, at)) return shape;
    shape.number = 2166136261u;
    for (uint32_t first = 1; first;) {
        first = word(file, at);
        const size_t words = !first ? 1 : !(first & IS_FACE) ? CORNERS : first & HAS_PICTURE ? FACE_WITH_PICTURE : FACE;
        if (at + words * 4 > end) throw NotAsExpected("the shape of a model has no end");
        for (size_t i = 0; i < words; i++, at += 4) {
            shape.words.push_back(word(file, at));
            shape.number = (shape.number ^ shape.words.back()) * 16777619u;
        }
    }
    return shape;
}

// see: is told each shape that was left out
inline Bytes of_model(const Bytes& file, const std::function<void(const Shape&)>& see) {
    const uint32_t mark = half(file, model::MARK);
    if (mark == model::MEASURED || !mark) return file;           // it has been here already, or there is nothing in it
    const auto length_at = [&](size_t at) { return (size_t)(word(file, at) & ~1u); };
    const auto copy = [&](Bytes& to, size_t from, size_t count) {
        if (from > file.size() || file.size() - from < count) throw NotAsExpected("a model ends too early");
        to.insert(to.end(), file.begin() + (std::ptrdiff_t)from, file.begin() + (std::ptrdiff_t)(from + count));
    };

    Bytes made;
    copy(made, 0, model::MESHES);
    put_half(made, model::MARK, model::MEASURED);
    size_t at = model::MESHES;
    for (uint32_t meshes = half(file, model::MESH_COUNT); meshes > 0; meshes--) {
        const size_t mesh_head = length_at(at);
        const uint32_t parts = half(file, at + model::PART_COUNT);
        copy(made, at, mesh_head);
        at += mesh_head;
        for (uint32_t part = 0; part < parts; part++) {
            const size_t part_head = length_at(at);
            copy(made, at, part_head);
            at += part_head;
            const size_t faces = length_at(at) & ~(size_t)3, next = at + 4 + length_at(at);
            if (next > file.size()) throw NotAsExpected("a model ends too early");
            const Shape shape = shape_at(file, at + 4, at + 4 + faces);
            if (shape.number) see(shape);
            add_word(made, shape.number);
            at = next;
        }
    }
    return made;
}

// ---------------------------------------------------------------- a picture
// The measures of one are these words. Which picture it is, for who has a drawing in its place, says the CRC-32 of its dots
namespace picture {
constexpr uint32_t OF_DISC = 0x10, MEASURED = 0x53414D50;       // the first word: "PMAS"
constexpr size_t WORDS = 8;
enum Word : size_t { MARK, WIDTH, HEIGHT, LEFT, TOP, COLOURS_IN_ROW, ROWS_OF_COLOURS, DOTS };
}

inline uint32_t crc32(const uint8_t* bytes, size_t count) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < count; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0);
    }
    return ~crc;
}

// What a .TIM says of itself: a header of two words, a block of colours when the second one says so, and a block of dots
inline Bytes of_picture(const Bytes& file) {
    constexpr uint32_t KIND = 7, SIXTEEN_COLOURS = 0, MANY_COLOURS = 1, HAS_COLOURS = 8;
    constexpr size_t HEADER = 8, BLOCK_HEADER = 12, LEFT = 4, TOP = 6, WIDTH = 8, HEIGHT = 10;
    if (word(file, 0) != picture::OF_DISC) return file;          // it has been here already, or it is something else
    const uint32_t how = word(file, 4), kind = how & KIND;
    if (kind != SIXTEEN_COLOURS && kind != MANY_COLOURS) return file;     // a whole screen, which is no thing's picture

    uint32_t words[picture::WORDS] = {picture::MEASURED};
    size_t at = HEADER;
    if (how & HAS_COLOURS) {
        words[picture::COLOURS_IN_ROW] = half(file, at + WIDTH);
        words[picture::ROWS_OF_COLOURS] = half(file, at + HEIGHT);
        at += word(file, at);
    }
    const uint32_t dots_in_place = kind == SIXTEEN_COLOURS ? 4 : 2, places = half(file, at + WIDTH);   // places of two bytes
    words[picture::WIDTH] = places * dots_in_place;
    words[picture::HEIGHT] = half(file, at + HEIGHT);
    words[picture::LEFT] = half(file, at + LEFT) * dots_in_place;
    words[picture::TOP] = half(file, at + TOP);
    const size_t dots = at + BLOCK_HEADER, bytes = (size_t)places * words[picture::HEIGHT] * 2;
    if (dots > file.size() || file.size() - dots < bytes) throw NotAsExpected("a picture ends too early");
    words[picture::DOTS] = crc32(file.data() + dots, bytes);
    Bytes made;
    for (const uint32_t one : words) add_word(made, one);
    return made;
}

// ---------------------------------------------------------------- files put together
// A "BIND": how many they are, a row for each (its name, where it begins, how many bytes) and then the files
struct Part {
    std::string name;
    Bytes bytes;
    // ending: in capitals; the disc has a few names in small letters
    bool ends_with(const std::string& ending) const {
        if (name.size() < ending.size()) return false;
        for (size_t i = 0; i < ending.size(); i++) {
            const char letter = name[name.size() - ending.size() + i];
            if ((letter >= 'a' && letter <= 'z' ? letter - 'a' + 'A' : letter) != ending[i]) return false;
        }
        return true;
    }
};
namespace bind {
constexpr char MARK[] = "BIND";
constexpr size_t MARK_BYTES = 4, COUNT = 4, ROWS = 8, ROW = 40, NAME = 32, BEGINS = 32, BYTES = 36;
}

inline bool is_bind(const Bytes& file) { return file.size() >= bind::ROWS && std::memcmp(file.data(), bind::MARK, bind::MARK_BYTES) == 0; }

inline std::vector<Part> parts_of(const Bytes& file) {
    std::vector<Part> parts;
    const uint32_t count = word(file, bind::COUNT);
    for (uint32_t number = 0; number < count; number++) {
        const size_t row = bind::ROWS + bind::ROW * number;
        const size_t begins = word(file, row + bind::BEGINS), bytes = word(file, row + bind::BYTES);
        if (begins > file.size() || file.size() - begins < bytes) throw NotAsExpected("a file of several ends too early");
        const char* const name = (const char*)&file[row];
        size_t letters = 0;
        while (letters < bind::NAME && name[letters]) letters++;
        parts.push_back({std::string(name, letters), Bytes(file.begin() + (std::ptrdiff_t)begins, file.begin() + (std::ptrdiff_t)(begins + bytes))});
    }
    return parts;
}

// Each begins at a whole word, and a word that is 0 comes after it, as on the disc
inline Bytes together(const std::vector<Part>& parts) {
    Bytes made(bind::MARK, bind::MARK + bind::MARK_BYTES);
    add_word(made, (uint32_t)parts.size());
    size_t begins = bind::ROWS + bind::ROW * parts.size();
    const auto room_for = [](const Part& part) { return (part.bytes.size() + 3) / 4 * 4 + 4; };
    for (const Part& part : parts) {
        const size_t row = made.size();
        made.insert(made.end(), part.name.begin(), part.name.end());
        made.resize(row + bind::BEGINS);
        add_word(made, (uint32_t)begins);
        add_word(made, (uint32_t)part.bytes.size());
        begins += room_for(part);
    }
    for (const Part& part : parts) {
        const size_t end = made.size() + room_for(part);
        made.insert(made.end(), part.bytes.begin(), part.bytes.end());
        made.resize(end);
    }
    return made;
}

// The file with `change` done to each of its parts, and to the parts of those that are files of several themselves
inline Bytes with_parts_changed(const Bytes& file, const std::function<void(Part&)>& change) {
    std::vector<Part> parts = parts_of(file);
    for (Part& part : parts) {
        if (is_bind(part.bytes)) part.bytes = with_parts_changed(part.bytes, change);
        else change(part);
    }
    return together(parts);
}

} // namespace measures
