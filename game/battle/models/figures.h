// figures.h - the models of a battle, and the figures: a record for each thing that is drawn as a model, with its bones when it moves
// by itself (lists_models.cpp, lists_figures.cpp). The fields of the records are in game_records.h: model, figure, bone_row.
//
// The CPU* that some functions still take goes with the console's libraries.
#pragma once
#include "game/battle/maths/matrices.h"
#include "game/battle/pictures/thing_pictures.h"
#include <string>

namespace figures {

// ---- the models, each with a number and a name (lists_models.cpp)
constexpr s16 NO_MODEL = -1;
s16 add_model(u32 a_model);                             // -> its number from now on
s16 read_models(CPU* c, s16 which_file);                // the model that is in a file of the disc, or all of them. -> the number of the last
s16 add_copy(s16 number, thing_pictures::Number picture);   // of that model, with the picture on all its parts and called as it
                                                        // is; 0: with none, called as the first. -> the number of the copy
std::string name_at(u32 address);                       // a name in the game's memory -> in capitals, as the models have theirs
s16 find_model(const std::string& name);                // in capitals. NO_MODEL: none has that name
u32 model_numbered(s16 number);                         // 0: NO_MODEL, or none

// ---- which model each kind of thing (model_kind) is drawn as: the first of the kind, the second ...
void make_row(u32 kind, u16 count);                     // so many of the kind, with no model for any of them yet
void fill_row(u32 kind, s16 which, const std::string& name);   // that one is drawn as the model of that name
u32 model_of(u32 kind, u32 which);                      // 0: none
void change_colours_of(u32 kind, u16 which, s16 rows);  // its model has the colours so many rows further on

// ---- the figures and the rows of bones (lists_figures.cpp)
u32 take_figure();                                      // what it had before is still there
void give_back_figure(u32 one);
void draw_as(u32 one, u32 kind, u16 which);             // the figure is one of these
u32 take_bones();                                       // all at rest, in the places they had
void give_back_bones(u32 row);
void begin_program_of_figures();                        // as the game's program starts: there are none
void begin_program_of_bones();
void begin_battle_of_figures();                         // as a battle is loaded: all are free
void begin_battle_of_bones();

// ---- the animations of the battle, which a clip or a gait says by their places, and the poses that bones take from them. An
// animation is a number (game/data/animations.h, or BUDDY_RULES_ANIMATION: the moves of a Buddy pack), NONE where there is none
constexpr u32 ANIMATION_PLACES = 55;
void forget_animations();                               // a battle begins
u32 animation_count();                                  // how many were put in
u32 animation_at(u32 place);
void put_animation(u32 place, u32 animation);
void pose_bones(u32 animation, u16 frame, u32 first_bone, u32 bones);   // bones: which of them, a bit each
void write_pose_of_bone(u32 animation, u16 frame, u32 bone_number, u32 to);   // three angles, 8 bytes on a position
void lay_bone(u32 one_bone, const maths::BoneRest& pose);
maths::BoneRest pose_of_file(u32 first, u32 second);    // from the two words of a file, which counts angles the other way round

} // namespace figures
