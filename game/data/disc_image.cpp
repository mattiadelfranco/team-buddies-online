// disc_image.cpp - see disc_image.h
#include "disc_image.h"
#include "game/console/psx.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <functional>
#ifndef _WIN32
#define _fseeki64 fseeko
#define _ftelli64 ftello
#endif

namespace {

constexpr u32 SECTORS_A_SECOND = 75;
constexpr u32 DATA_AT = 24, DATA_BYTES = 2048;       // what a sector has of a file, after its head
constexpr u32 VOLUME_SECTOR = 16;                    // it says where the first folder is

struct Bin { FILE* file; u32 start, sectors; };
std::vector<Bin> s_bins;
std::vector<disc_image::Track> s_tracks;
u32 s_sectors;

u32 number_at(const u8* at) { u32 number; memcpy(&number, at, 4); return number; }

struct Place { u32 sector = 0, bytes = 0; };

// An entry of a folder: how long it is, where the file is (+2), its bytes (+10), how long its name is (+32) and the name,
// which ends in ";1"
bool find_in(const u8* folder, const std::string& name, Place& place) {
    for (u32 at = 0; at < DATA_BYTES && folder[at]; at += folder[at]) {
        const u8* const entry = folder + at;
        const char* const its_name = (const char*)entry + 33;
        const size_t length = entry[32];
        if (length < name.size() || _strnicmp(its_name, name.c_str(), name.size()) != 0) continue;
        if (length > name.size() && its_name[name.size()] != ';') continue;
        place = {number_at(entry + 2), number_at(entry + 10)};
        return true;
    }
    return false;
}

bool find_file(const std::string& name, Place& place) {
    u8 sector[disc_image::SECTOR_BYTES];
    if (!disc_image::read_sector(VOLUME_SECTOR, sector)) return false;
    const u8* const root = sector + DATA_AT + 156;
    const Place folder = {number_at(root + 2), number_at(root + 10)};
    for (u32 i = 0; i < (folder.bytes + DATA_BYTES - 1) / DATA_BYTES; i++) {
        if (!disc_image::read_sector(folder.sector + i, sector)) return false;
        if (find_in(sector + DATA_AT, name, place)) return true;
    }
    return false;
}

// Gives the file's bytes to `take`, a sector's at a time, until it says false. False: not all of them were read and taken
bool each_part(const Place& place, const std::function<bool(const u8* bytes, u32 count)>& take) {
    u8 sector[disc_image::SECTOR_BYTES];
    for (u32 done = 0; done < place.bytes; done += DATA_BYTES)
        if (!disc_image::read_sector(place.sector + done / DATA_BYTES, sector) ||
            !take(sector + DATA_AT, std::min(DATA_BYTES, place.bytes - done))) return false;
    return true;
}

}  // namespace

bool disc_image::open(const std::string& cue_path) {
    const std::string folder = cue_path.substr(0, cue_path.find_last_of("/\\") + 1);
    std::ifstream cue(cue_path);
    if (!cue) return false;
    bool audio = false;
    for (std::string line; std::getline(cue, line);) {
        size_t at;
        if ((at = line.find("FILE \"")) != std::string::npos) {
            const size_t name = at + strlen("FILE \"");
            const std::string path = folder + line.substr(name, line.find('"', name) - name);
            FILE* const file = fopen(path.c_str(), "rb");
            if (!file) { plog("disc: cannot open %s\n", path.c_str()); return false; }
            _fseeki64(file, 0, SEEK_END);
            s_bins.push_back({file, s_sectors, (u32)(_ftelli64(file) / (long long)SECTOR_BYTES)});
            s_sectors += s_bins.back().sectors;
        } else if (line.find("TRACK ") != std::string::npos) {
            audio = line.find("AUDIO") != std::string::npos;
        } else if ((at = line.find("INDEX 01 ")) != std::string::npos && !s_bins.empty()) {
            u32 minute, second, sector;              // from the start of the BIN
            if (sscanf(line.c_str() + at + strlen("INDEX 01 "), "%u:%u:%u", &minute, &second, &sector) == 3)
                s_tracks.push_back({audio, s_bins.back().start + (minute * 60 + second) * SECTORS_A_SECOND + sector, 0});
        }
    }
    for (size_t i = 0; i < s_tracks.size(); i++)
        s_tracks[i].length = (i + 1 < s_tracks.size() ? s_tracks[i + 1].start : s_sectors) - s_tracks[i].start;
    plog("disc: %zu tracks, %u sectors\n", s_tracks.size(), s_sectors);
    return !s_bins.empty();
}

bool disc_image::read_sector(u32 number, u8 (&sector)[SECTOR_BYTES]) {
    for (const Bin& bin : s_bins) {
        if (number < bin.start || number >= bin.start + bin.sectors) continue;
        _fseeki64(bin.file, (long long)(number - bin.start) * (long long)SECTOR_BYTES, SEEK_SET);
        return fread(sector, 1, SECTOR_BYTES, bin.file) == SECTOR_BYTES;
    }
    memset(sector, 0, SECTOR_BYTES);
    return false;
}

const std::vector<disc_image::Track>& disc_image::tracks() { return s_tracks; }
u32 disc_image::sectors() { return s_sectors; }

std::vector<u8> disc_image::read_file(const std::string& name) {
    Place place;
    std::vector<u8> bytes;
    if (!find_file(name, place)) return bytes;
    bytes.reserve(place.bytes);
    if (!each_part(place, [&](const u8* part, u32 count) { bytes.insert(bytes.end(), part, part + count); return true; })) bytes.clear();
    return bytes;
}

bool disc_image::copy_file(const std::string& name, const std::string& path) {
    Place place;
    if (!find_file(name, place)) return false;
    FILE* const file = fopen(path.c_str(), "wb");
    if (!file) return false;
    const bool whole = each_part(place, [&](const u8* part, u32 count) { return fwrite(part, 1, count, file) == count; });
    return fclose(file) == 0 && whole;
}
