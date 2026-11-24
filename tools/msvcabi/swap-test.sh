#!/bin/sh
# The DLL swap check of the Visual C++ ABI build: the original programs of the XMP drop run the same job twice,
# on their own DLLs and with the named DLLs replaced by the ones tools/msvcabi/build.py made, and the two
# results must be the same bytes. The job: UCC.exe exports a map as text (every actor and every property of it).
#   swap-test.sh [--map XMP-Garden] <Dll> [<Dll> ...]          e.g. swap-test.sh Core
# Trees: <work>/run/xmp-prebuilt and <work>/run/xmp-swap. Exit 1 when a run does not end cleanly or the exports
# differ.
set -u
map=XMP-Garden
if [ "${1:-}" = --map ]; then map=$2; shift 2; fi
[ $# -gt 0 ] || { sed -n 2,7p "$0"; exit 2; }
repo=$(cd "$(dirname "$0")/../.." && pwd)
run=$(cd "$repo/.." && pwd)/run
"$repo/tools/dev/mkrun-xmp.sh" xmp-prebuilt prebuilt >/dev/null || exit 2
"$repo/tools/dev/mkrun-xmp.sh" xmp-swap swap "$@" >/dev/null || exit 2
bad=0
for tree in xmp-prebuilt xmp-swap; do
  rm -f "$run/$tree/out-t3d/myLevel.t3d"
  "$repo/tools/test/xrun.sh" "$run/$tree/System" 600 UCC.exe batchexport "..\\Maps\\$map.unr" level t3d '..\out-t3d'
  code=$?
  echo "$tree: UCC.exe exit code $code"
  [ $code -eq 0 ] || bad=1
done
a=$run/xmp-prebuilt/out-t3d/myLevel.t3d; b=$run/xmp-swap/out-t3d/myLevel.t3d
if [ $bad -eq 0 ] && [ -s "$a" ] && [ -s "$b" ] && cmp -s "$a" "$b"; then
  echo "OK: $map exported the same with $* replaced ($(wc -c < "$b") bytes)"
else
  echo "FAILED: a run did not end cleanly, or the exports differ or are missing ($a, $b)"; exit 1
fi
