#!/bin/sh
# sign_android.sh - signs the Android app for the players (build_android.sh with KIND=release). Needs a JDK and the SDK's build tools.
#   tools/sign_android.sh key  <private.keystore>                       a new key, and its password in <private.keystore>.password: both
#                                                                       kept offline, never committed, and copied somewhere safe
#   tools/sign_android.sh sign <private.keystore> <unsigned.apk> <apk>  writes the signed package and prints whose signature it has
# BUILD_TOOLS: the folder of apksigner; else the newest of ANDROID_HOME/build-tools.
set -eu
die() { echo "sign_android.sh: $*" >&2; exit 1; }
ALIAS=team-buddies-online

case "${1:-}" in
key)
    [ $# -eq 2 ] || die "usage: $0 key <private.keystore>"
    command -v keytool > /dev/null || die "needs keytool, of a JDK"
    for file in "$2" "$2.password"; do [ ! -e "$file" ] || die "$file already exists"; done
    umask 077
    openssl rand -hex 24 > "$2.password"
    keytool -genkeypair -keystore "$2" -storetype PKCS12 -storepass:file "$2.password" -alias "$ALIAS" -keyalg RSA -keysize 4096 \
        -validity 18250 -dname "CN=Team Buddies Online"
    echo "$2 and $2.password: keep a copy of both"
    ;;
sign)
    [ $# -eq 4 ] || die "usage: $0 sign <private.keystore> <unsigned.apk> <apk>"
    tools=${BUILD_TOOLS:-$(ls -d "${ANDROID_HOME:?set it to the folder of the Android SDK}"/build-tools/* | sort -V | tail -n 1)}
    "$tools/apksigner" sign --ks "$2" --ks-key-alias "$ALIAS" --ks-pass "file:$2.password" --out "$4" "$3"
    rm -f "$4.idsig" # of a way to install that is not used
    if "$tools/aapt" dump badging "$4" | grep -q "^application-debuggable"; then rm -f "$4"; die "$3 is a trial: build it with KIND=release"; fi
    "$tools/apksigner" verify --print-certs "$4" | grep "certificate SHA-256"
    ;;
*) die "usage: $0 key <private.keystore> | sign <private.keystore> <unsigned.apk> <apk>" ;;
esac
