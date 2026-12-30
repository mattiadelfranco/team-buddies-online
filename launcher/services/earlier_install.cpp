// earlier_install.cpp - see earlier_install.h.
#include "earlier_install.h"
#include "launcher/boot/install.h"
#include <fstream>

namespace fs = std::filesystem;

// What cannot be made again, by its place in the launcher's folder. The rest is made or downloaded anew: the voices, Story Mode's game,
// the level editor, the maps' pictures
static const char* const kPlayers[] = {"savedata", "memcards", "maps", "textures", "leveleditor/keys.txt", "community.key", "teambuddies.ini"};

static const char* const kDone = "earlier_version_copied.txt"; // there once all of it is here

// a file or a folder with all that is in it, dates too
static bool copy_all(const fs::path& from, const fs::path& to) {
    std::error_code error;
    if (!fs::is_directory(from, error)) {
        fs::copy_file(from, to, error);
        std::error_code no_date; // a wrong date is no reason to refuse a save
        fs::last_write_time(to, fs::last_write_time(from, no_date), no_date);
        return !error;
    }
    fs::create_directories(to, error);
    fs::directory_iterator file(from, error);
    for (; !error && file != fs::directory_iterator(); file.increment(error))
        if (!copy_all(file->path(), to / file->path().filename())) return false;
    return !error;
}

// under another name first: what has its own name here is whole
static bool take(const fs::path& from, const fs::path& to) {
    fs::path half = to;
    half += ".copying";
    std::error_code error;
    fs::remove_all(half, error);
    fs::create_directories(to.parent_path(), error);
    if (copy_all(from, half)) fs::rename(half, to, error);
    else error = std::make_error_code(std::errc::io_error);
    if (!error) return true;
    std::error_code ignored;
    fs::remove_all(half, ignored);
    return false;
}

fs::path earlier_install_folder(const fs::path& here) {
    const fs::path folder = (here / "").parent_path();
    return folder.filename() == INSTALL_FOLDER ? folder.parent_path() / EARLIER_INSTALL_FOLDER : fs::path(); // unpacked by hand elsewhere: on its own
}

EarlierInstall earlier_install_take_over(const fs::path& here) {
    const fs::path folder = (here / "").parent_path(), earlier = earlier_install_folder(here);
    std::error_code error;
    if (earlier.empty() || fs::exists(folder / kDone, error)) return EARLIER_NONE;
    bool copied = false, failed = false;
    for (const char* name : kPlayers) {
        if (!fs::exists(earlier / name, error) || fs::exists(folder / name, error)) continue;
        if (take(earlier / name, folder / name)) copied = true;
        else failed = true;
    }
    if (failed) return EARLIER_FAILED;
    std::ofstream(folder / kDone) << "What the player had in " EARLIER_INSTALL_FOLDER " was copied here, and is not copied again.\n";
    return copied ? EARLIER_COPIED : EARLIER_NONE;
}
