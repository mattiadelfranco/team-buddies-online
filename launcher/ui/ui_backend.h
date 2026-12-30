// ui_backend.h - what a drawing backend (ui_d2d.cpp on Windows, ui_soft.cpp on Linux) shares with the
// widgets in ui.cpp: the frame's timing and whether another frame is needed.
#pragma once
#include "ui.h"
#include <cstddef>

namespace ui::detail {
// begin_frame: dt in seconds since the last frame; snap = drawing a test snapshot (no window, animations jump)
void frame_start(double dt, bool snap);
// end_frame: input of this frame used up; true while something animates or asked to be drawn again
bool frame_finish();
// snapshot() has drawn the frames of the picture png: what they offer is checked (ui::unreachable)
void snapshot_drawn(const std::wstring& png);
// the backend's part of push_clip() and pop_clip(), which ui.cpp keeps count of
void clip_push(Rc r);
void clip_pop();
// a picture of launcher/art, its PNG as built in, or "song", the launcher's MP3 (music.h), or a sound of sounds.h; nullptr if there is none of that name
const unsigned char* art_file(const char* name, size_t& size);
// ui.h's icon c in Material Symbols, 0 if it is none, and how much larger than its font's size it is drawn
unsigned icon_glyph(unsigned c);
float icon_scale(unsigned c);
} // namespace ui::detail
