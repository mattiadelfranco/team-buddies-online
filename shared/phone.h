// phone.h - whether this is built for a phone or a tablet, and what the program calls itself to the player there: the app's own name.
#pragma once
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IOS)
const bool ON_PHONE = true;
#define PROGRAM_NAME "TB Online"
#else
const bool ON_PHONE = false;
#define PROGRAM_NAME "Team Buddies"
#endif
