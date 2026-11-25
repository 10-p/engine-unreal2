#!/bin/sh
# Runs a program of a run tree on a private display (the GPU's; U2_DISPLAY=soft: Xvfb, software GL), with no
# sound device and a time limit.
# A .exe runs under wine. The program's own log is <System>/<name>.log; its output goes to <System>/xrun.out.
#   xrun.sh <System dir> <seconds> <program> [args...]
# WINEPREFIX defaults to <work folder>/.cache/wine. XRUN_SIZE (default 1024x768) is the display's size.
set -u
sys=$1; limit=$2; prog=$3; shift 3
here=$(cd "$(dirname "$0")/../.." && pwd)
export WINEPREFIX=${WINEPREFIX:-$here/../.cache/wine}
export WINEDEBUG=${WINEDEBUG:--all}
export ALSOFT_DRIVERS=${ALSOFT_DRIVERS:-null}
export SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}
# A private display, drawn by the GPU unless U2_DISPLAY=soft (private-display.sh); its number comes from this
# shell's process id.
[ "$("$here/tools/test/private-display.sh" --mode)" = soft ] && export LIBGL_ALWAYS_SOFTWARE=1
disp=:$((200 + $$ % 300))
"$here/tools/test/private-display.sh" "$disp" "${XRUN_SIZE:-1024x768}" >/dev/null 2>&1 &
xvfb=$!
sleep 1.5
cd "$sys" || exit 2
case $prog in
  *.exe) DISPLAY=$disp timeout -k 10 "$limit" wine "$prog" "$@" >xrun.out 2>&1; code=$?
         DISPLAY=$disp wineserver -k 2>/dev/null ;;
  *)     # No address space randomization: a run's addresses (its -TESTRANDTRACE file) compare with another's.
         DISPLAY=$disp timeout -k 10 "$limit" setarch "$(uname -m)" -R "./$prog" "$@" >xrun.out 2>&1; code=$? ;;
esac
kill "$xvfb" 2>/dev/null
wait 2>/dev/null
exit $code
