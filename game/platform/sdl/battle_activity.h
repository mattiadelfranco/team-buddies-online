// battle_activity.h - on Android the game is an Activity of the app and the launcher another one: the one in front is the one that is
// seen, and only that one has a screen to draw on (android/, BattleActivity.java). Elsewhere windows show and hide, and this is not there.
#pragma once
#ifdef __ANDROID__
namespace battle_activity {
void start();               // once, after SDL's video: from then on it knows whether the game is seen
bool seen();                // the game is in front
bool came_back();           // it has come to the front since the last time this was asked: what it drew on is gone, and there is another
void to_front();            // and waits until it is there
void behind_the_launcher(); // the launcher in front, the game goes on unseen
void end(int code);         // what the launcher is told; the process ends next
} // namespace battle_activity
#endif
