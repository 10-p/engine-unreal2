#!/bin/sh
# Saving and loading a game across two native builds (e.g. 32 and 64 bits), in the launcher's test run (-TESTRUN,
# UnLaunchTest.h), as tools/test/save-ab.sh does for the stock and our wine DLLs.
#   save-native-ab.sh [--exec '<tick>:<cmd>|...'] [--save <tick>] <tree A> <tree B> <Map>
# The trees are native run trees (tools/dev/mkrun-u2.sh), named by their folder under <work>/run.
# 1. Each build starts in <Map>, runs the --exec commands, quick-saves at --save (QuickSave: Save0.usa) and leaves
#    60 ticks later; a picture at the tick before the save.
# 2. Each save is loaded by each build (?load=0), quick-saved again at tick 90 (the re-saved file; QuickSave does
#    nothing in the first ticks after a load) and left at tick 160; pictures at ticks 5, 30 and 150. A load run
#    whose log lacks the second "Save=" line did not save again (said in its pkg-*.txt).
# Results in <work>/run/save-native-ab/<Map>/: save-<tree>/ (the save, game.log), load-<save tree>-by-<tree>/ (the
# re-saved Save0.usa, t*.png, game.log), pkg-<save>-by-<tree>.txt (tools/test/pkg-diff.py of a save against its
# re-saved file), compare-*.txt (pictures against the save's own build), log-*.txt. RUN_ARGS adds arguments.
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
exec_=; save=900
while [ $# -gt 0 ]; do
  case $1 in
    --exec) exec_=$2; shift 2 ;;
    --save) save=$2; shift 2 ;;
    *) break ;;
  esac
done
[ $# -eq 3 ] || { sed -n 2,12p "$0"; exit 2; }
A=$1; B=$2; map=$3
base=$work/run/save-native-ab/$map
mkdir -p "$base"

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
  t=$work/run/$1; out=$2; ex=$3; shift 3
  rm -rf "$out"; mkdir -p "$out"
  rm -f "$t"/System/Shot*.bmp
  printf 'waitlog %d TestRun: tick %d exit\n' $(( 600 + ex )) "$ex" >"$out/scenario.scn"
  python3 "$repo/tools/test/scenario.py" "$t/System" unreal2-bin "$out" "$out/scenario.scn" -- "$@" >"$out/scenario.txt" 2>&1
}

# 1. The saves.
for v in $A $B; do
  t=$work/run/$v; rm -rf "$t/Save"
  out=$base/save-$v
  e="$save:QuickSave"; [ -n "$exec_" ] && e="$exec_|$e"
  run $v "$out" $(( save + 60 )) "$map.un2" -windowed -nosound -FLUSHLOG -TESTRUN ${RUN_ARGS:-} \
    -TESTSHOTS=$(( save - 1 )) -TESTEXIT=$(( save + 60 )) "-TESTEXEC=$e"
  shots "$t/System" "$out" before-save
  cp -r "$t/Save" "$out/Save" 2>/dev/null || echo "$map: no save made by $v"
done

# 2. Every save loaded and saved again by every build.
for s in $A $B; do
  for v in $A $B; do
    t=$work/run/$v; rm -rf "$t/Save"; mkdir -p "$t/Save"; cp "$base/save-$s/Save/"* "$t/Save/" 2>/dev/null
    out=$base/load-$s-by-$v
    run $v "$out" 160 "?load=0" -windowed -nosound -FLUSHLOG -TESTRUN ${RUN_ARGS:-} -TESTSHOTS=5,30,150 -TESTEXIT=160 \
      "-TESTEXEC=90:QuickSave"
    shots "$t/System" "$out" t005 t030 t150
    cp "$t/Save/Save0.usa" "$out/Save0.usa" 2>/dev/null || echo "$map: $v did not save $s's game again"
    { [ "$(grep -ac '^Log: Save=' "$out/game.log")" -ge 2 ] || echo "NOT SAVED AGAIN: the file is the loaded save"
      python3 "$repo/tools/test/pkg-diff.py" "$base/save-$s/Save/Save0.usa" "$out/Save0.usa"; } >"$base/pkg-$s-by-$v.txt" 2>&1
  done
done
for s in $A $B; do
  # (A save loaded and saved again by each build: the two files side by side.)
  python3 "$repo/tools/test/pkg-diff.py" "$base/load-$s-by-$A/Save0.usa" "$base/load-$s-by-$B/Save0.usa" >"$base/pkg-$s-resaved-$A-vs-$B.txt" 2>&1
  for v in $A $B; do
    [ $s = $v ] && continue
    python3 "$repo/tools/test/goals-compare.py" "$base/load-$s-by-$s" "$base/load-$s-by-$v" >"$base/compare-$s-by-$v.txt" 2>&1
    python3 "$repo/tools/test/map-ab-log.py" "$base/load-$s-by-$s/game.log" "$base/load-$s-by-$v/game.log" >"$base/log-$s-by-$v.txt" 2>&1
  done
done
python3 "$repo/tools/test/goals-compare.py" "$base/save-$A" "$base/save-$B" >"$base/compare-saves.txt" 2>&1
echo "== $map: saves"; ls -l "$base"/save-*/Save/Save0.usa 2>/dev/null
for f in "$base"/pkg-*.txt; do echo "== $(basename "$f")"; head -12 "$f"; done
for f in "$base"/compare-*.txt; do echo "== $(basename "$f")"; cat "$f"; done
for f in "$base"/log-*.txt; do echo "== $(basename "$f"): $(head -1 "$f")"; done
