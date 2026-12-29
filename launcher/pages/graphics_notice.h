// graphics_notice.h - the pop-up that says why battles can't be drawn: no graphics for them on this PC (graphics_check.h), or
// the graphics card stopped while a battle ran.
#pragma once
#include <string>

enum GraphicsNoticeWay { NOTICE_NONE, NOTICE_STORY, NOTICE_SETTINGS, NOTICE_FINE }; // where the player asked to go from it; fine: tried again, and it works

void graphics_notice_battles();          // a page of battles shows: what is wrong is said once, before anything is chosen
bool graphics_notice_stops_battle();     // a battle is about to start: true, and the pop-up opens, if it can't be drawn
bool graphics_notice_game_ended(int code); // true: the game ended because of its graphics (game_exit.h), and the pop-up says so
bool graphics_notice_shows();
void graphics_notice_close();
GraphicsNoticeWay graphics_notice_draw();
std::wstring graphics_notice_line();     // for the head of a page of battles; empty: nothing is wrong
