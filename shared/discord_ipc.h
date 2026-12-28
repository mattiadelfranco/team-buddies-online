// discord_ipc.h - Discord Rich Presence, for the game (discord.cpp) and the launcher (launcher/pages/app.cpp): the Discord app
// on this PC shows "Playing Team Buddies Online", what the player is doing, for how long, and the project's links.
// Only one of the two shows it at a time, the one whose window is up. Standard library only.
// Test harness: TB_DISCORD_PIPE names a fake Discord.
#pragma once
#include <string>

void discord_ipc_start(long long since); // once; since: when the player began, seconds since 1970. Shows nothing yet
void discord_ipc_show(const std::string& details, const std::string& state); // UTF-8; state "": none. Cheap to repeat
void discord_ipc_hide();                 // the status goes, until the next show
std::string discord_ipc_log();           // the lines to log since the last call
