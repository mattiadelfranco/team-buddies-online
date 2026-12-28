// story_game.cpp - see story_game.h.
#include "story_game.h"
#include "launcher/ui/plat.h"

#ifdef _WIN32
static const wchar_t* const kProgram = L"TeamBuddiesEU.exe";
#else
static const wchar_t* const kProgram = L"TeamBuddiesEU";
#endif

static GameMaker s_maker("story", L"making-story", L"making-story.log");
static std::wstring s_dir;
static StoryState s_state = STORY_WAITS;

std::wstring story_game_program() { return s_dir + L"story" + plat::kSep + kProgram; }
StoryState story_game_state() { return s_state; }
GameMaker& story_game_maker() { return s_maker; }

// The release's archive has a name, maker/story.id; make_game leaves it in story/pack.id once the game made from it is whole.
static StoryState look() {
    const std::string pack = maker_text(s_dir + L"maker" + plat::kSep + L"story.id");
    if (pack.empty()) return plat::file_info(story_game_program()).exists ? STORY_READY : STORY_MISSING;
    return maker_text(s_dir + L"story" + plat::kSep + L"pack.id") == pack ? STORY_READY : STORY_WAITS;
}

void story_game_init(const std::wstring& dir) {
    s_dir = dir;
    s_state = look();
}

void story_game_follow(const std::wstring& cue, bool may_work) {
    if (s_state == STORY_MAKING && (!may_work || cue != s_maker.cue)) story_game_stop();
    if (s_state == STORY_FAILED && cue != s_maker.cue) s_state = STORY_WAITS; // another disc may do
    if (s_state != STORY_WAITS || !may_work) return;
    s_maker.start(s_dir, cue);
    s_state = s_maker.running() ? STORY_MAKING : STORY_FAILED;
    if (s_maker.running()) plat::set_timer(TIMER_STORY, 500);
}

void story_game_tick() {
    if (s_maker.poll()) s_state = s_maker.done && look() == STORY_READY ? STORY_READY : STORY_FAILED;
    if (!s_maker.running()) plat::kill_timer(TIMER_STORY);
    plat::redraw();
}

void story_game_retry() {
    if (s_state == STORY_FAILED) s_state = STORY_WAITS;
}

void story_game_stop() {
    if (!s_maker.running()) return;
    plat::kill_timer(TIMER_STORY);
    s_maker.stop();
    s_state = STORY_WAITS;
}

void story_game_pretend(StoryState s, int pct, const wchar_t* error) {
    s_state = s;
    s_maker.pct = pct;
    s_maker.error = error;
}
