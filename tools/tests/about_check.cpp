// about_check.cpp - for test_about.py: what a game says that it runs (tbm::About), and why it can't join a room
//   about_check words <my version> <my PROTO> <the host's version> <the host's PROTO>    about_mismatch, for two builds that differ
//   about_check wire <version> <PROTO>                                                   the version's bytes and the number after them, as sent
#include "server/tbmatch_proto.h"
#include <cstdio>
#include <cstdlib>

static tbm::About about(char** a) { return tbm::about_make(a[0], (uint16_t)atoi(a[1]), "SCES-02986"); }

int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "words" && argc == 6) puts(tbm::about_mismatch(about(argv + 2), about(argv + 4), tbm::SAME_DISC).c_str());
    else if (what == "wire" && argc == 4) {
        const tbm::About a = about(argv + 2);
        unsigned char b[sizeof a];
        memcpy(b, &a, sizeof a);
        printf("%d.%d.%d %d\n", b[0], b[1], b[2], b[3] | b[4] << 8);
    } else return 2;
    return 0;
}
