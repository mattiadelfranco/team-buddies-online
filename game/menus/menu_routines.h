// menu_routines.h - where the game draws its menus and loads, for ours.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// hd_front.cpp: a frame of the menus begins and ends; a picture, a wide one, a bar, a line of text
REC_API void hd_front_begin();
REC_API void hd_front_end();
REC_API void hd_front_picture(CPU* c);
REC_API void hd_front_wide(CPU* c);
REC_API void hd_front_bar(CPU* c);
REC_API void hd_front_text(CPU* c);
// team_name.cpp: TEAM EDIT begins a frame
REC_API void team_name_frame(CPU* c);
// the same for a mission's words and the park (HD_BRIEFING, HD_PARK)
REC_API void hd_page_title(u32 index);
REC_API void hd_page_wrap(CPU* c);
REC_API void hd_page_briefing(CPU* c);
REC_API void hd_page_park(u32 names); // the font of the names
REC_API void hd_page_end();
REC_API void hd_page_text(CPU* c);
REC_API void hd_page_text_end(u32 pos);
REC_API void hd_page_picture(CPU* c, u32 records);
REC_API void hd_page_prompt(CPU* c);
REC_API void hd_page_turn(CPU* c, int part);
REC_API void hd_page_medal(CPU* c);
REC_API void hd_page_medal_end();
// loading_screen.cpp: a load begins, how long the game's bar is to be, the disc is done
REC_API void loading_screen_begins(int map, bool mission = false);
REC_API void loading_screen_bar(int target);
REC_API void loading_screen_disc_done();
