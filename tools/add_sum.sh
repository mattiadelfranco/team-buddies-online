#!/bin/sh
# add_sum.sh <dist folder> <file> - the file's line in SHA256SUMS.txt, replaced if it is there; for the package_app*.sh scripts
set -eu
cd "$1"
if command -v sha256sum > /dev/null; then hash=$(sha256sum "$2"); else hash=$(shasum -a 256 "$2"); fi
{ if [ -f SHA256SUMS.txt ]; then grep -vF "  $2" SHA256SUMS.txt || true; fi
  echo "${hash%% *}  $2"; } > SHA256SUMS.txt.tmp
mv SHA256SUMS.txt.tmp SHA256SUMS.txt
rm -f SHA256SUMS.txt.sig # of the old list: the launchers would refuse the release
echo "$1/$2  $(du -h "$2" | cut -f1)"
echo "SHA256SUMS.txt changed: sign it (tools/sign_release.sh) before uploading"
