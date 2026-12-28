// battle_models.cpp - the rewrite's battle family: what the things of a battle look like is read from the disc. Each type of
// unit, of weapon and of vehicle has a file of several parts, in this order:
//   .TIM  pictures that the models after them have on
//   .ICO  the picture that stands for it over a pile of crates
//   .LOD  models: the first is the thing itself. After it come a weapon's or a vehicle's shots, or what a unit holds in some moves
//   .PAD  poses (pose_file)
// Only what the battle can have is read: its types of unit, what the crates can give, what stands on the map.
//
// Things do not say a model but what they are, as its kind (model_kind) and which one of that kind. A row for each kind
// has the numbers of the models, and each model that is read is put there (lists_models.cpp).
#include "battle_parts.h"
#include "models.h"
#include "types.h"

namespace battle_files {
namespace {

using types::shot_type_of, types::weapon_type_of;

const u32 ROUTINE_GO_ON_WITH_BAR = ra(0x8003B19Cu);  // (how much further)

// ---------------------------------------------------------------- the rows of the models
const u32 MODELS = ra(0x800BE0E4u);                  // -> each model, by its number
const u32 ROUTINE_MAKE_ROW = ra(0x800AD8B8u);        // (model_kind, how many of it there are)
const u32 ROUTINE_FILL_ROW = ra(0x800AD934u);        // (model_kind, which of it, a model's name): it is drawn as that model
const u32 ROUTINE_COPY_MODEL = ra(0x800AD51Cu);      // (a model's number, a picture) -> the number of its copy with that picture on
const u32 PICTURES = ra(0x80049964u);                // the battle's pictures (named_picture)

void draw_as(CPU* c, u32 kind, u32 which, u32 model) { call_game(c, ROUTINE_FILL_ROW, kind, which, mem_read32(MODELS + model * 4) + model::NAME); }

// ---------------------------------------------------------------- what is held in some moves
// What units hold only while they move in a certain way: the binoculars of who looks about, and one thing at most of each type
const u32 HELD_COUNT = ra(0x800C044Eu);              // u16
const u32 BINOCULARS = ra(0x80119AFCu), NAME_OF_BINOCULARS = ra(0x80053FD4u);   // -> a figure; TOY_BINOS
const u32 ROUTINE_NEW_FIGURE = ra(0x800ADA68u), ROUTINE_SET_MODEL = ra(0x800ADAD8u);   // (figure, model_kind, which of it)

u32 figure_of_held(CPU* c, u32 which) {
    const u32 made = call_game(c, ROUTINE_NEW_FIGURE);
    figure::model.set(made, 0);
    figure::bones.set(made, 0);
    call_game(c, ROUTINE_SET_MODEL, made, model_kind::HELD_IN_MOVES, which);
    return made;
}

// ---------------------------------------------------------------- the poses
const u32 LAST_UNIT_POSES = ra(0x800BCB20u), OTHER_WEAPON_POSES = ra(0x800BCB28u);   // as FIRST_UNIT_POSES; nothing is known to read the second
const u32 POSE_FILE_COUNT = ra(0x800BE728u), POSE_FILES = ra(0x800BFFECu);           // -> each of them
const u32 POSES_OF_WALKERS = ra(0x8011A518u), POSES_OF_BOSS = ra(0x8011A51Cu);       // -> those of the vehicles that walk
const u32 ROUTINE_KEEP_POSES = ra(0x800ADC3Cu);      // (a pose file, its bytes) -> where it is until the battle ends
constexpr s32 NOT_YET = -1;

void keep_poses(CPU* c, u32 place, const FilePart& part) {
    if (!mem_read32(place)) mem_write32(place, call_game(c, ROUTINE_KEEP_POSES, part.at, pose_file::bytes(part.at)));
}

// ---------------------------------------------------------------- a unit
// These look like no other. All the rest have the first one's model with their own picture on it
constexpr u32 OWN_BODIES[] = {34, 46, 47, 48, 52, 57};
bool has_own_body(u32 type) { return unit_type::never_grabs(type) || types::is_in(OWN_BODIES, unit_type::number(type)); }

const u32 COMMON_BODY = ra(0x800C044Cu);             // s16: the number of the model of that first one
constexpr s16 NO_MODEL = -1;

struct UnitFile {
    u32 type, toy, models = 0;
    u16 last_picture = 0xFFFF;

    void read(CPU* c, const FilePart& part) {
        const std::string sort = part.sort();
        if (sort == "TIM") last_picture = add_picture(c, part);
        else if (sort == "ICO" && toy) toy::icon.set(toy, add_picture(c, part));
        else if (sort == "LOD") read_model(c, part);
        else if (sort == "PAD") read_poses(c, part);
    }

private:
    void read_model(CPU* c, const FilePart& part) {
        models++;
        if (models == 1) draw_as(c, model_kind::UNIT, unit_type::number(type), body(c, part));
        else if (models == 2) read_held(c, part);
    }

    u32 body(CPU* c, const FilePart& part) const {
        if (has_own_body(type)) return add_model(c, part);
        if ((s16)mem_read16(COMMON_BODY) != NO_MODEL)
            return call_game(c, ROUTINE_COPY_MODEL, (u32)(s16)mem_read16(COMMON_BODY), PICTURES + last_picture * named_picture::SIZE);
        const u32 first = add_model(c, part);
        mem_write16(COMMON_BODY, (u16)first);
        return first;
    }

    void read_held(CPU* c, const FilePart& part) const {
        const u32 which = mem_read16(HELD_COUNT);
        draw_as(c, model_kind::HELD_IN_MOVES, which, add_model(c, part));
        unit_type::second_figure.set(type, figure_of_held(c, which));
        if (const s32 alike = unit_type::alike(type); alike != unit_type::NOTHING)
            unit_type::second_figure.set(models::unit_type_of((u32)alike), figure_of_held(c, which));
        mem_write16(HELD_COUNT, (u16)(which + 1));
    }

    void read_poses(CPU* c, const FilePart& part) const {
        const auto at_least = [](u32 place, s32 number) { mem_write32(place, (u32)std::max((s32)mem_read32(place), number)); };
        if ((s32)mem_read32(models::FIRST_UNIT_POSES) == NOT_YET) mem_write32(models::FIRST_UNIT_POSES, mem_read32(POSE_FILE_COUNT));
        const u32 number = mem_read32(models::FIRST_UNIT_POSES) + moveset::poses(unit_type::moves(type));
        at_least(LAST_UNIT_POSES, (s32)mem_read32(models::FIRST_UNIT_POSES));
        if (mem_read32(POSE_FILES + number * 4)) return;     // types can share their moves
        keep_poses(c, POSE_FILES + number * 4, part);
        at_least(LAST_UNIT_POSES, (s32)number);
    }
};

const u32 FOLDERS_WITH_DRESS = ra(0x800BD8C0u);      // u16 each: the files of units that can be dressed up,
constexpr u32 FOLDERS_DRESSED = 1205, DRESSED_COUNT = 7;     // which are there again in every dress

u32 folder_of_unit(u32 type) {
    constexpr u32 FIRST_FOLDER = 1005, FIRST_LATER_TYPE = 36, LATER_FOLDERS = 997;
    const u32 number = unit_type::number(type), folder = (number < FIRST_LATER_TYPE ? FIRST_FOLDER : LATER_FOLDERS) + number;
    const u32 dress = setup::dress(MATCH_SETUP);
    for (u32 i = 0; dress && i < DRESSED_COUNT; i++)
        if (mem_read16(FOLDERS_WITH_DRESS + i * 2) == folder) return FOLDERS_DRESSED + (dress - 1) * DRESSED_COUNT + i;
    return folder;
}

template <class File> void read_file(CPU* c, u32 folder, File file) {
    constexpr u32 PART_OF_BAR = 5;
    each_part_on_disc(c, folder, [c, &file](const FilePart& part) { file.read(c, part); });
    call_game(c, ROUTINE_GO_ON_WITH_BAR, PART_OF_BAR);
}

// ---------------------------------------------------------------- the toys
// The first of all toys that gives that, 0 none does
u32 toy_that_gives(u32 kind, u32 number) {
    const u32 count = mem_read32(ra(0x800BC328u)), toys = mem_read32(ra(0x800BC32Cu));
    for (u32 i = 0; i < count; i++) {
        const u32 one = toys + i * toy::SIZE;
        if (toy::kind(one) == kind && toy::number(one) == number) return one;
    }
    return 0;
}

// Every toy the crates of this battle can give
template <class Look> void each_toy_of_battle(Look look) {
    constexpr u32 TOYS_BY_GAME = 18;
    for (u32 place = 0; place < TOYS_BY_GAME + battle_toys_more(); place++)
        if (const u32 one = mem_read32(battle_toy(ra(0x80117E94u) + place * 4))) look(one);
}

// ---------------------------------------------------------------- a weapon
bool has_look(u32 shot) { return shot_type::looks(shot) != shot_type::NO_LOOKS; }
void draw_shot_as(CPU* c, u32 shot, u32 model) { draw_as(c, model_kind::SHOT, shot_type::number(shot), model); }

struct WeaponFile {
    u32 type, toy, models = 0;

    void read(CPU* c, const FilePart& part) {
        const std::string sort = part.sort();
        if (sort == "TIM") add_picture(c, part);
        else if (sort == "ICO") toy::icon.set(toy, add_picture(c, part));
        else if (sort == "LOD") read_model(c, part);
        else if (sort == "PAD") read_poses(c, part);
    }

private:
    // the weapon, its shot, and what that bursts into
    void read_model(CPU* c, const FilePart& part) {
        models++;
        const u32 model = add_model(c, part), shot = weapon_type::shot(type);
        if (models == 1) return draw_as(c, model_kind::WEAPON, weapon::number(type), model);
        const bool of_child = models > 2 && shot_type::child(shot) >= 0;
        const u32 drawn = of_child ? shot_type_of((u32)shot_type::child(shot)) : shot;
        if (has_look(drawn)) draw_shot_as(c, drawn, model);
    }

    // The way it is held, from 1 on, ends the name of its file of poses. All weapons held that way share the file
    void read_poses(CPU* c, const FilePart& part) const {
        const size_t dot = part.name.rfind('.'), digits = part.name.find_last_not_of("0123456789", dot - 1) + 1;
        const u32 hold = (u32)std::stoi(part.name.substr(digits, dot - digits)) - 1;
        if ((s32)mem_read32(models::FIRST_WEAPON_POSES) == NOT_YET) {
            const u32 first = mem_read32(LAST_UNIT_POSES) + 1;
            mem_write32(models::FIRST_WEAPON_POSES, first);
            mem_write32(OTHER_WEAPON_POSES, first);
        }
        weapon_type::hold.set(type, (u16)hold);
        weapon_type::model.set(type, weapon_type::WANTED);
        keep_poses(c, POSE_FILES + (mem_read32(models::FIRST_WEAPON_POSES) + hold) * 4, part);
    }
};

// ---------------------------------------------------------------- a vehicle
struct VehicleFile {
    u32 type, toy, models = 0;                       // type 0: the battle has none of it; its pictures are read all the same

    void read(CPU* c, const FilePart& part) {
        const std::string sort = part.sort();
        if (sort == "TIM") add_picture(c, part);
        else if (sort == "ICO" && toy) toy::icon.set(toy, add_picture(c, part));
        else if (sort == "LOD" && type) read_model(c, part);
        else if (sort == "PAD" && type) keep_poses(c, vehicle_type::number(type) == THE_BOSS ? POSES_OF_BOSS : POSES_OF_WALKERS, part);
    }

private:
    static constexpr u32 THE_BOSS = 81;

    // The type of the shots of a weapon, 0: there is no such weapon, or its shots have no model
    static u32 shot_with_look(s32 a_weapon) {
        if (a_weapon == vehicle_type::NO_WEAPON) return 0;
        const u32 shot = weapon_type::shot(weapon_type_of((u32)a_weapon));
        return has_look(shot) ? shot : 0;
    }

    // the vehicle, then the shots of its weapons that have a look, the first weapon's before the second's
    void read_model(CPU* c, const FilePart& part) {
        models++;
        const u32 model = add_model(c, part);
        if (models == 1) {
            vehicle_type::model.set(type, vehicle_type::WANTED);
            draw_as(c, model_kind::VEHICLE, vehicle_number(type), model);
        } else if (models <= 3) {
            const u32 first = shot_with_look(vehicle_type::weapon(type)), second = shot_with_look(vehicle_type::second_weapon(type));
            if (const u32 shot = models == 2 && first ? first : second) draw_shot_as(c, shot, model);
        }
    }
};

void read_units(CPU* c) {
    for (u32 number = mem_read16(models::UNIT_TYPE_COUNT); number-- > 0;) {
        const u32 type = models::unit_type_of(number);
        if (!type || !unit_type::in_battle(type) || unit_type::model(type) != unit_type::NOTHING) continue;
        read_file(c, folder_of_unit(type), UnitFile{type, toy_that_gives(toy::BUDDY, number)});
        if (const s32 its_weapon = unit_type::own_weapon(type); its_weapon != unit_type::NOTHING)
            weapon_type::model.set(weapon_type_of((u32)its_weapon), weapon_type::WANTED);
    }
}

void read_weapons(CPU* c) {
    constexpr u32 FIRST_FOLDER = 1059;
    each_toy_of_battle([](u32 one) {
        if (toy::kind(one) == toy::WEAPON) weapon_type::model.set(weapon_type_of(toy::number(one)), weapon_type::WANTED);
    });
    for (u32 number = 0; number < types::WEAPONS; number++) {
        const u32 type = weapon_type_of(number);
        if (!type || !weapon_type::model(type)) continue;
        const u32 toy = toy_that_gives(toy::WEAPON, number);
        if (!toy) continue;
        weapon_type::model.set(type, 0);
        if (weapon_type::folder(type) != weapon_type::NO_FOLDER) read_file(c, FIRST_FOLDER + weapon_type::folder(type), WeaponFile{type, toy});
    }
}

void read_vehicle(CPU* c, u32 number, u32 toy) {
    constexpr u32 FIRST_FOLDER = 1121;
    const u32 ROUTINE_VEHICLE_TYPE = ra(0x800F5D58u);    // (a vehicle's number) -> its type, 0: no vehicle of the battle is one
    read_file(c, vehicle_folder(FIRST_FOLDER + number), VehicleFile{call_game(c, ROUTINE_VEHICLE_TYPE, number), toy});
}

// Those the crates give, those the map has, and then all the others the battle has a type of (types_needed.cpp): the game
// named these by the maps of the story that bring them
void read_vehicles(CPU* c) {
    each_toy_of_battle([c](u32 one) {
        if (toy::kind(one) == toy::VEHICLE) read_vehicle(c, toy::number(one), one);
    });

    const auto placed = [](u32 i) { return placed_vehicle_row::number(mem_read32(ra(0x800BB410u)) + i * placed_vehicle_row::SIZE); };
    for (u32 i = mem_read16(ra(0x800BB408u)); i-- > 0;) {
        u32 first = 0;
        while (placed(first) != placed(i)) first++;
        if (first == i) read_vehicle(c, (u16)placed(i), 0);
    }

    for (u32 number = 0; number < vehicle_count(); number++)
        if (const u32 type = types::vehicle_type_of(number); type && vehicle_type::model(type) != vehicle_type::WANTED) read_vehicle(c, number, 0);
}

// The rows, with no model in them yet, and the binoculars
void begin_rows(CPU* c) {
    constexpr u32 UNIT_TYPES = 62, SHOT_LOOKS = 82, HELD = 3;
    mem_write16(HELD_COUNT, 0);
    call_game(c, ROUTINE_MAKE_ROW, model_kind::UNIT, UNIT_TYPES);
    call_game(c, ROUTINE_MAKE_ROW, model_kind::WEAPON, types::WEAPONS);
    call_game(c, ROUTINE_MAKE_ROW, model_kind::SHOT, SHOT_LOOKS);
    call_game(c, ROUTINE_MAKE_ROW, model_kind::VEHICLE, vehicle_count());
    call_game(c, ROUTINE_MAKE_ROW, model_kind::HELD_IN_MOVES, HELD);
    call_game(c, ROUTINE_FILL_ROW, model_kind::HELD_IN_MOVES, mem_read16(HELD_COUNT), NAME_OF_BINOCULARS);
    mem_write32(BINOCULARS, figure_of_held(c, mem_read16(HELD_COUNT)));
    mem_write16(HELD_COUNT, (u16)(mem_read16(HELD_COUNT) + 1));
    mem_write16(COMMON_BODY, (u16)NO_MODEL);
}

// The ball of Bomb Ball, which is worn like a jet pack is
void read_ball(CPU* c) {
    constexpr u32 FILE_BALL = 3, BALL = 6, MAP_WITH_BALL = 4;
    const u32 ROUTINE_READ_MODELS = ra(0x800AD424u); // (which of the disc's files) -> the number of its last model
    if (setup::has(MATCH_SETUP, battle_trait::BALL) || setup::map(MATCH_SETUP) == MAP_WITH_BALL)
        draw_as(c, model_kind::WORN, BALL, call_game(c, ROUTINE_READ_MODELS, FILE_BALL));
}

} // namespace

// ENG 800A401C, with 800A370C, 800A37D0 for each file ()
void read_models(CPU* c) {
    const u32 SHARE_ICONS = ra(0x800741A0u);         // (): units that look alike have the same picture over a pile
    begin_rows(c);
    read_units(c);
    call_game(c, SHARE_ICONS);
    read_weapons(c);
    read_vehicles(c);
    read_ball(c);
}

} // namespace battle_files
