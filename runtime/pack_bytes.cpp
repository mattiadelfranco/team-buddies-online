// pack_bytes.cpp - see pack_bytes.h.
#include "pack_bytes.h"
#include <cstring>

namespace {
const char HEAD[4] = {'T', 'B', 'P', 'K'};
const size_t LENGTH_AT = sizeof HEAD;                  // the unpacked length
const size_t CHECK_AT = LENGTH_AT + sizeof(u64);       // the check of the parts
const size_t HEAD_SIZE = CHECK_AT + sizeof(u64);       // where the parts begin
const size_t SHORTEST_COPY = 4;       // a copy shorter than this would take more room than its bytes
const size_t FARTHEST_COPY = 65535;   // how far back a copy may begin: what a u16 holds
const u32 COUNT_GOES_ON = 15;         // in a part's first byte: the count continues in the next bytes
const int TABLE_BITS = 16;            // the packer remembers 65536 patterns: 256 KB of its own while it works

// a number that changes when any of the bytes does (FNV-1a, eight bytes at a step to be quick)
u64 check_of(const u8* bytes, size_t size) {
    u64 check = 1469598103934665603ull;
    size_t at = 0;
    for (; at + 8 <= size; at += 8) {
        u64 eight;
        memcpy(&eight, bytes + at, 8);
        check = (check ^ eight) * 1099511628211ull;
        check ^= check >> 29;   // lets the high bits of each eight reach the low ones too
    }
    for (; at < size; at++) check = (check ^ bytes[at]) * 1099511628211ull;
    return check;
}

// the place in the packer's table for the four bytes at `at`: there it keeps where it last saw such four
u32 pattern_slot(const u8* at) {
    u32 four;
    memcpy(&four, at, 4);
    return (four * 2654435761u) >> (32 - TABLE_BITS);
}

// a count of 15 or more: 15 went into the part's first byte, the rest follows in bytes of up to 255
void put_long_count(std::vector<u8>& out, size_t count) {
    if (count < COUNT_GOES_ON) return;
    size_t rest = count - COUNT_GOES_ON;
    while (rest >= 255) {
        out.push_back(255);
        rest -= 255;
    }
    out.push_back((u8)rest);
}

// one part: `taken` bytes as they are from `from`, then a copy of `copied` bytes from `back` bytes before (0: none)
void put_part(std::vector<u8>& out, const u8* from, size_t taken, size_t copied, size_t back) {
    const size_t copy_count = copied ? copied - SHORTEST_COPY : 0;
    const u32 high = taken < COUNT_GOES_ON ? (u32)taken : COUNT_GOES_ON;
    const u32 low = copy_count < COUNT_GOES_ON ? (u32)copy_count : COUNT_GOES_ON;
    out.push_back((u8)(high << 4 | low));
    put_long_count(out, taken);
    out.insert(out.end(), from, from + taken);
    if (!copied) return;
    out.push_back((u8)(back & 255));
    out.push_back((u8)(back >> 8));
    put_long_count(out, copy_count);
}

// reads a count that began as `first` in a part's first byte; false when the bytes end inside it
bool get_count(const std::vector<u8>& in, size_t& at, u32 first, size_t& count) {
    count = first;
    if (first < COUNT_GOES_ON) return true;
    for (;;) {
        if (at >= in.size()) return false;
        const u8 more = in[at++];
        count += more;
        if (more != 255) return true;
    }
}
}

std::vector<u8> pack_bytes(const std::vector<u8>& plain) {
    std::vector<u8> out(HEAD_SIZE);
    const u64 length = plain.size();
    memcpy(out.data(), HEAD, sizeof HEAD);
    memcpy(out.data() + LENGTH_AT, &length, sizeof length);

    const u8* const bytes = plain.data();
    const size_t size = plain.size();
    std::vector<u32> last_seen((size_t)1 << TABLE_BITS, 0);   // position + 1 of a pattern, 0: never seen
    size_t at = 0;        // the byte being looked at
    size_t pending = 0;   // the first byte not yet written to a part
    while (at + SHORTEST_COPY <= size) {
        const u32 slot = pattern_slot(bytes + at);
        const size_t seen = last_seen[slot];
        last_seen[slot] = (u32)(at + 1);
        const size_t earlier = seen - 1;
        const bool same_four = seen != 0 && at - earlier <= FARTHEST_COPY && memcmp(bytes + earlier, bytes + at, SHORTEST_COPY) == 0;
        if (!same_four) {
            at++;
            continue;
        }
        size_t same = SHORTEST_COPY;
        while (at + same < size && bytes[earlier + same] == bytes[at + same]) same++;
        put_part(out, bytes + pending, at - pending, same, at - earlier);
        at += same;
        pending = at;
    }
    if (pending < size) put_part(out, bytes + pending, size - pending, 0, 0);
    const u64 check = check_of(out.data() + HEAD_SIZE, out.size() - HEAD_SIZE);
    memcpy(out.data() + CHECK_AT, &check, sizeof check);
    return out;
}

bool unpack_bytes(const std::vector<u8>& packed, std::vector<u8>& plain, size_t most) {
    plain.clear();
    if (packed.size() < HEAD_SIZE || memcmp(packed.data(), HEAD, sizeof HEAD) != 0) return false;
    u64 length, check;
    memcpy(&length, packed.data() + LENGTH_AT, sizeof length);
    memcpy(&check, packed.data() + CHECK_AT, sizeof check);
    if (length > most) return false;
    if (check != check_of(packed.data() + HEAD_SIZE, packed.size() - HEAD_SIZE)) return false;
    plain.resize((size_t)length);
    u8* const out = plain.data();
    const size_t size = plain.size();
    size_t written = 0;       // bytes of `plain` that are right so far
    size_t at = HEAD_SIZE;    // the next packed byte
    while (written < size) {
        if (at >= packed.size()) return false;
        const u8 first = packed[at++];
        size_t taken;
        if (!get_count(packed, at, first >> 4, taken)) return false;
        if (taken > packed.size() - at || taken > size - written) return false;
        memcpy(out + written, packed.data() + at, taken);
        written += taken;
        at += taken;
        if (written == size) break;   // the bytes end here: this part's copy was never written
        if (packed.size() - at < 2) return false;
        const size_t back = (size_t)packed[at] | (size_t)packed[at + 1] << 8;
        at += 2;
        size_t copy_count;
        if (!get_count(packed, at, first & 15, copy_count)) return false;
        const size_t copied = copy_count + SHORTEST_COPY;
        if (back == 0 || back > written || copied > size - written) return false;
        // byte by byte: a copy may run into the bytes it is itself writing (a long row of the same byte)
        for (size_t i = 0; i < copied; i++) out[written + i] = out[written + i - back];
        written += copied;
    }
    return at == packed.size();
}
