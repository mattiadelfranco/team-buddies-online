// battle_setup_test.h - see battle_setup_test.cpp
#pragma once
struct BattleRequest;

bool battle_setup_is_checked();
void battle_setup_asked(const BattleRequest& battle);   // the menus are about to start this one
void battle_setup_check();                              // they have, and its loading begins
