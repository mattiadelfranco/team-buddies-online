// converted_music.cpp - the battle's music: each song of the disc that a battle can play becomes a WAV file.
#include "game_data.h"
#include "music_tracks.h"
#include "parts.h"
#include "wav.h"
#include <algorithm>
#include <initializer_list>
#include <memory>

namespace converter {
namespace {

// The songs of one file are its channels, a sector of each in turn
constexpr uint32_t CHANNELS = 32, SECTORS_AT_ONCE = 256;

constexpr uint32_t only(std::initializer_list<uint32_t> channels) {
    uint32_t bits = 0;
    for (const uint32_t channel : channels) bits |= 1u << channel;
    return bits;
}

struct FileOfSongs { const char* name; uint32_t wanted; };   // a bit for each channel
constexpr uint32_t ALL = ~0u, SUNG = ALL >> 1;
constexpr FileOfSongs FILES_OF_SONGS[] = {
    {"TEAMBUDG", ALL},                               // of the battles
    {"TEAMBUDM", only({1, 2, 3, 5, 7})},             // of a battle's end, and of some maps; the others are the menus' and the story's
    // What the winners sing, in three languages. Nothing asks for the last channel
    {"MPW", SUNG}, {"MPW_L1", SUNG}, {"MPW_L2", SUNG},
};

template <class Take> void each_sector(DiscImage& disc, const DiscFile& file, Take take) {
    const uint32_t sectors = (file.bytes + DiscImage::DATA_BYTES - 1) / DiscImage::DATA_BYTES;
    std::vector<uint8_t> raw(SECTORS_AT_ONCE * DiscImage::RAW_BYTES);
    for (uint32_t first = 0; first < sectors; first += SECTORS_AT_ONCE) {
        const uint32_t count = std::min(sectors - first, SECTORS_AT_ONCE);
        disc.raw_sectors(file.first_sector + first, count, raw.data());
        for (uint32_t i = 0; i < count; i++) take(&raw[i * DiscImage::RAW_BYTES]);
    }
}

struct Song {
    uint32_t sectors = 0;
    WavFormat format{};
};

bool is_wanted(const FileOfSongs& songs, const SectorOfMusic& sector) {
    return sector.is_sound && sector.channel < CHANNELS && (songs.wanted >> sector.channel & 1);
}

// How long each song is, which its file says first of all
std::vector<Song> look_for_songs(DiscImage& disc, const DiscFile& file, const FileOfSongs& songs) {
    std::vector<Song> found(CHANNELS);
    each_sector(disc, file, [&](const uint8_t* raw) {
        const SectorOfMusic sector = look_at_sector(raw);
        if (!is_wanted(songs, sector)) return;
        found[sector.channel].sectors++;
        found[sector.channel].format = {sector.two_ears ? 2 : 1, sector.rate};
    });
    return found;
}

// They are written side by side, as the disc has them, and no song is in memory as a whole
class SongBeingWritten {
public:
    SongBeingWritten(GameFiles& files, const std::string& name, const Song& song) : file_(files.begin(name)) {
        write(wav_header(song.sectors * VALUES_OF_SECTOR, song.format));
    }
    void add(const uint8_t* raw) {
        values_.clear();
        bytes_.clear();
        reader_.read(raw, values_);
        add_values(bytes_, values_);
        write(bytes_);
    }
    void finish() { file_.finish(); }

private:
    void write(const std::vector<uint8_t>& bytes) { file_.write(bytes.data(), bytes.size()); }

    FileBeingWritten file_;
    SongReader reader_;
    std::vector<int16_t> values_;
    std::vector<uint8_t> bytes_;
};

void convert_songs(DiscImage& disc, GameFiles& files, const FileOfSongs& songs, const std::function<void(double)>& so_far) {
    const DiscFile file = disc.find(std::string(songs.name) + ".XA");
    const std::vector<Song> found = look_for_songs(disc, file, songs);
    std::vector<std::unique_ptr<SongBeingWritten>> written(CHANNELS);
    for (uint32_t channel = 0; channel < CHANNELS; channel++)
        if (found[channel].sectors)
            written[channel] = std::make_unique<SongBeingWritten>(files, game_data::song_name(songs.name, channel), found[channel]);
    double read = 0;
    each_sector(disc, file, [&](const uint8_t* raw) {
        const SectorOfMusic sector = look_at_sector(raw);
        if (is_wanted(songs, sector)) written[sector.channel]->add(raw);
        so_far((read += DiscImage::DATA_BYTES) / file.bytes);
    });
    for (const auto& song : written)
        if (song) song->finish();
}

}  // namespace

void convert_music(DiscImage& disc, GameFiles& files, const std::function<void(double)>& so_far) {
    double all = 0, done = 0;                        // bytes
    for (const FileOfSongs& songs : FILES_OF_SONGS) all += disc.find(std::string(songs.name) + ".XA").bytes;
    for (const FileOfSongs& songs : FILES_OF_SONGS) {
        const double bytes = disc.find(std::string(songs.name) + ".XA").bytes;
        convert_songs(disc, files, songs, [&](double of_these) { so_far((done + of_these * bytes) / all); });
        done += bytes;
    }
}

}  // namespace converter
