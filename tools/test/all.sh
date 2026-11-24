#!/bin/sh
# The checks of both builds, on the run trees tools/dev/mkrun-xmp.sh makes (<work>/run/xmp-native, xmp-windows):
#   1. `ucc verifyclasses` on each: the C++ class layouts against the shipped script packages
#   2. the Visual C++ ABI build (if build-msvcabi exists): its DLLs in place of the originals, and its game
#      against the MinGW build's
#   3. the A/B run: the Windows build (Direct3D, under wine) against the Linux build (OpenGL), tools/test/ab.py
#   all.sh [map ...]        (default: XMP-Garden)
# Exits 1 when a check fails. Results: <work>/run/ab/<map>/report.json and shot-<tick>.png.
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
run=$(cd "$repo/.." && pwd)/run
fail=0
maps=${*:-XMP-Garden}
"$repo/tools/dev/mkrun-xmp.sh" xmp-native native >/dev/null || exit 2
"$repo/tools/dev/mkrun-xmp.sh" xmp-windows windows >/dev/null || exit 2
verify() {
  "$repo/tools/test/xrun.sh" "$run/$1/System" 300 "$2" verifyclasses
  if grep -aq "All native class layouts match" "$run/$1/System/xrun.out" "$run/$1/System"/[Uu][Cc][Cc].log 2>/dev/null; then
    echo "verifyclasses $1: OK"
  else
    echo "verifyclasses $1: FAILED"; fail=1
  fi
}
verify xmp-native ucc-bin
verify xmp-windows ucc.exe
# The Visual C++ ABI build, when it has been built: the DLL swap check, then its game against the MinGW build's.
if [ -f "$repo/build-msvcabi/U2XMP.exe" ]; then
  "$repo/tools/msvcabi/swap-test.sh" Core Engine Fire IpDrv UWeb Legend ParticleSystems UI U2 Window Editor WinDrv D3DDrv ALAudio | tail -1 || fail=1
  "$repo/tools/dev/mkrun-xmp.sh" xmp-msvcabi msvcabi >/dev/null || exit 2
  "$repo/tools/test/ab.py" "$run/ab/mingw-vs-msvcabi" XMP-Garden --a "$run/xmp-windows/System:U2XMP.exe" --b "$run/xmp-msvcabi/System:U2XMP.exe" --max-diff 0.005 || fail=1
fi
for map in $maps; do
  "$repo/tools/test/ab.py" "$run/ab/$map" "$map" --a "$run/xmp-windows/System:U2XMP.exe" --b "$run/xmp-native/System:u2xmp-bin" || fail=1
done
exit $fail
