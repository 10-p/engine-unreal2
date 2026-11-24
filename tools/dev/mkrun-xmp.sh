#!/bin/sh
# Makes a run tree for the XMP content of the source drop: <work>/run/<name>/System with the inis, the
# shipped script packages and the built programs, and the content folders linked from the drop.
#   mkrun-xmp.sh <name> native|windows|msvcabi|prebuilt|swap [Dll ...]
# native:   u2xmp-bin and ucc-bin from build-native (the ini names the SDL2 client and the OpenGL renderer)
# windows:  U2XMP.exe and ucc.exe from build-windows, plus the drop's OpenAL DLL
# msvcabi:  U2XMP.exe, UCC.exe and the fourteen DLLs from build-msvcabi (tools/msvcabi/build.py)
# prebuilt: the drop's own Windows binaries, the reference to compare against
# swap <Dll>...: the drop's binaries, with the named DLLs (Core Engine ...) taken from build-msvcabi
set -eu
name=$1; kind=$2; shift 2
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
drop=${U2_XMP_SOURCES:-$work/source-drops/U2XMP_all/depot}
tree=$work/run/$name
mkdir -p "$tree/System"
for d in Maps Textures Animations StaticMeshes Sounds Music Particles Fonts UIScripts Help; do
  ln -sfn "$drop/$d" "$tree/$d"
done
cd "$tree/System"
if [ "$kind" = prebuilt ] || [ "$kind" = swap ]; then
  cp -r "$drop/System/." .
else
  cp "$drop"/System/*.u "$drop"/System/*.int "$drop"/System/*.ini "$drop"/System/Packages.md5 .
fi
rm -f My*.ini Running.ini
case $kind in
  native)
    # The portable client's drivers in place of the Win32 ones.
    sed -i -e 's/^ViewportManager=WinDrv.WindowsClient/ViewportManager=SDL2Drv.SDL2Client/' \
           -e 's/^RenderDevice=D3DDrv.D3DRenderDevice/RenderDevice=OpenGLDrv.OpenGLRenderDevice/' U2XMP.ini
    # The renderer's options as the shipped ini sets D3DDrv's, so a picture compares with the Windows build's
    # (the driver's own defaults are antialiasing, 16x anisotropy and cubic lightmap filtering).
    cat >> U2XMP.ini <<'INI'

[OpenGLDrv.OpenGLRenderDevice]
DetailTextures=True
HighDetailActors=True
SuperHighDetailActors=True
UseTrilinear=True
UseCompressedLightmaps=True
UseVSync=False
LevelOfAnisotropy=1
DetailTexMipBias=0.800000
NumAASamples=0
UseBicubicLightmaps=False
INI
    ln -sf "$repo/build-native/Source/UCC/ucc-bin" ucc-bin
    ln -sf "$repo/build-native/Source/SDLLaunch/u2xmp-bin" u2xmp-bin
    # `ucc-bin make` reads <tree>/<Package>/Classes.
    for p in Core Engine Fire Editor UI ParticleSystems UnrealEd IpDrv UWeb Legend U2 Vehicles Weapons Deployables Pawns; do
      ln -sfn "$repo/Source/$p" "$tree/$p"
    done ;;
  windows)
    cp "$repo/build-windows/Source/Launch/U2XMP.exe" "$repo/build-windows/Source/UCC/ucc.exe" .
    cp "$drop/System/DefOpenAL32.dll" . ;;
  prebuilt) ;;
  msvcabi)
    # Every program and DLL from the Visual C++ ABI build; from the drop only the libraries that have no source
    # (OpenAL, expat, the force feedback runtime).
    cp "$repo"/build-msvcabi/*.dll "$repo"/build-msvcabi/*.exe .
    cp "$drop/System/DefOpenAL32.dll" "$drop/System/libexpat.dll" "$drop/System/IFC23.dll" . ;;
  swap)
    # The drop's binaries with the DLLs of the Visual C++ ABI build (tools/msvcabi/build.py) in their place.
    for dll in "$@"; do
      cp "$repo/build-msvcabi/$dll.dll" "$dll.dll"
    done ;;
  *) echo "unknown kind: $kind" >&2; exit 2 ;;
esac
echo "run tree: $tree"
