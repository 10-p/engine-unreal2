#!/bin/sh
# The five goals (<work>/PLAN.md) on the retail Unreal II with some of its parts replaced by ours: the swap tree
# <work>/run/u2-swap (made by tools/msvcabi/retail-swap-test.sh) gets the named parts from build-retail, the
# scenario tools/test/scenarios/u2-goals.scn drives the game from start to control of the character, and every
# picture is compared with the stock game's run of the same scenario (<work>/run/stock/goals).
#   retail-goals.sh [--stock] <part> [<part> ...]     parts: Unreal2.exe, or a DLL's name (Fire, WinDrv, ...)
#   retail-goals.sh --stock                           runs the untouched game again (<work>/run/u2-retail) instead,
#                                                     to see how much two stock runs differ
# The parts already swapped into the tree stay; "retail-swap-test.sh UCC.exe" resets it to stock first.
# Exit 1 when the game does not get through the scenario or a picture is not the stock scene.
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
ref=$work/run/stock/goals
[ $# -gt 0 ] || { sed -n 2,10p "$0"; exit 2; }
if [ "$1" = --stock ]; then
  tree=$work/run/u2-retail; out=$work/run/stock/goals-again; name=stock
else
  tree=$work/run/u2-swap; name=$(echo "$*" | tr ' ' '+'); out=$work/run/swap/goals-$name
  [ -d "$tree/System" ] || { echo "no swap tree: run tools/msvcabi/retail-swap-test.sh UCC.exe first"; exit 2; }
  for part in "$@"; do
    case $part in
      *.exe) cp "$repo/build-retail/$part" "$tree/System/$part" || exit 2 ;;
      *)     cp "$repo/build-retail/$part.dll" "$tree/System/$part.dll" || exit 2 ;;
    esac
  done
fi
rm -rf "$out"
# (No -FLUSHLOG: the scenario's waits were set against the stock program's log, which reaches the file in blocks.)
python3 "$repo/tools/test/scenario.py" "$tree/System" Unreal2.exe "$out" "$repo/tools/test/scenarios/u2-goals.scn" -- -windowed -nosound || exit 1
if grep -a -q "^Critical" "$out/game.log"; then echo "FAILED: the game reported an error:"; grep -a "^Critical" "$out/game.log" | head -5; exit 1; fi
mkdir -p "$work/shots"
python3 "$repo/tools/test/goals-compare.py" "$ref" "$out" --sheet "$work/shots/goals-$name-vs-stock.png"
