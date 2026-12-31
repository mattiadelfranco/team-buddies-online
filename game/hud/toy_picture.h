// toy_picture.h - which picture the battle has for a toy: hd_item (hud_hd.h) draws the port's for it
#pragma once
#include <cstdint>
#include <string>

// The toy, and its picture's name and number (thing_pictures.h), as a few toys have one of several
struct ToyPicture {
    int toy = -1;           // -1: there is none
    std::string name;
    uint32_t number = 0;
    bool operator==(const ToyPicture& other) const { return toy == other.toy && name == other.name && number == other.number; }
};
