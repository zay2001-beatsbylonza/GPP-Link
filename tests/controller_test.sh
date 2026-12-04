#!/bin/sh
# GPP Link for MPC 3 (controller mode) against a real hub.
# Usage: tests/controller_test.sh <hub> <controller_test>
set -e
HUB=$1; T=$2
S=$(mktemp -d)
B="$S/Beats"; H="$S/home"
mkdir -p "$B/Night Drive Stems" "$S/state" "$B/MPC Controller/To Computer" "$H"
# 3 seconds of a quiet tone, 16-bit stereo 44.1 kHz
wav() { ${PYTHON:-python3} -c "
import math,struct,sys,wave
w=wave.open(sys.argv[1],'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100)
w.writeframes(b''.join(struct.pack('<hh',v,v) for v in (int(3000*math.sin(i/10.0)) for i in range(132300))))" "$1"; }
wav "$B/Night Drive.wav"; wav "$B/Phone Pick.wav"
wav "$B/Night Drive Stems/kick.wav"; wav "$B/Night Drive Stems/snare.wav"
wav "$B/MPC Controller/To Computer/Export 1.wav"
mkdir -p "$S/elsewhere"; wav "$S/elsewhere/Bounce.wav"
GPP_LINK_STATE_DIR="$S/state" "$HUB" --dir "$B" --name "Test Mac" >"$S/hub.log" 2>&1 &
PID=$!
trap 'kill $PID 2>/dev/null; rm -rf "$S"' EXIT
for i in $(seq 1 50); do curl -s localhost:47800/api/hello >/dev/null && break; sleep 0.1; done
HOME="$H" USERPROFILE="$H" "$T" "$S/elsewhere/Bounce.wav" > "$S/out.txt" 2>&1 &
TP=$!
for i in $(seq 1 300); do grep -q READY "$S/out.txt" 2>/dev/null && break; sleep 0.1; done
# the hub lists it like an MPC; send a beat to it the way the hub/phone page does
curl -s localhost:47800/api/devices | grep -q '"MPC Controller"' && echo "PASS  the hub lists MPC Controller" || { echo "FAIL  not listed"; FAILED=1; }
curl -s -X POST -H 'Content-Type: application/json' -d '{"device":"MPC Controller","path":"Phone Pick.wav"}' localhost:47800/api/queue >/dev/null
wait $TP || FAILED=1
cat "$S/out.txt"
fail() { echo "FAIL: $1"; cat "$S/hub.log"; exit 1; }
[ -f "$B/From MPC/MPC Controller/Export 1.wav" ] || fail "SEND TO FOLDER didn't land"
[ -f "$B/From MPC/MPC Controller/Bounce.wav" ] || fail "the picked file didn't land"
[ -f "$B/Get Producers Paid/Export 1.wav" ] || fail "SEND TO GPP didn't land"
[ -f "$B/MPC Controller/From Computer/Night Drive.wav" ] || fail "SEND TO MPC didn't land in Beats/MPC Controller/From Computer"
curl -s "localhost:47800/api/list?format=tsv" | grep -q "$(printf '\t')MPC Controller/" && fail "the hub lists the MPC Controller folder"
[ ! -d "$H/Documents" ] || fail "made a Documents folder"
[ -z "$FAILED" ] || fail "see above"
echo "controller test: files all in place"
