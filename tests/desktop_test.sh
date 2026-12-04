#!/bin/sh
# The desktop plugin's sender against a real hub. Usage: tests/desktop_test.sh <hub> <desktop_link_test>
set -e
HUB=$1; T=$2
S=$(mktemp -d)
mkdir -p "$S/Beats" "$S/state"
printf 'RIFF....WAVEfmt ' > "$S/Night Drive (Final).wav"
GPP_LINK_STATE_DIR="$S/state" "$HUB" --dir "$S/Beats" --name "Test Mac" >"$S/hub.log" 2>&1 &
PID=$!
trap 'kill $PID 2>/dev/null; rm -rf "$S"' EXIT
for i in $(seq 1 50); do curl -s localhost:47800/api/hello >/dev/null && break; sleep 0.1; done
curl -s -H "X-MPC-Device: Live III" localhost:47800/api/hello >/dev/null   # an MPC with GPP Link open
"$T" "$S/Night Drive (Final).wav"
fail() { echo "FAIL: $1"; cat "$S/hub.log"; exit 1; }
[ -f "$S/Beats/From DAW/Night Drive (Final).wav" ] || fail "not in From DAW"
[ -f "$S/Beats/Get Producers Paid/Night Drive (Final).wav" ] || fail "not in Get Producers Paid"
[ -f "$S/Beats/From DAW/Night Drive (Final) (2).wav" ] || fail "the MPC send did not save a copy"
curl -s -H "X-MPC-Device: Live III" localhost:47800/api/inbox | grep -q "From DAW/Night Drive (Final) (2).wav" || fail "not queued for the Live III"
curl -s localhost:47800/api/devices | grep -q "GPP Link Desktop" && fail "the desktop plugin is listed as an MPC"
echo "desktop test: all checks passed"
