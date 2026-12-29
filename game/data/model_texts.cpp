// model_texts.cpp - see model_texts.h. What the texts look like: models/README.md
#include "model_texts.h"
#include "measures.h"
#include "text_file.h"
#include "converter/game_data.h"
#include "game/console/psx.h"
#include "shared/files.h"
#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

namespace model_texts {
namespace {

using measures::Bytes, measures::Part;
using text_file::Line, text_file::Lines;

// A line of files.txt: what the part of a file is, and its name in the other texts
struct Thing {
    enum Kind { PICTURE, ICON, MODEL, MOVES, CONVERTED } kind;
    std::string name;
};

std::map<std::string, Bytes> s_pictures, s_models;     // by their names in the texts: their measures, as a file has them
std::map<u32, std::vector<Thing>> s_files;             // by the file's number, in its order
u64 s_hash;

// ---------------------------------------------------------------- the texts
// In models/ beside the program (a build from the sources), or in maker/, where a release has them (level_texts.cpp)
std::string path_of(const std::string& name) {
    const std::string own = g_base_dir + "models" + PATH_SEP + name + ".txt";
    return file_exists(own) ? own : g_base_dir + "maker" + PATH_SEP + "model_" + name + ".txt";
}

// Gives the lines of a text to `take`; one that is wrong ends the program, saying where
template <class Take> void read(const std::string& name, Take take) {
    const std::string path = path_of(name);
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    if (text.empty()) fatal("A file of the game is missing:\n%s\nInstall the game again.", path.c_str());
    try {
        const Lines lines = text_file::lines_of(text);
        s_hash = text_file::hash_of(lines, s_hash);
        take(lines);
    } catch (const text_file::Error& error) {
        fatal("%s\n%s", path.c_str(), error.what());
    }
}

u32 number_in_hex(const Line& line, size_t word) {
    const std::string_view written = line.words.at(word);
    u32 number = 0;
    const auto read = std::from_chars(written.data(), written.data() + written.size(), number, 16);
    if (read.ec != std::errc() || read.ptr != written.data() + written.size()) line.wrong("\"" + std::string(written) + "\" is not a number in hex");
    return number;
}

// ---------------------------------------------------------------- names
constexpr std::string_view NO_NAME = "-";
constexpr char AGAIN = '~';                            // ANKH~2 is another one that is called ANKH too

std::string_view called(std::string_view name) { return name.substr(0, name.find(AGAIN)); }

void put_name(text_file::File& file, const Line& line, size_t word, size_t letters) {
    const std::string_view name = line.words.at(word) == NO_NAME ? std::string_view() : called(line.words[word]);
    if (name.size() > letters) line.wrong("the name \"" + std::string(name) + "\" has more than " + std::to_string(letters) + " letters");
    for (const char letter : name) file.u8(letter);
    file.nothing(letters - name.size());
}

// ---------------------------------------------------------------- the pictures
void read_pictures(const Lines& lines) {               // BARREL  32 32  1280 256  16 2  0123ABCD
    for (const Line& line : lines) {
        line.expect(measures::picture::WORDS);
        text_file::File file;
        file.u32(measures::picture::MEASURED);
        for (size_t word = 1; word < measures::picture::DOTS; word++) file.u32((u32)line.u16(word));
        file.u32(number_in_hex(line, measures::picture::DOTS));
        if (!s_pictures.emplace(line.words[0], file.bytes).second) line.wrong("this picture is there twice");
    }
}

// ---------------------------------------------------------------- the models
constexpr size_t LETTERS = 32, LETTERS_OF_PICTURE = 8;
constexpr u32 IS_LENGTH = 1;                           // the mark that a length has

// The angles and the place of a part at rest, as models::read_model takes them apart again (maths::bone_rest): three angles of 8 bits,
// which count the other way round, and three places of 13
void put_place(text_file::File& file, const Line& line, size_t word) {
    constexpr int TURN = 4096, STEPS = 256, FARTHEST = 4096;
    u32 turns = 0, places[3];
    for (size_t i = 0; i < 3; i++) {
        const int angle = line.whole(word + i, 0, TURN - 1);
        if (angle % (TURN / STEPS)) line.wrong("an angle has to be a multiple of " + std::to_string(TURN / STEPS));
        turns = turns << 8 | (u32)(-angle / (TURN / STEPS) & (STEPS - 1));
    }
    for (size_t i = 0; i < 3; i++) places[i] = (u32)line.whole(word + 3 + i, -FARTHEST, FARTHEST - 1) & (2 * FARTHEST - 1);
    file.u32(places[0] >> 6 << 24 | turns);
    file.u32(places[0] << 26 | places[1] << 13 | places[2]);
}

// part ARM  0 0 1024  12 -80 0  -8 40 -8  8 -40 8  FF8000 SKIN 0123ABCD: how it is turned, where it is, two corners of the box round it, its
// colour, its picture, its shape
void put_part(text_file::File& file, const Line& line) {
    constexpr u32 HEAD = 72;
    enum Word : size_t { NAME = 1, PLACE = 2, LOW_CORNER = 8, HIGH_CORNER = 11, COLOUR = 14, PICTURE, SHAPE, WORDS };
    line.expect(WORDS);
    file.u32(HEAD | IS_LENGTH);
    put_place(file, line, PLACE);
    file.u32(number_in_hex(line, COLOUR));
    for (const size_t corner : {LOW_CORNER, HIGH_CORNER}) {
        for (size_t i = 0; i < 3; i++) file.u16(line.s16(corner + i));
        file.u16(0);
    }
    put_name(file, line, PICTURE, LETTERS_OF_PICTURE);
    put_name(file, line, NAME, LETTERS);
    file.u32(number_in_hex(line, SHAPE));
}

// Of a model or a mesh, in the lines after its own: how many there are that begin with `word`, up to one that begins with `end`
int count_after(const Lines& lines, size_t at, std::string_view word, std::string_view end) {
    int count = 0;
    for (at++; at < lines.size() && lines[at].words[0] != end; at++) {
        if (lines[at].words[0] == "model") break;
        count += lines[at].words[0] == word;
    }
    return count;
}

void read_models(const Lines& lines) {
    constexpr u32 MESH_HEAD = 40;
    enum { NOTHING, IN_MODEL, IN_MESH } inside = NOTHING;
    text_file::File model;
    std::string name;
    const auto keep = [&] { if (inside != NOTHING) s_models[name] = std::move(model.bytes); };
    for (size_t at = 0; at < lines.size(); at++) {
        const Line& line = lines[at];
        const std::string_view what = line.words[0];
        if (what == "model") {
            keep();
            line.expect(2);
            name = line.words[1];
            if (s_models.count(name)) line.wrong("this model is there twice");
            const int meshes = count_after(lines, at, "mesh", "model");
            if (!meshes) line.wrong("a model has to have a mesh");
            model = {};
            put_name(model, line, 1, LETTERS);
            model.u16(meshes);
            model.u16(measures::model::MEASURED);
            inside = IN_MODEL;
        } else if (what == "mesh" && inside != NOTHING) {
            line.expect(2);
            model.u32(MESH_HEAD | IS_LENGTH);
            model.u16(0);
            model.u16(count_after(lines, at, "part", "mesh"));
            put_name(model, line, 1, LETTERS);
            inside = IN_MESH;
        } else if (what == "part" && inside == IN_MESH) {
            put_part(model, line);
        } else {
            line.wrong("a \"model\" has \"mesh\" lines, and a \"mesh\" has \"part\" lines");
        }
    }
    keep();
}

// ---------------------------------------------------------------- the files
Thing thing_in(const Line& line) {
    static const std::map<std::string_view, Thing::Kind> KINDS = {
        {"picture", Thing::PICTURE}, {"icon", Thing::ICON}, {"model", Thing::MODEL}, {"moves", Thing::MOVES}, {"converted", Thing::CONVERTED}};
    line.expect(2);
    const auto kind = KINDS.find(line.words[0]);
    if (kind == KINDS.end()) line.wrong("a file has pictures, icons, models and moves, not \"" + std::string(line.words[0]) + "\"");
    const Thing thing = {kind->second, std::string(line.words[1])};
    const bool is_picture = thing.kind == Thing::PICTURE || thing.kind == Thing::ICON;
    if ((is_picture && !s_pictures.count(thing.name)) || (thing.kind == Thing::MODEL && !s_models.count(thing.name)))
        line.wrong("no text has the " + std::string(line.words[0]) + " " + thing.name);
    return thing;
}

void read_files(const Lines& lines) {                  // file 1005, and a line for each of its parts
    std::vector<Thing>* file = nullptr;
    for (const Line& line : lines) {
        if (line.words[0] == "file") {
            line.expect(2);
            const auto added = s_files.emplace((u32)line.u16(1), std::vector<Thing>());
            if (!added.second) line.wrong("this file is there twice");
            file = &added.first->second;
        } else {
            if (!file) line.wrong("the first line has to say which file it is");
            file->push_back(thing_in(line));
        }
    }
}

// ---------------------------------------------------------------- a file of the archive
Part part_of(const Thing& thing, const std::vector<Part>& converted) {
    const auto with_ending = [&](const char* ending) { return std::string(called(thing.name)) + ending; };
    switch (thing.kind) {
        case Thing::PICTURE: return {with_ending(".TIM"), s_pictures.at(thing.name)};
        case Thing::ICON: return {with_ending(".ICO"), s_pictures.at(thing.name)};
        case Thing::MODEL: return {with_ending(".LOD"), s_models.at(thing.name)};
        case Thing::MOVES: return {with_ending(".PAD"), {}};
        case Thing::CONVERTED: break;
    }
    const auto its = std::find_if(converted.begin(), converted.end(), [&](const Part& part) { return part.name == thing.name; });
    if (its == converted.end()) fatal("The game's files lack %s: prepare the game again.", thing.name.c_str());
    return *its;
}

} // namespace

void open() {
    s_pictures.clear();
    s_models.clear();
    s_files.clear();
    s_hash = text_file::hash_of({});
    read("pictures", read_pictures);
    for (const char* const things : {"screen", "units", "weapons", "vehicles", "scenery"}) read(things, read_models);
    read("files", read_files);
    plog("model texts: %zu models, %zu pictures, fnv %016llx\n", s_models.size(), s_pictures.size(), (unsigned long long)s_hash);
}

u64 hash() { return s_hash; }

bool are_in(u32 number) { return s_files.count(number) != 0; }

std::vector<u8> whole_file(u32 number, const std::vector<u8>& converted) {
    std::vector<Part> there, pictures, models, all;
    if (measures::is_bind(converted)) there = measures::parts_of(converted);
    for (const Thing& thing : s_files.at(number)) {
        all.push_back(part_of(thing, there));
        (thing.kind == Thing::MODEL ? models : pictures).push_back(all.back());
    }
    if (!game_data::is_level(number)) return measures::together(all);
    // Of a level these are the files of its things: one with the pictures, one with the models
    return measures::together({{"PICTURES.BND", measures::together(pictures)}, {"MODELS.BND", measures::together(models)}});
}

} // namespace model_texts
