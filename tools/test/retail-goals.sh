#!/bin/sh
# The five goals (<work>/PLAN.md) on the retail Unreal II with some of its parts replaced by ours: the swap tree
# <work>/run/u2-swap (made by tools/msvcabi/retail-swap-test.sh) gets the named parts from build-retail, the
# scenario tools/test/scenarios/u2-goals.scn drives the game from start to control of the character, and every
# picture is compared with the reference run of the same scenario (<work>/run/stock/goals-ref).
#   retail-goals.sh <part> [<part> ...]     parts: Unreal2.exe, or a DLL's name (Core, Fire, U2AI, ...)
#   retail-goals.sh --reference             makes the reference: the stock DLLs under our launcher. (Our launcher,
#                                           because the scenario needs its -FLUSHLOG: the stock one writes its
#                                           log in blocks, and when a line reaches the file then depends on how
#                                           much was logged. Our launcher itself was checked against the stock
#                                           one's pictures.) Run it twice to see how much two runs differ.
# The parts already swapped into the tree stay; "retail-swap-test.sh UCC.exe" resets it to stock first, and
# --reference resets every DLL to the stock one.
# Exit 1 when the game does not get through the scenario or a picture is not the reference's scene.
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
ref=$work/run/stock/goals-ref
game=${U2_RETAIL_GAME:-$work/retail}
[ $# -gt 0 ] || { sed -n 2,14p "$0"; exit 2; }
tree=$work/run/u2-swap
[ -d "$tree/System" ] || { echo "no swap tree: run tools/msvcabi/retail-swap-test.sh UCC.exe first"; exit 2; }
if [ "$1" = --reference ]; then
  cp "$game"/System/*.dll "$tree/System/" || exit 2
  cp "$repo/build-retail/Unreal2.exe" "$tree/System/Unreal2.exe" || exit 2
  name=reference; out=$ref; [ -d "$ref" ] && out=$work/run/stock/goals-ref-again
else
  [ -d "$ref" ] || { echo "no reference run: retail-goals.sh --reference first"; exit 2; }
  name=$(echo "$*" | tr ' ' '+'); out=$work/run/swap/goals-$name
  cp "$repo/build-retail/Unreal2.exe" "$tree/System/Unreal2.exe" || exit 2
  for part in "$@"; do
    case $part in
      *.exe) cp "$repo/build-retail/$part" "$tree/System/$part" || exit 2 ;;
      GlmLibSA) cp "$repo/build-retail/GlmLibSA.dll" "$tree/System/GlmLib.dll" || exit 2; rm -f "$tree/System/GlmStock.dll" ;;   # the standalone Golem
      *)     cp "$repo/build-retail/$part.dll" "$tree/System/$part.dll" || exit 2 ;;
    esac
  done
fi
rm -rf "$out"
python3 "$repo/tools/test/scenario.py" "$tree/System" Unreal2.exe "$out" "$repo/tools/test/scenarios/u2-goals.scn" -- -windowed -nosound -FLUSHLOG || exit 1
if grep -a -q "^Critical" "$out/game.log"; then echo "FAILED: the game reported an error:"; grep -a "^Critical" "$out/game.log" | head -5; exit 1; fi
[ "$out" = "$ref" ] && { echo "reference made: $ref"; exit 0; }
mkdir -p "$work/shots"
python3 "$repo/tools/test/goals-compare.py" "$ref" "$out" --sheet "$work/shots/goals-$name-vs-reference.png"
