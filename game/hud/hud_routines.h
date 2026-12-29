// hud_routines.h - where the game draws its HUD and its words, for ours.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API void view_big_word(CPU* c);          // big_word.cpp

// hud_views.cpp: a view begins, with its camera and its player's view record (0 none)
REC_API void hud_src_view(u32 picture, u32 camera, u32 view);
// the game comes to its radar, its map of three or four views, its scores, its signs of Domination's zones and its match timer, and the
// port reads from the records what is to be seen there, in their place
REC_API void hud_radar(u32 a_view, s32 heading);   // the angle its camera looks at
REC_API void hud_map(CPU* c);
REC_API void hud_scores(u32 own_team);
REC_API void hud_zones();
REC_API void hud_zones_of_view(u32 a_view);
REC_API void hud_timer(CPU* c);
// hud_source.cpp: the game draws a mark over a unit (without HD graphics it is the one that is seen): its packets go from here to there
REC_API void hud_src_mark_begins();
REC_API void hud_src_mark_ends();
// hd_words.cpp: the game's words that the port writes
REC_API void hd_word_view_end(CPU* c);
REC_API void hd_word_line(CPU* c);
REC_API void hd_word_text(CPU* c, u32 pad);
REC_API void hd_word_text_end(u32 pos);
REC_API void hd_word_number(CPU* c);
REC_API void hd_word_number_end();
