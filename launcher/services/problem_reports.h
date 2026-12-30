// problem_reports.h - the reports of what goes wrong in the game: made when it ends, kept in reports/ until the project's server
// has them. Nothing is made or sent unless the player said yes (Settings::problem_reports). What is in one: problem_text.h
#pragma once
#include <string>

namespace problem_reports {

// folder: the launcher's, with the game and its log. changed: called from a thread of ours when a report has gone
void init(const std::wstring& folder, const std::string& version, void (*changed)());

// The launcher opens: looks at a game that ended while no launcher was there, and sends what waits
void look_back();
// A game ended with this code. stopped: from the launcher, because it did not answer
void game_ended(bool story, int code, bool stopped);
// The player allowed them or no longer does, just now: what waits is forgotten with a no
void answered();

// The last report made, as it is sent (JSON); "" none
std::string last();
bool last_is_sent();

} // namespace problem_reports
