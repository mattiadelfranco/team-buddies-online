// routine_saved.cpp - test harness of the rewrite: the files of routine_saved.h. Numbers as this machine keeps them.
#include "routine_saved.h"
#include <filesystem>
#include <memory>

namespace {

constexpr u32 WHOLE = 0x454C4F48;   // the last word of a file

[[noreturn]] void give_up(const char* what, const std::string& path) {
    plog("routine test: %s %s\n", what, path.c_str());
    fflush(nullptr);
    _Exit(1);
}

class File {
public:
    File(const std::string& path, const char* mode) : path_(path), file_(fopen(path.c_str(), mode), fclose) {
        if (!file_) give_up("can't open", path);
    }
    void write(const void* from, size_t bytes) {
        if (bytes && fwrite(from, bytes, 1, file_.get()) != 1) give_up("can't write", path_);
    }
    void read(void* to, size_t bytes) {
        if (bytes && fread(to, bytes, 1, file_.get()) != 1) give_up("not whole:", path_);
    }
    template <class T> void write(const T& one) { write(&one, sizeof one); }
    template <class T> void read(T& one) { read(&one, sizeof one); }
    template <class T> void write(const std::vector<T>& list) {
        write((u32)list.size());
        write(list.data(), list.size() * sizeof(T));
    }
    template <class T> void read(std::vector<T>& list) {
        u32 size;
        read(size);
        list.resize(size);
        read(list.data(), list.size() * sizeof(T));
    }
    void end_writing() {
        write(WHOLE);
        if (fflush(file_.get()) != 0) give_up("can't write", path_);
    }
    void end_reading() {
        u32 last;
        read(last);
        if (last != WHOLE) give_up("not whole:", path_);
    }
private:
    std::string path_;
    std::unique_ptr<FILE, int (*)(FILE*)> file_;
};

// The fields of the two records in the order of their files, to write (const) or to read
template <class Start, class Do> void each_of_start(Start& start, Do part) {
    part(start.ram);
    part(start.scratchpad);
    part(start.cpu);
    part(start.gte_data);
    part(start.gte_control);
}
template <class Case, class Do> void each_of_case(Case& one, Do part) {
    part(one.number);
    part(one.called_with);
    part(one.left_cpu);
    part(one.changes);
    part(one.left_words);
    part(one.left_gte_control);
    part(one.left_lost);
}

}  // namespace

SavedStep::SavedStep(const std::string& folder, u32 step) : folder_(folder + "/step-" + std::to_string(step)) {}

// With the address: one routine of ours can stand for several of the game's, which are tried one by one
std::string SavedStep::path_of(const RoutineTest& test) const {
    char address[16];
    snprintf(address, sizeof address, "-%08X", test.routine);
    return folder_ + "/" + test.name + address + ".cases";
}

void SavedStep::save(const SavedStart& start) const {
    std::error_code error;
    std::filesystem::create_directories(folder_, error);
    File file(folder_ + "/start", "wb");
    each_of_start(start, [&](auto& part) { file.write(part); });
    file.end_writing();
}

SavedStart SavedStep::load_start() const {
    SavedStart start;
    File file(folder_ + "/start", "rb");
    each_of_start(start, [&](auto& part) { file.read(part); });
    file.end_reading();
    if (start.ram.size() != RAM_BYTES) give_up("made by a game with another memory:", folder_);
    return start;
}

void SavedStep::save(const RoutineTest& test, const std::vector<SavedCase>& cases) const {
    File file(path_of(test), "wb");
    file.write((u32)cases.size());
    for (const SavedCase& one : cases) each_of_case(one, [&](auto& part) { file.write(part); });
    file.end_writing();
}

bool SavedStep::has(const RoutineTest& test) const {
    std::error_code error;
    return std::filesystem::exists(path_of(test), error);
}

std::vector<SavedCase> SavedStep::load_cases(const RoutineTest& test) const {
    File file(path_of(test), "rb");
    u32 size;
    file.read(size);
    std::vector<SavedCase> cases(size);
    for (SavedCase& one : cases) each_of_case(one, [&](auto& part) { file.read(part); });
    file.end_reading();
    return cases;
}
