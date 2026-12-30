// find_words_check.cpp - for test_find_words.py: is what is typed (1st argument) in the name (2nd)? Says yes or no
#include "launcher/ui/find_words.h"
#include <clocale>
#include <cstdio>
#include <cstdlib>

static std::wstring wide(const char* text) {
    std::wstring to(1000, L'\0');
    to.resize(mbstowcs(&to[0], text, to.size()));
    return to;
}

int main(int argc, char** argv) {
    if (argc != 3 || !setlocale(LC_CTYPE, "C.UTF-8")) return 2;
    puts(find_words::all_in(wide(argv[1]), wide(argv[2])) ? "yes" : "no");
    return 0;
}
