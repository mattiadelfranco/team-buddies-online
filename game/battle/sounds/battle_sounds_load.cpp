// battle_sounds_load.cpp - which sounds a battle needs, and in which order they are loaded.
//
// The disc has far more sounds than the console's sound chip had room for. So a battle asks what is in it, the units, the
// vehicles, the weapons and the map, marks the sounds that those make and loads them one after the other: the ones that
// every battle has, those of the vehicles, those of the weapons, and last the voices, until the room is used up. What
// asks for a sound later (battle_sounds.cpp) finds it by the tables that are filled here.
//
// Which voices found room is part of the rules: one that is not there draws no random number and shows no sign. That is why
// the order, the draws and the limit are the console's, on every machine.
#include "battle_sounds.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"
#include "game/battle/models/types.h"
#include "game/battle/weapons/weapon_set.h"
#include <algorithm>
#include <initializer_list>
#include <vector>

namespace {

using battle_storage::ForAWhile;
using maths::random_number;

// ---------------------------------------------------------------- what is marked, and the sounds that are loaded

// A byte for each thing of a sort, not 0: the battle has it, or needs it
class Marks {
public:
    Marks(u32 address, u32 count) : address_(address), count_(count) {}
    void clear() const { for (u32 which = 0; which < count_; which++) put(which, false); }
    void put(u32 which, bool wanted) const { mem_write8(address_ + which, wanted); }
    void add(u32 which) const { put(which, true); }
    void add(std::initializer_list<u32> list) const { for (const u32 which : list) add(which); }
    void add_from_to(u32 first, u32 last) const { for (u32 which = first; which <= last; which++) add(which); }
    void remove(std::initializer_list<u32> list) const { for (const u32 which : list) put(which, false); }
    bool has(u32 which) const { return mem_read8(address_ + which) != 0; }
    u32 count() const { return count_; }
    u32 at(u32 which) const { return address_ + which; }
    // How many are marked before this one: only those are loaded, so it is also how far on in the list this one is
    u32 before(u32 which) const {
        u32 marked = 0;
        for (u32 lower = 0; lower < which; lower++) marked += has(lower);
        return marked;
    }

private:
    u32 address_, count_;
};

const u32 LOADED_COUNT = ra(0x8004A630u);            // how many sounds have been loaded: the number of the next one
const u32 LAST_ADDRESS = ra(0x80047984u);            // where the last one that was tried came to in the sound chip's memory
constexpr u32 ROOM_ENDS = 0x78D98;                   // it found no room beyond this

u32 loaded_count() { return mem_read16(LOADED_COUNT); }
bool room_is_used_up() { return mem_read32(LAST_ADDRESS) > ROOM_ENDS; }

// -> one of the disc's files, by its number
u32 read_file(CPU* c, u32 number) { return shots::call_game(c, ra(0x8003D234u), number, battle_storage::ABOVE); }

// Loads a file of sounds: those that are marked, a byte each from `marks` on, 0: all of them -> how many the file has
constexpr u32 ALL = 0;
u32 load(CPU* c, u32 file, u32 marks) { return shots::call_game(c, ra(0x8003DC8Cu), file, marks); }

void forget_loaded_sounds() {
    const u32 LOADED_SOUNDS = ra(0x80049E60u);       // (loaded_sound)
    constexpr u32 PLACES = 100;
    for (u32 number = 0; number < PLACES; number++) {
        const u32 sound = LOADED_SOUNDS + number * loaded_sound::SIZE;
        loaded_sound::sample.set(sound, 0);
        loaded_sound::bytes.set(sound, 0);
        loaded_sound::pitch.set(sound, 0);
        loaded_sound::half_10.set(sound, 0);
    }
}

// No one has said anything yet
void forget_what_was_said() {
    const u32 SAID_AT = ra(0x80047988u), ANYTHING_SAID_AT = ra(0x8004A668u), SECONDS_NOW = ra(0x8004A65Cu);   // (battle_sounds.cpp)
    const u32 LAST_SPEAKER = ra(0x8004A63Cu), PHRASE_PLACE = ra(0x8004A660u);   // (battle_steps.cpp)
    const u32 CALLS_DRAWN = ra(0x8004A634u);         // (unit_voice.cpp)
    constexpr u32 LOADED_VOICES = 70, LONG_AGO = 32000, NO_ONE = 0xFFFF, LAST_PHRASE = 7, WHOLE_BAG = 5, TEAMS = 4;
    for (u32 voice = 0; voice < LOADED_VOICES; voice++) mem_write16(SAID_AT + 2 * voice, LONG_AGO);
    mem_write16(LAST_SPEAKER, NO_ONE);
    mem_write16(PHRASE_PLACE, LAST_PHRASE);
    mem_write16(ANYTHING_SAID_AT, mem_read16(SECONDS_NOW));
    for (u32 team = 0; team < TEAMS; team++) mem_write8(CALLS_DRAWN + team, WHOLE_BAG);
}

// ---------------------------------------------------------------- what the battle has

constexpr u32 UNIT_TYPES = 62, VOICES_OF_SET = 71;

struct Present {
    Marks weapons, vehicles, voices, units;          // voices: those that the battle needs
};

// The lists are memory of the game that goes back when all is loaded; where they are stays written
Marks list_in_memory(u32 pointer, u32 count) {
    const u32 list = battle_storage::take(count, battle_storage::ABOVE);
    mem_write32(pointer, list);
    return Marks(list, count);
}

Present make_lists() {
    const Marks weapons = list_in_memory(ra(0x80049E50u), types::WEAPONS);
    const Marks vehicles = list_in_memory(ra(0x80049E54u), VEHICLES_DISC);
    const Marks voices = list_in_memory(ra(0x80049E5Cu), VOICES_OF_SET);
    const Marks units = list_in_memory(ra(0x80049E58u), UNIT_TYPES);
    return {weapons, vehicles, voices, units};
}

// The crates of this battle can give a Buddy
bool crates_give_buddies() {
    const u32 TOYS_OF_BATTLE = ra(0x8011A328u);      // -> each (toy), 0 none
    constexpr u32 TOYS = 18;
    for (u32 place = 0; place < TOYS + battle_toys_more(); place++) {
        const u32 given = mem_read32(battle_toy(TOYS_OF_BATTLE + 4 * place));
        if (given && toy::kind(given) == toy::BUDDY && toy::number(given) == unit_type::BUDDY) return true;
    }
    return false;
}

void mark_what_is_there(const Present& present) {
    const u32 UNIT_TABLE = ra(0x80119B00u);          // -> each type (unit_type), 0: not in this battle
    for (u32 type = 0; type < UNIT_TYPES; type++) present.units.put(type, mem_read32(UNIT_TABLE + 4 * type) != 0);
    for (u32 number = 0; number < VEHICLES_DISC; number++) present.vehicles.put(number, types::vehicle_type_of(number) != 0);
    for (u32 number = 0; number < types::WEAPONS; number++) present.weapons.put(number, types::weapon_type_of(number) != 0);
    if (!crates_give_buddies()) present.units.put(unit_type::BUDDY, false);
}

// ---------------------------------------------------------------- the sounds of every battle

const u32 SOUND_ON = ra(0x8004A640u), SOUND_OFF = ra(0x8004A664u);   // s16: the sounds of this level (mode_objects.cpp)

struct SoundsOfMap { u32 map; s16 on, off; bool third; };            // third: and the one after them
constexpr SoundsOfMap SOUNDS_OF_MAPS[] = {
    {1, 36, 37, true}, {45, 36, 37, true}, {19, 34, 34, false}, {29, 34, 34, false}, {37, 34, 34, false}, {7, 32, 33, false}, {36, 32, 33, false}};

void mark_sounds_of_map(const Marks& wanted) {
    s16 on = -1, off = -1;
    for (const SoundsOfMap& its : SOUNDS_OF_MAPS) {
        if (its.map != setup::map(MATCH_SETUP)) continue;
        on = its.on;
        off = its.off;
        wanted.add({(u32)on, (u32)off});
        if (its.third) wanted.add((u32)off + 1);
    }
    mem_write16(SOUND_ON, (u16)on);
    mem_write16(SOUND_OFF, (u16)off);
}

void load_general(CPU* c, const Present& present) {
    const u32 PLACE_OF_SOUND = ra(0x80047C88u);      // a byte for each: which loaded sound it is
    constexpr u32 SOUNDS = 42, IN_EVERY_BATTLE = 32, FILE = 424, SECOND_FILE = 425, FIRST_OF_SECOND = 27;
    constexpr u32 LESSON_MAP = 32, UNIT_WITH_SOUND = 3, VEHICLE_WITH_SOUND = 81;
    constexpr u32 STACK_BYTES = 48;                   // whole words
    const StackRoom room(c, STACK_BYTES);
    const Marks wanted(room.address(), SOUNDS);
    wanted.clear();
    wanted.add_from_to(0, IN_EVERY_BATTLE - 1);
    mark_sounds_of_map(wanted);
    if (present.vehicles.has(VEHICLE_WITH_SOUND)) wanted.add(39);
    if (present.units.has(UNIT_WITH_SOUND)) wanted.add(40);
    if (setup::map(MATCH_SETUP) == LESSON_MAP) wanted.add(41);
    for (u32 which = 0; which < SOUNDS; which++) mem_write8(PLACE_OF_SOUND + which, (u8)wanted.before(which));
    load(c, FILE, wanted.at(0));
    load(c, SECOND_FILE, wanted.at(FIRST_OF_SECOND));
}

// ---------------------------------------------------------------- the sounds of vehicles

void mark_sounds_of_vehicle(const Marks& wanted, u32 number) {
    enum : u32 { BUS = 73, TANDEM_PLANE = 74, MECH_WALKER = 26, SECOND_WALKER = 81, THIRD_WALKER = 83 };
    enum : u32 { GUN = 10, FIRST_STEP = 12, LAST_STEP = 14, OF_BUS = 18, OF_PLANE = 19, SECOND_OF_PLANE = 20 };
    const u32 type = types::vehicle_type_of(number);
    if (!type) return;
    if (vehicle_type::gun_part(type) >= 0) wanted.add(GUN);
    if (vehicle_type::engine_sound(type) >= 0) wanted.add((u32)vehicle_type::engine_sound(type));
    switch (vehicle_like(number)) {                  // one that a set adds sounds like the one it is made from
    case BUS: wanted.add(OF_BUS); break;
    case TANDEM_PLANE: wanted.add({OF_PLANE, SECOND_OF_PLANE}); break;
    case MECH_WALKER: case SECOND_WALKER: case THIRD_WALKER: wanted.add_from_to(FIRST_STEP, LAST_STEP); break;
    }
}

void load_of_vehicles(CPU* c) {
    constexpr u32 SOUNDS = 22, IN_EVERY_BATTLE = 10, OF_BALL = 20, FILE = 426;
    const Marks wanted(ra(0x80047CB4u), SOUNDS);
    wanted.clear();
    wanted.add(IN_EVERY_BATTLE);
    for (u32 number = 0; number < vehicle_count(); number++) mark_sounds_of_vehicle(wanted, number);
    if (setup::has(MATCH_SETUP, battle_trait::BALL)) wanted.add(OF_BALL);
    const u32 first = loaded_count();
    load(c, FILE, wanted.at(0));

    // From now on the same bytes say which loaded sound each of them is
    u32 number = first;
    for (u32 which = 0; which < SOUNDS; which++) {
        const bool is_loaded = wanted.has(which);
        mem_write8(wanted.at(which), (u8)number);
        number += is_loaded;
    }
}

// ---------------------------------------------------------------- the sounds of weapons

struct Quieter { u32 group; sounds::WeaponSound sound; u8 share; };  // than the others, or louder

void set_loudness_of_weapons() {
    using namespace sounds;
    const u32 WEAPON_LOUDNESS = ra(0x80047AC8u);     // five bytes for each group, of 128
    constexpr u8 USUAL[] = {128, 64, 128, 128, 128};
    constexpr Quieter OTHERS[] = {{0, SHOT, 64}, {1, HIT, 64}, {4, HIT, 64}, {7, HIT, 64}, {8, HIT, 27}, {10, SHOT, 85}, {10, HIT, 65},
                                  {14, SHOT, 200}, {18, SHOT, 85}, {18, HIT, 64}, {22, SHOT, 85}, {22, HIT, 64}, {46, HIT, 65}};
    constexpr u32 SOUNDS = (u32)std::size(USUAL);
    for (u32 group = 0; group < types::WEAPONS; group++)
        for (u32 which = 0; which < SOUNDS; which++) mem_write8(WEAPON_LOUDNESS + group * SOUNDS + which, USUAL[which]);
    for (const Quieter& its : OTHERS) mem_write8(WEAPON_LOUDNESS + its.group * SOUNDS + its.sound, its.share);
}

void load_of_weapons(CPU* c, const Marks& weapons) {
    const u32 GROUP_OF_WEAPON = ra(0x80047890u);     // a byte for each weapon: whose sounds it has
    const u32 WEAPON_SOUNDS = ra(0x80047A14u);       // (weapon_sounds)
    constexpr u32 FILE_OF_GROUPS = 22, FIRST_FILE = 427;
    for (u32 number = 0; number < weapons.count(); number++)
        if (weapons.has(number)) weapons.add(mem_read8(GROUP_OF_WEAPON + weapon_set_sounds_of(number)));

    {
        const ForAWhile while_loading;
        const u32 has_sounds = read_file(c, FILE_OF_GROUPS);   // a byte for each group
        for (u32 group = 0; group < weapons.count(); group++) {
            const u32 its_sounds = WEAPON_SOUNDS + group * weapon_sounds::SIZE;
            weapon_sounds::first.set(its_sounds, (u8)loaded_count());
            weapon_sounds::has.set(its_sounds, mem_read8(has_sounds + group));
            if (weapons.has(group) && weapon_sounds::has(its_sounds)) load(c, FIRST_FILE + group, ALL);
        }
    }
    set_loudness_of_weapons();
}

// ---------------------------------------------------------------- the voices

const u32 VOICE_SET_OF = ra(0x8004880Cu);            // s16 for each speaker: which set of voices it has, below 0 none
constexpr u32 SPEAKERS = 70, FIRST_PEOPLE = UNIT_TYPES;   // the types of unit, then the peoples
constexpr u32 SETS_AT_ONCE = 10;                     // there is no room for more
constexpr s16 NO_VOICE = -1;

s16 set_of(u32 speaker) { return (s16)mem_read16(VOICE_SET_OF + 2 * speaker); }
void give_set(u32 speaker, s16 set) { mem_write16(VOICE_SET_OF + 2 * speaker, (u16)set); }

// In a battle of teams that players set up the peoples speak, and these types not
bool has_voice_of_its_type(u32 type) {
    constexpr u32 FIRST_GHOST = 36, LAST_GHOST = 43, FIRST_THAT_IS_NO_MEMBER = 6, SPECIES[] = {31, 33};
    if (type >= FIRST_GHOST && type <= LAST_GHOST) return false;   // a ghost speaks as the living do
    return !setup::versus(MATCH_SETUP) || (type >= FIRST_THAT_IS_NO_MEMBER && !types::is_in(SPECIES, type));
}

// The teams whose colour is known while the battle is loaded, the first four
template <class Look> void each_team(Look look) {
    const u32 teams = std::min<u32>(setup::teams(MATCH_SETUP), setup::colours.count);
    for (u32 number = 0; number < teams; number++) look(sounds::people_of_colour(setup::colours(MATCH_SETUP, number)));
}

void choose_speakers(const Marks& units) {
    s16 sets = 0;
    for (u32 speaker = 0; speaker < SPEAKERS; speaker++) give_set(speaker, NO_VOICE);
    for (u32 type = 0; type < UNIT_TYPES; type++)
        if (units.has(type) && has_voice_of_its_type(type)) give_set(type, sets++);
    if (setup::versus(MATCH_SETUP)) each_team([&](u32 people) { give_set(FIRST_PEOPLE + people, sets++); });
}

void mark_voices(const Present& present) {
    constexpr u32 BOAST_OF[] = {14, 16, 17, 18, 19, 15};   // by voice_of_shot: what is said of a hit
    constexpr u32 FIRST_NAME = 6;                          // the peoples' names
    constexpr u32 QUIET_MAP = 30;
    present.voices.clear();
    for (u32 number = 0; number < types::WEAPONS; number++)
        if (present.weapons.has(number)) present.voices.add(BOAST_OF[sounds::voice_of_shot(weapon_type::shot(types::weapon_type_of(number)))]);
    present.voices.add_from_to(0, 4);
    present.voices.add_from_to(21, 25);
    present.voices.add_from_to(31, 47);
    present.voices.add_from_to(49, 70);
    each_team([&](u32 people) { present.voices.add(FIRST_NAME + people); });
    if (setup::map(MATCH_SETUP) == QUIET_MAP) present.voices.remove({22, 23, 33, 35, 36, 37, 38, 39, 55});
}

// Two teams of one people have one set, and the number of the other is not used: the sets are numbered again
void number_sets_again() {
    s16 sets = 0;
    for (u32 speaker = 0; speaker < SPEAKERS; speaker++)
        if (set_of(speaker) != NO_VOICE) give_set(speaker, sets < (s16)SETS_AT_ONCE ? sets++ : NO_VOICE);
}

// Each voice is on the disc in several variants. The files of a set have them all, voice after voice
struct VoiceSet {
    u32 file;                                        // the next file to load
    u32 marks;                                       // where the marks of its variants begin, a byte each
    std::vector<u32> voice_of;                       // for each variant: of which voice it is one
    u32 done = 0;                                    // so many variants were in the files before
    bool is_complete() const { return done >= voice_of.size(); }
};

// The disc's list of the voices in a language
namespace voice_list {
constexpr Fields<u16> first_file{0, SPEAKERS};
constexpr u32 VARIANTS = 140, HABITS = 5110, HABIT_BYTES = 284;      // where they begin: how many variants each voice has; voice_habit
u32 variants(u32 list, u32 speaker, u32 voice) { return mem_read8(list + VARIANTS + speaker * VOICES_OF_SET + voice); }
}

struct Language { u32 list, first_file; };
constexpr Language LANGUAGES[] = {{19, 23}, {20, 136}, {21, 282}};
Language spoken_language() {
    const u32 OPTIONS = ra(0x8004A9C4u);             // (options)
    return LANGUAGES[std::min<u32>(options::language(OPTIONS), (u32)std::size(LANGUAGES) - 1)];
}

void keep_list(u32 list) {
    const u32 FIRST_FILES = ra(0x800489BCu), VOICE_HABITS = ra(0x80048898u);
    for (u32 at = 0; at < voice_list::HABIT_BYTES; at++) mem_write8(VOICE_HABITS + at, mem_read8(list + voice_list::HABITS + at));
    for (u32 speaker = 0; speaker < SPEAKERS; speaker++) mem_write16(FIRST_FILES + 2 * speaker, voice_list::first_file(list, speaker));
}

std::vector<VoiceSet> list_sets(u32 list, u32 first_file) {
    std::vector<VoiceSet> sets;
    for (u32 speaker = 0; speaker < SPEAKERS; speaker++) {
        if (set_of(speaker) == NO_VOICE) continue;
        VoiceSet set{first_file + voice_list::first_file(list, speaker), 0, {}};
        for (u32 voice = 0; voice < VOICES_OF_SET; voice++)
            set.voice_of.insert(set.voice_of.end(), voice_list::variants(list, speaker, voice), voice);
        sets.push_back(std::move(set));
    }
    return sets;
}

// One variant of each voice for the whole battle. It is drawn for a voice that the battle does not need too
void choose_variants(std::vector<VoiceSet>& sets, const Marks& wanted) {
    constexpr u32 PART = 0x3FF, PARTS_SHIFT = 10;
    u32 count = 0;
    for (const VoiceSet& set : sets) count += (u32)set.voice_of.size();
    u32 marks = battle_storage::take(count, battle_storage::ABOVE);
    Marks(marks, count).clear();
    for (VoiceSet& set : sets) {
        set.marks = marks;
        for (u32 first = 0; first < set.voice_of.size();) {
            const u32 voice = set.voice_of[first];
            const u32 variants = (u32)std::count(set.voice_of.begin() + first, set.voice_of.end(), voice);
            const u32 chosen = (random_number() & PART) * variants >> PARTS_SHIFT;
            mem_write8(marks + first + chosen, wanted.has(voice));
            first += variants;
        }
        marks += (u32)set.voice_of.size();
    }
}

// The next file of a set. The voices in it are numbered whether they found room or not (voice_of_set::is_loaded)
void load_next_file(CPU* c, VoiceSet& set, u32 voices, u32& number) {
    const u32 variants = load(c, set.file++, set.marks + set.done);
    const u32 end = std::min(set.done + variants, (u32)set.voice_of.size());
    for (u32 variant = set.done; variant < end; variant++) {
        if (!mem_read8(set.marks + variant)) continue;
        const u32 voice = voices + set.voice_of[variant] * voice_of_set::SIZE;
        voice_of_set::number.set(voice, (u16)number++);
        voice_of_set::is_loaded.set(voice, 1);
    }
    set.done += variants;
}

// A file of each set in turn, so that all of them have some voices when the room is used up
void load_files(CPU* c, std::vector<VoiceSet>& sets) {
    const u32 VOICES = ra(0x80047CCCu);              // for each set all the voices (voice_of_set)
    constexpr u32 BYTES_OF_SET = voice_of_set::COUNT * voice_of_set::SIZE;
    for (u32 at = 0; at < SETS_AT_ONCE * BYTES_OF_SET; at += sizeof(u32)) mem_write32(VOICES + at, 0);
    u32 number = loaded_count();
    for (bool any = true; any;) {
        any = false;
        for (u32 set = 0; set < sets.size(); set++) {
            if (sets[set].is_complete()) continue;
            any = true;
            load_next_file(c, sets[set], VOICES + set * BYTES_OF_SET, number);
            if (room_is_used_up()) return;
        }
    }
}

void load_voices(CPU* c, const Marks& wanted) {
    const u32 FIRST_VOICE = ra(0x8004A674u);         // u16: the number of the first loaded sound that is a voice
    const ForAWhile while_loading;
    number_sets_again();
    mem_write16(FIRST_VOICE, (u16)loaded_count());
    const Language language = spoken_language();
    const u32 list = read_file(c, language.list);
    keep_list(list);
    std::vector<VoiceSet> sets = list_sets(list, language.first_file);
    choose_variants(sets, wanted);
    load_files(c, sets);
}

}  // namespace

// SYS 8003DA74 (): a battle's sounds are loaded, and none is being played yet
void sounds_load(CPU* c) {
    const ForAWhile while_loading;
    const Present present = make_lists();
    forget_loaded_sounds();
    forget_what_was_said();
    mark_what_is_there(present);
    choose_speakers(present.units);
    mark_voices(present);
    load_general(c, present);
    load_of_vehicles(c);
    load_of_weapons(c, present.weapons);
    load_voices(c, present.voices);
    sounds_clear(c);
    sounds_prepare(c);
}
