#!/bin/sh
# Runs a Windows program of a run tree under wine on a private display, takes a screenshot after a
# delay, then stops it. The log is the program's own (<System>/<name>.log).
#   wine-shot.sh <System dir> <exe> <seconds> <shot.png> [args...]
# WINEPREFIX defaults to <work folder>/.cache/wine.
set -u
sys=$1; exe=$2; secs=$3; shot=$4; shift 4
here=$(cd "$(dirname "$0")/../.." && pwd)
export WINEPREFIX=${WINEPREFIX:-$here/../.cache/wine}
export WINEDEBUG=${WINEDEBUG:--all}
disp=:$((200 + $$ % 300))
# (drawn by the GPU unless U2_DISPLAY=soft: tools/test/private-display.sh)
"$here/tools/test/private-display.sh" "$disp" 1024x768 >/dev/null 2>&1 &
xvfb=$!
sleep 1.5
cd "$sys" || exit 2
DISPLAY=$disp wine "$exe" "$@" >/dev/null 2>&1 &
sleep "$secs"
ffmpeg -loglevel error -y -f x11grab -video_size 1024x768 -i "$disp" -frames:v 1 "$shot"
# Ask the program to close (it flushes its log on a normal exit), then stop whatever is left.
DISPLAY=$disp wine taskkill /IM "$(basename "$exe")" >/dev/null 2>&1
sleep 6
DISPLAY=$disp wineserver -k 2>/dev/null
sleep 1
kill "$xvfb" 2>/dev/null
wait 2>/dev/null
echo "screenshot: $shot"
