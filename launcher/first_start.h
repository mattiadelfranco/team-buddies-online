// first_start.h - the launcher's guided first start: a whole window that asks for the disc, says which one it is, makes
// the game from it (maker/make_game, in every package) and opens the launcher once it can be played. app.cpp shows it
// instead of its pages while first_start_on(); what it needs from there comes in FirstStartDisc and goes back as FirstStartAsk.
#pragma once
#include <string>
#include <vector>

struct FirstStartDisc {
    int state = 0;          // DiscInfo's: 0 none, 1 recognised, 2 another game, 3 a file is missing
    std::wstring title, detail; // as the bottom bar says them
    std::wstring languages; // "English, Spanish and Italian"
    bool pick_language = false; // the game's language is the launcher's to set (SCES-02986)
    std::wstring game;      // the game's name, without .exe ("TeamBuddiesEU")
    std::wstring cue;       // the disc's .cue
};
enum FirstStartAsk { FS_NOTHING, FS_CHOOSE_DISC, FS_ONLINE, FS_STORY, FS_HELP };

void first_start_init(const std::wstring& launcher_dir);
bool first_start_ready(const std::wstring& game);     // the game is whole and of this version (or the package has no maker/)
void first_start_disc(const FirstStartDisc& d, bool chosen); // the disc at hand, whenever it may have changed; chosen: picked just now
bool first_start_problem(const std::wstring& title, const std::wstring& what); // the file picked is no disc; false: not on the page that says it
void first_start_enter();                             // Enter: the page's main button
bool first_start_on();
FirstStartAsk first_start_draw(int& language);        // language: Settings::language, changed by the player
void first_start_tick();                              // TIMER_FIRST
void first_start_stop();                              // the launcher closes: the next start goes on from there
void first_start_shots(const std::wstring& dir, void (*frame)()); // test harness: every page
const int TIMER_FIRST = 40;
