// editor_release_check.cpp - which of GitHub's releases of the level editor the launcher takes (upd::read_releases, newest_release), for
// test_editor_release.py: editor_release_check <oldest version> with the list on stdin; prints the tag, or "not a list".
#include "launcher/services/update_impl.h"
#include <cstdio>
#include <iostream>
#include <iterator>

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string oldest = argv[1], list((std::istreambuf_iterator<char>(std::cin)), {});
    std::vector<upd::Release> releases;
    if (!upd::read_releases(list, releases)) { puts("not a list"); return 0; }
    puts(upd::ascii(upd::newest_release(releases, std::wstring(oldest.begin(), oldest.end()))).c_str());
}
