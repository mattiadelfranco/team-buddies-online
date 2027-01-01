#!/bin/sh
# Builds the Android app: the launcher and the battles, without Story Mode, the Level Editor and the launcher's own updates.
#   ./build_android.sh            the package for phones (arm64-v8a)
#   ABI=x86_64 ./build_android.sh the one for the emulator
#   KIND=release ./build_android.sh  the one for the players, which still has to be signed (tools/sign_android.sh); the others are
#                                 for trials: signed with this computer's own debug key, and open to debuggers
# Needs: ANDROID_HOME, an Android SDK with platforms;android-35, ndk;28.2.13676358 and cmake;3.22.1; SDL3_SOURCE, the sources
# of SDL 3.4.4 or newer; gradle 8.9 or newer (GRADLE) and a JDK 17 or newer.
set -eu
ROOT=$(cd "$(dirname "$0")" && pwd)
OUT=${OUT:-$ROOT/build-android}
ABI=${ABI:-arm64-v8a}
GRADLE=${GRADLE:-gradle}
KIND=${KIND:-debug}
case "$KIND" in
debug) TASK=assembleDebug BUILT=debug/app-debug.apk NAME=TeamBuddies-$ABI.apk ;;
release) TASK=assembleRelease BUILT=release/app-release-unsigned.apk NAME=TeamBuddies-$ABI-unsigned.apk ;;
*) echo "KIND is debug or release"; exit 1 ;;
esac
: "${ANDROID_HOME:?set it to the folder of the Android SDK}"
: "${SDL3_SOURCE:?set it to the folder of the sources of SDL3}"
[ -f "$SDL3_SOURCE/android-project/app/src/main/java/org/libsdl/app/SDLActivity.java" ] || { echo "no sources of SDL3 in $SDL3_SOURCE"; exit 1; }

mkdir -p "$OUT"
"$GRADLE" -p "$ROOT/android" --project-cache-dir "$OUT/gradle" -Pabi="$ABI" -Psdl3Source="$SDL3_SOURCE" "$TASK"
cp "$ROOT/android/app/build/outputs/apk/$BUILT" "$OUT/$NAME"
echo "=== done: $OUT/$NAME"
