// values_folder.cpp - see values_folder.h
#include "values_folder.h"
#include "shared/files.h"
#include <fstream>
#include <iterator>

namespace values_folder {
namespace {

u64 s_hash;

std::string path_of(const std::string& name) {
    const std::string own = g_base_dir + "values" + PATH_SEP + name;
    return file_exists(own) ? own : g_base_dir + "maker" + PATH_SEP + "values_" + name;
}

} // namespace

std::string text_of(const std::string& name) {
    std::ifstream file(path_of(name), std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    if (text.empty()) fatal("A file of the game is missing or damaged:\n%s\nInstall the game again.", path_of(name).c_str());
    return text;
}

void forget_hash() { s_hash = 14695981039346656037ull; }   // FNV-1a, 64 bits
void add_to_hash(const std::string& text) {
    for (const char letter : text) s_hash = (s_hash ^ (u8)letter) * 1099511628211ull;
}
u64 hash() { return s_hash; }

} // namespace values_folder
