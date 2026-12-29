// hud_routines.h - where the game draws its HUD and its words, for ours.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API void view_big_word(CPU* c);          // big_word.cpp

// hud_source.cpp: the battle HUD's routines, hooked at entry (a0) and just before they return (recomp/region_*.inc),
// and the text a number of it was formatted into
enum { HUD_SRC_NONE, HUD_SRC_ICON, HUD_SRC_PODS, HUD_SRC_STATS, HUD_SRC_STATS_ICON, HUD_SRC_TIMER, HUD_SRC_MARK, HUD_SRC_RADAR, HUD_SRC_MAP, HUD_SRC_SCORES, HUD_SRC_ZONES, HUD_SRC_BARS, HUD_SRC_WORD, HUD_SRC_PAGE };
REC_API void hud_src_enter(int src, u32 a0);
REC_API void hud_src_leave(int src);
REC_API void hud_src_text(u32 str);
// hud_views.cpp: a view begins, with its camera and its player's view record (0 none)
REC_API void hud_src_view(u32 picture, u32 camera, u32 view);
// the same file: the game comes to its radar, its map of three or four views, its scores and its signs of Domination's
// zones, and the port reads from the records what is to be seen there. True: the game has nothing to draw
REC_API bool hud_radar(CPU* c);
REC_API bool hud_map(CPU* c);
REC_API bool hud_scores(CPU* c);
REC_API bool hud_zones(CPU* c);
REC_API bool hud_zones_of_view(CPU* c);
REC_API void hd_word_view_end(CPU* c);
REC_API void hd_word_world(bool on);
REC_API void hd_word_world_end(CPU* c);
REC_API void hd_word_line(CPU* c);
REC_API void hd_word_text(CPU* c, u32 pad);
REC_API void hd_word_text_end(u32 pos);
REC_API void hd_word_number(CPU* c);
REC_API void hd_word_number_end();

REC_API void hud_src_bar(CPU* c); // a mission's health bar

// hd_over.cpp: a mark on the picture begins and ends: the binoculars' corners; the health of the one a medic or a mechanic aims at
REC_API void hd_over_sight(CPU* c);
REC_API void hd_over_sight_end(CPU* c);
REC_API void hd_over_bar(CPU* c, u32 colours);
REC_API void hd_over_bar_end(CPU* c);
