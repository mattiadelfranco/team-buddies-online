// mp3.cpp - an MP3 song read over and over (mp3.h), with dr_mp3 (third_party/dr_libs/dr_mp3.h).
#include "mp3.h"

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#elif defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#include "third_party/dr_libs/dr_mp3.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

struct Mp3::Impl {
    std::vector<uint8_t> bytes;   // dr_mp3 reads from them: they live as long as the decoder
    drmp3 dec;
    bool open = false;
    std::vector<int16_t> buf;
};

Mp3::Mp3() : m(new Impl) {}
Mp3::~Mp3() { close(); }

bool Mp3::open(const std::vector<uint8_t>& bytes) {
    close();
    m->bytes = bytes;
    if (m->bytes.empty() || !drmp3_init_memory(&m->dec, m->bytes.data(), m->bytes.size(), nullptr)) {
        m->bytes.clear();
        return false;
    }
    m->open = m->dec.channels >= 1 && m->dec.channels <= 2 && m->dec.sampleRate >= 8000;
    if (!m->open) { drmp3_uninit(&m->dec); m->bytes.clear(); return false; }
    // a song of no frames would never fill a read
    int16_t probe[4];
    if (drmp3_read_pcm_frames_s16(&m->dec, 1, probe) != 1) { close(); return false; }
    drmp3_seek_to_pcm_frame(&m->dec, 0);
    return true;
}

void Mp3::close() {
    if (m->open) drmp3_uninit(&m->dec);
    m->open = false;
    m->bytes.clear();
    m->bytes.shrink_to_fit();
}

bool Mp3::is_open() const { return m->open; }
int Mp3::rate() const { return m->open ? (int)m->dec.sampleRate : 0; }
void Mp3::rewind() { go_to(0); }
uint64_t Mp3::place() const { return m->open ? m->dec.currentPCMFrame : 0; }
void Mp3::go_to(uint64_t place) { if (m->open) drmp3_seek_to_pcm_frame(&m->dec, place); }

size_t Mp3::read_once(int16_t* l, int16_t* r, size_t frames) {
    if (!m->open) return 0;
    const unsigned ch = m->dec.channels;
    m->buf.resize(frames * ch);
    const size_t got = (size_t)drmp3_read_pcm_frames_s16(&m->dec, frames, m->buf.data());
    for (size_t i = 0; i < got; i++) {
        l[i] = m->buf[i * ch];
        r[i] = m->buf[i * ch + ch - 1];
    }
    return got;
}

void Mp3::read(int16_t* l, int16_t* r, size_t frames) {
    size_t got = 0;
    for (int tries = 0; got < frames && tries < 2;) {
        const size_t n = read_once(l + got, r + got, frames - got);
        got += n;
        if (got < frames) {   // its end: from the start again (twice with nothing read: give up, silence)
            rewind();
            tries = n ? 0 : tries + 1;
        }
    }
    for (; got < frames; got++) l[got] = r[got] = 0;
}
