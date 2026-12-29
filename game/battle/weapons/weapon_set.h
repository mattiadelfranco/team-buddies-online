// weapon_set.h - a weapon set (.tbweapons): the player's own numbers for the game's weapons and their shots.
// Format: docs/TBWEAPONS_FORMAT.md.
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "game/battle/items/powerup_set.h"
#include "game/console/psx.h"

// A set is played with the HD graphics alone (settings_hd): the launcher asks for them before a battle with one, and
// online the host cannot start while a player has them off (netplay.cpp).
// The set of g_settings.weapon_set (TB_WEAPONS: another file) is read and checked; none, or one that is refused (a
// line in the log says why), leaves the game's own weapons.
void weapon_set_init();
bool weapon_set_on();   // there is one that changes the game (a set can be the crates' recipes alone)
// Another set in its place while the game waits for a battle: the launcher's choice in a room (launcher_link.cpp).
void weapon_set_change(const std::string& files);
// The set's own crate recipes ("crates"): is the battle to come played with them (BattleSetup.toys is TOYS_SET)?
void weapon_set_crates_picked(bool picked);
// What the launcher shows of a set's crates: "NAME;TOY,TOY..;TOY=NAME,TOY=NAME", the names in hex, the 12 toys each
// pile's from red crates, then with a mega one (-1 the map's); empty: the set has no recipes
std::string weapon_set_words(const std::vector<u8>& numbers);
// the place in the game's table of weapon number `weapon` of a set: a new one's (89 to 92), or the number itself
int weapon_set_place(int weapon);
// The custom level that is picked has this weapons.json (empty: none), or none is picked any more (cdrom.cpp)
void weapon_set_level(const std::vector<u8>& numbers, const std::string& level);
// A set from its bytes, for a check without the game: false with err set when it is not a usable set.
bool weapon_set_check(const std::vector<u8>& bytes, std::string& err);
// Online, the host's set is the session's on every machine (netplay.cpp): the weapons.json of the set of the settings
// (empty: none, or more than a session carries), a check of one that came from the host, and the session's (empty: none).
const u32 WEAPON_SET_MAX_NUMBERS = 1024 * 1024;
struct HostSet {                               // for the waiting room's thread
    u32 change = ~0u;                          // the count of weapon_set_change this one is from
    std::vector<u8> numbers;
    bool custom = false;                       // it changes the game: the HD graphics are needed
};
bool weapon_set_host(HostSet& set);            // false: the same as the last time
bool weapon_set_numbers_ok(const std::vector<u8>& numbers, std::string& err);
void weapon_set_session(const std::vector<u8>& numbers);
// The toys that give a power-up of the set's (powerup_set.cpp), as the battle's set has them
std::map<int, PowerupToy> weapon_set_powerups();
// The HD look (hd_arms.cpp): what the battle's set makes of the drawings of the weapon this mesh of the game's is of;
// null: nothing, the drawings as they are.
struct WeaponModel {
    std::vector<u8> record;
    u64 key = 0;                               // of its bytes: the same for the same model
};
struct WeaponLook {
    std::vector<std::pair<u32, u32>> colors;   // "hd_colors": a colour of the port's drawing (0xRRGGBB), and what it becomes
    std::map<u32, WeaponModel> textured;       // "hd_textured": the same with a picture on it (hd_textured.h), before those of `models` where it can be drawn
    std::map<u32, WeaponModel> models;         // "hd_models": by the hash of a mesh, the set's own drawing in its place (a record of hd_arms.dat)
};
const WeaponLook* weapon_set_look(u32 mesh, int held);
const WeaponLook* weapon_set_look_of(int weapon);   // of that weapon of the battle, nullptr: the game's own
// The parts of a look in a weapons.json, which a new vehicle has too (vehicle_set.cpp): 0xRRGGBB from six hex digits, -1:
// not that; and "hd_models" or "hd_textured", false with err set when it is not one. `of`: whose it is, for err.
long weapon_color(const std::string& text);
bool weapon_models_read(const tbmap::Json& value, const std::string& of, const char* field, std::map<u32, WeaponModel>& out, std::string& err);
// the new vehicles of the set this battle is played with (vehicle_set.cpp); null: it is played with none
const std::vector<struct NewVehicle>* weapon_set_vehicles();
// The picture the battle's set has for a toy of the game's table ("icon_png"): side x side pixels, RGBA with the
// colours times the alpha, r in the low byte; null: none, the port's drawing or the game's picture.
const u32* weapon_set_toy_picture(int toy, int& side);

// The weapon whose sounds a weapon has: another one when the set says so (battle_sounds.cpp)
u32 weapon_set_sounds_of(u32 weapon);

// The type of a weapon or of a shot is made from its record by the rewrite (types_rows.cpp) or by the game (type_routines.h, the
// hooks): the record to make it from, and a weapon's marks (weapon_type::flags), as the battle's set has them.
u32 weapon_set_weapon_row(u32 number, u32 row);
u16 weapon_set_marks(u32 number, u16 marks);
struct ShotRow { u32 row, kind; };                // the addresses of its record and of the word with its class
ShotRow weapon_set_shot_row(u32 number, const ShotRow& of_disc);

// The number by which the game tells the weapons whose shots leave level, whatever the aim's height
u32 weapon_set_thrown_as(u32 weapon_number);
// The game's table of toys, as the battle's set has it: TOYS.BIN before the table is made of it, and the names at the end
void weapon_set_change_toys(u32 file);
void weapon_set_name_toys();

// Much of what a shot does and how it looks is not in its record: the game picks it by the shot's number. A shot that a
// set makes or changes has a number of its own there, so whoever picks by the number asks here which of the game's shots
// it is to be taken for.
enum class ShotAspect {
    BEHAVIOUR,       // what it does: whom it spares, how it leaves its weapon, how it leaps
    DRAWN_AS,        // its model, or the line of light it is
    TRAIL,           // the light that flies with it, the smoke and the flames behind it
    LAUNCH_EFFECT,   // what shows where it leaves its weapon
    END_EFFECT,      // what shows where it ends
};
u32 weapon_set_shot_known_as(u32 number, ShotAspect aspect);   // the number itself: the set says nothing of it
// The place of its model among the loaded ones, for a shot with the model of another: before it is drawn
void weapon_set_place_shot_model(u32 number);
