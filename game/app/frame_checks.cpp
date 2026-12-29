// frame_checks.cpp - see frame_checks.h. All of it is asked for by the log's level or by a variable of the test harness:
//   TB_RAM_DUMP=frame     the game's memory (ram.bin) and what its pictures are drawn in (vram.bin, 16-bit words) go to
//                         TB_SHOT_DIR at that frame
//   TB_RAM_TRACE=from:to  a fingerprint of the memory in the log at each of these frames: where two games that should run the
//                         same first part ways
//   TB_POKE8=address=value[@from[-to]];...   bytes of the memory held at a value, the address in hex
#include "frame_checks.h"
#include "game/console/psx.h"
#include <chrono>
#include <cstdlib>

extern u64 g_dbg_frames;                             // next_frame.cpp
extern int g_dbg_audio_peak;                         // the platform's: the loudest sample since it was set to 0
int platform_private_mb();

namespace {

// Games that run the same have the same one
u64 fingerprint_of_memory() {
    constexpr u64 START = 1469598103934665603ull, FACTOR = 1099511628211ull;
    u64 print = START;
    for (u32 at = 0; at < RAM_BYTES; at += sizeof(u64)) {
        u64 word;
        memcpy(&word, g_ram + at, sizeof word);
        print = (print ^ word) * FACTOR;
    }
    return print;
}

void log_now_and_then() {
    constexpr u64 FRAMES = 60;
    constexpr int DETAILED = 2;
    if (g_settings.log_level < DETAILED || g_dbg_frames % FRAMES != 0) return;
    using Clock = std::chrono::steady_clock;
    static Clock::time_point last = Clock::now() - std::chrono::seconds(1);
    const Clock::time_point now = Clock::now();
    const double seconds = std::chrono::duration<double>(now - last).count();
    last = now;
    const DisplayInfo shown = gpu_display();
    plog("[frame %llu] %.1f a second, shown %dx%d at %d,%d%s, loudest sample %d, %d MB, memory %016llX\n", (unsigned long long)g_dbg_frames,
         FRAMES / seconds, shown.w, shown.h, shown.x, shown.y, shown.enabled ? "" : " (dark)", g_dbg_audio_peak, platform_private_mb(),
         (unsigned long long)fingerprint_of_memory());
    g_dbg_audio_peak = 0;
    netplay_log_stats();
}

void write_file(const std::string& path, const void* bytes, size_t size) {
    if (FILE* const file = fopen(path.c_str(), "wb")) {
        fwrite(bytes, 1, size, file);
        fclose(file);
    }
}

void dump_memory() {
    static const char* const asked = getenv("TB_RAM_DUMP");
    static const u64 frame = asked ? strtoull(asked, nullptr, 10) : 0;
    if (!asked || g_dbg_frames != frame) return;
    constexpr size_t PICTURE_MEMORY_BYTES = 1024 * 512 * sizeof(u16);
    const char* const asked_folder = getenv("TB_SHOT_DIR");
    const std::string folder = asked_folder ? asked_folder : g_base_dir;
    write_file(folder + PATH_SEP "ram.bin", g_ram, RAM_BYTES);
    write_file(folder + PATH_SEP "vram.bin", gpu_vram(), PICTURE_MEMORY_BYTES);
    plog("ram and vram dumped to %s\n", folder.c_str());
}

void trace_memory() {
    struct Range { unsigned long long from = 1, to = 0; };
    static const Range traced = [] {
        Range range;
        if (const char* const asked = getenv("TB_RAM_TRACE")) sscanf(asked, "%llu:%llu", &range.from, &range.to);
        return range;
    }();
    if (g_dbg_frames < traced.from || g_dbg_frames > traced.to) return;
    plog("frame %llu ram=%016llX\n", (unsigned long long)g_dbg_frames, (unsigned long long)fingerprint_of_memory());
}

void hold_bytes() {
    static const char* const asked = getenv("TB_POKE8");
    for (const char* one = asked; one && *one; one = strchr(one, ';'), one += one ? 1 : 0) {
        unsigned address = 0, value = 0;
        unsigned long long from = 0, to = ~0ull;
        if (sscanf(one, "%x=%u@%llu-%llu", &address, &value, &from, &to) < 2) continue;
        if (g_dbg_frames >= from && g_dbg_frames <= to) g_ram[address & RAM_MASK] = (u8)value;
    }
}

}  // namespace

void frame_checks() {
    log_now_and_then();
    dump_memory();
    trace_memory();
    hold_bytes();
}
