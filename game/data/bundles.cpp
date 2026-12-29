// bundles.cpp - see bundles.h. The file: "BIND", how many there are, then for each its name (32 bytes), where it begins and
// how long it is.
#include "bundles.h"
#include "archive.h"
#include "disc_files.h"
#include "game/console/psx.h"
#include "shared/tbmap.h"

bool disc_bundle(u32 number, const char* first, Bundle& files) {
    std::vector<u8> bytes;
    if (disc_file(number, bytes) && tbmap::read_bind(bytes, files) && !files.empty() && files[0].first == first) return true;
    plog("bundles: file %u of the disc does not begin with %s\n", number, first);
    return false;
}

std::vector<u8> disc_table(const std::string& name) {
    Bundle files;
    if (!disc_bundle(archive::TABLES, "TOYS.BIN", files)) return {};
    for (auto& file : files) if (file.first == name) return std::move(file.second);
    return {};
}
