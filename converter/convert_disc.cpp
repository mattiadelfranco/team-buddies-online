// convert_disc.cpp - makes files of ours (game_data.h) of the voices on the player's own disc. converter/make_game/make_game.cpp runs it as the game
// is prepared, the first time and after an update that changes VERSION. What it writes is the game's: it stays on the player's PC.
// usage: convert_disc <disc .cue> <the folder that game_data goes into>
#include "game_data.h"
#include "parts.h"
#include <cstdio>
#include <exception>

using namespace converter;

namespace {

// How far it is, for make_game: a line at every percent
void progress(int percent) {
    static int told = 0;
    if (percent <= told) return;
    told = percent;
    std::printf("PROGRESS %d\n", percent);
    std::fflush(stdout);
}

// How it ends, for make_game
enum Ending { DONE = 0, WRONG_USE = 2, DISC_FAILED = 3, WRITE_FAILED = 4 };

void check_disc(DiscImage& disc) {
    const std::vector<uint8_t> system = disc.read(disc.find("SYSTEM.CNF"));   // names the program the console starts
    if (std::string(system.begin(), system.end()).find("SCES_029.86") == std::string::npos)
        throw DiscError("this is not the European disc SCES-02986");
}

int convert(const std::filesystem::path& cue, const std::filesystem::path& folder) {
    try {
        DiscImage disc(cue);
        check_disc(disc);
        BuddiesDat archive(disc);
        GameFiles files(folder / game_data::FOLDER);
        constexpr int VOICES_DONE = 20, MUSIC_DONE = 98;   // about as long as each takes
        convert_voices(archive, files);
        progress(VOICES_DONE);
        convert_music(disc, files, [&](double so_far) { progress(VOICES_DONE + int(so_far * (MUSIC_DONE - VOICES_DONE))); });
        files.put_in_place();
        return DONE;
    } catch (const DiscError& error) {
        std::printf("disc: %s\n", error.what());
        return DISC_FAILED;
    } catch (const std::exception& error) {       // WriteError, or the file system's own
        std::printf("write: %s\n", error.what());
        return WRITE_FAILED;
    }
}

} // namespace

#ifdef _WIN32
int wmain(int count, wchar_t** words) {           // every letter a folder's name can have
#else
int main(int count, char** words) {
#endif
    if (count != 3) {
        std::fprintf(stderr, "usage: convert_disc <disc .cue> <folder>\n");
        return WRONG_USE;
    }
    return convert(words[1], words[2]);
}
