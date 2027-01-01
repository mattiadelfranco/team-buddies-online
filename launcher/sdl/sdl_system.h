// sdl_system.h - what the launcher's programs on SDL3 share, those of Linux and macOS (main_linux.cpp) and those of phones
// (launcher/phone/main_phone.cpp): files, text, timers, the file chooser, and what the player's hands do.
#pragma once
#include <SDL3/SDL.h>
#include <string>

namespace sdl_system {
extern SDL_Window* window;
extern bool running; // false: the program closes
extern bool dirty;   // there is a new picture to draw

extern std::string (*to_file)(const std::string& chosen); // where the file chooser does not answer with a path, a phone: makes it one; "" can't be read

void events_start();                              // once, after SDL_Init
bool event(const SDL_Event& e, float to_dips);    // the mouse, the keys, letters, messages of plat::post, a file chosen: true if it was one
long long timers_wait();                          // ms until the next of plat::set_timer, -1 none
void run_timers();
} // namespace sdl_system
