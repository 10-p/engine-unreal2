# engine-u2

The portable build of Legend's Unreal II engine, from the Unreal II XMP source drop (UE2 build 2226, package
version 126). CMake with GCC for Linux and MinGW-w64 for Windows, in place of the Visual Studio solution
(`Source/U2XMP.sln`). Game content is never in this repository, and nothing in it names a path outside it: the
tools that read other trees take them as arguments or environment variables.

The baseline is `../source-drops/U2XMP_all/depot` (`tools/dev/import-xmp-sources.py` made the first commit from
it: text files only, LF line endings). The GCC port of the shared Epic code was merged from engine-uc2, a port
of the same engine generation (`tools/dev/merge-port.py`). The portable client's drivers (`Source/SDL2Drv`,
`Source/OpenGLDrv`) come from the UT2004 port and are adapted to this engine's interfaces.

## Build

```bash
cmake --preset native  && cmake --build --preset native  -j"$(nproc)"   # 32-bit Linux, GCC
cmake --preset windows && cmake --build --preset windows -j"$(nproc)"   # 32-bit Windows, MinGW-w64 (posix threads)
```

| Preset | Output |
|---|---|
| `native` | `build-native/Source/SDLLaunch/u2xmp-bin`: the game, with the SDL2 client (SDL2Drv), the OpenGL renderer (OpenGLDrv) and OpenAL audio (ALAudio); `build-native/Source/UCC/ucc-bin`: the commandlet host |
| `windows` | `build-windows/Source/Launch/U2XMP.exe`: the game, with the original Win32 client (Window, WinDrv), Direct3D 8 renderer (D3DDrv) and OpenAL audio (ALAudio); `build-windows/Source/UCC/ucc.exe` |

Needs: gcc/g++ with 32-bit multilib; `libexpat`, `libsdl2-dev` and `libopenal-dev` for i386;
`g++-mingw-w64-i686-posix`; CMake 3.21 or newer. The checks also need Xvfb, wine and Python 3 with Pillow.

Every package is a static library linked whole into the program (`__STATIC_LINK`). Classes, native functions
and package init functions register themselves (`Source/Core/Inc/UnObjBas.h`, `UnScript.h`): a package's
classes are created when the package is bound, as loading its DLL did.

## Run

```bash
tools/dev/mkrun-xmp.sh xmp-native native        # ../run/xmp-native
cd ../run/xmp-native/System && ./u2xmp-bin XMP-Garden -windowed
./ucc-bin verifyclasses
./ucc-bin batchexport ../Maps/XMP-Garden.unr level t3d ../out-t3d

tools/dev/mkrun-xmp.sh xmp-windows windows      # ../run/xmp-windows
tools/dev/wine-shot.sh ../run/xmp-windows/System U2XMP.exe 75 shot.png XMP-Garden -windowed
```

`ucc verifyclasses` compares the C++ layout of every native class with the script packages; it reports no
mismatch on both presets. `tools/dev/mkrun-xmp.sh <name> prebuilt` makes a tree of the drop's own binaries, the
reference the builds are compared against.

## The Visual C++ ABI build

```bash
tools/msvcabi/build.py [Core Engine ...]       # build-msvcabi/<Package>.dll, .lib and the two programs
tools/msvcabi/exports.py build-msvcabi/Core.dll <original Core.dll>
tools/msvcabi/swap-test.sh Core Engine
```

A third build, for one purpose: DLLs that are binary compatible with the ones Visual C++ 7 made, so that ours
and the shipped ones can be mixed. clang compiles as Visual C++ 7 (the Microsoft C++ ABI, UNICODE, wchar_t as
unsigned short, 4-byte packing, each package a DLL with the original project's file list and exports) against
wine's Windows headers and import libraries; lld links, with the drop's own Visual C++ static libraries (Karma,
RoQ, nvTriStrip, nvDXT, IFC), so this build has the physics the GCC builds leave out. It needs no Visual C++ and
no Windows SDK: clang, lld and the LLVM tools (Ubuntu: `clang lld llvm`; `--llvm <bin dir>` or `$U2_LLVM_BIN`
for another LLVM) and wine's development files (`libwine-dev`). `Source/MsvcRt` is the part of Visual C++'s runtime library the build has to bring itself
(the DLL entry point, the exit list, a few helpers the drop's libraries call).

Built: all of it. The fourteen DLLs (Core, Engine, Fire, IpDrv, UWeb, Legend, ParticleSystems, UI, U2, Window,
Editor, WinDrv, D3DDrv, ALAudio; UI and ParticleSystems with the drop's FEAST library, so `Exp(...)` works in this
build) and the programs `UCC.exe` and `U2XMP.exe`. `tools/dev/mkrun-xmp.sh xmp-msvcabi msvcabi` makes a run tree
of them.

- Every name an original program imports from the fourteen is exported (`tools/msvcabi/exports.py`; what is left
  over are Visual C++ 7's guard variables of static locals, which nothing imports).
- `tools/msvcabi/swap-test.sh <Dll>...` puts DLLs of this build in place of the originals in a copy of the drop's
  binaries and has the original `UCC.exe` export a map: with all fourteen replaced the result is the same file,
  byte for byte, as on the original DLLs. Our own `UCC.exe` on our DLLs writes that same file too.
- The original `U2XMP.exe` runs XMP-Garden on the fourteen.
- `tools/test/ab.py` between this build's `U2XMP.exe` and the MinGW build's: the shots differ by 0.01% and the
  runs end on the same random number.

`tools/msvcabi/vtables.py` reads the virtual function tables of a DLL's exported classes out of the binary and
compares two DLLs class by class. This build's tables are the original XMP DLLs', slot for slot. The same
comparison between the XMP DLLs and another version of the game (the retail Unreal II DLLs) lists, per class,
which virtual functions were added, removed or moved: the differences a build for that version has to follow.

What clang needed where it is not Visual C++ (each is commented where it is):

- Its Microsoft-style assembler reads a reference operand as the object, not the pointer: the assembly blocks
  with reference parameters use their C paths (`ASM_REFS`), and the time stamp counter is read by intrinsic.
- Variable arguments are read in place (`GET_VARARGS`): Visual C++'s trick of finding them behind the caller's
  format parameter needs that parameter in its stack slot.
- `-fno-lifetime-dse` and `-fno-delete-null-pointer-checks`: the engine reads members of destroyed objects and
  calls members through null pointers (the GCC builds have both too). `-fasync-exceptions`: an access violation
  reaches `catch(...)`, as with /EHa, so the guard history is complete.
- Static variables of inline functions are exported under Visual C++ 7's block numbers too (clang counts one
  higher), and `TArray<BYTE>` is exported from Engine by explicit instantiation.
- An `FString` passed through variable arguments gets its `*` (`tools/dev/fix-fstring-varargs.py`): Visual C++
  pushes the object and the format happens to read its first member.
- A delegate names its member function as `&THIS_CLASS::OnClick` (Visual C++ took the bare name), the guards
  pass on a thrown `const TCHAR*` as they do Visual C++ 7's `TCHAR*`, and wine's `windows.h` counts as windows.h.
- FEAST's node headers: a specialization names its id as the primary template's parameter, which only Visual C++
  allows; for clang the id is the line number it stands for. `-ftemplate-depth` covers FEAST's walk over them.

## The retail Unreal II layout

The single-player game (retail Unreal II) is an older version of this engine: its DLLs keep their classes'
functions and data in other places than the XMP DLLs this source builds. `tools/msvcabi/build.py --retail`
builds the Visual C++ ABI build with `U2_RETAIL` defined, into `build-retail`, linking against import libraries
made from the retail game's own DLLs. Everything retail does differently is under `#if U2_RETAIL` and says how
it was found. The parts are brought over one at a time and each must leave the retail game working:

```bash
tools/msvcabi/retail-swap-test.sh UCC.exe Core   # the level TutA exported with our parts, byte for byte as the untouched game exports it
tools/test/retail-goals.sh --reference           # once: the reference run (stock DLLs under our launcher)
tools/test/retail-goals.sh Core Fire U2AI        # the game with our parts: from start to control of the character, against the reference
```

`retail-goals.sh` drives the game with `tools/test/scenario.py` through `tools/test/scenarios/u2-goals.scn`
(attract mode, main menu, first level, dialogue choice, control) and compares every picture with the reference's
(`tools/test/goals-compare.py`). The scenario runs in real time, so a picture counts as the same scene below a
limit (8% mean difference), not at zero. It always runs our launcher with `-FLUSHLOG`: the scenario waits for
log lines, and the stock launcher writes its log in blocks, so when a line reaches the file would depend on how
much the DLLs under test log.

From the tag `xmp-and-retail-both-build` on, the tree follows the retail game where it differs from XMP: the
retail build is `build.py --retail`, compiled for the x87 floating point unit as Visual C++ 7 compiled the game
(with SSE, numbers the game computes come out a last digit off and exports no longer match byte for byte).

Every part of the retail game the single-player game needs is built here, and the game runs through the five
goals on them: `Unreal2.exe`, `UCC.exe`, `Core.dll`, `Engine.dll`, `Fire.dll`, `Legend.dll`,
`ParticleSystems.dll`, `UI.dll`, `U2.dll`, and the parts the game ships without source, rewritten from the stock
binaries: `U2AI.dll`, `U2Dialog.dll`, Golem (`Source/GlmLib`) and the FEAST parser (`Source/Feast`). Karma is
linked from the SDK's libraries, never rewritten.

```bash
python3 tools/msvcabi/build.py --retail Core Engine Fire Legend ParticleSystems UI U2 U2AI U2Dialog UCC Launch GlmLibSA
tools/test/retail-goals.sh Core Fire U2AI Legend U2Dialog ParticleSystems UI U2 Engine   # with build-retail/GlmLibSA.dll copied in as GlmLib.dll
```

Golem is built two ways. `GlmLib` is a hybrid: it forwards every export to the stock DLL renamed `GlmStock.dll`
and jumps from the stock address of each function we have written to ours, so functions can be switched on
one at a time (`GLM_HOOKS` by name, `GLM_HOOKS_FILE` by address, `GLM_HOOKS_LIST` to list them,
`analysis/glmlib/work/bisect/hookbisect.py` to find the one that breaks the game, `GLM_CRASHLOG` for the code
addresses on the stack at a crash). `GlmLibSA` is the standalone DLL, all ours. `analysis/glmlib/MAP.md` maps
the stock DLL and the rewrite.

Where the truth about the retail layout comes from:

- Exported names (`exports.py`) and virtual function tables (`vtables.py`) of the retail DLLs.
- `accessors.py`: the offsets of the members behind exported one-instruction accessors.
- `ucc layoutdump <out> <packages>` (ours, run inside the retail game): size and variable offsets of every class
  and struct as the running retail DLLs hold them; `layout.py --compare` lists what differs from the XMP layout.
- Interfaces implemented in the programs (the config cache): read from the stock programs with `disasm.py`,
  which names the imported calls and the text a function refers to.
- Ghidra, headless: `tools/re/ghidra.sh import <dll>` analyses a stock binary once, `tools/re/decomp.sh <dll>
  <name | re:pattern | str:text | 0xaddress>...` prints functions as C. All of Ghidra's files stay inside the
  work folder.
- `build.py --retail --vtables <header> <stock dll> <package>` and `--layout <header> <layout dump> <package>`:
  the function tables (with signatures) and the data layouts our headers give, against the stock DLL and the
  running game, without linking anything.
- `ucc nativedump` with `tools/re/natives.py`: which function the running DLLs have behind every number of the
  script machine.

`Source/Launch/Src/LaunchRetail.cpp` is the retail launcher: no log window, splash screen or configuration
wizard yet (those are Window.dll classes), with the test run of `UnLaunchTest.h` and `-FLUSHLOG` (every log
line reaches the file at once).

## Checks

```bash
tools/test/all.sh                 # both run trees, verifyclasses on each, then the A/B run on XMP-Garden
tools/test/ab.py <out> <map> --a <System>:<program> --b <System>:<program>
```

Both launchers take a test run (`Source/Engine/Inc/UnLaunchTest.h`): `-TESTRUN` fixes every tick at 1/30 s and
the random seed, `-TESTSHOTS=<ticks>` takes screenshots, `-TESTEXEC=<tick>:<command>` runs a console command,
`-TESTEXIT=<tick>` ends the run and logs the generator's next number. `tools/test/ab.py` gives two builds the
same test run on private Xvfb displays (`tools/test/xrun.sh`; a `.exe` under wine) and fails when a shot
differs by more than a threshold or when the two runs end on different random numbers. The generator's state
depends only on how many numbers were drawn, so the check says the two runs drew equally many by the exit tick.
Runs are silent (`-nosound`): a sound's end is reported in real time and moves the script that waits for it to
another tick.

The three builds (Linux on OpenGL, MinGW and the Visual C++ ABI build on Direct3D under wine) end XMP-Garden on
the same number at tick 160 and at tick 310, and each build repeats its own run. The engine seeds its startup
from a fixed value in a test run: the first map's actors begin play, with timers of random periods, before the
launcher's loop starts.

When two runs that should match do not: `-TESTRANDTRACE=<file>` (Linux) writes the callers of every random
number, and the first line where two traces differ names the code that ran differently (a number drawn by
script is preceded by a line naming the script function and its object).

The reference picture is the one `Source/D3DDrv` draws. OpenGLDrv mirrors UT2004's Direct3D driver, so
`tools/dev/d3d-parity.py <UT2004 D3DDrv/Src>` lists what this engine's D3DDrv does differently from that one:
each entry is something OpenGLDrv has to do as `Source/D3DDrv` does. Followed so far: the lights' scale under 2x
lighting, lightmaps over static lighting, the light factors. Not followed: `UHardwareShader` materials
(Direct3D 8 shader assembly), which draw their fallback material.

## What differs from the Visual Studio build

- **TCHAR is ANSI** (the original is UNICODE). Bare `L"..."` literals in Legend's code became `TEXT("...")`.
- **Random numbers** are the Microsoft C runtime's sequence on every target (`Source/Core/Src/UnAnsi.cpp`), so
  a seed plays the same game on Linux as on Windows.
- **The Linux client has no game pads** yet, and its cursor handling is the UT2004 port's, untested against
  Legend's menus.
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
| `tools/dev/d3d-parity.py` | where this engine's D3DDrv differs from UT2004's (what OpenGLDrv has to follow) |
| `tools/test/all.sh`, `ab.py`, `xrun.sh` | the checks: class layouts, A/B runs, a headless run |
| `tools/msvcabi/build.py`, `exports.py`, `swap-test.sh` | the Visual C++ ABI build, its export comparison and its DLL swap check |
| `tools/msvcabi/vtables.py` | the virtual function tables of a DLL's exported classes; two DLLs compared |
| `tools/dev/fix-fstring-varargs.py` | puts the `*` on FString objects passed through variable arguments, from clang's diagnostics |
| `tools/msvcabi/accessors.py`, `layout.py`, `disasm.py` | member offsets from exported accessors; layout dumps compared; a stock binary's function with its calls named |
| `tools/msvcabi/retail-swap-test.sh`, `tools/test/retail-goals.sh`, `scenario.py`, `goals-compare.py` | the checks on the retail game with parts replaced |
| `tools/dev/mkrun-xmp.sh`, `wine-shot.sh` | run trees; a wine run with a screenshot |
