// phone.h - what main_phone.cpp asks of the phone's own system (android/system_android.cpp)
#pragma once
#include <string>

namespace phone {
std::string folder();                            // the app's own, where what comes with the game and what the player has are; ends in /
std::string chosen_file(const std::string& path); // what the system's file chooser answered, as a file that can be read; "" it can't
bool battle_in_front();                           // the game has the screen, or is about to
} // namespace phone
