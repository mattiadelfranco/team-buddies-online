#!/bin/sh
# sign_windows.sh - Authenticode signatures on Windows programs, which Windows shows the publisher of, on Linux and macOS.
# package_win.sh and package_app_win.sh call it before they pack and hash anything; it is not the signature of the updates
# (sign_release.sh), which comes last.
#   tools/sign_windows.sh <program>...     (in place; one call for more programs costs fewer signatures of the month's)
# With Azure Artifact Signing: SIGN_ENDPOINT (weu.codesigning.azure.net for West Europe) and SIGN_PROFILE (<account>/<certificate
# profile>). Who signs is an app of the tenant (AZURE_TENANT_ID, AZURE_CLIENT_ID, AZURE_CLIENT_SECRET) or who did `az login`,
# with the role "Artifact Signing Certificate Profile Signer".
# To try it: SIGN_TEST_P12, a key of one's own whose password is "test". Windows trusts no program signed with it.
# Without any of these the programs stay unsigned, and it says so. It needs Jsign 7: the command jsign, or JSIGN, its .jar.
set -eu
[ $# -ge 1 ] || { echo "usage: $0 <program>..." >&2; exit 1; }
if [ -z "${SIGN_ENDPOINT:-}${SIGN_PROFILE:-}${SIGN_TEST_P12:-}" ]; then
    echo "warning: not signed for Windows (SIGN_ENDPOINT and SIGN_PROFILE are not set): $(for f; do printf '%s ' "${f##*/}"; done)"
    exit 0
fi
jsign() { if [ -n "${JSIGN:-}" ]; then java -jar "$JSIGN" "$@"; else command jsign "$@"; fi; }
if [ -n "${SIGN_TEST_P12:-}" ]; then
    echo "warning: signed with a test key, not to be released"
    jsign --storetype PKCS12 --keystore "$SIGN_TEST_P12" --storepass test --alg SHA-256 --replace --name "Team Buddies Online" "$@"
    exit
fi
: "${SIGN_ENDPOINT:?set it to the endpoint of the signing account}" "${SIGN_PROFILE:?set it to <account>/<certificate profile>}"
if [ -n "${AZURE_CLIENT_SECRET:-}" ]; then SIGN_LOGIN="${AZURE_TENANT_ID:?}|${AZURE_CLIENT_ID:?}|$AZURE_CLIENT_SECRET"
else SIGN_LOGIN=$(az account get-access-token --resource https://codesigning.azure.net --query accessToken --output tsv); fi
export SIGN_LOGIN # read from there by Jsign: a command's arguments can be seen by every user of the PC
# the certificates last three days: the time stamp, which Jsign asks Microsoft for, keeps the signature good after them
jsign --storetype TRUSTEDSIGNING --keystore "$SIGN_ENDPOINT" --storepass env:SIGN_LOGIN --alias "$SIGN_PROFILE" \
    --alg SHA-256 --replace --name "Team Buddies Online" "$@"
