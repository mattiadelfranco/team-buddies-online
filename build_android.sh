#!/bin/sh
# Builds the battles as an Android app, a trial: one battle on the phone, with the controller drawn on its screen or a real one. No launcher.
#   ./build_android.sh            the package for phones (arm64-v8a)
#   ABI=x86_64 ./build_android.sh the one for the emulator
# Needs: ANDROID_HOME, an Android SDK with platforms;android-35, ndk;28.2.13676358 and cmake;3.22.1; SDL3_SOURCE, the sources
# of SDL 3.4.4 or newer; gradle 8.9 or newer (GRADLE) and a JDK 17 or newer.
set -eu
ROOT=$(cd "$(dirname "$0")" && pwd)
OUT=${OUT:-$ROOT/build-android}
ABI=${ABI:-arm64-v8a}
GRADLE=${GRADLE:-gradle}
: "${ANDROID_HOME:?set it to the folder of the Android SDK}"
: "${SDL3_SOURCE:?set it to the folder of the sources of SDL3}"
[ -f "$SDL3_SOURCE/android-project/app/src/main/java/org/libsdl/app/SDLActivity.java" ] || { echo "no sources of SDL3 in $SDL3_SOURCE"; exit 1; }

mkdir -p "$OUT"
"$GRADLE" -p "$ROOT/android" --project-cache-dir "$OUT/gradle" -Pabi="$ABI" -Psdl3Source="$SDL3_SOURCE" assembleDebug
cp "$ROOT/android/app/build/outputs/apk/debug/app-debug.apk" "$OUT/TeamBuddies-$ABI.apk"
echo "=== done: $OUT/TeamBuddies-$ABI.apk"
