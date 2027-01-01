// headless.cpp - the game without its window, for what the launcher asks it meanwhile: the maps' pictures (--map-pictures) and
// what an online room must have in common (--online-ids). A program of its own, in the package as a library because only what is
// there may be run; the folder it is started in is the game's (main.cpp, exe_dir).
#include <SDL3/SDL_main.h>
#undef main

int main(int argc, char** argv) { return SDL_main(argc, argv); }
