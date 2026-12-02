#!/bin/sh
# In-game A/B of retail maps: the game started straight into a map (Unreal2.exe <Map>.un2 -windowed -nosound
# -FLUSHLOG) in the launcher's test run (-TESTRUN: fixed 1/30 s ticks, fixed random seed; UnLaunchTest.h), once with
# the untouched game's DLLs (under our launcher, as retail-goals.sh --reference) and once with ours, pictures taken
# by the game itself ("shot") at fixed ticks, then compared (goals-compare.py) and the two logs diffed (map-ab-log.py).
#   map-ab.sh [--secs 5,15,30,60] [--exec '<tick>:<cmd>|...'] [--only stock|ours] [--restock] <Map> [<Map> ...]
# --secs: game seconds after the start of the main loop (the map is loaded by then) at which to take pictures.
# --exec: console commands at ticks (-TESTEXEC; "KEY <n>" presses input key n, e.g. '3600:KEY 49' = key 1).
# The stock run of a map is kept (<work>/run/maps-ab/<Map>/stock) and only made again with --restock or other
# --secs. Results: <work>/run/maps-ab/<Map>/{stock,ours}/ (t<secs>.png, game.log), compare.txt, log-diff.txt,
# <work>/shots/maps-ab-<Map>.png (stock on top); one line per map in <work>/run/maps-ab/results.txt.
# MAPS_PARTS overrides our parts (default: all ours; a part given as a path is copied from there); MAPS_ARGS adds arguments to the game's command line (for
# example -TESTRANDCHECK: the log then shows in which 10 ticks the two runs' random draws first differ); MAPS_BASE
# puts the trees and results somewhere other than <work>/run/maps-ab.
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
game=${U2_RETAIL_GAME:-$work/retail}
parts=${MAPS_PARTS:-Core Fire Engine Legend U2Dialog ParticleSystems UI U2 U2AI GlmLibSA}
secs=5,15,30,60; only=; restock=0; exec_=
while [ $# -gt 0 ]; do
  case $1 in
    --secs) secs=$2; shift 2 ;;
    --exec) exec_=$2; shift 2 ;;
    --only) only=$2; shift 2 ;;
    --restock) restock=1; shift ;;
    *) break ;;
  esac
done
[ $# -gt 0 ] || { sed -n 2,12p "$0"; exit 2; }
ticks=$(echo "$secs" | tr ',' '\n' | awk '{printf "%s%d", (NR>1?",":""), $1*30}')
last=$(echo "$secs" | tr ',' '\n' | sort -n | tail -1)
exitick=$(( last*30 + 5 ))
base=${MAPS_BASE:-$work/run/maps-ab}
mkdir -p "$base" "$work/shots"

# A tree of the game: content linked, System copied, then the variant's DLLs.
mktree() {  # <tree> <stock|ours>
  t=$1
  mkdir -p "$t/System"
  for sub in Dialog Help Maps Meshes Music Prefabs Scripts Sounds StaticMeshes UIScripts Voice textures; do
    ln -sfn "$game/$sub" "$t/$sub"
  done
  ln -sfn "$game/textures" "$t/Textures"
  rm -f "$t"/System/*.log "$t"/System/Shot*.bmp "$t/System/GlmStock.dll"
  cp -r "$game/System/." "$t/System/"
  # A game folder never started has no Unreal2.ini or User.ini: they are made from Default.ini and DefUser.ini.
  [ -e "$game/System/Unreal2.ini" ] || cp "$t/System/Default.ini" "$t/System/Unreal2.ini"
  [ -e "$game/System/User.ini" ] || cp "$t/System/DefUser.ini" "$t/System/User.ini"
  sed -i 's/^StartupFullscreen=True/StartupFullscreen=False/' "$t/System/Unreal2.ini"
  # No mouse look: the GPU display (tools/test/private-display.sh) is a window on the desktop, and a pointer
  # passing over it turns the player's view in one run and not in the other.
  sed -i 's/^MouseSensitivity=.*/MouseSensitivity=0.000000/' "$t/System/User.ini"
  cp "$repo/build-retail/Unreal2.exe" "$t/System/Unreal2.exe" || return 1
  if [ "$2" = ours ]; then
    for part in $parts; do
      case $part in
        *.exe) cp "$repo/build-retail/$part" "$t/System/$part" || return 1 ;;
        GlmLibSA) cp "$repo/build-retail/GlmLibSA.dll" "$t/System/GlmLib.dll" || return 1 ;;
        /*) cp "$part" "$t/System/" || return 1 ;;   # a DLL from another build folder, by its path
        *) cp "$repo/build-retail/$part.dll" "$t/System/$part.dll" || return 1 ;;
      esac
    done
  fi
}

# Stray game processes (Unreal2.exe, UCC.exe and wineserver of this wine prefix, left by an earlier test):
# reported and stopped by PID before and after each run. Then the prefix's wineserver is shut down, which also ends
# wine's own helper processes (winedevice.exe, services.exe, ...) that would otherwise stay behind.
wineserver_bin=$(command -v wineserver || ls /usr/lib/*/wine/wineserver /usr/lib/wine/wineserver 2>/dev/null | head -1)
strays() {  # <when>
  for p in $(pgrep -x Unreal2.exe; pgrep -x UCC.exe; pgrep -x wineserver); do
    # Games of other wine prefixes belong to other tests and are left alone.
    tr '\0' '\n' < "/proc/$p/environ" 2>/dev/null | grep -qx "WINEPREFIX=${WINEPREFIX:-$work/.cache/wine}" || continue
    echo "$(date +%H:%M) map-ab: $1: stray $(ps -o pid=,args= -p "$p" | cut -c1-80), stopped" | tee -a "$base/strays.log" >&2
    kill "$p" 2>/dev/null
  done
  [ -n "$wineserver_bin" ] && WINEPREFIX=${WINEPREFIX:-$work/.cache/wine} "$wineserver_bin" -k 2>/dev/null
}

# One run: <Map> <stock|ours> <out dir>
runone() {
  rmap=$1; v=$2; out=$3
  strays "before $rmap $v"
  t=$base/tree-$v
  mktree "$t" "$v" || { echo "tree $v not made"; return 1; }
  rm -rf "$out"; mkdir -p "$out"
  # (A loaded machine runs the fixed ticks slowly: a generous limit. Then the game is given time to shut down by
  # itself, so that the logs end alike.)
  printf 'waitlog %d TestRun: tick %d exit\nwaitexit 60\n' $(( 600 + last*30 )) "$exitick" >"$out/scenario.scn"
  python3 "$repo/tools/test/scenario.py" "$t/System" Unreal2.exe "$out" "$out/scenario.scn" -- \
    "$rmap.un2" -windowed -nosound -FLUSHLOG -TESTRUN ${MAPS_ARGS:-} -TESTSHOTS=$ticks -TESTEXIT=$exitick \
    ${exec_:+"-TESTEXEC=$exec_"} >"$out/scenario.txt" 2>&1
  code=$?
  sleep 2; strays "after $rmap $v"
  echo "$key" >"$out/secs.txt"
  # The game's shots, in the order taken, named by their game second.
  python3 - "$t/System" "$out" "$secs" <<'EOF'
import glob, os, sys
from PIL import Image
sysdir, out, secs = sys.argv[1], sys.argv[2], sys.argv[3].split(',')
shots = sorted(glob.glob(os.path.join(sysdir, 'Shot*.bmp')))
for s, f in zip(secs, shots):
    Image.open(f).convert('RGB').save(os.path.join(out, 't%03ds.png' % int(s)))
    os.remove(f)
EOF
  return $code
}

key=$secs${exec_:+ exec $exec_}   # what a kept stock run was made with
for map in "$@"; do
  d=$base/$map; mkdir -p "$d"
  if [ "$only" != ours ]; then
    if [ $restock -eq 1 ] || [ ! -f "$d/stock/secs.txt" ] || [ "$(cat "$d/stock/secs.txt")" != "$key" ]; then
      runone "$map" stock "$d/stock" || echo "$map: the stock run did not end as planned (see $d/stock/scenario.txt)"
    fi
  fi
  [ "$only" = stock ] && continue
  runone "$map" ours "$d/ours"; ok=$?
  python3 "$repo/tools/test/goals-compare.py" "$d/stock" "$d/ours" --sheet "$work/shots/maps-ab-$map.png" >"$d/compare.txt" 2>&1
  python3 "$repo/tools/test/map-ab-log.py" "$d/stock/game.log" "$d/ours/game.log" >"$d/log-diff.txt" 2>&1
  pics=$(grep -c 'mean difference' "$d/compare.txt")
  worst=$(sed -n 's/.*mean difference *\([0-9.]*\)%.*/\1/p' "$d/compare.txt" | sort -n | tail -1)
  rs=$(sed -n 's/.*TestRun: tick [0-9]* exit rand\[\([0-9-]*\)\].*/\1/p' "$d/stock/game.log" | tail -1)
  ro=$(sed -n 's/.*TestRun: tick [0-9]* exit rand\[\([0-9-]*\)\].*/\1/p' "$d/ours/game.log" | tail -1)
  printf '%-22s run %s, %s pictures, worst mean difference %s%%, exit rand stock %s ours %s, %s\n' "$map" \
    "$( [ $ok -eq 0 ] && echo ok || echo FAILED)" "$pics" "${worst:-?}" "${rs:-?}" "${ro:-?}" "$(head -1 "$d/log-diff.txt")" \
    | tee -a "$base/results.txt"
done
