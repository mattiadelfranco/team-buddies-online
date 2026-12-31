// species_types.h - what each species of unit does in its own way: things.h, behaviours.h. A Buddy, an animal or another unit the
// level places gets its species from its type as it is made (species_new.cpp). What they do is in unit_*.cpp and species_*.cpp.
#pragma once
#include "game/battle/memory/things.h"
#include <vector>

// What all that walk and think have in common. A record is of this very type while it is being made, and as it ends.
struct Unit : ArmedThing {
    using ArmedThing::ArmedThing;
    void end(CPU* c, u32 one, bool free_its_place) const override;
    void forget(CPU* c, u32 one, u32 gone) const override;
    ThingKind kind(CPU*, u32) const override { return KIND_UNIT; }
    u32 sort(CPU*, u32) const override { return thing::ANIMAL; }
    bool stands_alone(CPU*, u32 one) const override { return !unit::vehicle(one); }
    void be_hit(CPU* c, u32 one, u32 by) const override;
    bool lose_life(CPU* c, u32 one, u32 how_much) const override;
    u32 warmth_kept(CPU* c, u32 one) const override;
    bool hidden_from(u32 one, u32 who, bool even_laden) const override;

    virtual void turn(CPU* c, u32 one) const;                           // all it does in a step of the rules
    virtual void die(CPU*, u32) const {}                                // it begins to
    virtual void dying_step(CPU* c, u32 one) const;                     // and goes on with it
    virtual void hurt_step(CPU* c, u32 one) const;                      // a step after it was hurt
    virtual bool arrive(CPU*, u32) const { return true; }               // a step of its way into the battle. -> it is in it

    virtual void new_picture(u32 one) const;                            // it is made anew, as its type now has it
    virtual void find_bones(u32 one) const;                             // in the new picture
    virtual void idle_move(u32 one) const;                              // it chooses one
    virtual u32 say(CPU* c, u32 one, u32 sound, u32 loudness, u32 place = 0) const;    // -> the sound, 0: it says nothing

    virtual void steer(u32 one) const;                                  // it walks where it looks,
    virtual void sidestep(u32 one) const;                               // or looks elsewhere as it walks,
    virtual void no_push(u32 one) const;                                // or stands
    virtual u32 hop(CPU* c, u32 one) const;                             // it jumps. -> which move its legs do (activity)
    virtual void aim(u32 one, bool keeps_facing) const;
    virtual u32 strike(CPU* c, u32 one) const;                          // -> which move it strikes with (activity), 0 none
    virtual bool take_order(CPU* c, u32 one, u32 giver, u32 order, u32 vote) const;   // -> it does what it is told

    virtual bool lift(CPU*, u32) const { return false; }                // the crate in front of it. -> it has it, or has done with it
    virtual void hold_load(CPU* c, u32 one) const;                      // what it carries goes along with its hands
    virtual u32 put_down(CPU*, u32) const { return 0; }                 // -> how high that came to be, for the move of its arms
    virtual bool open_crate(CPU*, u32) const { return false; }          // or whatever else it does with the one in front of it
};

const Unit& type_of_unit(u32 one);

namespace species {

extern const Unit& ANY_UNIT;
// ---- those of the teams
extern const Unit& BUDDY;
extern const Unit& COMMANDO;
extern const Unit& CYBORG;
extern const Unit& NINJA;
extern const Unit& MEDIC;
extern const Unit& SNEAK;
extern const Unit& SUPERBUDDY;
extern const Unit& GHOST;                      // comes in place of a team's last Buddy
// ---- on four legs
extern const Unit& QUADRUPED;                  // before it is one of these two:
extern const Unit& KICKER;
extern const Unit& PACK_ANIMAL;
// ---- on two, people too
extern const Unit& BIPED;
extern const Unit& PUNCHER;
extern const Unit& CAREFUL_PUNCHER;
extern const Unit& HOUSE_ANIMAL;               // lives in a house of the level
extern const Unit& FIGHTER;

const std::vector<const Unit*>& types();

} // namespace species
