#!/bin/sh
# Saving and loading a game, A/B: the untouched game's DLLs (under our launcher) against ours, in the launcher's
# test run (-TESTRUN, UnLaunchTest.h), as tools/test/map-ab.sh runs maps.
#   save-ab.sh [--exec '<tick>:<cmd>|...'] [--save <tick>] <Map>
# 1. For each side (stock, ours): the game starts in <Map>, runs the --exec commands (e.g. '3450:KEY 49', the
#    key 1), quick-saves at --save (the F5 command QuickSave: Save0.usa) and leaves 60 ticks later; a picture at the
#    tick before the save. The save folder is kept (<out>/save-<side>/).
# 2. Each save is loaded by each side (Unreal2.exe ?load=0): pictures at ticks 5, 30 and 150 after the start.
# Results in <work>/run/save-ab/<Map>/: save-{stock,ours}/, load-<save>-by-<side>/ (t*.png, game.log), cmp.txt (the
# save files compared; pkg-diff.txt: export by export, tools/test/pkg-diff.py), compare-*.txt (pictures), log-*.txt.
# MAPS_ARGS adds arguments to every run's command line.
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
game=${U2_RETAIL_GAME:-$work/retail}
parts=${MAPS_PARTS:-Core Fire Engine Legend U2Dialog ParticleSystems UI U2 U2AI GlmLibSA}
exec_=; save=900
while [ $# -gt 0 ]; do
  case $1 in
    --exec) exec_=$2; shift 2 ;;
    --save) save=$2; shift 2 ;;
    *) break ;;
  esac
done
[ $# -eq 1 ] || { sed -n 2,13p "$0"; exit 2; }
map=$1
base=$work/run/save-ab/$map
trees=$work/run/save-ab
mkdir -p "$base"

mktree() {  # <tree> <stock|ours>
  t=$1
  mkdir -p "$t/System"
  for sub in Dialog Help Maps Meshes Music Prefabs Scripts Sounds StaticMeshes UIScripts Voice textures; do
    ln -sfn "$game/$sub" "$t/$sub"
  done
  ln -sfn "$game/textures" "$t/Textures"
  rm -rf "$t/Save"; rm -f "$t"/System/*.log "$t"/System/Shot*.bmp "$t/System/GlmStock.dll"
  cp -r "$game/System/." "$t/System/"
  # A game folder never started has no Unreal2.ini or User.ini: they are made from Default.ini and DefUser.ini.
  [ -e "$game/System/Unreal2.ini" ] || cp "$t/System/Default.ini" "$t/System/Unreal2.ini"
  [ -e "$game/System/User.ini" ] || cp "$t/System/DefUser.ini" "$t/System/User.ini"
  sed -i 's/^StartupFullscreen=True/StartupFullscreen=False/' "$t/System/Unreal2.ini"
  cp "$repo/build-retail/Unreal2.exe" "$t/System/Unreal2.exe" || return 1
  if [ "$2" = ours ]; then
    for part in $parts; do
      case $part in
        GlmLibSA) cp "$repo/build-retail/GlmLibSA.dll" "$t/System/GlmLib.dll" || return 1 ;;
        *) cp "$repo/build-retail/$part.dll" "$t/System/$part.dll" || return 1 ;;
      esac
    done
  fi
}

shots() {  # <System> <out> <names...>: the game's Shot*.bmp, in order, as <name>.png
  python3 - "$@" <<'EOF'
import glob, os, sys
from PIL import Image
sysdir, out, names = sys.argv[1], sys.argv[2], sys.argv[3:]
for n, f in zip(names, sorted(glob.glob(os.path.join(sysdir, 'Shot*.bmp')))):
    Image.open(f).convert('RGB').save(os.path.join(out, n + '.png')); os.remove(f)
EOF
}

run() {  # <tree> <out> <exit tick> <game args...>
  t=$1; out=$2; ex=$3; shift 3
  rm -rf "$out"; mkdir -p "$out"
  printf 'waitlog %d TestRun: tick %d exit\n' $(( 240 + ex/3 )) "$ex" >"$out/scenario.scn"
  python3 "$repo/tools/test/scenario.py" "$t/System" Unreal2.exe "$out" "$out/scenario.scn" -- "$@" >"$out/scenario.txt" 2>&1
}

# 1. The saves.
for v in stock ours; do
  t=$trees/tree-$v; mktree "$t" $v || exit 2
  out=$base/save-$v
  e="$save:QuickSave"; [ -n "$exec_" ] && e="$exec_|$e"
  run "$t" "$out" $(( save + 60 )) "$map.un2" -windowed -nosound -FLUSHLOG -TESTRUN ${MAPS_ARGS:-} \
    -TESTSHOTS=$(( save - 1 )) -TESTEXIT=$(( save + 60 )) "-TESTEXEC=$e"
  shots "$t/System" "$out" before-save
  cp -r "$t/Save" "$out/Save" 2>/dev/null || echo "$map: no save made by $v"
done
{ for f in $(cd "$base/save-stock/Save" 2>/dev/null && ls); do
    if cmp -s "$base/save-stock/Save/$f" "$base/save-ours/Save/$f"; then echo "$f identical ($(wc -c < "$base/save-ours/Save/$f") bytes)"
    else echo "$f DIFFERS: stock $(wc -c < "$base/save-stock/Save/$f" 2>/dev/null) bytes, ours $(wc -c < "$base/save-ours/Save/$f" 2>/dev/null); first: $(cmp "$base/save-stock/Save/$f" "$base/save-ours/Save/$f" 2>&1 | head -1)"; fi
  done; } >"$base/cmp.txt"
python3 "$repo/tools/test/map-ab-log.py" "$base/save-stock/game.log" "$base/save-ours/game.log" >"$base/log-save.txt" 2>&1
[ -s "$base/save-stock/Save/Save0.usa" ] && [ -s "$base/save-ours/Save/Save0.usa" ] && \
  python3 "$repo/tools/test/pkg-diff.py" "$base/save-stock/Save/Save0.usa" "$base/save-ours/Save/Save0.usa" >"$base/pkg-diff.txt" 2>&1

# 2. Every save loaded by every side.
for s in stock ours; do
  for v in stock ours; do
    t=$trees/tree-$v; mktree "$t" $v || exit 2
    mkdir -p "$t/Save"; cp "$base/save-$s/Save/"* "$t/Save/" 2>/dev/null
    out=$base/load-$s-by-$v
    run "$t" "$out" 160 "?load=0" -windowed -nosound -FLUSHLOG -TESTRUN ${MAPS_ARGS:-} -TESTSHOTS=5,30,150 -TESTEXIT=160
    shots "$t/System" "$out" t005 t030 t150
  done
done
for s in stock ours; do
  python3 "$repo/tools/test/goals-compare.py" "$base/load-stock-by-stock" "$base/load-$s-by-ours" --sheet "$work/shots/save-ab-$map-$s-by-ours.png" >"$base/compare-$s-by-ours.txt" 2>&1
  python3 "$repo/tools/test/map-ab-log.py" "$base/load-stock-by-stock/game.log" "$base/load-$s-by-ours/game.log" >"$base/log-$s-by-ours.txt" 2>&1
done
python3 "$repo/tools/test/goals-compare.py" "$base/load-stock-by-stock" "$base/load-ours-by-stock" --sheet "$work/shots/save-ab-$map-ours-by-stock.png" >"$base/compare-ours-by-stock.txt" 2>&1
python3 "$repo/tools/test/map-ab-log.py" "$base/load-stock-by-stock/game.log" "$base/load-ours-by-stock/game.log" >"$base/log-ours-by-stock.txt" 2>&1
echo "== $map: saves"; cat "$base/cmp.txt"; head -1 "$base/log-save.txt"; head -40 "$base/pkg-diff.txt" 2>/dev/null
for f in compare-stock-by-ours compare-ours-by-ours compare-ours-by-stock; do echo "== $f (against stock save loaded by stock)"; cat "$base/$f.txt"; done
for f in log-stock-by-ours log-ours-by-ours log-ours-by-stock; do echo "== $f: $(head -1 "$base/$f.txt")"; done
