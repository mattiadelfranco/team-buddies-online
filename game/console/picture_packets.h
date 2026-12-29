// picture_packets.h - drawing with the console's graphics chip: packets written into the picture that is being put together
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"

const u32 PICTURE = ra(0x80042F50u);                 // -> namespace picture
// A view's packets are kept by how far away they are; here the nearest, over the whole scene
const u32 NEAREST_DRAWN_LAST = ra(0x8004B420u);      // -> the packet that came first,
const u32 NEAREST_DRAWN_FIRST = NEAREST_DRAWN_LAST + 4;   // and the newest, 0 none yet

constexpr u32 DISTANCES = 2048, DISTANCE_SIZE = 8;   // the lists of the others, farther and farther, follow in the same way
constexpr u32 PACKET_ADDRESS = 0xFFFFFF;             // the part of a packet's first word that says which is next; over it, how long it is

// A packet has a word that links it to the next, then its content. -> where it was written
template <u32 WORDS> u32 write_packet(const u32 (&content)[WORDS]) {
    const u32 the_picture = mem_read32(PICTURE), packet = picture::next_packet(the_picture);
    picture::packets.set(the_picture, picture::packets(the_picture) + 1);
    picture::next_packet.set(the_picture, packet + (WORDS + 1) * 4);
    for (u32 i = 0; i < WORDS; i++) mem_write32(packet + 4 + i * 4, content[i]);
    return packet;
}

// Before the others of the picture's front
template <u32 WORDS> void draw_in_front(const u32 (&content)[WORDS]) {
    const u32 packet = write_packet(content);
    const u32 front = picture::front(mem_read32(PICTURE)), first = mem_read32(front);
    mem_write32(packet, (first & PACKET_ADDRESS) | WORDS << 24);
    mem_write32(front, (first & ~PACKET_ADDRESS) | packet);
}

// In the scene of the view that is being drawn, so far away: over what is farther, below what was drawn there until now
template <u32 WORDS> void draw_in_scene(u32 distance, const u32 (&content)[WORDS]) {
    const u32 its_last = NEAREST_DRAWN_LAST + distance * DISTANCE_SIZE, its_first = NEAREST_DRAWN_FIRST + distance * DISTANCE_SIZE;
    const u32 packet = write_packet(content), first = mem_read32(its_first);
    if (!first) mem_write32(its_last, packet);
    mem_write32(packet, first | WORDS << 24);
    mem_write32(its_first, packet);
}
template <u32 WORDS> void draw_over_scene(const u32 (&content)[WORDS]) { draw_in_scene(0, content); }
template <u32 WORDS> void draw_before_scene(const u32 (&content)[WORDS]) { draw_in_scene(DISTANCES - 1, content); }

// A view's scene has no packets yet
inline void begin_scene_packets() {
    for (u32 distance = 0; distance < DISTANCES; distance++) mem_write32(NEAREST_DRAWN_FIRST + distance * DISTANCE_SIZE, 0);
}

// The view is done: its packets, the farthest first, go behind the first packet of the picture's front
inline void put_scene_in_picture() {
    const auto link = [](u32 packet, u32 next) { mem_write32(packet, (mem_read32(packet) & ~PACKET_ADDRESS) | (next & PACKET_ADDRESS)); };
    u32 last = picture::front(mem_read32(PICTURE)) + 4;
    const u32 after_scene = mem_read32(last);
    for (u32 distance = DISTANCES; distance-- > 0;) {
        const u32 first = mem_read32(NEAREST_DRAWN_FIRST + distance * DISTANCE_SIZE);
        if (!first) continue;
        link(last, first);
        last = mem_read32(NEAREST_DRAWN_LAST + distance * DISTANCE_SIZE);
    }
    link(last, after_scene);
}
