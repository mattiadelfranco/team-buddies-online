// graphics_check.cpp - see graphics_check.h
#include "graphics_check.h"
#include "launcher/ui/plat.h"
#include "shared/game_exit.h"
#include <atomic>
#include <thread>

static std::atomic<GraphicsAnswer> s_answer{GRAPHICS_UNKNOWN};
static std::wstring s_asked;   // the game's file and its time when it was asked; empty: to be asked
static void (*s_changed)();

void graphics_check_init(void (*changed)()) { s_changed = changed; }
GraphicsAnswer graphics_check() { return s_answer; }
void graphics_check_set(GraphicsAnswer answer) { s_answer = answer; }

void graphics_check_again() {
    if (s_answer == GRAPHICS_ASKING) return;
    s_answer = GRAPHICS_ASKING;   // at once, for the button: the next frame asks
    s_asked.clear();
}

void graphics_check_follow(const std::wstring& game, const std::wstring& folder, bool may_work) {
    if (!may_work) return;
    const plat::FileInfo file = plat::file_info(game);
    const std::wstring now = game + L"|" + std::to_wstring(file.mtime);
    if (!file.exists || s_asked == now) return;
    s_asked = now;
    s_answer = GRAPHICS_ASKING;
    std::thread([game, folder] {
        const int code = plat::run_wait(game, folder, {"--check-graphics"});
        s_answer = code == 0 ? GRAPHICS_FINE : code == EXIT_NO_GRAPHICS ? GRAPHICS_MISSING : GRAPHICS_UNKNOWN;
        s_changed();
    }).detach();
}
