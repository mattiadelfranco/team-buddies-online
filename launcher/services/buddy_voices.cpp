// buddy_voices.cpp - see buddy_voices.h.
#include "buddy_voices.h"
#include "game_maker.h"
#include "launcher/ui/plat.h"
#include "converter/game_data.h"

static GameMaker s_maker("TeamBuddiesEU", L"making", L"making.log");
static std::wstring s_dir;
static bool s_there;          // this version's are in the folder
static std::wstring s_failed; // the disc that didn't give them: not asked again until the next start, or another disc

// The list of the files made from the disc begins with the version that made them
static bool look() {
    const std::string first = game_data::first_line_of_list();
    const std::wstring list = s_dir + plat::from_utf8(game_data::FOLDER) + plat::kSep + plat::from_utf8(game_data::LIST);
    return maker_text(list, first.size()) == first;
}

void buddy_voices_init(const std::wstring& dir) {
    s_dir = dir;
    s_there = look();
}

bool buddy_voices_over() {
    return s_there || !maker_there(s_dir) || (!s_failed.empty() && s_failed == s_maker.cue);
}

void buddy_voices_follow(const std::wstring& cue, bool may_work) {
    if (s_maker.running()) {
        if (!may_work || cue != s_maker.cue) buddy_voices_stop();
        return;
    }
    if (!may_work || s_there || cue == s_failed || !maker_there(s_dir)) return;
    s_maker.start(s_dir, cue);
    if (s_maker.running()) plat::set_timer(TIMER_VOICES, 500);
    else s_failed = cue;
}

void buddy_voices_tick() {
    if (s_maker.poll()) {
        s_there = s_maker.done && look();
        if (!s_there) s_failed = s_maker.cue;
    }
    if (!s_maker.running()) plat::kill_timer(TIMER_VOICES);
    plat::redraw();
}

void buddy_voices_stop() {
    if (!s_maker.running()) return;
    plat::kill_timer(TIMER_VOICES);
    s_maker.stop();
}
