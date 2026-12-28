// waiting_screen.h - what the window shows while the game waits for a battle
#pragma once
#include <string>
struct FpsOverlay;

enum WaitingFor { A_BATTLE, THE_HOSTS_NEXT_BATTLE };    // the second: in a session, between two battles

void waiting_screen_frame(WaitingFor what);             // each frame of the wait: what is shown, and the buttons (offline_battle.cpp, session_battle.cpp)
void waiting_screen_gone();                             // the wait is over
bool waiting_screen_shown();
void waiting_screen_session_ended(const std::string& why); // said from the next wait on, until a room opens
const FpsOverlay* waiting_screen_overlay(int ww, int wh);  // over the whole window; nullptr: nothing is waited for
