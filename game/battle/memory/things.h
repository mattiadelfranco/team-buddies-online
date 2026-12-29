// things.h - what every thing of a battle (a unit, a crate, a vehicle, a weapon, a shot, an item, scenery...) can be asked, and
// does in the way of its type. behaviours.h says how the types work; what only units or only shots do is in a class of
// theirs, made from this one, in the folder of the family.
#pragma once
#include "game/battle/memory/behaviours.h"
#include "game/battle/memory/game_records.h"

// What can watch others and is told when one of them is no more: every thing, and also a mind, an area or a rule
struct Observer : Behaviour {
    using Behaviour::Behaviour;
    virtual void end(CPU* c, u32 one, bool free_memory) const = 0;      // it is no more; its memory may go with that of others
    virtual void forget(CPU* c, u32 one, u32 gone) const = 0;
};

// Most types do most of this in the same way (things.cpp); each says what it is and what warmth it keeps
struct Thing : Observer {
    using Observer::Observer;
    void end(CPU* c, u32 one, bool free_memory) const override;
    void forget(CPU* c, u32 one, u32 gone) const override;
    virtual ThingKind kind(CPU* c, u32 one) const = 0;
    virtual u32 sort(CPU* c, u32 one) const = 0;                        // a thing::Sort, 0 for one the computer has no use for
    virtual bool stands_alone(CPU* c, u32 one) const;                   // false: something carries it, and turns it
    virtual void leave_battle(CPU* c, u32 one) const;                   // no one sees it or watches it any more
    virtual void be_hit(CPU* c, u32 one, u32 by) const;                 // by a shot, or by what ran into it
    virtual void point_out(CPU* c, u32 one, u32 order, u32 steps) const;  // an order is about it: it flashes that much longer
    virtual bool lose_life(CPU* c, u32 one, u32 how_much) const;        // -> that was all it had left
    virtual u32 warmth_kept(CPU* c, u32 one) const = 0;                 // how much of its warmth it keeps in a step
};

// What can have a weapon: a unit or a vehicle
struct ArmedThing : Thing {
    using Thing::Thing;
    virtual void use_ammunition(u32 one, u32 used) const;
    virtual bool hidden_from(u32 one, u32 who, bool even_laden) const;  // who: a unit, 0 anyone. even_laden: whatever it carries
};

// What watches or is watched before it is anything else, and again once it has ended
extern const Observer& BARE;
// What a record is before it is of a type, and what an armed one is again as it ends: no one asks it what it is
extern const Thing& ANY_THING;
extern const ArmedThing& ANY_ARMED;

const Thing& type_of_thing(u32 one);
const ArmedThing& type_of_armed(u32 one);
const Observer& type_of_observer(u32 one);

inline ThingKind kind_of(CPU* c, u32 one) { return type_of_thing(one).kind(c, one); }

// Is it a unit of a team, and not one that the level placed?
inline bool is_teams_buddy(CPU* c, u32 one) { return type_of_thing(one).sort(c, one) == thing::UNIT; }
