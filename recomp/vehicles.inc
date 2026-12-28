    // vehicles.inc - the disc's 84 vehicles and the port's own from 84 on (runtime/vehicle_set.cpp). Part of k_patches
    // (region_pal.inc). With none of the port's in the battle every line computes what the game's code does.
    {"GAME", 0x800F5D68u, nullptr, "c->r[4] = vehicle_slot(c->r[4], c->r[2]);"},   // a type by its number
    // the battle's types: the table cleared, a type's address stored, a type made from its row
    {"GAME", 0x800F6B44u, nullptr, "vehicle_types_clear();"},
    {"GAME", 0x800F6DE0u, nullptr, "c->r[4] = vehicle_slot(c->r[4], c->r[8]);"},
    {"GAME", 0x800F6E58u, nullptr, "vehicle_row(c);"},
    {"GAME", 0x800F6E84u, nullptr, "c->r[18] = vehicle_like(c->r[18]);"},   // s2: the number it keeps and decides by
    {"GAME", 0x800F6E94u, nullptr, "c->r[5] = vehicle_toy(c->r[5]);"},
    // the models: their list of places, the folder a battle loads, the place a type's model takes
    {"ENG", 0x800A3750u, "0x54u", "vehicle_count()"},
    {"ENG", 0x800A433Cu, nullptr, "c->r[4] = vehicle_folder(c->r[4]);"},
    {"ENG", 0x800A4400u, nullptr, "c->r[4] = vehicle_folder(c->r[4]);"},
    {"ENG", 0x800A3CE8u, nullptr, "c->r[5] = vehicle_number(c->r[30]);"},
    // what the models' parts say of each type (800F5D78): the loop, and a choice by its number
    {"GAME", 0x800F6834u, "0x54u", "vehicle_count()"},
    {"GAME", 0x800F5EA8u, nullptr, "c->r[4] = vehicle_like(c->r[30]) - 13u;"},
    {"SYS", 0x8003F79Cu, nullptr, "vehicle_sounds(c);"},
