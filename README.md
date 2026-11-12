# engine-u2

The portable build of Legend's Unreal II engine, from the Unreal II XMP source drop (UE2 build 2226, package
version 126). CMake with GCC for Linux and MinGW-w64 for Windows, in place of the Visual Studio solution
(`Source/U2XMP.sln`). Game content is never in this repository.

The baseline is `../source-drops/U2XMP_all/depot` (`tools/dev/import-xmp-sources.py` made the first commit from
it: text files only, LF line endings). The GCC port of the shared Epic code was merged from engine-uc2, a port
of the same engine generation (`tools/dev/merge-port.py`).

## Build

```bash
cmake --preset native  && cmake --build --preset native  -j"$(nproc)"   # 32-bit Linux, GCC
cmake --preset windows && cmake --build --preset windows -j"$(nproc)"   # 32-bit Windows, MinGW-w64 (posix threads)
```

| Preset | Output |
|---|---|
| `native` | `build-native/Source/UCC/ucc-bin`: the commandlet host, headless |
| `windows` | `build-windows/Source/Launch/U2XMP.exe`: the game, with the original Win32 client (Window, WinDrv), Direct3D 8 renderer (D3DDrv) and OpenAL audio (ALAudio); `build-windows/Source/UCC/ucc.exe` |

Needs: gcc/g++ with 32-bit multilib, `libexpat` for i386, `g++-mingw-w64-i686-posix`, CMake 3.21 or newer.

Every package is a static library linked whole into the program (`__STATIC_LINK`). Classes, native functions
and package init functions register themselves (`Source/Core/Inc/UnObjBas.h`, `UnScript.h`): a package's
classes are created when the package is bound, as loading its DLL did.

## Run

```bash
tools/dev/mkrun-xmp.sh xmp-native native        # ../run/xmp-native
cd ../run/xmp-native/System && ./ucc-bin verifyclasses
./ucc-bin batchexport ../Maps/XMP-Garden.unr level t3d ../out-t3d

tools/dev/mkrun-xmp.sh xmp-windows windows      # ../run/xmp-windows
tools/dev/wine-shot.sh ../run/xmp-windows/System U2XMP.exe 75 shot.png XMP-Garden -windowed
```

`ucc verifyclasses` compares the C++ layout of every native class with the script packages; it reports no
mismatch on both presets. `tools/dev/mkrun-xmp.sh <name> prebuilt` makes a tree of the drop's own binaries, the
reference the builds are compared against.

## What differs from the Visual Studio build

- **TCHAR is ANSI** (the original is UNICODE). Bare `L"..."` literals in Legend's code became `TEXT("...")`.
- **No Karma.** MathEngine's libraries exist only for MSVC; the engine's no-Karma path is compiled, as Epic's
  Linux build did.
- **No FEAST.** The UI's `Exp(...)` expressions parse to nothing (one warning in the log); the library exists
  only as MSVC static libraries.
- **No RoQ movies, no force feedback (IFC), no NvTriStrip, no expat on Windows**: each exists only as an MSVC
  library; the entry points are present and do nothing.
- **D3DX8** is replaced by `Source/D3DDrv/Src/D3DXCompat.cpp`: the matrix functions are written out, and shader
  assembly is taken from `d3dx9_36.dll` when the system has one.
- `ucc make` does not complete yet (it stops while importing default properties).

## Tools

| Tool | Purpose |
|---|---|
| `tools/dev/merge-port.py` | three-way merge of another UE2 port's changes onto this tree |
| `tools/dev/fix-bitfield-pack.py`, `tail-padding.py` | keep C++ class layouts equal to the script layouts under GCC |
| `tools/dev/wide-literals.py`, `fix-includes.py`, `fix-token-paste.py`, `fix-rc-paths.py` | the mechanical MSVC-to-GCC source fixes, repeatable |
| `tools/dev/errs.sh` | build with `-k` and print an error census |
| `tools/dev/mkrun-xmp.sh`, `wine-shot.sh` | run trees; a wine run with a screenshot |
