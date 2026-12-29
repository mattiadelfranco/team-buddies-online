// psx.h - internal interfaces between the native runtime modules.
#pragma once
#include "game/recompiled/rec.h"
#include <cstdio>
#include <string>
#include <vector>

#ifndef PATH_SEP
#ifdef _WIN32
#define PATH_SEP "\\"
#else
#define PATH_SEP "/"
#endif
#endif
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif

// ------------------------------------------------------------------ logging
void plog(const char* fmt, ...);
void log_once(const char* key, const char* fmt, ...);
[[noreturn]] void fatal(const char* fmt, ...);
// What the rules rely on. The game the tests run on stops where it does not hold; the players' (TB_ENGINE) goes on.
#ifdef TB_ENGINE
inline void rely_on(bool, const char*) {}
#else
inline void rely_on(bool holds, const char* what) { if (!holds) fatal("This does not hold: %s", what); }
#endif

// timing_log.cpp: where a second goes, written to timing.txt (timing_log in the ini); all of these do nothing while it is off
enum { TIME_PACE, TIME_PRESENT, TIME_LIST, TIME_BETWEEN, TIME_MENU, TIME_KINDS };
bool timing_on();
void timing_add(int kind, long long ticks);         // so long (plat_ticks) spent on that
void timing_batch(size_t draws, size_t vertices);   // a batch sent to the graphics card
void timing_gpu(const char* name);                  // the graphics card's name, once
void timing_picture();                              // a picture has been shown
struct TimingScope { // from here to the end of the block
    int kind;
    long long from;
    explicit TimingScope(int k);
    ~TimingScope();
};

// ------------------------------------------------------------------ settings (teambuddies.ini)
#include "shared/settings.h"
#include "shared/tbmap.h"

// ------------------------------------------------------------------ scheduler (CPU-cycle based)
enum EventId { EV_VBLANK, EV_TIMER0, EV_TIMER1, EV_TIMER2, EV_CDROM_CMD, EV_CDROM_READ, EV_CDROM_SEEK, EV_SPU, EV_DMA, EV_CARD, EV_MDEC, EV_SIO, EV_COUNT };
typedef void (*EventFn)(int id);
void sched_init();
void sched_start();
void sched_set(int id, u64 cpu_cycles_from_now, EventFn fn);
void sched_repeat(int id, u64 period_cycles, EventFn fn); // relative to the previous deadline
void sched_cancel(int id);
bool sched_active(int id);
u64 sched_remaining(int id);
u64 cpu_now();             // current time in CPU cycles
void sched_battle_step();  // a step of a battle: with the extended limits the CPU is faster
void sched_run();

const u64 CPU_HZ = 33868800;
// Video timing, set by the game's display mode (GP1(08h) bit 3, gpu.cpp). A console starts with NTSC's, and the game, which is
// the European one, asks for PAL's.
struct VideoTiming {
    u32 cycles_per_line, lines_per_frame;
    constexpr u64 cycles_per_frame() const { return (u64)cycles_per_line * lines_per_frame; }
    constexpr u32 frame_us() const { return (u32)((cycles_per_frame() * 1000000 + CPU_HZ / 2) / CPU_HZ); }
};
constexpr VideoTiming NTSC_TIMING = {2152, 263};     // 59.84 Hz
constexpr VideoTiming PAL_TIMING = {2168, 314};      // 49.75 Hz
constexpr u32 GAME_FRAME_US = PAL_TIMING.frame_us(); // how long a frame of the game lasts, offline and online
extern u32 g_cycles_per_line, g_lines_per_frame;
inline u64 cycles_per_frame() { return (u64)g_cycles_per_line * g_lines_per_frame; }

// ------------------------------------------------------------------ interrupts
enum { IRQ_VBLANK, IRQ_GPU, IRQ_CDROM, IRQ_DMA, IRQ_TIMER0, IRQ_TIMER1, IRQ_TIMER2, IRQ_SIO0, IRQ_SIO1, IRQ_SPU, IRQ_PIO };
extern u32 g_istat, g_imask;
void irq_raise(int n);
void irq_update();       // re-evaluates whether an interrupt must be taken
bool irq_take_now(const CPU* c);

// ------------------------------------------------------------------ soft reset
// Restarts the game inside the running process, as if the console were switched off and on again (an online
// session starting or ending: every machine must start from the same state). Requested from the frame loop;
// it takes effect after this vblank, when the next event check throws SoftReset out of the game to main().
struct SoftReset {};
void machine_request_reset();
bool machine_reset_requested();
// the parts the reset puts back to power-on (each X_init above also calls them on a fresh boot)
void mem_reset();
void cpu_reset();
void gpu_power_on();
void sio_reset();
void interp_reset();
void online_view_reset();
void platform_common_reset();

// ------------------------------------------------------------------ memory / io
void mem_init();
u32 hw_read(u32 phys, int size);
void hw_write(u32 phys, u32 v, int size);

// ------------------------------------------------------------------ dma
void dma_init();
u32 dma_read(u32 off);
void dma_write(u32 off, u32 v);
void dma_mdec_ready();
bool dma_draws();                      // a list of drawing commands is on its way to the graphics chip

// ------------------------------------------------------------------ timers
void timers_init();
u32 timers_read(u32 off);
void timers_write(u32 off, u32 v);
void timers_vblank(bool start);
void timers_hblank_reset();

// ------------------------------------------------------------------ cpu / dispatch
void cpu_init();
void cpu_run(u32 pc);
RecFn rec_lookup(u32 addr);
std::string rec_loaded_overlays(); // the overlays loaded where they share memory (MNU, ROT, MPLR, GAME), space-separated
void interp_call(CPU* c, u32 pc);
void wait_for_event(CPU* c);           // the game has nothing to do until the console's next event, a vblank or another
extern int g_exception_depth;

// ------------------------------------------------------------------ bios (HLE kernel)
void bios_init();
void bios_boot(const std::vector<u8>& exe);
void bios_irq_exception(CPU* c);
void bios_vblank();
struct ExceptionReturn {};

// ------------------------------------------------------------------ gte
void gte_init();

// ------------------------------------------------------------------ gpu
void gpu_init();
void gpu_reset();
u32 gpu_read(u32 off);
void gpu_write(u32 off, u32 v);
void gpu_gp0(u32 v);
void gpu_gp1(u32 v);
u32 gpu_read_data();
void gpu_dma_write(const u32* words, int n);
void gpu_vblank();
u16* gpu_vram();
bool gpu_go_hardware(); // from the software renderer to the hardware one as the game runs; false: there is none
// when VRAM's own copy (gpu_vram) was last written: the renderer tells of every rectangle it changes; a stamp taken before a
// rectangle was read is still at least gpu_vram_changed() of it for as long as its words are the same
void gpu_vram_touch(int x, int y, int w, int h);
u32 gpu_vram_now();
u32 gpu_vram_changed(int x, int y, int w, int h);
const u16* gpu_vram_shared(); // VRAM from uploads, fills and copies only: the same on every machine of a session
void gpu_vram_write(int x, int y, int w, int h, const u16* data); // outside the GP0 stream, as an upload
struct DisplayInfo {
    int x, y, w, h;      // in VRAM pixels (w is in 24-bit pixels when depth24)
    bool depth24;
    bool enabled;
    bool interlaced;
};
DisplayInfo gpu_display();
extern bool g_gpu_widescreen_hack;
extern int g_gpu_widescreen_q16;
extern bool g_wide2d;                  // widescreen 2D (gpu.cpp): gte.cpp counts the screen positions it projects
extern u32 g_gte_mark_n[2];            // how many: this frame's [g_gte_mark_cur], the last one's
extern int g_gte_mark_cur;
// PGXP (rec.h, gte.cpp, gpu.cpp): the sub-pixel part of the screen positions RTPS / RTPT produced, kept by the RAM
// address their words are carried to, with the camera depth. Nothing emulated reads it.
extern bool g_pgxp;     // the setting: the fine places are drawn
extern u32 g_gte_frame; // frames shown (gpu.cpp): a note from this frame or the last one is current
double pgxp_word(u32 addr); // the whole number kept at addr with what it lost on the way there, when that is known
double gte_fine_tr(int k); // the GTE's translation (k: 0 x, 1 y, 2 z) with what its whole number lost, when that is known
const PgxpFine* pgxp_at(u32 addr, u32 value); // the fine place of the screen position stored at addr, if value is still it
extern u32 g_gpu_word_at; // the RAM address of the next word the list sends to the GPU, 0 none
int render_scale(); // the hardware renderer's multiple: resolution_scale, or what "screen" picks for the window

// ------------------------------------------------------------------ renderer backend
struct Vertex {
    s32 x, y;
    u8 r, g, b;
    u8 u, v;
    float px = 0, py = 0, pw = 1; // PGXP (gpu.cpp): sub-pixel offset of x and y, perspective w (1 = none)
    bool gte = false;             // its position is one RTPS / RTPT produced: the 3D world's, not 2D drawing
};
// How a thing of the HD look minds the distance (the depth buffer, gpu_sdlgpu.cpp): not at all, drawn over what is there; seen
// only where nothing nearer is; and hiding what is farther away as well
enum HdDeep : u8 { DEEP_OFF, DEEP_SEEN, DEEP_SOLID };
// GpuDrawState::hd_thing of the ground, of what lies on it (pads, shades, marks) and may be behind a hill, of buddies: + its number
const int DEEP_GROUND = 1, DEEP_ON_GROUND = 3, DEEP_BUDDY = 0x20000;

struct GpuDrawState {
    u16 texpage;           // GP0(E1) style bits 0-11
    u16 clut;              // x/16 | y<<6
    u8 tex_mask_x, tex_mask_y, tex_off_x, tex_off_y;
    s16 clip_x1, clip_y1, clip_x2, clip_y2;
    bool set_mask, check_mask;
    bool dither;
    s8 icon = -1;          // >= 0: draw from the button-glyph atlas slot instead of VRAM (icons.cpp)
    u8 icon_u = 0, icon_v = 0, icon_w = 0, icon_h = 0; // texel rectangle the glyph replaces
    s16 glyph = -1;        // >= 0: a letter of the game's fonts, drawn from its HD reconstruction (hd_text.cpp)
    float w2k = 1.f, w2c = 0.f; // widescreen 2D (gpu.cpp): a HUD primitive's x drawn at w2c + (x - w2c) * w2k
    float w2ky = 1.f, w2cy = 0.f; // and its y at w2cy + (y - w2cy) * w2ky (hud_scale: smaller, towards its corner)
    s16 hd_under = -1;     // ... the square of the ground under a pad's picture, the vertices' r = their corners of it
    s16 hd_tile = -1;      // the HD trial (hd_world.h): a square of the ground, its vertices' u = their corners of it
    s16 hd_obj = 0;        // the model it is part of, 0 none
    u32 hd_line = 0x0E0D0D; // the colour of the line around it, 0 none (in-between frames)
    HdDeep hd_deep = DEEP_OFF;
    int hd_thing = 0;      // what is part of one thing, drawn one after the other, lies as it was drawn, whatever the distances: its number
    float hd_net = 0;      // how far the moving light on the ground's liquids is (hd_net.cpp)
    bool w2m = false;      // w2c is the middle of a marker over a unit and moves with it (in-between frames)
};
enum PrimFlags { PF_TEXTURED = 1, PF_SEMI = 2, PF_RAW = 4, PF_GOURAUD = 8 };
struct VertexF {             // sub-pixel position, for in-between frames
    float x, y;
    u8 r, g, b;
    u8 u, v;
    float w = 1.f;           // perspective (PGXP), 1 = none
};
struct HdVertex { float x, y, w; u8 r, g, b; };  // the HD trial's own shapes: triangles of plain colours
struct HdBackVertex { float x, y, w, u, v; u8 rgb[3]; s8 cell; }; // the HD trial's backdrop: triangles, cell of its picture (-1 plain colours)
struct HdBuddy; // hd_buddy.h
struct HdShown; // hd_kept.h
struct Renderer {
    virtual ~Renderer() {}
    virtual void triangle(const Vertex* v, int flags, const GpuDrawState& st) = 0;
    virtual void rect(s32 x, s32 y, s32 w, s32 h, u8 r, u8 g, u8 b, u8 u, u8 v, int flags, const GpuDrawState& st, bool flipx, bool flipy) = 0;
    virtual void line(const Vertex& a, const Vertex& b, int flags, const GpuDrawState& st) = 0;
    virtual void fill(int x, int y, int w, int h, u32 color) = 0;
    virtual void vram_write(int x, int y, int w, int h, const u16* data, const GpuDrawState& st) = 0;
    virtual void vram_copy(int sx, int sy, int dx, int dy, int w, int h, const GpuDrawState& st) = 0;
    virtual void vram_read(int x, int y, int w, int h) = 0;   // make CPU copy (gpu_vram) current
    virtual void present(const DisplayInfo& d) = 0;
    virtual void flush() {}
    virtual void next_frame() {} // once per shown vblank, before present() or an in-between frame
    virtual bool hd() const { return false; }     // draws GpuDrawState::hd_tile and hd_ink (the HD trial)
    virtual bool hd_view() { return false; }      // a view of the HD look begins: nothing of it is near yet. false: no depth buffer, everything is DEEP_OFF
    virtual void hd_wait() {}                     // until no ground piece is still being read for what was drawn so far
    // ink behind a model: a face of it (n 3 or 4) grown by ix, iy, black
    virtual void hd_model(const HdVertex* v, int n, float dx, float dy, const GpuDrawState& st, bool semi = false, float over = 0) {} // over: so much of them covers what is there
    virtual bool hd_buddy(const HdBuddy& b, float dx, float dy, const GpuDrawState& st) { return false; } // a part of one (hd_buddy.h); false: nothing of it is seen
    virtual bool hd_back_picture(const u32* rgba, int w, int h) { return false; } // the backdrop's picture; false: cannot draw it
    virtual void hd_back(const HdBackVertex* v, int n, float dx, float dy, const GpuDrawState& st) {}
    virtual void hd_ahead(size_t points, size_t corners) {} // a map with so much ground begins
    virtual bool hd_textured() { return false; }  // draws a solid with a picture of its own (hd_textured.h): it has a depth buffer
    virtual u64 hd_memory() { return 0; } // so much of the graphics card's memory the HD look's ground and models may take together
    virtual bool hd_painted() { return false; }   // draws a picture over the thing it is painted on (HdSolid::painted), with a depth buffer and without
    virtual void hd_shown(const HdShown& s, float dx, float dy, const GpuDrawState& st) {}
    virtual void hd_back_shown(const HdShown& s, float dx, float dy, const GpuDrawState& st) {}
    virtual void hd_veil(bool begin, const GpuDrawState& st) {} // what is drawn between the two calls is seen through, as one: half of it, half of what was there
    virtual void hd_ink(const VertexF* v, int n, float ix, float iy, const GpuDrawState& st, u32 bgr = 0x0E0D0D) {}
    virtual bool wide2d() const { return false; } // draws GpuDrawState::w2k (widescreen 2D)
    // frame interpolation (interp.cpp): redraw a recorded frame into a separate target and show that.
    // VRAM coordinates as usual; nothing here touches emulated VRAM.
    virtual bool interp_supported() const { return false; }
    virtual bool interp_ready(const DisplayInfo& d) { return false; } // target available for this display
    virtual bool interp_begin(const DisplayInfo& d) { return false; } // starts from the displayed buffer's pixels
    virtual void hd_square(const VertexF* v, const GpuDrawState& st) {} // a triangle of the HD ground's square st.hd_tile, v[].u: the square's corners (hd_squares.cpp)
    virtual bool has_texture_picture(u16 page, u16 palette, const int (&box)[4]) { return false; } // textures/ has one to show in place of those texels (texpack.h)
    virtual void interp_tri(const VertexF* v, int flags, const GpuDrawState& st) {}
    virtual void interp_rect(float x, float y, s32 w, s32 h, u8 r, u8 g, u8 b, u8 u, u8 v, int flags, const GpuDrawState& st, bool flipx, bool flipy) {}
    virtual void interp_line(const VertexF& a, const VertexF& b, int flags, const GpuDrawState& st) {}
    virtual void interp_fill(int x, int y, int w, int h, u32 color) {}
    virtual void interp_present(const DisplayInfo& d, bool pace) {} // pace: then wait for the vblank as present() does
};

// ------------------------------------------------------------------ frame interpolation (interp.cpp)
extern bool g_interp_on;     // recording primitives (frame_rate above the game's own)
extern u32 g_gpu_packet;     // RAM address of the DMA packet being drawn (0 = written directly)
void interp_rec_poly(const Vertex* v, int n, int flags, const GpuDrawState& st);
void interp_rec_rect(s32 x, s32 y, s32 w, s32 h, u32 color, u8 u, u8 v, int flags, const GpuDrawState& st, bool flipx, bool flipy);
void interp_rec_line(const Vertex& a, const Vertex& b, int flags, const GpuDrawState& st);
void interp_rec_fill(int x, int y, int w, int h, u32 color);
// the HD trial's own, drawn anew in every picture
void interp_rec_buddy(const HdBuddy& b, int offx, int offy, const GpuDrawState& st);
void interp_rec_veil(bool begin, const GpuDrawState& st);
void interp_rec_model(const std::vector<HdVertex>& v, float ox, float oy, const GpuDrawState& st); // hd_model's, moved by ox, oy
void interp_flip(const DisplayInfo& d);    // the game showed a new frame (display start changed)
bool interp_present(const DisplayInfo& d);  // at vblank: true if an in-between frame was shown
Renderer* renderer_create_software(u16* vram);
Renderer* renderer_create_sdlgpu(u16* vram);  // SDL3 GPU (gpu_sdlgpu.cpp)
Renderer* renderer_create_hardware(u16* vram); // the platform's GPU renderer when renderer = hardware, else nullptr

// ------------------------------------------------------------------ cdrom
bool cd_open(const std::string& cue);
void cd_init();
u8 cd_read(u32 off);
void cd_write(u32 off, u8 v);
u32 cd_dma_read();
void cd_dma_read_block(u8* dst, u32 bytes);
bool cd_read_raw_sector(u32 lba, u8* out2352);
bool cd_find_file(const char* name, u32& lba, u32& size);
std::vector<u8> cd_read_file(const char* name);
// CD-DA / XA output at 44.1 kHz, stereo: as the console has it, and as it is heard (menu_music.h's songs in it), which can pass 16 bits
void cd_get_audio(s16* out, s32* heard, int frames);
void cd_file_asked(u32 number);   // the game is about to get this file of the disc's (disc_files.h)
void cd_story_map();   // the story's level selection is being drawn

// ------------------------------------------------------------------ spu
void spu_init();
u16 spu_read(u32 off);
void spu_write(u32 off, u16 v);
void spu_dma_write(const u8* src, u32 bytes);
void spu_dma_read(u8* dst, u32 bytes);
void spu_tick(int samples);
// how many samples (SPU_RATE a second) pass until a voice started now with the sample at `address` is silent
constexpr u32 SPU_RATE = 44100, SPU_NEVER_SILENT = 0xFFFFFFFFu;
u32 spu_samples_until_silent(int voice, u32 address, u32 pitch);

// ------------------------------------------------------------------ mdec
void mdec_init();
u32 mdec_read(u32 off);
void mdec_write(u32 off, u32 v);
void mdec_dma_in(const u32* words, int n);
void mdec_dma_out(u32* words, int n);
bool mdec_out_ready();

// ------------------------------------------------------------------ pads / memory cards
enum PadButton {
    PAD_SELECT = 0x0001, PAD_L3 = 0x0002, PAD_R3 = 0x0004, PAD_START = 0x0008,
    PAD_UP = 0x0010, PAD_RIGHT = 0x0020, PAD_DOWN = 0x0040, PAD_LEFT = 0x0080,
    PAD_L2 = 0x0100, PAD_R2 = 0x0200, PAD_L1 = 0x0400, PAD_R1 = 0x0800,
    PAD_TRIANGLE = 0x1000, PAD_CIRCLE = 0x2000, PAD_CROSS = 0x4000, PAD_SQUARE = 0x8000,
};
struct PadState {
    bool connected;
    u16 buttons;        // 1 = pressed
    u8 lx, ly, rx, ry;
    u8 motor_small, motor_big; // rumble requested by the game
};
// between battles the host's next battle is a frame of its pad, told by its right stick (launcher_link_input); its
// second byte is a sign: STARS for a frame with the teams' stars, which goes before it, or MEMBERS and up for the battle with
// the most buddies of a team: the map's own, 4, 5 ...
namespace next_battle {
inline constexpr u8 MARK = 0x5A, STARS = 0xA3, MORE_STARS = 0xA4, MEMBERS = 0xA5;   // STARS: of the first six teams, MORE_STARS: of the others
inline constexpr u8 LAST_SIGN = MEMBERS + 1 + tbmap::MOST_MEMBERS - tbmap::FEWEST_MEMBERS;
inline constexpr u16 CPUS = 15, EXTENDED = 16;   // the buttons with the battle itself: how many computer teams; the extended limits
inline constexpr u32 STARS_IN_PAD = 6;   // teams, half a byte each: in the left stick, then the lower buttons
inline u8 sign_of(int buddies) { return (u8)(buddies ? MEMBERS + 1 + buddies - tbmap::FEWEST_MEMBERS : MEMBERS); }
inline u8 buddies_of(u8 sign) { return (u8)(sign == MEMBERS ? 0 : sign - MEMBERS - 1 + tbmap::FEWEST_MEMBERS); }
inline void write_stars(PadState& pad, const tbmap::TeamStars& stars, u32 first_team) {
    const auto two = [&](u32 team) { return (u8)(stars[first_team + team] | stars[first_team + team + 1] << 4); };
    pad.lx = two(0); pad.ly = two(2); pad.buttons = two(4);
}
inline void read_stars(const PadState& pad, tbmap::TeamStars& stars, u32 first_team) {
    const u32 all = pad.lx | (u32)pad.ly << 8 | (u32)(pad.buttons & 0xFF) << 16;
    for (u32 i = 0; i < STARS_IN_PAD; i++) stars[first_team + i] = (u8)std::min<u32>(all >> 4 * i & 15, tbmap::MOST_STARS);
}
static_assert(tbmap::MOST_TEAMS == 2 * STARS_IN_PAD);
}
inline bool next_battle_pad(const PadState& p) { return p.rx == next_battle::MARK && p.ry >= next_battle::STARS && p.ry <= next_battle::LAST_SIGN; }
using AllPads = PadState[8];
extern AllPads g_pads;   // players 1-4: port 1 (a pad, or the multitap's slots); 5-8: a second multitap in port 2 (g_six)
bool pads_multitap();            // the pads of players 1-4 are in a multitap in port 1 (sio.cpp)
// more than four players (six.cpp): on in an online session of 5 or 6; port 2 then holds a second multitap
extern bool g_six;
void battle_pick(int teams, int most, bool more); // the next battle's teams, their most buddies (0 the map's own) and its limits (BattleSetup.more)
void six_offline(int teams);     // before the machine reset of a battle on this PC with five or six teams (0: it is over)
void six_online_teams(int teams); // online: the teams of the battle that begins, computer teams too (0: it is over)
int six_mixed_teams();           // the teams of a battle with five or six and its players in the game's own record, 0 none
void six_session(int players);   // at the machine reset that starts (its players) or ends (0) an online session
int six_colour(u32 used, int want, int dir); // the team colour nearest to want, going dir (1, -1), that is not in the
                                 // mask: one TEAM SELECT offers (0 to 8 without 3); -1: none left
extern int g_six_pick[2];        // the colours of players 5 and 6 in a session (-1: none yet)
u32 sio_read(u32 off);
void sio_write(u32 off, u32 v);
void card_init(const std::string& root); // the savedata folder: its saves are read, never written
bool card_read_frame(int slot, int frame, u8* out128);
bool card_write_frame(int slot, int frame, const u8* in128);
bool card_present(int slot);

// ------------------------------------------------------------------ platform
bool platform_init();
void platform_shutdown();
bool platform_pump();                // false when the user closed the window
int platform_refresh_hz();            // the monitor the window is on
double platform_refresh_exact();    // the same, not rounded; 0 when the game has no window on a screen
double platform_pace_ratio();       // this much faster than the game's own rate: following the screen, or online
double platform_vblank_hz();        // the vblanks a second the game is run at now (pace_hz)
bool platform_follows_screen();     // offline with vsync: the game runs at the screen's rate (pace_hz)
void platform_present_unlocked(int fps, bool (*draw)(double frac)); // frames between vblanks, then pacing (interp.cpp)
void platform_frame_pace();
void platform_pace_shift(int us);
u64 platform_idle_us();              // microseconds the pacing and the presents waited since the last call (netplay)
void platform_audio_push(const s16* stereo, int frames);
int platform_audio_queued();         // frames waiting to be played
void* platform_hwnd();
void platform_get_window_size(int& w, int& h);
void platform_toggle_fullscreen();
void platform_present_image(const u32* rgba, int w, int h, int stride, bool enabled); // a CPU-made picture (software renderer, 24-bit movies)
// a 24-bit movie frame from the hardware renderer: platform_present_image, or with fmv_filter = sharp deblocked,
// scaled and sharpened on the GPU to its size in the window (present.hlsl)
void platform_present_movie(const u32* rgba, int w, int h, int stride, bool enabled);
void platform_hold_frame();           // a frame that is not shown: the window keeps its picture
void platform_show_window();          // a window created hidden (--background) comes up, in front
void platform_hide_window();          // and goes away again (between battles: the launcher shows)
// the launcher's ONLINE page (launcher_link.cpp): --background (no window and no sound until the match begins) and
// --control PORT (the waiting room's state to the launcher, its commands back)
void launcher_link_start(int argc, char** argv);
bool launcher_background();
void launcher_link_tick();            // every frame, game thread
bool launcher_solo_battle();          // the launcher's battle of one player against the computer is on (--solo)
bool launcher_solo();                 // the game runs for the launcher's Offline Battle (--solo)
void launcher_solo_over();            // the battle is being left: with --solo the game ends with it
void launcher_solo_pads();            // every frame, after the pads were read: only the battle's players have one
void launcher_link_input();           // every frame, before netplay_sync: the host's next battle in its own input
void launcher_link_bye(const char* why); // a session ended: why, for the launcher to say when it shows again
void platform_reshow(bool shot);      // the last picture again with the chips as they are now (a wait: no frame, no
                                      // pacing, not counted); shot: saved as a screenshot (test harness)
void platform_loading_sound(const s16* stereo, int frames); // fast loading: never through audible sound
bool platform_loading_frame();        // the frame that begins now is part of a load (the same on every machine online)
void platform_file_loaded();          // the game got a file: a load is under way
void platform_loading_reset();        // no load is under way: an online session begins, or the launcher is waited for
bool platform_loading_hold();         // fast loading: this frame is not shown (the loading screen is, 30 times a second)
void platform_restart_hide();         // the console starts, or starts again: run unseen, unpaced and silent...
void platform_restart_shown();        // ...up to the wait for a battle (battle_start.cpp), then the game shows again
bool platform_restart_hidden();       // this frame is on that way (gpu.cpp: the window keeps its last picture)
u64 gpu_flips();                      // frames the game has shown so far (its display start moved)
bool gpu_frame_flat();                // widescreen 2D: the frame shown has no 3D (shown at 4:3)
void gpu_frame_has_world();           // this frame has a view that the port draws by itself: it is 3D, whatever the game projected
// hud_source.cpp: which of the battle HUD's pieces the packet going to the GPU is (HUD_SRC_*, rec.h),
// set by sched.cpp around each packet of a list; gpu.cpp leaves such a primitive out
extern int g_hud_src, g_hud_src_kind; // g_hud_src_kind: a counter's, 0 health, 1 ammo, 3 a mission's
extern int g_hud_mark; // the packet is part of a marker over a unit (the target ring): which one, 0 none. Drawn, as the world's
bool hud_src_open(); // a piece of the HUD is being drawn
void hud_src_view_opens(); // a view begins, the world and the HUD: its packets go from here
void hud_src_view_end();   // to here
int hud_src_packet(u32 addr);
void hud_src_list_end();
// hd_over.cpp: the marks on the picture. A packet of the list going out that is part of one is left out (true), and with the
// first of them out holds the port's drawing of it, for gpu_hd_model
void hd_over_list_begin();
bool hd_over_packet(u32 addr, std::vector<HdVertex>& out);
void hd_over_list_end();
void gpu_hd_model(const std::vector<HdVertex>& v); // draws them where the list is now, in its drawing area
bool online_shows_radar();
bool online_hides_on_radar(u32 unit); // the unit of another player, whose place the host's rules keep to that player
bool online_split_whole();       // online: a match of several views, each machine showing its own whole
// hud_modern.cpp: the text of a counter, or of the match timer, as the game formatted it
void hud_modern_text(bool timer, const char* text);
// build_hud.cpp: its boxes are shown (hud_views.cpp then does not draw what the team builds); where the pods'
// top left is (below zero: their top right, the boxes go there), fractions of the picture
bool build_hud_boxes_shown();
void build_hud_anchor(float x0, float y0, float y1);
// the margin the HUD keeps from the picture's edges, in VRAM pixels of a drawing area w x h (false: none yet);
// gpu.cpp moves what the game still draws there itself to it
bool hud_modern_margin(int area_w, int area_h, float& mx, float& my);
// the last frame shown had the battle HUD (health or ammo): hud_scale and the margins apply only then, not to menus
bool hud_battle();
void hud_modern_frame();              // a frame was shown: what its HUD groups said becomes what is drawn
void fps_game_frame();                // the game flipped to a new frame (FPS counter)
extern Renderer* g_renderer;
extern std::string g_base_dir;
extern std::string g_log_path; // where plog writes: empty is teambuddies.log next to the game (TB_LOG: another)
extern std::string g_ini_path; // teambuddies.ini, or TB_INI (test harness)

// ------------------------------------------------------------------ icons (button prompts follow the input device)
void icons_frame_start(u64 frame);
bool gpu_tracing(); // inside a TB_GPU_TRACE frame
void icons_trace(const char* kind, s32 x, s32 y, s32 w, s32 h, int u0, int v0, int u1, int v1, int flags, const GpuDrawState& st);
enum InputDevice { DEV_PLAYSTATION, DEV_XBOX, DEV_KEYBOARD };
extern InputDevice g_input_device;   // last device the player used (platform layer)
enum IconId { ICON_NONE = -1, ICON_CROSS, ICON_CIRCLE, ICON_SQUARE, ICON_TRIANGLE, ICON_START, ICON_SELECT,
              ICON_L1, ICON_R1, ICON_L2, ICON_R2, ICON_COUNT };
IconId icons_lookup(const GpuDrawState& st, int u0, int v0, int w, int h);
void icons_vram_changed();
void icon_atlas_build();
const u32* icon_atlas_pixels(int& w, int& h); // premultiplied BGRA, nullptr if unavailable
int icon_slot(InputDevice dev, IconId id);    // atlas slot, -1 = keep the game's own icon
u16 icon_sample_555(int slot, int u, int v, int w, int h);
void icons_apply(GpuDrawState& ds, int u0, int v0, int w, int h); // sets ds.icon when the texels are a prompt
// ------------------------------------------------------------------ HD text (hd_text.cpp)
const int HD_TEXT_K = 12;   // reconstruction pixels per texel
const int HD_TEXT_PAD = 1;  // texels of border around a letter's reconstruction
const int HD_TEXT_MAX_W = 32, HD_TEXT_MAX_H = 24; // largest letter sprite, texels
struct HdGlyph {
    u8 w, h;                // texels
    u8 lo, hi;              // palette entries of the dark rim (coverage 0) and of the letter (coverage 1)
    u8 style;               // 0 anti-aliased letter (an even rim is drawn), 1 / 2 drawn outline 1 / 2 texels wide (kept)
    u8 code = 0;            // the character (glyph_hashes.inc), 0: not known
    u8 font = 0;            // the game's font, 0-6: A B C D E H I
    // the letter is drawn in the port's font (hd_text_letter) in a sprite of its own, vw x vh texels (0: the font has
    // no such letter, the game's is drawn), vem texels an em tall and vsq times as wide (vsq 2 in 640-wide modes, where
    // a texel is half as wide as tall); its pen starts vleft texels and vphase quarters of one from the sprite's left
    // edge and its baseline is vbase texels below the sprite's top
    u8 vw = 0, vh = 0, vsq = 0, vleft = 0, vbase = 0, vphase = 0;
    float vem = 0, vadv = 0; // vadv: the font's advance, texels
    u8 fill, f0, f1;        // fill = 1: a gradient letter (font E) whose inside is drawn from palette entries f0..f1
    std::vector<u8> idx;    // w*h palette indices
    u16 pal[16];
};
void hd_text_apply(GpuDrawState& ds, int u0, int v0, int w, int h); // sets ds.glyph when the texels are a letter
void hd_text_vram_changed();
const HdGlyph* hd_text_glyph(int id);
// input of the GPU reconstruction: fw x fh pairs (opacity, coverage 0 rim .. 255 letter), rows pitch pairs apart
void hd_text_source(const HdGlyph& g, u8* rgba, int pitch, int& fw, int& fh);
// the letter's atlas cell (cw x ch pixels, as ps_glyph writes it) in the port's font; false = no such letter
bool hd_text_letter(const HdGlyph& g, u32* rgba, int cw, int ch);
// letter code drawn like letter from (same font, size and colours; the game may never have drawn it), its pen `phase`
// quarters of a texel further right; -1 none
int hd_text_like(int from, u8 code, int phase);
// the shown language (online on the European disc: the player's own while the match runs in English): a line of the
// game's English text (its letters, no spaces) in that language, or nullptr (not a line of the text, or not on)
const std::string* hd_text_translate(const std::string& letters);
std::vector<std::string> cd_level_titles(int lang); // cdrom.cpp: the names of its levels in that language, capitals; empty: not read
// one of the maps added to the disc's is picked -> true, and its name
bool cd_added_map_picked(std::string& name);
std::shared_ptr<const tbmap::Image> cd_map_loading_picture(); // cdrom.cpp: the picked custom level's loading.png; nullptr: none
std::vector<std::string> cd_text_lines(int lang); // cdrom.cpp: the European disc's text in that language, 281 lines
float hd_text_space(const HdGlyph& g); // the width of a space between letters like g, texels
bool gamepad_init();
void gamepad_shutdown();
int gamepad_poll(int first_player); // returns the InputDevice family used this frame, or -1
int gamepad_first_family();
int gamepad_family_of(int player, int first); // the InputDevice family of that player's controller, or -1 (first: as for gamepad_poll)
int gamepad_count();               // the controllers plugged in
void gamepad_close_ranks();        // the players of the controllers from the first on, none left out for one unplugged
const std::vector<u8>& card_image(int slot);
void card_replace(int slot, const u8* data128k);

// ------------------------------------------------------------------ online play (netplay.cpp)
bool netplay_start(int argc, char** argv, const std::vector<u8>& exe); // --host / --join ...: opens the waiting room (true)
void netplay_ids(const std::vector<u8>& exe, u64& build, u64& disc, int& proto); // what the server's room list matches (--online-ids)
// the battle a session starts with (the launcher's ONLINE page: the host picks it before START, every game gets it
// with START): BATTLE SELECT's rows as the game keeps them; on = 0: none picked (battle_that_fits)
const int TOYS_MAP = 25;   // past the TOYS row's 25 choices: the map's own toys (cdrom.cpp map_toys)
const int TOYS_SET = 26;   // and past it: those of the set the battle is played with ("crates", weapon_set.cpp)
struct BattleSetup { u8 on = 0, type = 0, map = 0, limit = 1, toys = TOYS_MAP, cpus = 0, buddies = 0; tbmap::TeamStars stars = {}; u8 more = 0; }; // cpus: computer teams beside the players; buddies: the most a team can have, 4 to 12, 0 the map's own; stars: of each team; more: 1 the extended limits (rec.h: g_battle_more), 0 the game's own
// --battle-now (offline_battle.cpp): from the start straight into a battle on this PC, as the launcher's Offline Battle
// asks: players 1-4, each on a screen part of its own, and computer teams; map = BATTLE SELECT's map, or map_id a custom level's id (cdrom.cpp); type 0-3 (Death Match,
// Bomb Ball, Domination, Capture), -1 the first the map has; cpus 0-11 (0 only with
// two players or more; no more than the map has bases for), -1 as many as the map holds; buddies, stars and more as in BattleSetup
struct QuickBattle { bool on = false; int players = 1, map = 0, type = -1, cpus = -1, limit = 1, toys = TOYS_MAP, buddies = 0, more = 0,
                     give = -1,  // the weapon player 1's Buddies have in hand from the start, -1 none
                     ride = -1; // the number of the vehicle they are put into, -1 none
                     tbmap::TeamStars stars = {};
                     std::string map_id; };
extern QuickBattle g_quick;
extern int g_pad_first;    // the player of the first controller: 0 (with the keyboard), 1 when the battle has one player
                           // more than there are controllers, so the keyboard plays alone
bool quick_battle_args(int argc, char** argv); // true when the command line asks for one (g_quick set)
// the next battle is on this one of the maps to choose from, of the type with this mode, by this mission's rules -> its number
// on the disc
u32 map_pick(u32 row, u32 mode, u32 mission);
int cd_pack_file_by_id(const std::string& id);   // BATTLE SELECT's file of the custom level with this id, -1 none
int cd_most_teams();                           // the most teams any map here holds, the custom levels' too: 4 to 6
std::string cd_toys_lines();                  // what each choice of toys makes, for the launcher (cdrom.cpp)
namespace tbmap { struct Map; }
int cd_made_from(u32 file);                      // the disc's map that one of the port's own two is made from, -1: it is none of them
const tbmap::Map* cd_custom_level(u32 file);    // the custom level at a BATTLE SELECT file, null none
std::vector<u8> cd_battle_table();              // the battles of the disc's maps, as it has them (battle_list.cpp)
std::string cd_pack_id(u32 file);              // the custom level's id at a BATTLE SELECT file, "" none
int cd_map_pictures(const std::string& dir);    // --map-pictures: each map from above, as PNGs
int cd_editor_data(const std::string& dir);     // --editor-data: the disc's files the level editor reads
void netplay_set_battle(const BattleSetup& b); // this machine's choice for a room it hosts (before START)
BattleSetup netplay_battle();                  // the session's
// the host's rules for an online match, the same on every machine (they come with START): radar 0 = none, 1 = the map
// and every team's base, no one else's units (the default), 2 = everything the game draws on it; stats: the player
// list shows the others' health and buddies too (default: only this machine's own). Drawing only.
// referee: the host asks the match server to be the input referee (only the host's counts; not sent to the others)
struct MatchRules { u8 radar = 1, stats = 0, referee = 0; };
void netplay_set_rules(const MatchRules& r); // this machine's choice for a room it hosts (before START)
MatchRules netplay_rules();                  // the session's (offline: the defaults)
bool launcher_battle_fits(const BattleSetup& b, int players); // launcher_link.cpp: at START, for the room as it is
BattleSetup netplay_battle_pick();             // this machine's choice (the solo room's battle, the host's next one)
std::string netplay_room_set();                // the recipes of the room's or the session's set (weapon_set_words); empty: none
BattleSetup netplay_room_battle();             // a client in a waiting room: the host's choice so far
bool netplay_active();
// the ping chip (display only): this machine's round trip to each other player of the session, in ms (-1 not
// known: no answer yet, or an older build), renewed about once a second. via: 0 direct, 1 through the host,
// 2 through the server's relay. stall: this machine just waited for that player's input. there: a line on the
// chip (not for a player whose build never answered the ping). Any thread.
struct PingInfo {
    int players = 0, me = 0;
    int ms[6] = {-1, -1, -1, -1, -1, -1};
    u8 via[6] = {};
    bool stall[6] = {}, there[6] = {};
};
PingInfo netplay_pings();
// the player list (display only): every player of the session in player order, with the nickname it chose
// (teambuddies.ini nickname; "Player N" when it chose none: named false) and this machine's round trip to it as the
// ping chip has it (ms -1: not known, and always for this machine's own player without a referee; with the match
// server as input referee: each player's round trip to the server, this machine's own too). host: player 1, who
// made the room; out: it left or lost its connection (renewed with the pings, about once a second). count 0: no
// session. Any thread.
struct NetPlayer {
    char name[16] = {};
    bool named = false, me = false, host = false, out = false, stall = false;
    bool reg = false; // the matchmaking server knows it as registered; else a guest
    int ms = -1;
    u8 via = 0; // as PingInfo's
};
struct NetPlayers {
    int count = 0, me = 0;
    bool referee = false;
    NetPlayer p[6];
};
NetPlayers netplay_players();
std::string name_shown(const char* name, bool registered); // as the others see it: a guest's name after [GUEST]
void netplay_pass(const char* hex); // a registered player's proof for the matchmaking server (server/pass.h), "" none
bool netplay_rushing();       // a frame run to catch up with the input referee: unpaced
double netplay_ref_hz();      // the input referee's clock in Hz, 0 without one: online pacing
bool online_battle_running(); // online_pause.cpp: an online battle runs (from the game's state: alike everywhere)
bool netplay_warping();       // a session's first frames: run unseen, unpaced and silent up to its first battle
void netplay_log_stats();     // log_level 2, with the speed line: the waits for the other players' inputs
void netplay_machine_reset(); // during the soft reset: a session starting gets its settings, cards and inputs
// the waiting room (the game keeps running; everyone in: the game restarts into the session)
// online custom levels (cdrom.cpp): the package at a BATTLE SELECT file (0 none), whether this machine has one, its
// file, and the session's (or, end, all of them again) at the machine reset; the session's at this file
u64 cd_pack_hash(u32 file);
bool cd_has_pack(u64 hash);
bool cd_pack_weapons(u64 hash);   // that one has a weapon set of its own
bool cd_pack_file(u64 hash, std::vector<u8>& out);
void cd_session_pack(u64 hash, std::vector<u8>&& got, bool end);
u32 cd_session_pack_file();

enum LobbyStage { LOBBY_OFF, LOBBY_SEARCHING, LOBBY_CONNECTING, LOBBY_CARDS, LOBBY_WAITING, LOBBY_STARTING, LOBBY_LEAVING, LOBBY_FAILED,
                  LOBBY_MAP };   // LOBBY_MAP: a client gets the host's custom level (percent)
enum LobbySlot { LOBBY_SLOT_EMPTY, LOBBY_SLOT_JOINING, LOBBY_SLOT_IN, LOBBY_SLOT_READY };
struct LobbyInfo {
    LobbyStage stage = LOBBY_OFF;
    bool host = false, quick = false; // this machine hosts; Quick Match
    std::string code, address, error; // room code; the host's address; why it failed
    std::string note;                   // a private room without the matchmaking server: why there is no room code
    int count = 0, me = 0, percent = 0; // players in; this machine's slot (-1 not yet); the host's cards received
    int slots = 4;                      // how many players the room takes
    int ping[6] = {-1, -1, -1, -1, -1, -1}; // ms, -1 unknown
    int slot[6] = {};                   // LobbySlot
    std::string name[6];                // nicknames ("" = none chosen, or not known yet)
    bool reg[6] = {};                   // registered (NetPlayer.reg)
    bool can_start = false;             // the host may press START
    bool custom = false;                // the battle to come has custom weapons (a weapon set): played with the HD graphics alone
    bool no_hd[6] = {};                 // that player has them off: no START until all have them on
};
LobbyInfo netplay_lobby();     // a copy, any time
void netplay_lobby_start();    // the host: START
bool netplay_emote(int what);  // quick chat 1..4 (GG, WAIT, GO, THANKS); false: not in a room or a session
bool netplay_chat(const char* text); // typed chat (printable ASCII, up to 80); false: not in a room or a session
// what was said in the room or the session (typed and quick chat, this machine's too), oldest first, for the launcher:
// "PLAYER KIND HEX" (player 0..5, kind 0 typed / 1 quick, the text in hex); false: nothing new
bool netplay_chat_take(std::string& line);
void netplay_lobby_leave();    // BACK: leave the waiting room (or dismiss its error)
bool netplay_leave();          // leave the session: the game restarts offline; false: nothing to leave
bool netplay_needs_leave();    // a session (or what it left: its settings, the host's cards) is on
bool netplay_lobby_held();     // a waiting room from the command line is open: the test scripts wait for the session
// Discord Rich Presence (discord.cpp)
void discord_start(int argc, char** argv); // once, after the settings are read
void discord_tick();      // every vblank, on the game thread
void netplay_sync();      // at every frame boundary, after local input was read into g_pads[0]
void netplay_shutdown();  // tell the peer, restore local settings
bool netplay_plays_by_steps(); // the battle does not wait for the others' pads: each turn takes its own, not each frame (online_battle.h)
int netplay_local_slot(); // player index of this machine (0 when offline; a match whose session ended keeps it)
void netplay_fixed_point(bool first_step); // the match loop is about to run a step (snapshot.h), the first of its battle or not
u32 netplay_frame();      // the session's lockstep frame, the same on every machine at the same point of the game (0 offline)
bool netplay_ghosts();    // a match whose session ended goes on, or is being loaded, with the other players' pads idle
bool netplay_player_gone(int slot); // that player left the online session or lost the connection: its pad stays neutral
// online: one full-screen view per machine (online_view.cpp)
extern bool g_view_filter;       // this match runs with all views full screen: the other players' are left out
extern bool g_gpu_skip_draw;     // GP0 commands keep setting state, but draw nothing
extern bool g_gpu_flat2d;        // polygons being sent are the port's own 2D drawing: no PGXP, never the 3D world's,
                                 // still on in-between frames
void view_match_step();          // rt_call: the match loop is about to run its next step
void bench_step();               // bench.cpp: TB_BENCH writes what RAM holds at this step (test harness)
void draw_probe_step();          // draw_probe.cpp: the same moment (test harness: what the drawing of a view writes, a view left out)
void draw_probe_call(CPU* c, u32 address, void (*routine)(CPU*));   // cpu.cpp: runs it, unless the harness leaves it out
void picture_for_rules(CPU* c);  // view_blocks.cpp: in place of the picture of a step, only what the rules need of it
void view_blocks_only(CPU* c);   // view_blocks.cpp: in place of a view's scene, only which blocks of the map it sees
bool bench_is_beside_effect(u32 where);   // two bytes of RAM (an offset) that the game fills by chance and nothing reads
bool bench_leaves_out(u32 where);   // TB_BENCH_SKIP names this place of RAM (an offset): it holds when something happened, not what came of it
void ours_report();              // ours_check.cpp: the game quits, what TB_OURS_CHECK found goes to the log
u32 ours_families(const char* list); // ours.cpp: the families named in a list like "crates,shots", as bits
void routine_test_step();        // routine_test.cpp: TB_ROUTINE_TEST compares each routine of ours with the game's (test harness)
void calculations_test_step();   // calculations_test.cpp: TB_CALCULATIONS_TEST compares maths:: with the console's library (test harness)
bool ours_start();               // ours.cpp: logs the families that run as the port's own code; false when this game cannot run the test asked of it
void pad_tape();                 // pad_tape.cpp: TB_REC keeps every change of a pad in a file, TB_PLAY plays one (test harness)
void pad_tape_step();            //   the match is about to run its next step: a change is told by the step it came at
void pad_tape_args(int argc, char** argv); // the battle the command line asks for, for the file's head
void view_build_begin(u32 view); // rt_call: around the two functions that build a view's primitives
void view_build_end();
bool view_list_begin();          // dma_run, a GPU list: true = ask view_packet() for each packet
bool view_packet(u32 addr, u32* words, u32 n); // true = another player's view, do not draw; may move shared ones
void view_list_end();
void platform_set_title(const char* text);
bool platform_pump_messages(); // window messages only; false once the user closed the window
void platform_watchdog_alive(); // the game thread waits on purpose (netplay's lockstep wait): the hang watchdog keeps quiet
void netplay_dialog();     // F9
// Quick Match, host, or join (address = a room code, or name or IP, optionally :port): opens the waiting room
// (netplay.cpp); nullptr = opened, else why not (also in netplay_lobby().error)
enum OnlineMode { ONLINE_QUICK, ONLINE_HOST, ONLINE_JOIN, ONLINE_LISTED }; // LISTED: a room the room list shows
const char* online_start(OnlineMode mode, const std::string& address);
// the arguments for that session (as on the command line); false: why not
bool online_args(OnlineMode mode, const std::string& address, std::vector<std::string>& args, std::string& why);
BattleSetup battle_that_fits(int players);  // battle_start.cpp: for a session whose host picked none, or one too small
// the battles of a session (session_battle.cpp)
void session_battle_reset();                // the machine was reset
BattleSetup session_battle();               // the one that runs, or ran last
bool session_arrives();                     // the console still starts: its first battle is not begun
bool session_between_battles();             // the next battle is waited for
int online_team_player(int team, int players); // the player of a battle's team (-1: none), players in the session
bool online_team_cpu(int team);             // the computer has it: one more, or that of a player who left before the battle
int online_player_view(int player);         // the view of a session's player in this battle
void online_series_menus();                 // online_view.cpp: a session is between battles (a battle's result is due)
const int FLOW_PLAYERS = 6;                 // players of a session at most
