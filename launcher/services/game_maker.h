// game_maker.h - a run of maker/make_game, the program in every package that makes a game from the player's disc: how far
// it is, how long it still takes and, when it fails, what to tell the player. There are two games, each with its run: the
// battles' (first_start.cpp) and Story Mode's (story_game.cpp).
#pragma once
#include <string>
#include <vector>

struct GameMaker {
    // which: what make_game calls the game, "TeamBuddiesEU" or "story"; work: its folder for what it has done so far
    GameMaker(const char* which, const wchar_t* work, const wchar_t* log) : which(which), work(work), log(log) {}

    void start(const std::wstring& launcher_dir, const std::wstring& disc_cue); // goes on where a stopped run was
    void stop();
    bool running() const { return job != 0; }
    bool poll();                    // reads how far it is; true once, when it has ended: with done, or with an error
    bool begun() const;             // a run was stopped halfway: its folder is there
    std::wstring time_left() const; // "" while it is too early to say
    bool copy_report();             // what went wrong, to the clipboard, without the player's folders

    int pct = 0;
    bool done = false;
    std::wstring error;             // make_game's DISC, SPACE, WRITE, TOOLS or BUILD
    std::wstring error_text;        // and its own words, for the report

    const std::string which;
    const std::wstring work, log;
    std::wstring dir, cue;

private:
    void fail(const std::wstring& kind, const std::wstring& text);
    long long job = 0;
    unsigned long long since = 0;   // when the compiler was seen at work in this run, and how far it was then
    int since_pct = 0;
};

// The words for an error of make_game's: what happened, and what to do about it. other_disc: only another disc helps.
struct MakerWords { const wchar_t *title, *what; bool other_disc; };
MakerWords maker_words(const std::wstring& error);

bool maker_there(const std::wstring& launcher_dir); // false: a build of one's own, without maker/
std::string maker_text(const std::wstring& path, size_t most = 256); // the start of a file, "" if it isn't there
