// settings_check.cpp - teambuddies.ini saved by one version of the port and by another (runtime/settings.cpp), for
// test_settings.py: settings_check <ini> loads it and saves it back, as a game does when it closes.
#include "../../runtime/settings.h"

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    settings_load(argv[1]);
    return settings_save(argv[1]) ? 0 : 1;
}
