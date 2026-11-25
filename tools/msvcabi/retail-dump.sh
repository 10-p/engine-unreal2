#!/bin/sh
# What the retail Unreal II says about itself, taken with our UCC.exe (build-retail) running inside the game
# (the swap tree <work>/run/u2-swap, made by retail-swap-test.sh):
#   <work>/analysis/layout/layout-retail.txt   size and variable offsets of every class and struct (ucc layoutdump)
#   <work>/analysis/retail-scripts/<Package>/  the script source the retail packages carry (ucc scriptdump)
#   Source/<Package>/Inc/Retail/<Package>Classes.h
#                                              the C++ headers of the native classes, written by the retail game's
#                                              own Editor DLL as "ucc make" would (ucc headerdump). A class gets
#                                              its '#include "AActor.h"' when Source/<Package>/Inc or its Retail
#                                              folder has that file (retail-cpptext.py writes missing ones);
#                                              script structs the exporter does not declare are added from
#                                              the layout (retail-structs.py); narrow first members get
#                                              GCC_PACK(4) (retail-gccpack.py), the ints that hold pointers
#                                              PTRINT (retail-ptrint.py, from Core's placeholder table).
#   retail-dump.sh [layout] [scripts] [headers]      (all three when none is named)
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
tree=$work/run/u2-swap
[ -d "$tree/System" ] || { echo "no swap tree: run tools/msvcabi/retail-swap-test.sh UCC.exe first"; exit 2; }
cp "$repo/build-retail/UCC.exe" "$tree/System/UCC.exe" || exit 2
[ $# -gt 0 ] || set -- layout scripts headers
game="Core Engine Editor Fire IpDrv UWeb Legend ParticleSystems UI U2 Golem U2Dialog U2AI U2AIOld U2Weapons U2Pawns U2Vehicles U2Decorations Environment"
run() { "$repo/tools/test/xrun.sh" "$tree/System" 900 UCC.exe "$@" || { echo "FAILED: ucc $1"; tail -5 "$tree/System/xrun.out"; exit 1; }; tail -n +1 "$tree/System/xrun.out" | grep -a "written\|FAILED" ; }
for what in "$@"; do
  case $what in
    layout)
      mkdir -p "$work/analysis/layout"
      run layoutdump layout-retail.txt $game
      mv "$tree/System/layout-retail.txt" "$work/analysis/layout/layout-retail.txt" ;;
    scripts)
      mkdir -p "$work/analysis/retail-scripts"
      run scriptdump '..\..\..\analysis\retail-scripts' $game U2CTF U2Test U2XMP U2_Atlantis U2_M01 U2_M07 ;;
    headers)
      # The exporter's ..\<Package>\Inc: the class files of Source/<Package>/Inc, and those of its Retail folder
      # (the retail game's own versions, see retail-cpptext.py), which the header finds first beside itself.
      for p in Core Engine Editor Fire IpDrv UWeb Legend ParticleSystems UI U2; do
        rm -rf "$tree/$p"; mkdir -p "$tree/$p/Inc"
        for f in "$repo/Source/$p/Inc"/*.h "$repo/Source/$p/Inc/Retail"/*.h; do
          [ -f "$f" ] && ln -sf "$f" "$tree/$p/Inc/$(basename "$f")"
        done
      done
      rm -rf "$tree/headers"; mkdir -p "$tree/headers"
      run headerdump '..\headers' Core Engine Editor Fire IpDrv UWeb Legend ParticleSystems UI U2 U2Dialog U2AI
      for h in "$tree"/headers/*Classes.h; do
        p=$(basename "$h" Classes.h)
        if [ -d "$repo/Source/$p" ]; then
          mkdir -p "$repo/Source/$p/Inc/Retail"; cp "$h" "$repo/Source/$p/Inc/Retail/"
          # The script structs the exporter leaves to hand-written headers, declared from the layout.
          [ -f "$work/analysis/layout/layout-retail.txt" ] && python3 "$repo/tools/msvcabi/retail-structs.py" "$work/analysis/layout/layout-retail.txt" "$repo/Source/$p/Inc/Retail/${p}Classes.h" "$repo/Source"
          # A class's narrow first member outside the base class's tail bytes under GCC, as in script.
          python3 "$repo/tools/msvcabi/retail-gccpack.py" "$repo/Source/$p/Inc/Retail/${p}Classes.h"
          # The script ints that hold a C++ pointer (Core's native placeholder table) declared PTRINT.
          python3 "$repo/tools/msvcabi/retail-ptrint.py" "$repo/Source/$p/Inc/Retail/${p}Classes.h"
        else mkdir -p "$work/analysis/retail-headers"; cp "$h" "$work/analysis/retail-headers/"; fi
      done ;;
    *) echo "unknown: $what"; exit 2 ;;
  esac
done
