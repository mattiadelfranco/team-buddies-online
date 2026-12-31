#!/bin/sh
# install.sh - builds tbmatch (the matchmaking and relay server) and runs it as a systemd service on this Linux machine.
#   sudo sh server/install.sh          run again after an update of the source: it builds and restarts the server
# PORT (default 7847, UDP) can be set. Needs g++ and systemd. The machine needs a public IPv4 address, and its firewall
# (the provider's too) must let the UDP port in. Everything it installs: /usr/local/bin/tbmatch,
# /etc/systemd/system/tbmatch.service, the server's key in /var/lib/tbmatch, and in /etc/tbmatch/pass.key the key it shares
# with the maps server (its MATCH_KEY), which tells it who is a registered player. That one is made here the first time.
# /usr/local/share/tbmatch/countries.csv is the list of which addresses are of which country (countries.h), fetched anew every
# time from GitHub. Without it (no curl, no way out to GitHub) the one from before stays, and with none the server works all the same.
set -eu
PORT=${PORT:-7847}
ROOT=$(cd "$(dirname "$0")" && pwd)
die() { echo "install.sh: $*" >&2; exit 1; }
case "$PORT" in "" | *[!0-9]*) die "bad port: $PORT" ;; esac
[ "$(id -u)" = 0 ] || die "run it as root (sudo)"
command -v systemctl >/dev/null || die "needs systemd"
command -v g++ >/dev/null || die "needs g++ (Debian, Ubuntu: apt install g++)"

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
g++ -std=c++17 -O2 -Wall -Wextra -static -o "$TMP/tbmatch" "$ROOT/tbmatch.cpp"
install -m 755 "$TMP/tbmatch" /usr/local/bin/tbmatch.new
mv /usr/local/bin/tbmatch.new /usr/local/bin/tbmatch

LIST=user-country-ipv4-num.csv
FROM=https://github.com/sapics/ip-location-db/releases/download
if (cd "$TMP" && curl -fsSL --max-time 120 -O "$FROM/latest/$LIST" -O "$FROM/checksum/$LIST.sha256" && sha256sum -c --quiet "$LIST.sha256"); then
    install -d -m 755 /usr/local/share/tbmatch
    install -m 644 "$TMP/$LIST" /usr/local/share/tbmatch/countries.csv
else
    echo "the list of countries could not be fetched: the one from before stays, if there is one" >&2
fi

if [ ! -s /etc/tbmatch/pass.key ]; then
    install -d -m 700 /etc/tbmatch
    (umask 077; head -c 32 /dev/urandom | od -An -v -tx1 | tr -d ' \n' > /etc/tbmatch/pass.key)
    echo "made /etc/tbmatch/pass.key: put the same 64 digits in the maps server's .env as MATCH_KEY (they are a secret)"
fi

cat > /etc/systemd/system/tbmatch.service <<EOF
[Unit]
Description=Team Buddies Online matchmaking and relay server
After=network-online.target
Wants=network-online.target

[Service]
ExecStart=/usr/local/bin/tbmatch --port $PORT
Environment=TBMATCH_KEY_FILE=/var/lib/tbmatch/tbmatch.key
Environment=TBMATCH_PASS_KEY_FILE=%d/pass.key
Environment=TBMATCH_COUNTRIES_FILE=/usr/local/share/tbmatch/countries.csv
LoadCredential=pass.key:/etc/tbmatch/pass.key
StateDirectory=tbmatch
StateDirectoryMode=0700
DynamicUser=yes
Restart=always
RestartSec=2
ProtectSystem=strict
ProtectHome=yes
PrivateDevices=yes
NoNewPrivileges=yes
CapabilityBoundingSet=
RestrictAddressFamilies=AF_INET AF_INET6 AF_UNIX
MemoryMax=512M

[Install]
WantedBy=multi-user.target
EOF
systemctl daemon-reload
systemctl enable tbmatch
systemctl restart tbmatch
if command -v ufw >/dev/null && ufw status | grep -q "^Status: active"; then ufw allow "$PORT/udp"; fi
sleep 1
/usr/local/bin/tbmatch --health --port "$PORT" || die "the server does not answer: journalctl -u tbmatch"
echo "tbmatch answers on UDP $PORT. Players use it with match_server = <this machine's address>:$PORT"
