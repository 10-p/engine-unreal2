#!/bin/sh
# Makes a run tree of the retail Unreal II for a native build (STUDY E): <work>/run/<name> with the game's content
# folders linked from the retail game (<work>/retail, or $U2_RETAIL_GAME), its System folder copied, and the
# build's programs beside it: unreal2-bin, ucc-bin and the OpenAL Soft library ALAudio loads at run time.
#   mkrun-u2.sh <build dir> <name> [--link]
# --link links the programs instead of copying them (a rebuild is then picked up without making the tree again).
# The System folder is copied anew each time (the inis as the game ships them), as the wine runs' trees are:
#   - StartupFullscreen=False, so the game opens its 1024x768 window (the stock reference runs do the same);
#   - [OpenGLDrv.OpenGLRenderDevice] gets the options the retail ini gives D3DDrv, so pictures compare with the
#     stock game's (OpenGLDrv's own defaults are 4x antialiasing, 16x anisotropy and cubic lightmap filtering).
# The launcher replaces the Windows devices the ini names (WinDrv, D3DDrv) with SDL2Drv and OpenGLDrv itself.
# Run the five goals with tools/test/scenario.py <tree>/System unreal2-bin <out> tools/test/scenarios/u2-goals.scn
# -- -windowed -nosound -FLUSHLOG.
set -eu
[ $# -ge 2 ] || { sed -n 2,13p "$0"; exit 2; }
build=$(cd "$1" && pwd); name=$2; mode=${3:-copy}
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
game=${U2_RETAIL_GAME:-$work/retail}
tree=$work/run/$name
[ -e "$build/unreal2-bin" ] || [ -e "$build/ucc-bin" ] || { echo "no unreal2-bin or ucc-bin in $build: build the SDLLaunch or UCC target first" >&2; exit 2; }
mkdir -p "$tree/System"
for d in Dialog Help Maps Meshes Music Prefabs Scripts Sounds StaticMeshes UIScripts Voice textures; do
  ln -sfn "$game/$d" "$tree/$d"
done
ln -sfn "$game/textures" "$tree/Textures"
rm -f "$tree"/System/*.log "$tree"/System/Shot*.bmp "$tree"/System/Shot*.png
cp -r "$game/System/." "$tree/System/"
cd "$tree/System"
sed -i 's/^StartupFullscreen=True/StartupFullscreen=False/' Unreal2.ini
# (The retail inis end their lines with CR LF; so do these.)
printf '\n[OpenGLDrv.OpenGLRenderDevice]\n%s' "\
DetailTextures=True
HighDetailActors=False
UseCompressedLightmaps=False
UseTrilinear=True
UseVSync=False
ReduceMouseLag=False
LevelOfAnisotropy=1
DetailTexMipBias=0.800000
NumAASamples=0
UseBicubicLightmaps=False
UseHardwareGamma=False
" | sed 's/$/\r/' >> Unreal2.ini
for f in unreal2-bin ucc-bin libopenal.so libopenal.so.1; do
  rm -f "$f"
  [ -e "$build/$f" ] || continue
  if [ "$mode" = --link ]; then ln -s "$build/$f" "$f"; else cp -L "$build/$f" "$f"; fi
done
echo "run tree: $tree"
