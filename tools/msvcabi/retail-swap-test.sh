#!/bin/sh
# The swap check on the retail Unreal II: a copy of the retail game's System folder (<work>/run/u2-swap, content
# linked from <work>/retail) gets the named parts from build-retail (tools/msvcabi/build.py --retail) in place of
# the stock ones, and our run must give what the untouched game gives (<work>/run/u2-retail): UCC exports a level
# as text (every actor and every property of it), byte for byte.
#   retail-swap-test.sh [--map TutA] <part> [<part> ...]      parts: UCC.exe, or a DLL's name (Core, Fire, ...)
# Without UCC.exe among the parts the stock UCC.exe runs the swapped DLLs. Exit 1 when a run does not end cleanly
# or the export differs.
set -u
map=TutA
if [ "${1:-}" = --map ]; then map=$2; shift 2; fi
[ $# -gt 0 ] || { sed -n 2,8p "$0"; exit 2; }
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
game=${U2_RETAIL_GAME:-$work/retail}
tree=$work/run/u2-swap
mkdir -p "$tree/System" "$tree/out" "$tree/out-stock"
for d in Dialog Help Maps Meshes Music Prefabs Scripts Sounds StaticMeshes UIScripts Voice textures; do
  ln -sfn "$game/$d" "$tree/$d"
done
ln -sfn "$game/textures" "$tree/Textures"
cp -r "$game/System/." "$tree/System/"
# A game folder never started has no Unreal2.ini or User.ini: they are made from Default.ini and DefUser.ini.
[ -e "$game/System/Unreal2.ini" ] || cp "$tree/System/Default.ini" "$tree/System/Unreal2.ini"
[ -e "$game/System/User.ini" ] || cp "$tree/System/DefUser.ini" "$tree/System/User.ini"
sed -i 's/^StartupFullscreen=True/StartupFullscreen=False/' "$tree/System/Unreal2.ini"
cp "$game/System/UCC.exe" "$tree/System/UCCstock.exe"
for part in "$@"; do
  case $part in
    *.exe) cp "$repo/build-retail/$part" "$tree/System/$part" ;;
    GlmLibSA) cp "$repo/build-retail/GlmLibSA.dll" "$tree/System/GlmLib.dll"; rm -f "$tree/System/GlmStock.dll" ;;   # the standalone Golem
    *)     cp "$repo/build-retail/$part.dll" "$tree/System/$part.dll" ;;
  esac
done
bad=0
# The reference: the untouched game's own export (<work>/run/u2-retail, made once and kept).
ref=$work/run/stock/export-$map
if [ ! -s "$ref/MyLevel.t3d" ]; then
  stock=$work/run/u2-retail
  [ -d "$stock/System" ] || { echo "no stock run tree at $stock"; exit 2; }
  mkdir -p "$ref" "$stock/out-export"; rm -f "$stock/out-export/MyLevel.t3d"
  "$repo/tools/test/xrun.sh" "$stock/System" 600 UCC.exe batchexport "..\\Maps\\$map.un2" level t3d '..\out-export' || bad=1
  cp "$stock/out-export/MyLevel.t3d" "$ref/MyLevel.t3d" 2>/dev/null || bad=1
fi
rm -f "$tree/out/MyLevel.t3d"
"$repo/tools/test/xrun.sh" "$tree/System" 600 UCC.exe batchexport "..\\Maps\\$map.un2" level t3d '..\out' || bad=1
a=$ref/MyLevel.t3d; b=$tree/out/MyLevel.t3d
if [ $bad -eq 0 ] && [ -s "$a" ] && [ -s "$b" ] && cmp -s "$a" "$b"; then
  echo "OK: retail $map exported as the untouched game exports it, with $* replaced ($(wc -c < "$b") bytes)"
else
  echo "FAILED: a run did not end cleanly, or the export differs from the untouched game's or is missing ($a, $b)"; exit 1
fi
