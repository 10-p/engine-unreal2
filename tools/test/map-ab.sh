#!/bin/sh
# In-game A/B of retail maps: the game started straight into a map (Unreal2.exe <Map>.un2 -windowed -nosound
# -FLUSHLOG) in the launcher's test run (-TESTRUN: fixed 1/30 s ticks, fixed random seed; UnLaunchTest.h), once with
# the untouched game's DLLs (under our launcher, as retail-goals.sh --reference) and once with ours, pictures taken
# by the game itself ("shot") at fixed ticks, then compared (goals-compare.py) and the two logs diffed (map-ab-log.py).
#   map-ab.sh [--secs 5,15,30,60] [--only stock|ours] [--restock] <Map> [<Map> ...]
# --secs: game seconds after the start of the main loop (the map is loaded by then) at which to take pictures.
# The stock run of a map is kept (<work>/run/maps-ab/<Map>/stock) and only made again with --restock or other
# --secs. Results: <work>/run/maps-ab/<Map>/{stock,ours}/ (t<secs>.png, game.log), compare.txt, log-diff.txt,
# <work>/shots/maps-ab-<Map>.png (stock on top); one line per map in <work>/run/maps-ab/results.txt.
# MAPS_PARTS overrides our parts (default: all ours; a part given as a path is copied from there); MAPS_ARGS adds arguments to the game's command line (for
# example -TESTRANDCHECK: the log then shows in which 10 ticks the two runs' random draws first differ).
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
game=${U2_RETAIL_GAME:-$work/retail}
parts=${MAPS_PARTS:-Core Fire Engine Legend U2Dialog ParticleSystems UI U2 U2AI GlmLibSA}
secs=5,15,30,60; only=; restock=0
while [ $# -gt 0 ]; do
  case $1 in
    --secs) secs=$2; shift 2 ;;
    --only) only=$2; shift 2 ;;
    --restock) restock=1; shift ;;
    *) break ;;
  esac
done
[ $# -gt 0 ] || { sed -n 2,11p "$0"; exit 2; }
ticks=$(echo "$secs" | tr ',' '\n' | awk '{printf "%s%d", (NR>1?",":""), $1*30}')
last=$(echo "$secs" | tr ',' '\n' | sort -n | tail -1)
exitick=$(( last*30 + 5 ))
base=$work/run/maps-ab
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
  sed -i 's/^StartupFullscreen=True/StartupFullscreen=False/' "$t/System/Unreal2.ini"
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

# One run: <Map> <stock|ours> <out dir>
runone() {
  rmap=$1; v=$2; out=$3
  t=$base/tree-$v
  mktree "$t" "$v" || { echo "tree $v not made"; return 1; }
  rm -rf "$out"; mkdir -p "$out"
  printf 'waitlog %d TestRun: tick %d exit\n' $(( 180 + last*10 )) "$exitick" >"$out/scenario.scn"
  python3 "$repo/tools/test/scenario.py" "$t/System" Unreal2.exe "$out" "$out/scenario.scn" -- \
    "$rmap.un2" -windowed -nosound -FLUSHLOG -TESTRUN ${MAPS_ARGS:-} -TESTSHOTS=$ticks -TESTEXIT=$exitick >"$out/scenario.txt" 2>&1
  code=$?
  echo "$secs" >"$out/secs.txt"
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

for map in "$@"; do
  d=$base/$map; mkdir -p "$d"
  if [ "$only" != ours ]; then
    if [ $restock -eq 1 ] || [ ! -f "$d/stock/secs.txt" ] || [ "$(cat "$d/stock/secs.txt")" != "$secs" ]; then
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
