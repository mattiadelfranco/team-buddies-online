// model_texts_check.cpp - game/data/model_texts.*: reads models/ in a folder and writes a file of the archive as the game gets it
// (test_model_texts.py).   model_texts_check <folder> <number> <the file to write>
#include "../../game/data/model_texts.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

std::string g_base_dir;
void plog(const char*, ...) {}
void fatal(const char* format, ...) {
    va_list values;
    va_start(values, format);
    vprintf(format, values);
    va_end(values);
    exit(1);
}

int main(int count, char** words) {
    if (count != 4) return 2;
    g_base_dir = std::string(words[1]) + "/";
    model_texts::open();
    const u32 number = (u32)atoi(words[2]);
    if (!model_texts::are_in(number)) return 3;
    const std::vector<u8> whole = model_texts::whole_file(number);
    std::ofstream(words[3], std::ios::binary).write((const char*)whole.data(), (std::streamsize)whole.size());
    printf("%016llx\n", (unsigned long long)model_texts::hash());
    return 0;
}
