// maps_folder.cpp - see maps_folder.h
#include "maps_folder.h"
#include "game/console/psx.h"
#include "shared/files.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <cinttypes>
#include <filesystem>

namespace {

namespace fs = std::filesystem;

const std::string EXTENSION = ".tbmap";
constexpr size_t DIGITS = 16;

std::string folder() {
    const char* const other = getenv("TB_MAPS");     // test harness
    return other && *other ? std::string(other) : g_base_dir + "maps";
}

std::string end_of_copy(u64 hash) {
    char digits[DIGITS + 1];
    snprintf(digits, sizeof digits, "%016" PRIx64, hash);
    return "-" + std::string(digits) + EXTENSION;
}

bool ends_in(const std::string& text, const std::string& end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

// Before the whole file is read: only one that is called so can be a copy
bool named_as_copy(const std::string& path) {
    const size_t end = 1 + DIGITS + EXTENSION.size();
    if (path.size() < end || !ends_in(path, EXTENSION) || path[path.size() - end] != '-') return false;
    return path.find_first_not_of("0123456789abcdef", path.size() - end + 1) == path.size() - EXTENSION.size();
}

fs::file_time_type time_of(const std::string& path) {
    std::error_code none;
    const fs::file_time_type time = fs::last_write_time(fs::path(path), none);
    return none ? fs::file_time_type::min() : time;
}

}  // namespace

std::vector<u8> maps_folder::read(const std::string& path) {
    std::vector<u8> bytes;
    FILE* const file = fopen(path.c_str(), "rb");
    if (!file) return bytes;
    u8 part[65536];
    while (const size_t count = fread(part, 1, sizeof part, file)) {
        bytes.insert(bytes.end(), part, part + count);
        if (bytes.size() > tbmap::MAX_PACKAGE_BYTES) break;
    }
    const bool usable = !ferror(file) && bytes.size() <= tbmap::MAX_PACKAGE_BYTES;
    fclose(file);
    if (!usable) bytes.clear();
    return bytes;
}

bool maps_folder::is_copy(const std::string& path, const std::vector<u8>& bytes) {
    return !bytes.empty() && ends_in(path, end_of_copy(tbmap::fnv(bytes.data(), bytes.size())));
}

std::vector<std::string> maps_folder::packages() {
    std::vector<std::string> own;
    struct Copy { std::string path; fs::file_time_type time; };
    std::vector<Copy> copies;
    for (const std::string& path : tbmap::list(folder())) {
        if (named_as_copy(path) && is_copy(path, read(path))) copies.push_back({path, time_of(path)});
        else own.push_back(path);
    }
    std::stable_sort(copies.begin(), copies.end(), [](const Copy& a, const Copy& b) { return a.time > b.time; });
    for (const Copy& copy : copies) own.push_back(copy.path);
    return own;
}

std::string maps_folder::path_of_copy(const std::string& id, u64 hash) { return folder() + PATH_SEP + id + end_of_copy(hash); }

bool maps_folder::keep_copy(const std::string& path, const std::vector<u8>& bytes) {
    make_dirs(folder());
    const std::string part = path + ".part";         // renamed once it is all on the disk
    bool saved = false;
    if (FILE* const file = fopen(part.c_str(), "wb")) {
        saved = fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
        saved = fclose(file) == 0 && saved;
    }
    if (saved && file_move(part, path, MOVE_DURABLE)) return true;
    file_delete(part);
    return false;
}

void maps_folder::remove_other_copies(const std::string& id, const std::string& but, const std::vector<std::string>& in_use) {
    for (const std::string& path : tbmap::list(folder())) {
        if (path == but || !named_as_copy(path) || std::find(in_use.begin(), in_use.end(), path) != in_use.end()) continue;
        const std::vector<u8> bytes = read(path);
        tbmap::Map level;
        std::string error;
        if (!is_copy(path, bytes) || !tbmap::parse(bytes, path, level, error) || level.id != id) continue;
        file_delete(path);
        plog("custom levels: %s removed: another copy of the host's level\n", path.c_str());
    }
}
