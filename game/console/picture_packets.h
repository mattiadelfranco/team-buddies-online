// picture_packets.h - drawing with the console's graphics chip: packets written into the picture that is being put together
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"

const u32 PICTURE = ra(0x80042F50u);                 // -> namespace picture
// A view's packets are kept by how far away they are; here the nearest, over the whole scene
const u32 NEAREST_DRAWN_LAST = ra(0x8004B420u);      // -> the packet that came first,
const u32 NEAREST_DRAWN_FIRST = NEAREST_DRAWN_LAST + 4;   // and the newest, 0 none yet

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
    constexpr u32 ADDRESS = 0xFFFFFF;
    const u32 packet = write_packet(content);
    const u32 front = picture::front(mem_read32(PICTURE)), first = mem_read32(front);
    mem_write32(packet, (first & ADDRESS) | WORDS << 24);
    mem_write32(front, (first & ~ADDRESS) | packet);
}

// Over the scene of the view that is being drawn, below what was drawn there until now
template <u32 WORDS> void draw_over_scene(const u32 (&content)[WORDS]) {
    const u32 packet = write_packet(content), first = mem_read32(NEAREST_DRAWN_FIRST);
    if (!first) mem_write32(NEAREST_DRAWN_LAST, packet);
    mem_write32(packet, first | WORDS << 24);
    mem_write32(NEAREST_DRAWN_FIRST, packet);
}
