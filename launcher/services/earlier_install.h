// earlier_install.h - what the player had in a version before 0.20 (launcher/boot/install.h: the folder of those is another), taken over
// once, the first time that the launcher opens: saves, custom levels, texture pictures, settings and the community account. They are
// copied: that version keeps its own, and nothing is ever written in its folder.
#pragma once
#include <filesystem>

enum EarlierInstall {
    EARLIER_NONE,   // there is none, or it was taken over before
    EARLIER_COPIED,
    EARLIER_FAILED, // something could not be copied: what is missing is tried again the next time
};
// here: the launcher's folder
EarlierInstall earlier_install_take_over(const std::filesystem::path& here);
// that version's own folder, only to be read; empty: here is not the folder of an installed launcher
std::filesystem::path earlier_install_folder(const std::filesystem::path& here);
