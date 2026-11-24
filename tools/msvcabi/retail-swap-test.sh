#!/bin/sh
# The swap check on the retail Unreal II: a copy of the retail game's System folder (<work>/run/u2-swap, content
# linked from <work>/retail) gets the named parts from build-retail (tools/msvcabi/build.py --retail) in place of
# the stock ones, and our run must give what the stock program gives in the same folder: UCC exports a level
# as text (every actor and every property of it), byte for byte.
#   retail-swap-test.sh [--map TutA] <part> [<part> ...]      parts: UCC.exe, or a DLL's name (Core, Fire, ...)
# The stock UCC.exe stays beside ours as UCCstock.exe. Exit 1 when a run does not end cleanly or the exports differ.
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
sed -i 's/^StartupFullscreen=True/StartupFullscreen=False/' "$tree/System/Unreal2.ini"
cp "$game/System/UCC.exe" "$tree/System/UCCstock.exe"
for part in "$@"; do
  case $part in
    *.exe) cp "$repo/build-retail/$part" "$tree/System/$part" ;;
    *)     cp "$repo/build-retail/$part.dll" "$tree/System/$part.dll" ;;
  esac
done
bad=0
rm -f "$tree/out/MyLevel.t3d" "$tree/out-stock/MyLevel.t3d"
"$repo/tools/test/xrun.sh" "$tree/System" 600 UCCstock.exe batchexport "..\\Maps\\$map.un2" level t3d '..\out-stock' || bad=1
"$repo/tools/test/xrun.sh" "$tree/System" 600 UCC.exe batchexport "..\\Maps\\$map.un2" level t3d '..\out' || bad=1
a=$tree/out-stock/MyLevel.t3d; b=$tree/out/MyLevel.t3d
if [ $bad -eq 0 ] && [ -s "$a" ] && [ -s "$b" ] && cmp -s "$a" "$b"; then
  echo "OK: retail $map exported the same with $* replaced ($(wc -c < "$b") bytes)"
else
  echo "FAILED: a run did not end cleanly, or the exports differ or are missing ($a, $b)"; exit 1
fi
