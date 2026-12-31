// install.h - where the release as one file keeps the launcher and all that is the player's: a folder of its own in the system's folder
// for programs' data. The versions from 0.20 on, its betas too, have another one than those before: both can be on a computer, and
// neither updates or changes the other (launcher/services/earlier_install.h takes over what the player had). C, for boot_mac.c too;
// tools/appimage/AppRun has the same names.
#pragma once

#define INSTALL_FOLDER "Team Buddies Online 0.20"
#define EARLIER_INSTALL_FOLDER "Team Buddies Online"

// one launcher at a time is open for each of the two: its window's class on Windows, and its lock
#define INSTALL_LAUNCHER "TeamBuddiesLauncher-0.20"

#define INSTALL_WIDE_(text) L##text
#define INSTALL_WIDE(text) INSTALL_WIDE_(text)
