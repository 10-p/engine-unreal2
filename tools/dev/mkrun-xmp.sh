#!/bin/sh
# Makes a run tree for the XMP content of the source drop: <work>/run/<name>/System with the inis, the
# shipped script packages and the built programs, and the content folders linked from the drop.
#   mkrun-xmp.sh <name> native|windows|prebuilt
# native:   ucc-bin from build-native (headless: the ini's viewport manager becomes Engine.Client)
# windows:  U2XMP.exe and ucc.exe from build-windows, plus the drop's OpenAL DLL
# prebuilt: the drop's own Windows binaries, the reference to compare against
set -eu
name=$1; kind=$2
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
drop=${U2_XMP_SOURCES:-$work/source-drops/U2XMP_all/depot}
tree=$work/run/$name
mkdir -p "$tree/System"
for d in Maps Textures Animations StaticMeshes Sounds Music Particles Fonts UIScripts Help; do
  ln -sfn "$drop/$d" "$tree/$d"
done
cd "$tree/System"
if [ "$kind" = prebuilt ]; then
  cp -r "$drop/System/." .
else
  cp "$drop"/System/*.u "$drop"/System/*.int "$drop"/System/*.ini "$drop"/System/Packages.md5 .
fi
rm -f My*.ini Running.ini
case $kind in
  native)
    sed -i 's/^ViewportManager=WinDrv.WindowsClient/ViewportManager=Engine.Client/' U2XMP.ini
    ln -sf "$repo/build-native/Source/UCC/ucc-bin" ucc-bin
    # `ucc-bin make` reads <tree>/<Package>/Classes.
    for p in Core Engine Fire Editor UI ParticleSystems UnrealEd IpDrv UWeb Legend U2 Vehicles Weapons Deployables Pawns; do
      ln -sfn "$repo/Source/$p" "$tree/$p"
    done ;;
  windows)
    cp "$repo/build-windows/Source/Launch/U2XMP.exe" "$repo/build-windows/Source/UCC/ucc.exe" .
    cp "$drop/System/DefOpenAL32.dll" . ;;
  prebuilt) ;;
  *) echo "unknown kind: $kind" >&2; exit 2 ;;
esac
echo "run tree: $tree"
