#!/bin/sh
# Packs the retail Unreal II single-player game with every game DLL built from our source, for Windows.
#
#   package-windows.sh [<commit>]        (default: HEAD)
#
# Builds the given commit in a clean worktree (<work>/dist/src-<commit>, so uncommitted work in progress is not
# packed), then makes, in <work>/dist:
#   Unreal2-ours-<commit>/          the whole game: a copy of <work>/retail (hard links for the unchanged files)
#                                   with our binaries in System/ and the originals kept in System/Original/
#   Unreal2-ours-<commit>.zip       that folder, zipped
#   Unreal2-ours-patch-<commit>.zip only our binaries and the notes, to unpack over an existing installation
# Our binaries: Unreal2.exe, UCC.exe, Core, Engine, Fire, Legend, ParticleSystems, UI, U2, U2AI, U2Dialog, and
# Golem's standalone build (GlmLibSA.dll, shipped as GlmLib.dll).
set -eu
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
game=${U2_RETAIL_GAME:-$work/retail}
rev=$(git -C "$repo" rev-parse --short "${1:-HEAD}")
dist=$work/dist
src=$dist/src-$rev
mkdir -p "$dist"

# 1. A clean build of the commit.
if [ ! -d "$src" ]; then
  git -C "$repo" worktree add --detach "$src" "$rev" >/dev/null
fi
out=$src/build-retail
U2_RETAIL_GAME=$game U2_XMP_SOURCES=${U2_XMP_SOURCES:-$work/source-drops/U2XMP_all/depot} \
python3 "$src/tools/msvcabi/build.py" --retail --out "$out" \
  Core Engine Fire Legend ParticleSystems UI U2 U2AI U2Dialog GlmLibSA UCC Launch

# 2. The game folder.
pkg=$dist/Unreal2-ours-$rev
rm -rf "$pkg"
cp -al "$game" "$pkg"                     # hard links: no extra space for the content
mkdir -p "$pkg/System/Original"
for f in Unreal2.exe UCC.exe Core.dll Engine.dll Fire.dll Legend.dll ParticleSystems.dll UI.dll U2.dll U2AI.dll \
         U2Dialog.dll GlmLib.dll; do
  cp "$game/System/$f" "$pkg/System/Original/$f"
  rm -f "$pkg/System/$f"                  # (break the hard link before writing ours: the original stays untouched)
done
for f in Unreal2.exe UCC.exe; do cp "$out/$f" "$pkg/System/$f"; done
for d in Core Engine Fire Legend ParticleSystems UI U2 U2AI U2Dialog; do cp "$out/$d.dll" "$pkg/System/$d.dll"; done
cp "$out/GlmLibSA.dll" "$pkg/System/GlmLib.dll"
# Logs and saves of the copy are its own (they are written next to the binaries).
for f in "$pkg"/System/*.log; do [ -e "$f" ] && rm -f "$f"; done
cp "$repo/tools/dist/README-ours.txt" "$pkg/README-ours.txt"
sed -i "s/@REV@/$rev/; s/@DATE@/$(date +%Y-%m-%d)/" "$pkg/README-ours.txt"
( cd "$pkg/System" && sha256sum Unreal2.exe UCC.exe Core.dll Engine.dll Fire.dll Legend.dll ParticleSystems.dll \
    UI.dll U2.dll U2AI.dll U2Dialog.dll GlmLib.dll > ../SHA256SUMS-ours.txt )

# 3. The zips.
rm -f "$dist/Unreal2-ours-$rev.zip" "$dist/Unreal2-ours-patch-$rev.zip"
( cd "$dist" && zip -q -r -1 "Unreal2-ours-$rev.zip" "Unreal2-ours-$rev" )
( cd "$pkg" && zip -q "$dist/Unreal2-ours-patch-$rev.zip" README-ours.txt SHA256SUMS-ours.txt \
    System/Unreal2.exe System/UCC.exe System/Core.dll System/Engine.dll System/Fire.dll System/Legend.dll \
    System/ParticleSystems.dll System/UI.dll System/U2.dll System/U2AI.dll System/U2Dialog.dll System/GlmLib.dll \
    System/Original/* )
ls -la "$dist/Unreal2-ours-$rev.zip" "$dist/Unreal2-ours-patch-$rev.zip"
