// battle_activity.cpp - see battle_activity.h
#include "battle_activity.h"
#ifdef __ANDROID__
#include "game/platform/platform_common.h"
#include <SDL3/SDL.h>
#include <atomic>
#include <jni.h>

namespace battle_activity {
static std::atomic<bool> s_seen{true}, s_came_back;

// a method of BattleActivity; none in a run without an Activity (headless.cpp)
template <class... Args> static void call(const char* method, const char* signature, Args... args) {
    JNIEnv* const env = (JNIEnv*)SDL_GetAndroidJNIEnv();
    const jobject activity = env ? (jobject)SDL_GetAndroidActivity() : nullptr;
    if (!activity) return;
    const jclass its = env->GetObjectClass(activity);
    env->CallVoidMethod(activity, env->GetMethodID(its, method, signature), args...);
    env->DeleteLocalRef(its);
    env->DeleteLocalRef(activity);
}

static bool SDLCALL watch(void*, SDL_Event* e) {
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) s_seen = false;
    if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND) s_seen = s_came_back = true;
    return true;
}
void start() { SDL_AddEventWatch(watch, nullptr); }
bool seen() { return s_seen; }
bool came_back() { return s_came_back.exchange(false); }

void to_front() {
    call("inFront", "(Z)V", (jboolean) true);
    const Uint64 since = SDL_GetTicks();
    while (!s_seen && SDL_GetTicks() - since < 5000) SDL_WaitEventTimeout(nullptr, 20); // another app may have the screen: the game goes on without
    plog("activity: in front after %d ms%s\n", (int)(SDL_GetTicks() - since), s_seen ? "" : ", still unseen");
}
void behind_the_launcher() { call("inFront", "(Z)V", (jboolean) false); }
void end(int code) { call("end", "(I)V", (jint)code); }
} // namespace battle_activity
#endif
