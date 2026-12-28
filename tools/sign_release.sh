#!/bin/sh
# sign_release.sh - signs a release of the game for the launcher's updates, on Linux and macOS (needs openssl).
#   tools/sign_release.sh <private.pem> [dir]     writes <dir>/SHA256SUMS.txt.sig (default dist/) and checks it against
#                                                 launcher/services/release_key.inc the way the launcher will
# Run it after the last package script and upload the .sig with the other files. The private key stays offline, never in
# the repository. A new one: tools/sign_editor.sh key <private.pem>, whose bytes go in launcher/services/release_key.inc.
set -eu
[ $# -ge 1 ] || { echo "usage: $0 <private.pem> [dir]" >&2; exit 1; }
root=$(cd "$(dirname "$0")/.." && pwd)
KEY_INC=launcher/services/release_key.inc exec sh "$root/tools/sign_editor.sh" sign "$1" "${2:-$root/dist}"
