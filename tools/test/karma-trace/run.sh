#!/bin/sh
# One arm of a Karma A/B scenario: the game in the test run (-TESTRUN, UnLaunchTest.h) with the Karma call trace
# (-KARMATRACE, Source/KarmaTrace) on a private display; the trace, the log and the game's own pictures go to <out>.
#   run.sh <scenario> <arm> <out dir>
# <arm>: stock (the retail DLLs under our Unreal2.exe, wine; KAB_STOCK, default <work>/run/karma-ab/tree-stock) or the
# name of a native run tree (<work>/run/karma-ab/<arm>, unreal2-bin built with U2_KARMA_TRACE).
# Scenarios:
#   combat     m01a: a Skaarj summoned at tick 1200 fights (the player fires back), is killed at 1810 and its
#              Golem ragdoll falls; "Where" every 100 ticks and at 2380; exit at 2400
#   ragdoll    m01a: a light Skaarj summoned at 1200, killed at 1240; "Where" every 40 ticks; exit at 1620
# (The stock Core keeps a command line of about a thousand characters: the commands are kept short.)
#   levelchange TutA, "open m01a" at tick 300 (the level's McdSpace destroyed, m01a's made); exit at 900
#   tuta       TutA for 1805 ticks with -TESTRANDCHECK
#   tuta-plain TutA for 1805 ticks (the level sweep's run: its exit number checks that the trace changes nothing)
# KAB_NOTRACE=1 runs without the trace (the same command line otherwise). WINEPREFIX is required for the stock arm.
set -u
[ $# -eq 3 ] || { sed -n 2,13p "$0"; exit 2; }
scen=$1; arm=$2; out=$3
repo=$(cd "$(dirname "$0")/../../.." && pwd)
work=$(cd "$repo/.." && pwd)
cheats=0; args=""
case $scen in
  combat)
    map=m01a; cls=U2SkaarjMedium; exit_tick=2400; shots=1230,1500,1790,1830,1900,2390; cheats=1
    ex="1200:Summon U2Pawns.$cls"
    for t in 1260 1320 1380 1440 1500 1560 1620 1680 1740; do ex="$ex|$t:Fire"; done
    ex="$ex|1800:SetHealth 1 ${cls}0|1810:Damage 10 ${cls}0"
    for t in $(seq 1820 100 2320) 2380; do ex="$ex|$t:Where ${cls}0"; done ;;
  ragdoll)
    map=m01a; cls=U2SkaarjLight; exit_tick=1620; shots=1230,1260,1320,1440,1600; cheats=1
    ex="1200:Summon U2Pawns.$cls|1230:SetHealth 1 ${cls}0|1240:Damage 10 ${cls}0"
    for t in $(seq 1240 40 1600); do ex="$ex|$((t+1)):Where ${cls}0"; done ;;
  levelchange)
    map=TutA; exit_tick=900; shots=299,850; ex="300:open m01a"; cheats=1 ;;
  tuta)
    map=TutA; exit_tick=1805; shots=150,450,900,1800; ex=""; args=-TESTRANDCHECK ;;
  tuta-plain)
    map=TutA; exit_tick=1805; shots=150,450,900,1800; ex="" ;;
  *) echo "run.sh: no scenario $scen"; exit 2 ;;
esac
mkdir -p "$out"; out=$(cd "$out" && pwd)
rm -f "$out"/*.png "$out"/game.log "$out"/trace.kt
if [ "$arm" = stock ]; then
  tree=${KAB_STOCK:-$work/run/karma-ab/tree-stock}; prog=Unreal2.exe
  [ -n "${WINEPREFIX:-}" ] || { echo "run.sh: set WINEPREFIX (a prefix of your own)"; exit 2; }
  trace="Z:$(echo "$out/trace.kt" | tr / '\\')"
  # The stock launcher has no -ini: overrides: the cheats are switched in the tree's User.ini for the run.
  sed -i "s/^bCheatsEnabled=[a-z]*/bCheatsEnabled=$( [ $cheats = 1 ] && echo true || echo false)/" "$tree/System/User.ini"
else
  tree=$work/run/karma-ab/$arm; prog=unreal2-bin; trace=$out/trace.kt
  [ $cheats = 1 ] && args="$args -ini:User:[Engine.PlayerController]:bCheatsEnabled=True"
fi
[ "${KAB_NOTRACE:-0}" = 1 ] && trace=
sys=$tree/System
rm -f "$sys"/Shot*.bmp
printf 'waitlog %d TestRun: tick %d exit\n' $(( 600 + exit_tick / 2 )) "$exit_tick" >"$out/scenario.scn"
set -- "$map.un2" -windowed -nosound -FLUSHLOG -TESTRUN -TESTEXIT=$exit_tick -TESTSHOTS=$shots $args
[ -n "$trace" ] && set -- "$@" "-KARMATRACE=$trace"
[ -n "$ex" ] && set -- "$@" "-TESTEXEC=$ex"
printf "%s\n" "$@" >"$out/args.txt"
python3 "$repo/tools/test/scenario.py" "$sys" "$prog" "$out" "$out/scenario.scn" -- "$@" >"$out/scenario.txt" 2>&1
code=$?
python3 - "$sys" "$out" "$shots" <<'EOF'
import glob, os, sys
from PIL import Image
sysdir, out, shots = sys.argv[1], sys.argv[2], sys.argv[3].split(',')
for t, f in zip(shots, sorted(glob.glob(os.path.join(sysdir, 'Shot*.bmp')))):
    Image.open(f).convert('RGB').save(os.path.join(out, 'shot-%s.png' % t))
    os.remove(f)
EOF
[ "$arm" = stock ] && sed -i 's/^bCheatsEnabled=[a-z]*/bCheatsEnabled=false/' "$tree/System/User.ini"
r=$(sed -n 's/.*TestRun: tick [0-9]* exit rand\[\([0-9-]*\)\].*/\1/p' "$out/game.log" | tail -1)
echo "$scen $arm: scenario exit $code, exit rand ${r:-?}, $(wc -l <"$out/trace.kt" 2>/dev/null || echo 0) trace lines"
