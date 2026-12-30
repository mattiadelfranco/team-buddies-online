// versions_check.cpp - for test_versions.py:
//   versions_check newer <a> <b>                       yes or no (update_newer)
//   versions_check offered <this build's version>      the release taken from GitHub's list on stdin (upd::newest_release)
//   versions_check needs [<version> <yes|no>]...       the oldest game a level plays on, when those versions bring something it uses or not
//   versions_check words <version>                     as players read it, and without the beta (map_needs.h)
//   versions_check changelog <file>                    the version that the start programs read in it (launcher/boot/version.h)
//   versions_check take_over <the launcher's folder>   none, copied or failed (earlier_install.h)
//   versions_check names                               the folder of the versions from 0.20 on, and the launcher's lock
#include "launcher/boot/install.h"
#include "launcher/boot/version.h"
#include "launcher/services/earlier_install.h"
#include "launcher/services/map_needs.h"
#include "launcher/services/update.h"
#include "launcher/services/update_impl.h"
#include <cstdio>
#include <iostream>
#include <iterator>

static std::wstring wide(const char* s) { return std::wstring(s, s + strlen(s)); }

int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "newer" && argc == 4) puts(update_newer(wide(argv[2]), wide(argv[3])) ? "yes" : "no");
    else if (what == "offered" && argc == 3) {
        std::vector<upd::Release> releases;
        const std::string list((std::istreambuf_iterator<char>(std::cin)), {});
        if (!upd::read_releases(list, releases)) return 1;
        puts(upd::ascii(upd::newest_release(releases, L"", upd::is_beta(wide(argv[2])))).c_str());
    } else if (what == "needs") {
        std::vector<map_needs::News> news;
        for (int i = 2; i + 1 < argc; i += 2)
            news.push_back({argv[i], argv[i + 1][0] == 'y' ? +[](const tbmap::Map&) { return true; } : +[](const tbmap::Map&) { return false; }});
        puts(map_needs::oldest_game({}, news).c_str());
    } else if (what == "words" && argc == 3) {
        printf("%ls|%ls\n", map_needs::in_words(argv[2]).c_str(), map_needs::release_in_words(argv[2]).c_str());
    } else if (what == "changelog" && argc == 3) {
        FILE* f = fopen(argv[2], "r");
        Version v;
        if (!f || !version_of_changelog(f, &v)) return 1;
        fclose(f);
        printf("%d.%d.%d %d\n", v.number[0], v.number[1], v.number[2], v.beta == DEFINITIVE ? 0 : v.beta);
    } else if (what == "take_over" && argc == 3) {
        const EarlierInstall was = earlier_install_take_over(argv[2]);
        puts(was == EARLIER_COPIED ? "copied" : was == EARLIER_FAILED ? "failed" : "none");
    } else if (what == "names") printf("%s\n%s\n", INSTALL_FOLDER, INSTALL_LAUNCHER);
    else return 2;
    return 0;
}
