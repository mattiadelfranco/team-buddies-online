// bundles.cpp - see bundles.h. The file: "BIND", how many there are, then for each its name (32 bytes), where it begins and
// how long it is.
#include "bundles.h"
#include "archive.h"
#include "disc_files.h"
#include "game/console/psx.h"
#include <cstring>

bool read_bundle(const std::vector<u8>& bytes, Bundle& files) {
    constexpr size_t HEAD = 8, NAME_BYTES = 32, ENTRY_BYTES = 40;
    constexpr u32 MOST = 512;
    files.clear();
    if (bytes.size() < HEAD || memcmp(bytes.data(), "BIND", 4) != 0) return false;
    u32 count;
    memcpy(&count, &bytes[4], 4);
    if (count >= MOST || bytes.size() < HEAD + ENTRY_BYTES * (size_t)count) return false;
    for (u32 i = 0; i < count; i++) {
        const char* const name = (const char*)&bytes[HEAD + ENTRY_BYTES * i];
        u32 at, size;
        memcpy(&at, name + NAME_BYTES, 4);
        memcpy(&size, name + NAME_BYTES + 4, 4);
        if ((u64)at + size > bytes.size()) return false;
        files.emplace_back(std::string(name, strnlen(name, NAME_BYTES)), std::vector<u8>(bytes.begin() + at, bytes.begin() + at + size));
    }
    return true;
}

bool disc_bundle(u32 number, const char* first, Bundle& files) {
    std::vector<u8> bytes;
    if (disc_file(number, bytes) && read_bundle(bytes, files) && !files.empty() && files[0].first == first) return true;
    plog("bundles: file %u of the disc does not begin with %s\n", number, first);
    return false;
}

std::vector<u8> disc_table(const std::string& name) {
    Bundle files;
    if (!disc_bundle(archive::TABLES, "TOYS.BIN", files)) return {};
    for (auto& file : files) if (file.first == name) return std::move(file.second);
    return {};
}
