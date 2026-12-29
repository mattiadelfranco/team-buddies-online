// hd_look.cpp - what all of the HD look asks: whether it is on, where its files are, how wide its lines are (hd_world.h)
#include "game/hd/ground/hd_world.h"
#include "shared/files.h"
#include <cstdlib>

// In the folder TB_HD names, or in hd/ beside the program (a build from the sources), or in maker/, where a release has them: the
// launchers up to 0.17.0 take no package with a folder they do not know.
std::string hd_file(const char* name) {
    if (const char* dir = getenv("TB_HD"); dir && *dir) return std::string(dir) + PATH_SEP + name;
    const std::string own = g_base_dir + PATH_SEP + "hd" + PATH_SEP + name;
    if (FILE* f = fopen(own.c_str(), "rb")) { fclose(f); return own; }
    return g_base_dir + PATH_SEP + "maker" + PATH_SEP + name;
}

// Every battle, with the hardware renderer, which alone draws the HD look
bool hd_on() { return settings_hd(g_settings); }

float hd_ink() {
    static const float w = getenv("TB_HD_INK") ? (float)atof(getenv("TB_HD_INK")) : 0.8f;
    return w;
}
