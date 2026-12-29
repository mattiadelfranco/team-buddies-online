// messages.cpp - which line stands at the foot of the screen in a battle, and which comes after it.
#include "messages.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "shared/team_colours.h"

namespace {

const u32 SHOWN = ra(0x800C0498u), NEXT = ra(0x800C049Cu);   // the number of each and one more, 0 none
const u32 SINCE = ra(0x800C045Cu);                   // the battle's clock when the first was put there
const u32 BATTLE_CLOCK = ra(0x800C048Cu);            // in steps
const u32 BOX = ra(0x800C0454u), SCREEN = ra(0x8004905Cu);   // screen_box: where it is, and the whole screen

}  // namespace

void messages::begin() {
    constexpr s32 FROM_SIDE = 48, FROM_TOP = 192, WIDE = 528, HIGH = 32;
    mem_write32(SHOWN, 0);
    mem_write32(NEXT, 0);
    screen_box::left.set(BOX, (s16)(screen_box::left(SCREEN) + FROM_SIDE));
    screen_box::top.set(BOX, (s16)(screen_box::top(SCREEN) + FROM_TOP));
    screen_box::wide.set(BOX, WIDE);                 // not from the screen's own width, which is set later in the loading
    screen_box::high.set(BOX, HIGH);
}

void messages::step() {
    constexpr u32 STEPS_A_SECOND = 25, STAYS = 3 * STEPS_A_SECOND;
    const u32 clock = mem_read32(BATTLE_CLOCK), next = mem_read32(NEXT);
    const bool changes = mem_read32(SHOWN) ? clock - mem_read32(SINCE) > STAYS : next != 0;
    if (!changes) return;
    mem_write32(SHOWN, next);
    mem_write32(NEXT, 0);
    mem_write32(SINCE, clock);
}

void messages::tell(u32 number) { mem_write32(NEXT, number + 1); }

void messages::tell_at_once(u32 number) {
    mem_write32(SHOWN, number + 1);
    mem_write32(SINCE, mem_read32(BATTLE_CLOCK));
}

u32 messages::shown() { return mem_read32(SHOWN) - 1; }

u32 messages::base_destroyed(u32 colour) {
    return team_colours::is_of_port((int)colour) ? BASE_OF_FIRST_PORT_COLOUR + colour - team_colours::FIRST_OF_PORT : BASE_OF_FIRST_COLOUR + colour;
}
