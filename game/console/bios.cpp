// bios.cpp - high level replacement for the PlayStation kernel (no BIOS ROM needed).
#include "psx.h"
#include "game/online/snapshot.h"
#include "game/recompiled/region.h"
#include <cstdlib>
#include <cctype>
#include <cstdarg>
#include <deque>
#include <algorithm>

static inline u32 rd32(u32 a) { u32 v; memcpy(&v, g_ram + (a & RAM_MASK & ~3u), 4); return v; }
static inline void wr32(u32 a, u32 v) { memcpy(g_ram + (a & RAM_MASK & ~3u), &v, 4); }
static inline u8* ptr(u32 a) { return g_ram + (a & RAM_MASK); }
// memory calls with lengths from the game: a range past the top of RAM goes on at its start (RAM addresses wrap),
// at most the whole RAM, never past g_ram
static bool ram_flat(u32 a, u32 n) { return (u64)(a & RAM_MASK) + n <= RAM_BYTES; }
static void ram_get(void* dst, u32 a, u32 n) {
    for (u8* d = (u8*)dst; n;) {
        const u32 o = a & RAM_MASK, k = std::min(n, RAM_BYTES - o);
        memcpy(d, g_ram + o, k);
        d += k; a += k; n -= k;
    }
}
static void ram_put(u32 a, const void* src, u32 n) {
    for (const u8* s = (const u8*)src; n;) {
        const u32 o = a & RAM_MASK, k = std::min(n, RAM_BYTES - o);
        memcpy(g_ram + o, s, k);
        s += k; a += k; n -= k;
    }
}
static void ram_fill(u32 a, int v, u32 n) {
    for (n = std::min(n, RAM_BYTES); n;) {
        const u32 o = a & RAM_MASK, k = std::min(n, RAM_BYTES - o);
        memset(g_ram + o, v, k);
        a += k; n -= k;
    }
}
static void ram_move(u32 to, u32 from, u32 n) {
    n = std::min(n, RAM_BYTES);
    if (ram_flat(to, n) && ram_flat(from, n)) return void(memmove(ptr(to), ptr(from), n));
    std::vector<u8> t(n);
    ram_get(t.data(), from, n);
    ram_put(to, t.data(), n);
}
static int ram_cmp(u32 a, u32 b, u32 n) {
    n = std::min(n, RAM_BYTES);
    if (ram_flat(a, n) && ram_flat(b, n)) return memcmp(ptr(a), ptr(b), n);
    for (u32 i = 0; i < n; i++)
        if (*ptr(a + i) != *ptr(b + i)) return *ptr(a + i) < *ptr(b + i) ? -1 : 1;
    return 0;
}
static void print_ram(u32 a, u32 n) { // a write() to stdout: into the log
    char b[4097];
    n = std::min<u32>(n, 4096);
    ram_get(b, a, n);
    b[n] = 0;
    plog("%s", b);
}
static std::string rdstr(u32 a, size_t max = 256) {
    std::string s;
    for (size_t i = 0; i < max; i++) { char ch = (char)mem_read8(a + (u32)i); if (!ch) break; s += ch; }
    return s;
}

const u32 EXC_STACK = 0x8000FF00;

// ---------------------------------------------------------------- events
struct Event { u32 cls, spec, mode, func, status; };
enum { EvStUNUSED = 0, EvStWAIT = 0x1000, EvStACTIVE = 0x2000, EvStALREADY = 0x4000 };
enum { EvMdINTR = 0x1000, EvMdNOINTR = 0x2000 };
static Event s_events[32];

static void deliver_event(CPU* c, u32 cls, u32 spec) {
    for (auto& e : s_events) {
        if (e.status == EvStUNUSED || e.cls != cls || e.spec != spec) continue;
        if (e.status != EvStACTIVE) continue;
        if (e.mode == EvMdINTR) {
            if (e.func) {
                CPU saved = *c;
                c->r[31] = 0;
                rt_call(c, e.func);
                *c = saved;
            }
        } else {
            e.status = EvStALREADY;
        }
    }
}

// ---------------------------------------------------------------- kernel state
static u32 s_custom_exit = 0;
static u32 s_chains[4];
static bool s_clear_rcnt[4] = {true, true, true, true};
static bool s_clear_pad = true;
static u32 s_pad_buf[2], s_pad_len[2];
static bool s_pad_started = false;
static u32 s_old_pad_buf = 0;
// ---------------------------------------------------------------- heap (A0:33..39)
static u32 s_heap_base = 0, s_heap_end = 0;
// block header: size (bytes incl. header) | 1 if used

static u32 heap_malloc(u32 size) {
    if (!s_heap_base) return 0;
    size = (size + 7) & ~7u;
    u32 need = size + 8;
    for (u32 p = s_heap_base; p + 8 <= s_heap_end;) {
        u32 h = rd32(p), bs = h & ~7u;
        if (bs == 0) break;
        if (!(h & 1)) {
            // merge following free blocks
            while (p + bs < s_heap_end) {
                u32 n = rd32(p + bs);
                if ((n & 1) || (n & ~7u) == 0) break;
                bs += n & ~7u;
            }
            wr32(p, bs);
            if (bs >= need) {
                if (bs - need >= 16) {
                    wr32(p, need | 1);
                    wr32(p + need, bs - need);
                } else wr32(p, bs | 1);
                return p + 8;
            }
        }
        p += bs;
    }
    log_once("heap", "malloc(%u) failed\n", size);
    return 0;
}
static void heap_free(u32 a) {
    if (!a || a < s_heap_base + 8 || a >= s_heap_end) return;
    u32 p = a - 8;
    wr32(p, rd32(p) & ~7u);
}
static u32 heap_size(u32 a) { return (rd32(a - 8) & ~7u) - 8; }

// ---------------------------------------------------------------- printf
static std::string guest_format(CPU* c, u32 fmt, int first_arg) {
    std::string out;
    int argi = first_arg;
    auto arg = [&]() -> u32 {
        u32 v = argi < 4 ? c->r[4 + argi] : rd32(c->r[29] + argi * 4);
        argi++;
        return v;
    };
    std::string f = rdstr(fmt, 1024);
    for (size_t i = 0; i < f.size(); i++) {
        if (f[i] != '%') { out += f[i]; continue; }
        std::string spec = "%";
        i++;
        while (i < f.size() && strchr("-+ #0123456789.lh", f[i])) { if (f[i] != 'l' && f[i] != 'h') spec += f[i]; i++; }
        if (i >= f.size()) break;
        char t = f[i];
        char buf[512];
        switch (t) {
        case 'd': case 'i': snprintf(buf, sizeof buf, (spec + "d").c_str(), (s32)arg()); out += buf; break;
        case 'u': case 'x': case 'X': case 'o': snprintf(buf, sizeof buf, (spec + t).c_str(), arg()); out += buf; break;
        case 'c': out += (char)arg(); break;
        case 'p': snprintf(buf, sizeof buf, "%08X", arg()); out += buf; break;
        case 's': { std::string s = rdstr(arg()); snprintf(buf, sizeof buf, (spec + "s").c_str(), s.c_str()); out += buf; break; }
        case '%': out += '%'; break;
        default: out += t; break;
        }
    }
    return out;
}

// ---------------------------------------------------------------- pads
AllPads g_pads;

static void write_pad(u8* d, const PadState& p) {
    u16 b = (u16)~p.buttons;
    if (!p.connected) { d[0] = 0xFF; d[1] = 0xFF; d[2] = 0xFF; d[3] = 0xFF; return; }
    d[0] = 0x00;
    d[1] = 0x41;
    d[2] = b & 0xFF;
    d[3] = b >> 8;
}

static void pad_update() {
    if (s_pad_started) {
        for (int port = 0; port < 2; port++) {
            if (!s_pad_buf[port]) continue;
            const bool tap = port == 0 && pads_multitap() && s_pad_len[port] >= 34;
            const u32 len = tap ? 34 : 4;
            u8 d[34];
            ram_get(d, s_pad_buf[port], len);
            if (tap) {
                d[0] = 0x00;
                d[1] = 0x80;
                for (int k = 0; k < 4; k++) {
                    u8* s = d + 2 + k * 8;
                    memset(s, 0xFF, 8);
                    write_pad(s, g_pads[k]);
                }
            } else {
                write_pad(d, g_pads[port]);
            }
            ram_put(s_pad_buf[port], d, len);
        }
    }
    if (s_old_pad_buf) {
        u32 v = 0;
        for (int port = 0; port < 2; port++) {
            u16 b = g_pads[port].connected ? (u16)~g_pads[port].buttons : 0xFFFF;
            u32 sw = ((b & 0xFF) << 8) | (b >> 8);
            v |= sw << (16 * port);
        }
        wr32(s_old_pad_buf, v);
    }
}

void bios_vblank() {}

// ---------------------------------------------------------------- exception (interrupt) entry
extern u64 g_dbg_exceptions;
void bios_irq_exception(CPU* c) {
    g_dbg_exceptions++;
    CPU saved = *c;
    u32 sr = c->cop0[12];
    c->cop0[12] = (sr & ~0x3Fu) | ((sr << 2) & 0x3C);
    c->cop0[13] = (c->cop0[13] & ~0x7Cu);
    g_exception_depth++;
    try {
        c->r[29] = EXC_STACK;
        // kernel handlers: pads on vblank, root counter events
        if (g_istat & g_imask & 1) {
            pad_update();
            if (s_clear_pad && s_pad_started) g_istat &= ~1u;
        }
        static const int rc_irq[4] = {IRQ_TIMER0, IRQ_TIMER1, IRQ_TIMER2, IRQ_VBLANK};
        for (int n = 0; n < 4; n++) {
            u32 bit = 1u << rc_irq[n];
            if (!(g_istat & g_imask & bit)) continue;
            constexpr u32 INTERRUPTED = 2;
            deliver_event(c, 0xF2000000u + n, INTERRUPTED);
            if (s_clear_rcnt[n]) g_istat &= ~bit;
        }
        // handlers registered with SysEnqIntRP
        for (int pr = 0; pr < 4; pr++) {
            u32 node = s_chains[pr];
            for (int guard = 0; node && guard < 32; guard++) {
                u32 next = rd32(node), second = rd32(node + 4), first = rd32(node + 8);
                if (first) {
                    c->r[31] = 0;
                    rt_call(c, first);
                    c->escape = 0; // a handler can't unwind past the kernel
                    u32 v = c->r[2];
                    if (v && second) {
                        c->r[4] = v;
                        c->r[31] = 0;
                        rt_call(c, second);
                        c->escape = 0;
                    }
                }
                node = next;
            }
        }
        if (s_custom_exit) {
            u32 b = s_custom_exit;
            c->r[31] = rd32(b + 0);
            c->r[29] = rd32(b + 4);
            c->r[30] = rd32(b + 8);
            for (int i = 0; i < 8; i++) c->r[16 + i] = rd32(b + 12 + i * 4);
            c->r[28] = rd32(b + 44);
            c->r[2] = 1;
            rt_call(c, c->r[31]);
        } else {
            g_istat &= ~g_imask;
        }
    } catch (ExceptionReturn&) {
    }
    g_exception_depth--;
    *c = saved;
    if (irq_take_now(c)) g_next_event = 0;
}

// ---------------------------------------------------------------- boot
void bios_init() {
    memset(s_events, 0, sizeof s_events);
    memset(s_chains, 0, sizeof s_chains);
    s_custom_exit = 0;
    // the rest of the kernel state as at power-on too: bios_init is also the soft reset that starts an online session
    for (bool& b : s_clear_rcnt) b = true;
    s_clear_pad = true;
    memset(s_pad_buf, 0, sizeof s_pad_buf);
    memset(s_pad_len, 0, sizeof s_pad_len);
    s_pad_started = false;
    s_old_pad_buf = 0;
    s_heap_base = s_heap_end = 0;
    for (PadState& p : g_pads) p = PadState{};
    // fake kernel function tables (same places as the real kernel): libraries that look up or
    // patch kernel functions get addresses that rt_call maps back to the HLE kernel
    for (u32 i = 0; i < 0xC0; i++) wr32(0x80000200 + i * 4, 0x80001000 + i * 4);
    for (u32 i = 0; i < 0x60; i++) wr32(0x80000874 + i * 4, 0x80001400 + i * 4);
    for (u32 i = 0; i < 0x20; i++) wr32(0x80000674 + i * 4, 0x80001800 + i * 4);
}

void bios_boot(const std::vector<u8>& exe) {
    u32 taddr = *(u32*)&exe[0x18], tsize = *(u32*)&exe[0x1C];
    u32 baddr = *(u32*)&exe[0x28], bsize = *(u32*)&exe[0x2C];
    if (tsize > exe.size() - 0x800) tsize = (u32)exe.size() - 0x800;
    ram_put(taddr, &exe[0x800], tsize);
    ram_fill(baddr, 0, bsize);
}

// ---------------------------------------------------------------- dispatch
static void bios_a0(CPU* c, u32 fn) {
    u32 a0 = c->r[4], a1 = c->r[5], a2 = c->r[6];
    u32& v0 = c->r[2];
    switch (fn) {
    case 0x03: if (a0 == 1) { print_ram(a1, a2); v0 = a2; } break; // stdout
    case 0x0E: v0 = (u32)abs((s32)a0); break;
    case 0x10: v0 = (u32)atoi(rdstr(a0).c_str()); break;
    case 0x15: {
        std::string s = rdstr(a0) + rdstr(a1);
        ram_put(a0, s.c_str(), (u32)s.size() + 1);
        v0 = a0;
        break;
    }
    case 0x17: v0 = (u32)strcmp(rdstr(a0).c_str(), rdstr(a1).c_str()); break;
    case 0x18: v0 = (u32)strncmp(rdstr(a0).c_str(), rdstr(a1).c_str(), a2); break;
    case 0x19: { std::string s = rdstr(a1); ram_put(a0, s.c_str(), (u32)s.size() + 1); v0 = a0; break; }
    case 0x1A: {
        std::string s = rdstr(a1);
        for (u32 i = 0; i < std::min(a2, RAM_BYTES); i++) *ptr(a0 + i) = i < s.size() ? s[i] : 0;
        v0 = a0;
        break;
    }
    case 0x1B: v0 = (u32)rdstr(a0, 0x100000).size(); break;
    case 0x25: v0 = (u32)toupper((int)(a0 & 0xFF)); break;
    case 0x26: v0 = (u32)tolower((int)(a0 & 0xFF)); break;
    case 0x27: ram_move(a1, a0, a2); break;
    case 0x28: ram_fill(a0, 0, a1); break;
    case 0x29: v0 = (u32)ram_cmp(a0, a1, a2); break;
    case 0x2A: ram_move(a0, a1, a2); v0 = a0; break;
    case 0x2B: ram_fill(a0, (int)(a1 & 0xFF), a2); v0 = a0; break;
    case 0x2C: ram_move(a0, a1, a2); v0 = a0; break;
    case 0x2D: v0 = (u32)ram_cmp(a0, a1, a2); break;
    case 0x2F: { static u32 seed = 0x24040001; seed = seed * 1103515245 + 12345; v0 = (seed >> 16) & 0x7FFF; break; }
    case 0x33: v0 = heap_malloc(a0); break;
    case 0x34: heap_free(a0); break;
    case 0x37: v0 = heap_malloc(a0 * a1); if (v0) ram_fill(v0, 0, a0 * a1); break;
    case 0x38: {
        if (!a0) { v0 = heap_malloc(a1); break; }
        if (!a1) { heap_free(a0); v0 = 0; break; }
        u32 old = heap_size(a0);
        u32 n = heap_malloc(a1);
        if (n) { ram_move(n, a0, old < a1 ? old : a1); heap_free(a0); }
        v0 = n;
        break;
    }
    case 0x39:
        s_heap_base = (a0 + 7) & ~7u;
        s_heap_end = (a0 + a1) & ~7u;
        wr32(s_heap_base, s_heap_end - s_heap_base);
        plog("InitHeap %08X size %X\n", a0, a1);
        break;
    case 0x3C: plog("%c", (char)a0); break;
    case 0x3E: plog("%s\n", rdstr(a0).c_str()); break;
    case 0x3F: plog("%s", guest_format(c, a0, 1).c_str()); break;
    case 0x44: break; // FlushCache
    case 0x49: gpu_gp0(a0); break;
    case 0x4D: v0 = gpu_read(4); break;
    case 0x55: case 0x70: v0 = 1; break; // _bu_init
    case 0x56: case 0x72: break;         // CdRemove
    case 0xAD: v0 = 0; break;
    default:
        log_once(("A0" + std::to_string(fn)).c_str(), "unimplemented BIOS A0:%02X\n", fn);
        v0 = 0;
        break;
    }
}

static void bios_b0(CPU* c, u32 fn) {
    u32 a0 = c->r[4], a1 = c->r[5], a2 = c->r[6], a3 = c->r[7];
    u32& v0 = c->r[2];
    switch (fn) {
    case 0x07: deliver_event(c, a0, a1); break;
    case 0x08: {
        v0 = 0xFFFFFFFF;
        for (int i = 0; i < 32; i++) {
            if (s_events[i].status != EvStUNUSED) continue;
            s_events[i] = {a0, a1, a2, a3, EvStWAIT};
            v0 = 0xF1000000u | i;
            break;
        }
        break;
    }
    case 0x09: s_events[a0 & 31].status = EvStUNUSED; v0 = 1; break;
    case 0x0A: {
        Event& e = s_events[a0 & 31];
        for (int guard = 0; e.status == EvStACTIVE && guard < 100000; guard++) wait_for_event(c);
        if (e.status == EvStALREADY) { e.status = EvStACTIVE; v0 = 1; } else v0 = 0;
        break;
    }
    case 0x0B: {
        Event& e = s_events[a0 & 31];
        if (e.status == EvStALREADY) { e.status = EvStACTIVE; v0 = 1; } else v0 = 0;
        break;
    }
    case 0x0C: if (s_events[a0 & 31].status != EvStUNUSED) s_events[a0 & 31].status = EvStACTIVE; v0 = 1; break;
    case 0x0D: if (s_events[a0 & 31].status != EvStUNUSED) s_events[a0 & 31].status = EvStWAIT; v0 = 1; break;
    case 0x12: // InitPAD
        s_pad_buf[0] = a0; s_pad_len[0] = a1; s_pad_buf[1] = a2; s_pad_len[1] = a3;
        if (a0) ram_fill(a0, 0xFF, a1);
        if (a2) ram_fill(a2, 0xFF, a3);
        v0 = 1;
        break;
    case 0x13: // StartPAD
        s_pad_started = true;
        g_imask |= 1;
        c->cop0[12] |= 0x401;
        irq_update();
        v0 = 1;
        break;
    case 0x14: s_pad_started = false; v0 = 1; break;
    case 0x15: // OutdatedPadInitAndStart
        s_old_pad_buf = a1;
        if (a1) wr32(a1, 0xFFFFFFFF);
        g_imask |= 1;
        c->cop0[12] |= 0x401;
        irq_update();
        v0 = 2;
        break;
    case 0x16: { u32 v = 0; for (int p = 0; p < 2; p++) v |= (u32)g_pads[p].buttons << (16 * p); v0 = v; break; }
    case 0x17: // ReturnFromException
        if (g_exception_depth > 0) throw ExceptionReturn();
        break;
    case 0x18: s_custom_exit = 0; break;
    case 0x19: s_custom_exit = a0; break;
    case 0x20: for (auto& e : s_events) if (e.cls == a0 && e.spec == a1 && e.status == EvStALREADY) e.status = EvStACTIVE; break;
    case 0x35:
        if (a0 == 1) { print_ram(a1, a2); v0 = a2; } // stdout
        break;
    case 0x3D: plog("%c", (char)a0); break;
    case 0x3F: plog("%s\n", rdstr(a0).c_str()); break;
    case 0x4A: case 0x4B: v0 = 1; break; // InitCARD, StartCARD: the game readies the memory card with the pads; there is none
    case 0x54: case 0x55: v0 = 0; break;
    case 0x56: v0 = 0x80000674; break; // GetC0Table
    case 0x57: v0 = 0x80000874; break; // GetB0Table
    case 0x5B: s_clear_pad = a0 != 0; break;
    case 0x5C: v0 = 0x01; break;
    default:
        log_once(("B0" + std::to_string(fn)).c_str(), "unimplemented BIOS B0:%02X\n", fn);
        v0 = 0;
        break;
    }
}

static void bios_c0(CPU* c, u32 fn) {
    u32 a0 = c->r[4], a1 = c->r[5];
    u32& v0 = c->r[2];
    switch (fn) {
    case 0x02: { // SysEnqIntRP(priority, struct)
        u32 pr = a0 & 3;
        wr32(a1, s_chains[pr]);
        s_chains[pr] = a1;
        v0 = 0;
        break;
    }
    case 0x03: { // SysDeqIntRP
        u32 pr = a0 & 3;
        if (s_chains[pr] == a1) s_chains[pr] = rd32(a1);
        else {
            u32 p = s_chains[pr];
            for (int guard = 0; p && guard < 64; guard++) {
                u32 nn = rd32(p);
                if (nn == a1) { wr32(p, rd32(a1)); break; }
                p = nn;
            }
        }
        v0 = 0;
        break;
    }
    case 0x0A: { // ChangeClearRCnt(timer, flag)
        u32 t = a0 & 3;
        v0 = s_clear_rcnt[t] ? 1 : 0;
        s_clear_rcnt[t] = a1 != 0;
        break;
    }
    default:
        log_once(("C0" + std::to_string(fn)).c_str(), "unimplemented BIOS C0:%02X\n", fn);
        v0 = 0;
        break;
    }
}

extern u64 g_dbg_bios;
extern u32 g_dbg_last_bios;
void rt_bios(CPU* c, u32 vec) {
    u32 fn = c->r[9] & 0xFF;
    g_dbg_bios++;
    g_dbg_last_bios = ((vec >> 4) << 8) | fn;
    if (g_settings.log_level >= 3) plog("bios %02X:%02X a0=%08X a1=%08X\n", vec, fn, c->r[4], c->r[5]);
    switch (vec) {
    case 0xA0: bios_a0(c, fn); break;
    case 0xB0: bios_b0(c, fn); break;
    case 0xC0: bios_c0(c, fn); break;
    }
}

// snapshot.h: what the kernel keeps for the game: its events, the interrupt chains, the pad buffers it fills and
// the heap's bounds
void bios_snap(Snap& s) {
    s.section("BIOS");
    s.value(s_events);
    s.value(s_custom_exit);
    s.value(s_chains);
    s.value(s_clear_rcnt);
    s.value(s_clear_pad);
    s.value(s_pad_buf);
    s.value(s_pad_len);
    s.value(s_pad_started);
    s.value(s_old_pad_buf);
    s.value(s_heap_base);
    s.value(s_heap_end);
}
