#!/usr/bin/env bash
# Real-OBS test: load the plugin in the installed OBS (headless), go live, and check that two extra
# platforms receive video while a third, unreachable one fails cleanly. Usage: obs-live-test.sh <plugin .so>
set -euo pipefail

SO="$1"
WORK="${RUNNER_TEMP:-/tmp}/obs-live"
CFG="$HOME/.config/obs-studio"
mkdir -p "$WORK"
rm -rf "$CFG"
mkdir -p "$CFG/plugins/rally-suite/bin/64bit" "$CFG/basic/profiles/Untitled" "$CFG/plugin_config/rally-suite" "$CFG/plugin_config/obs-websocket"
cp "$SO" "$CFG/plugins/rally-suite/bin/64bit/rally-suite.so"
cp -r data "$CFG/plugins/rally-suite/data"

# OBS 30 reads global.ini; OBS 31+ splits user settings into user.ini. Write both.
for ini in global.ini user.ini; do
  cat > "$CFG/$ini" <<'INI'
[General]
FirstRun=false
[Basic]
Profile=Untitled
ProfileDir=Untitled
SceneCollection=Untitled
SceneCollectionFile=Untitled
[OBSWebSocket]
FirstLoad=false
ServerEnabled=true
ServerPort=4455
AlertsEnabled=false
AuthRequired=false
INI
done
echo '{"alerts_enabled":false,"auth_required":false,"first_load":false,"server_enabled":true,"server_password":"","server_port":4455}' > "$CFG/plugin_config/obs-websocket/config.json"
cat > "$CFG/basic/profiles/Untitled/basic.ini" <<'INI'
[General]
Name=Untitled
[Output]
Mode=Simple
[SimpleOutput]
VBitrate=1500
StreamEncoder=x264
ABitrate=128
[Video]
BaseCX=640
BaseCY=360
OutputCX=640
OutputCY=360
FPSCommon=30
INI
echo '{"type":"rtmp_custom","settings":{"server":"rtmp://127.0.0.1:1935/live","key":"main","use_auth":false}}' > "$CFG/basic/profiles/Untitled/service.json"
cat > "$CFG/plugin_config/rally-suite/targets.json" <<'JSON'
{"auto_start":true,"targets":[
 {"id":"shared","name":"Shared encoder","server":"rtmp://127.0.0.1:1936/live","key":"second","enabled":true,"own_encoder":false,"bitrate":6000},
 {"id":"own","name":"Own encoder","server":"rtmp://127.0.0.1:1937/live","key":"third","enabled":true,"own_encoder":true,"bitrate":1500},
 {"id":"down","name":"Unreachable","server":"rtmp://127.0.0.1:1999/live","key":"x","enabled":true,"own_encoder":false,"bitrate":6000}]}
JSON

cat > "$WORK/ws.mjs" <<'JS'
const [,, type] = process.argv; const ws = new WebSocket('ws://127.0.0.1:4455');
const timer = setTimeout(() => { console.log('ws timeout'); process.exit(1); }, 8000);
ws.onmessage = (e) => { const m = JSON.parse(e.data);
  if (m.op === 0) ws.send(JSON.stringify({ op: 1, d: { rpcVersion: 1 } }));
  else if (m.op === 2) ws.send(JSON.stringify({ op: 6, d: { requestType: type, requestId: '1' } }));
  else if (m.op === 7) { console.log(type, JSON.stringify(m.d.requestStatus)); clearTimeout(timer); ws.close(); process.exitCode = m.d.requestStatus.result ? 0 : 1; } };
ws.onerror = () => { console.log('ws error'); process.exit(1); };
JS

for p in 1935:main 1936:second 1937:third; do
  ffmpeg -nostdin -loglevel info -listen 1 -i "rtmp://127.0.0.1:${p%%:*}/live/${p##*:}" -t 25 -f null - > "$WORK/ff-${p##*:}.log" 2>&1 &
done
Xvfb :99 -screen 0 1600x900x24 > /dev/null 2>&1 &
sleep 2
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 obs --disable-shutdown-check --disable-updater --multi > "$WORK/obs-stdout.log" 2>&1 &
OBS_PID=$!

stop_all() {
  kill "$OBS_PID" 2>/dev/null || true
  for _ in $(seq 1 10); do kill -0 "$OBS_PID" 2>/dev/null || break; sleep 1; done
  kill -9 "$OBS_PID" 2>/dev/null || true
  pkill -f "ffmpeg -nostdin" 2>/dev/null || true
  pkill Xvfb 2>/dev/null || true
}
trap stop_all EXIT

ready=0
for _ in $(seq 1 20); do
  if timeout 10 node "$WORK/ws.mjs" GetVersion > /dev/null 2>&1; then ready=1; break; fi
  sleep 2
done
# Newer OBS opens its first-run setup wizard even with FirstRun=false; close it like a person would.
for _ in 1 2 3; do
  win=$(DISPLAY=:99 xdotool search --name "Auto-Configuration" 2>/dev/null | head -1 || true)
  [ -z "$win" ] && break
  echo "Closing OBS's first-run wizard"
  DISPLAY=:99 xdotool windowactivate --sync "$win" key Escape 2>/dev/null || true
  sleep 2
  # A "are you sure" prompt may follow; Enter accepts it.
  confirm=$(DISPLAY=:99 xdotool search --name "Auto-Configuration" 2>/dev/null | head -1 || true)
  [ -n "$confirm" ] && DISPLAY=:99 xdotool key Return 2>/dev/null || true
  sleep 1
done
DISPLAY=:99 timeout 10 import -window root "$WORK/obs-start.png" 2>/dev/null || true
if [ "$ready" != 1 ]; then
  echo "::error::OBS didn't start or its WebSocket never answered"
  tail -60 "$WORK/obs-stdout.log"
  exit 1
fi

timeout 15 node "$WORK/ws.mjs" StartStream
sleep 18
DISPLAY=:99 timeout 10 import -window root "$WORK/obs-live.png" 2>/dev/null || true
timeout 15 node "$WORK/ws.mjs" StopStream || true
sleep 3
stop_all
trap - EXIT

LOG="$(ls -t "$CFG"/logs/*.txt 2>/dev/null | head -1)"
[ -n "$LOG" ] || { echo "::error::OBS wrote no log"; tail -60 "$WORK/obs-stdout.log"; exit 1; }
cp "$LOG" "$WORK/obs.log"
frames() { grep -o 'frame= *[0-9]*' "$WORK/ff-$1.log" | tail -1 | grep -o '[0-9]*' || echo 0; }
echo "OBS: $(grep -m1 -o 'OBS [0-9.]*' "$LOG" || true)"
echo "Frames received: main=$(frames main) shared=$(frames second) own=$(frames third)"

fail=0
grep -q '\[rally-suite\] loaded' "$LOG" || { echo "::error::Rally Suite did not load"; fail=1; }
[ "$(frames second)" -gt 30 ] || { echo "::error::Shared-encoder platform received no video"; fail=1; }
[ "$(frames third)" -gt 30 ] || { echo "::error::Own-encoder platform received no video"; fail=1; }
grep -q "rally-ms-down-output.*failed" "$LOG" || { echo "::error::Unreachable platform didn't fail cleanly"; fail=1; }
if grep -qiE 'unhandled exception|segmentation fault|crash' "$LOG" "$WORK/obs-stdout.log"; then echo "::error::OBS crashed"; fail=1; fi
if [ "$fail" != 0 ]; then
  echo "::group::OBS log (streaming lines)"
  sed -n "/Startup complete/,\$p" "$LOG" | head -120 || true
  echo "::endgroup::"
  if [ -f "$WORK/obs-live.png" ]; then
    echo "SCREENSHOT-BEGIN"
    convert "$WORK/obs-live.png" -resize 900x -quality 60 jpg:- | base64 -w 0 || true
    echo
    echo "SCREENSHOT-END"
  fi
  echo "::group::Receiver (main)"
  tail -15 "$WORK/ff-main.log" || true
  echo "::endgroup::"
fi
exit "$fail"
