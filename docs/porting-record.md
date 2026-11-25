# Porting record: what it took to make Unreal II run natively

A record kept as history, for porting XMP (and any other Unreal Engine 2 game of Legend's) the same way later:
every change the single-player game needed to build and run outside the stock Windows binary layout, by area.
Each entry says what was changed, why, where (files), and whether XMP will need the same. Workers append to the
section of their area as they go; the newest entry of a section goes last.

## Build system (CMake, presets, toolchains)

- S0: GCC needs `-ftemplate-depth=8192` for UI and U2Dialog: FEAST's registration walks its 513 node ids by template
  recursion (`FeastExpressions.h`), past GCC's default 900. build.py already passes it (clang). XMP: the same for its UI.
- S0: GCC keeps `-fpermissive` (as engine-ut2004/engine-uc2): `Sort<INT>` (`UnTemplate.h`) finds UnTerrain.cpp's
  `Compare(INT&,INT&)` only at instantiation. GCC turns that warning into an error only when the file has another
  error. XMP: the same.
- S1: the CMake build is the retail single-player game's only: `U2_RETAIL=1` for every file, `U2_STOCK_ABI` never
  (`CMakeLists.txt`). Dropped from CMake: XMP's package set, the Editor (and expat, its only user), the MinGW client
  (Window, WinDrv, D3DDrv, the XMP launcher; their per-package CMakeLists stay, unused) and the `windows` preset; a
  WIN32 configure stops with a message. The MinGW presets (`windows`, `windows64`) come later. XMP: its own package
  set and no `U2_RETAIL` when it is ported again (its build broke when the tree started following retail).
- S1: one source of truth for the file lists: `tools/msvcabi/build.py` (the wine build's lists) answers
  `build.py --list <Package>` without any tool: `src`, `inc`, `dep`, `glob` lines of the native set, which is the
  retail set minus `native_exclude` (file name patterns) plus `native_src` (globs), from the module function
  `package_sources()` that `Build.sources()` now calls too (the wine lists are unchanged: checked by dumping every
  package's list with the old and the new build.py). `NATIVE` holds the native-only packages (SDL2Drv, OpenGLDrv,
  SDLLaunch). `cmake/U2Package.cmake`: `u2_sources()` runs it at configure time (Python 3 needed), `u2_package()`
  makes the static library (sources, build.py's include folders as private ones, `Source/<Pkg>/Inc` public,
  `GPackage`/`ThisPackage`, an empty `<PKG>_API`); build.py, each `.vcproj` and each globbed folder make CMake
  configure again. Natively: Core takes `UnUnix.cpp` + `UnGUID.cpp` instead of `UnVcWin32.cpp`; Golem (`GlmLibSA`) is
  without `GlmHook.cpp`, `GlmForward.cpp`, `GlmToolStubs*.cpp`; ALAudio takes `Src/*.cpp`; IpDrv's retail set
  (`retail_exclude`) is without XMP's GameSpy `MasterServerClient.cpp`/`MasterServerUplink.cpp` (the wine build never
  builds IpDrv). XMP: the same mechanism over build.py's XMP lists (a `--list` mode without `--retail`).
- S1: packages (all static): Feast (`Source/Feast`), GlmLib (`GlmLibSA`'s native set, `GLM_HYBRID=0`), Core, Engine
  (+`Src/Retail`), Fire, IpDrv, UWeb (the retail game ships UWeb.u with the native WebRequest/WebResponse), Legend,
  ParticleSystems, UI, U2, U2AI, U2Dialog, U2Music (`Thirdparty/U2Music`'s own CMakeLists, target `u2music`, linked
  into Engine with `U2_PORTABLE_MUSIC=1`), the client SDL2Drv, OpenGLDrv, ALAudio; programs `unreal2-bin`
  (`Source/SDLLaunch`) and `ucc-bin` (`Source/UCC`, SDL2Drv included) at the top of the build folder. Registration as
  the XMP Linux build had it: every package `-Wl,--whole-archive` (Golem too, as its DLL kept every object: classes
  a `.gem` names are found by name, not referenced), `-Wl,-export-dynamic` (appGetDllHandle's `GLoaded<Package>` lookup), `-Wl,-rpath,.`; FEAST, Karma,
  U2Music, roq (stub), zlib, ogg, vorbis plain. XMP: the same registration.
- S1: fetched libraries exactly as engine-ut2004 (FetchContent, same remotes and refs): SDL2 `release-2.32.x`
  (static, X11 forced at 32 bits, the 64-bit libsamplerate shim), OpenAL Soft `10-p/openal-soft-web` `ufront/web`
  (shared, EAX, copied beside `unreal2-bin` as `libopenal.so` and `libopenal.so.1`, the name ALAudio's `AL_DLL`
  asks for; loaded at run time, never linked), gl4es `10-p/gl4es` `ufront` (fetched and aliased `gl4es::GL`, but
  out of `all` until the GL4ES binding links it: S7), metoolkit-karma-decomp `main`. Offline: `U2_DEPS_DIR` (default
  `<repo>/../deps`) sets `FETCHCONTENT_SOURCE_DIR_<NAME>` for every library with a checkout there (also gl4es's own
  fetches, `etcpak` and `astcenc`); `/home/ion/WorkUnreal2/deps/{SDL2,openal-soft-web,gl4es,metoolkit-karma-decomp,
  astc-encoder,etcpak}` are copies of engine-ut2004's `build-native/_deps` checkouts. XMP: the same.
- S1: Karma: `WITH_KARMA=1` and `ME_FORCE_CDECL=1` global, the recovered C at `-O0` (GCC -O2's value-range bug in
  MdtKea, engine-ut2004), `metoolkit_decomp::all` linked by Engine and Golem (one copy for both, STUDY C.5). Natively
  the Karma headers are the fetched repository's `metoolkit/include` (global), not the source drop's
  `Thirdparty/metoolkit/include` (u2_sources drops it from build.py's include lists): the two differ in `MeCall.h`
  (the `ME_FORCE_CDECL` guard), `MePrecision.h` (`MeUintPtr` = `uintptr_t` on Linux), `MeMath.h`, `MeStream.h`,
  `MeViewerTypes.h` and RCS keywords. XMP: the same when it links Karma.
- S1: presets `native` (32-bit, x87 math as the retail DLLs), `native-sse` (`UE_FPMATH_SSE`: `-msse2 -mfpmath=sse`,
  the control arm), `native64` (`UE_ALLOW_64BIT`); engine-ut2004's `UE_PTR_BYTES` computation with its Android and
  Emscripten arms; `-ftemplate-depth=8192` global (S0). XMP: the same.
- S1: openal-soft at 32 bits uses SSE intrinsics outside its SSE mixers (`common/alnumeric.h` `fastf2i`,
  `alc/effects/convolution.cpp`): GCC refuses to inline them without `-msse` ("target specific option mismatch").
  engine-ut2004 compiles every module with `-march=pentium -msse -mmmx`; here only openal-soft's directory gets
  `-msse` (CMAKE_C/CXX_FLAGS around its MakeAvailable), so the engine stays x87-only as the retail DLLs (with
  `-msse` GCC may vectorise float loops into SSE single precision). XMP: the same.

## IpDrv (the retail set)

- S1: the retail IpDrv was never built from our source (the wine build uses the stock IpDrv.dll); natively it is
  XMP's minus the GameSpy master server files (Build system above) with four `#if U2_RETAIL` changes:
  `InternetLink.cpp`: the retail native is `Validate(ValidationString, GameName)` (`execValidate`, stock 0x10704650),
  not XMP's `GameSpyGameName`/`GameSpyValidate`: written as **not ported** (logs once, returns ""); the two
  `ArMaxSerializeSize` assignments are XMP's (the retail FArchive has no such member). `HTTPDownload.cpp`: the retail
  FPackageInfo has no `DownloadSize`: the Content-Length is only checked against FileSize, in a local (UT2003's
  IpDrv does the same; not compared with the stock code). `UCompressCommandlet.cpp`: the retail `FFileManager::Copy`
  has no compression argument; `ucc compress`/`decompress` stop with "not ported" (how the stock compresses is not
  read). Retail native classes without any source: `IpDrv.UpdateServerCommandlet`, `IpDrv.MasterServerCommandlet`
  (both commandlets). XMP: no (its IpDrv is its own).

## Core: compiler portability (GCC/clang outside MSVC)

- S1: `Src/UnUnix.cpp` (the respawn-after-exit path) called XMP's `appToAnsi(Str, Buffer)`; the retail `appToAnsi`
  takes no buffer, so it copies the result (`strcpy`). The S0 census never compiled UnUnix.cpp (build.py's Core list
  has UnVcWin32.cpp). XMP: no (its appToAnsi has the buffer).

## The stock binary ABI switch (`U2_STOCK_ABI`) vs the retail game (`U2_RETAIL`)

- S0: `tools/msvcabi/build.py --retail` defines `U2_STOCK_ABI=1` beside `U2_RETAIL=1`; `Core/Inc/UnBuild.h` documents
  it and refuses it without `U2_RETAIL`. `U2_RETAIL` = the retail game's data, scripts, behaviour (native builds want it);
  `U2_STOCK_ABI` = only what makes our DLL stand in for a stock one. Native builds define `U2_RETAIL` alone. XMP: a
  similar switch if its DLL build keeps exported-name parity (build.py without --retail defines neither).
- S0: under `U2_STOCK_ABI`: `RETAIL_LAYOUT` (now defined in UnBuild.h, empty otherwise; the generated
  `Retail/*Classes.h` keep their own fallback, unused) and Golem's `GLM_LAYOUT` (`GlmCore.h`); the plain stock-size
  `static_assert`s (`Retail/UnStats.h`, `UnRenderIterator.h`, `UnSkeletalMesh.h`/`.cpp`, `UnAnim.h`, `KTypes.h`,
  `KarmaSupport.h`, `U2Structs.h`, `U2DialogStructs.h`, `DialogCondition.h`, Legend `ULineRI.cpp`/`UActorRotatorRI.cpp`);
  the hand-declared Win32 `IsBadReadPtr` (`UnLegendMesh.cpp`); the `/alternatename` pragma (`ABreakableGlass.cpp`).
  XMP: no (retail-only checks).
- S0: Windows API that is behaviour, not ABI, is under `_WIN32` instead: `Retail/UnRetailClasses.cpp`'s GDI TrueType
  import (natively `UTrueTypeFontFactory::FactoryCreateNew` logs an error; an editor importer only). XMP: its
  `TTFontImport.cpp` is the Editor's and already left out of the Linux build.

## Engine

- S0: `Engine.h`: `ADDMYMARKER_RESULT` was defined only under `_MSC_VER`, so `AWarpZoneInfo.h`, `ALadderVolume.h`,
  `Retail/APickup.h` failed in every GCC file; now for all compilers. XMP: yes (same header).
- S0: `Engine.h`: `WITH_KARMA` for `_MSC_VER || U2_RETAIL` (the retail game needs Karma: Golem ragdolls; natively the
  portable source). XMP: define `WITH_KARMA` from the build once it links portable Karma.
- S0: `UnObj.h`: the opaque `enum EMeshNodeRelType;` removed (GCC wants a fixed type; every use follows its definition
  in the generated `Retail/EngineClasses.h`, which is not hand-edited). XMP: no (retail-only).
- S0: `Retail/UnLegendMesh.cpp` satellite check: natively `UObject::GetIndexedObject(ActorIndex)==Actor` (does not read
  the pointer) instead of Win32 `IsBadReadPtr`. XMP: no (Golem meshes are retail).
- S0: `KarmaSupport.h`'s `GlmEntityCall` (Golem virtuals by byte offset/4 through `__thiscall` pointers: MSVC table
  layout) removed; `KarmaSupport.cpp`, `KScript.cpp` call the virtuals `Retail/GlmLib.h` declares (`EntityGetProperty`,
  `EntityGetChannelCount`, `EntitySetChannelProcess`, `IEntProperty::PropertyGetObject`, `ProcessDestroy`). XMP: no.
- S0: left: `Retail/UnMusicScript.cpp` (DirectMusic) still includes `windows.h`: the music work replaces it.
- S2: `Retail/GlmLib.h` declares `GLM::LIB_SetRandom` natively (not under `U2_STOCK_ABI`) and `GLM_SET_ENGINE_RANDOM()`,
  which `ULegendMesh::StaticInit` (`Retail/UnLegendMesh.cpp`) calls after `TIME_Init` on the same line (no line moves:
  `check()` texts keep their numbers): natively Golem then draws from `appRand`, as stock Golem and Core shared
  MSVCR70's `rand`. Empty in the wine build. XMP: no.
- S2, not done (the STUDY gives it to S1/S2): Engine still declares Golem's classes itself (`Retail/GlmLib.h`), which
  in one native binary is a second declaration of the same classes. Measured: of Engine's 48 classes, 3 are not
  Golem's (`FTreeLink`, `TDatTreeLink`, `VMat3`); 17 virtual names differ (`AnimGetFrameCount/Name/Props/Rate`,
  `FactoryCreateEntity`, `LogTargetOpen/Close/Write`, `MaterialGetBlendMode`, `MemAlloc`, `PropFind`,
  `PropGetFloat/Int/Object/String`, `DeletingDestructor`, ...: Golem's are `EntScriptGet*`, `EntityFactoryNew`,
  `LogOpen/Close/Write`, `MaterialGetFlags`, the `IGemAttrTable` names), interfaces have other names (`IEntFactory`
  = `IEntEntityFactory`, `IEntAnim` = `IEntScript`, `IEntProps` = `IGemAttrTable`), `ELogLevel`'s `LOGLEVEL_2` is
  `LOGLEVEL_Log`, `DWORD` (`unsigned int`) stands where Golem has `unsigned long` (other Itanium names), and
  placeholder slots (`RetailSlotNN`) where Golem has a virtual destructor (two Itanium slots). The switch: Engine
  includes `Source/GlmLib/Inc/GlmLib.h`, its uses take Golem's names (`UnLegendMesh*.cpp`, `KarmaSupport.cpp`,
  `KScript.cpp`, OpenGLDrv's `OpenGLGolem.cpp`: `GOLEM_MATERIAL_FLAGS` becomes `MaterialGetFlags()`), the offset cast
  `(BYTE*)Blueprint + 0x90` a `static_cast`, and the wine Engine.dll's imports from GlmLib are checked to be the same
  names.

## Golem (GlmLib) and FEAST

- S0: `GlmCore.h`: `GLM_LAYOUT` (the stock Golem layouts, 32-bit MSVC) is empty without `U2_STOCK_ABI`. The rest of
  Golem's portability is S2's.
- S0: FEAST node headers (`Thirdparty/Feast/Inc/StandardFeastNodes.h`, `UI/Inc/UIFeastNodes.h`,
  `U2Dialog/Inc/DialogFeastNodes.h`): the `T` macro (a node's own id, `__LINE__-2`) for every compiler but MSVC proper
  (was clang only). XMP: yes, for its UI's nodes.
- S0: `FeastExpressions.h`: the iterators specialized a member template inside its class (`template<> struct
  NodeType<0>`), which GCC rejects; off MSVC they are partial specializations through a dummy parameter
  (`FEAST_NODETYPE`, `FEAST_NODETYPE_OF`; the MSVC form is unchanged). XMP: yes.
- S0: `UI/Src/ActionEvents.cpp`: `WITH_FEAST` for `_MSC_VER || U2_RETAIL` (our `Source/Feast` is portable), so the native
  UI evaluates `Exp(...)` as the game does instead of leaving values unchanged. XMP: yes once it links `Source/Feast`.
- S2: Golem compiles and runs natively (g++ -m32), the wine DLLs unchanged. The native set is build.py's `GlmLibSA`
  with `native_exclude` (`GlmHook.cpp`, `GlmForward.cpp`, `GlmToolStubs*.cpp`): no hooks, forwarders, or stubs bound
  by MSVC linker pragmas. XMP: no for all S2 entries (XMP has no Golem), unless said.
- S2: `Inc/GlmPlatform.h` (new, included first by `GlmLib.h`): off `_WIN32` the MSVC calling-convention keywords
  (`__cdecl`, `__stdcall`, `__thiscall`, `__fastcall`) are empty, `_stricmp` is `strcasecmp`, `_finite` is
  `__builtin_isfinite`, and the `PLAT_` functions of `Src/GlmPlatform.cpp` (new; POSIX, empty under `_WIN32`) are
  declared: the monotonic clock (`clock_gettime`), file names (`\` to `/`, then each missing part of the path looked
  for whatever its case, since the data names files in any case), `chdir`/`getcwd`/`_fullpath` with Golem's
  backslashes, finding files (`*.*` is every name as on Windows; sorted by name whatever the case, as NTFS gives
  them), and a reader of `.ini` values for `U2.gws` (as `GetPrivateProfileStringA`). `GlmLib.h`: `GLMLIB_API` is
  empty off `_WIN32` (Golem is linked into the program).
- S2: Win32 imports, file by file, under `#if defined(_WIN32)`, with file-local stand-ins of the same names otherwise,
  so the code reads as the stock does: `GlmLog.cpp` (no message box: an alert line has gone to the log already, and
  the engine starts the log without the alert flag; `QueryPerformanceCounter` from the clock in nanoseconds),
  `GlmCore.cpp` (no module handles; no plug-ins: the only one, `Plugins/UnrImp.gpi`, is the editor's Windows DLL, and
  one found is logged; no module list; `_msize` is `malloc_usable_size`), `GlmFile.cpp` (`_findfirst`/`_chdir`/`fopen`
  through the platform layer), `GlmGemWorkspace.cpp` (`GetPrivateProfileStringA`; every drive local and writable;
  `Sleep(0)` nothing), `GlmAbilities1.cpp` (`APlaySound` plays no `.wav` of its own natively: logged).
- S2: the x87 forms (inline `fsqrt`/`fsin`/`fcos`/`fpatan`, and the MSVC runtime's `_CIacos`/`_CIfmod`/`_CIasin`
  called by inline `call`) only under `U2_STOCK_ABI`; otherwise `__builtin_sqrt/sin/cos/atan2/acos/asin/fmod` in
  double (`GlmEntityPrivate.h`, `GlmAbilities1Private.h`, `GlmAbilities2Private.h`, `GlmBones.cpp`, `GlmRagdoll.cpp`,
  `GlmNodeAbilities1.cpp`). The values agree but for rounding in the last places, so animation drifts by rounding,
  not by logic.
- S2: MSVC-ABI calls made portable: `GEM_STATIC_NEW` (`GlmGemClasses.cpp`) called constructors by their MSVC
  mangled names through asm labels; natively placement new, sized by the compiler (`sizeof`, not the stock size: the
  Itanium layout of a class can differ). `GlmStandalone.cpp` named two `StaticGetClass` by MSVC names; natively
  `GlmFrames.cpp` (where the classes are declared) has a function for each. The `GlmSlot<>` calls by MSVC slot number
  are the hybrid build's only (the stock random generator), and the source-control calls by slot number
  (`GlmGemFile.cpp`, `GlmGemWorkspace.cpp`) are under `U2_STOCK_ABI`: natively unreachable, since
  `VSS_CreateDatabase` (`GlmTool.cpp`) makes no database.
- S2: random numbers: the stock Core and GlmLib both drew from MSVCR70's `rand` (one state). Natively `GlmCore.h`
  has `LIB_SetRandom( int (*)() )` for the engine to hand Golem `appRand`, and `LIB_Random()`, which until then is
  Golem's own copy of the Visual C++ generator with its first seed (1). `GlmRandom`, `AbilRand`,
  `AbilRandomUnit` use it natively, and `AgentRandomMax` is 0x7fff there (glibc's `RAND_MAX` is not). The wine
  build keeps msvcrt's `rand`. (Observation: in the wine build our Core's `appRand` is its own LCG, so there Golem's
  and the engine's draws no longer share a sequence as they did in the stock game.)
- S2: tool-side entries: `GlmTool.cpp` already had them (message boxes logged, no source control, no file dialog).
  New `Src/GlmNative.cpp` (native only): what the DLL takes from the generated stubs: the class objects' storage
  (`sClass`), the classes' `operator delete` (the allocator's `MemFree`, as the stock), and `StaticNew` of the
  classes the game never makes (logged once as `!!NOT PORTED`, as the stubs); likewise `GlmFrames.cpp` (point frames)
  and `GlmGemTree.cpp` (`RGemImageList::sInstance`). The generated copy constructors (`GlmStandaloneClasses.cpp`,
  exports only) are compiled only for `_WIN32` (also in its generator, `analysis/glmlib/mkstandalone.py`).
- S2: `GlmStandaloneData.cpp`: the objects the class registrations at load use (`CRefPtr::sFreeList`, ...) were made
  first by `#pragma init_seg(lib)`, which only MSVC knows; natively `__attribute__((init_priority(1000)))` (without
  it the native program crashed in the first registration).
- S2: `GlmCore.h` now declares what the engine calls and only `.cpp` files declared: `ILogTarget`, `LOG_AddTarget`,
  `LOG_Shutdown`, `TIME_Init/Shutdown/GetTimeRaw`, `PLG_Init/Shutdown`.
- S2, for 64 bits (STUDY C.2, not done): Golem's `unsigned long` (its DWORD, 8 bytes on LP64) is in layouts, file
  reads of 4 bytes and `~0ul` tests; `.gem` object fixups write object pointers into 32-bit slots
  (`GlmGemFile.cpp`, `GlmScripts.cpp`, `mFileValue`); `operator new( unsigned int )` in every class and in
  `GlmCore.h`'s placement new must take `size_t`; `GlmFloatBits`/`Abil2Abs` read a float through an `unsigned long`
  union (works little-endian, but wrong width); `sprintf("%d", long)` in `GlmScripts.cpp:107,157`,
  `GlmGemObject.cpp:657`; `PLAT_FindFirst`'s handles and `long` `_findfirst` handles are fine. Engine's
  `(IEntFactory*)((BYTE*)Blueprint + 0x90)` (`UnLegendMesh.cpp`) is an MSVC offset: a static_cast once Engine
  includes Golem's headers.
- S2, floating point on a 32-bit x87 build: Golem's abilities reproduce where the stock code rounds to float with
  `(float)` casts and assignments (`GlmAbilities1Private.h`); GCC drops such roundings unless compiled with
  `-fexcess-precision=standard` (its C++ default is `fast`; clang always rounds). The native build should pass it
  for Golem at least (the test's CMakeLists does). Windows (and wine) run the x87 at 53-bit precision, Linux at 64:
  `glmdump` sets 0x27f natively on x87; the native engine should do the same at start-up on an x87 build (Core,
  S3/S4) to be near the stock game; SSE builds need neither. XMP: the precision part yes, for any x87 Linux build.
- S2, the check (`Source/GlmLib/test`): `glmdump` loads `U2.gws` and the 226 `.gem` as the engine does, makes the
  entity of each of the 718 blueprints, evaluates level 0's points and normals at rest and for three scripts at 0, 37
  and 81 % of their length, and prints per evaluation the mean and deviation of each axis (tenths of a unit; normals
  hundredths) and every log line; `compare.py` takes one unit of the last place as equal. Native (g++ -m32, its own
  CMakeLists.txt) against the wine build (`build-wine.py`: glmdump.exe on GlmLibSA.dll, in a prefix of its own):
  8337 lines, 8320 equal, 8 within one unit, 9 differ, all of them the Point Plumper ability (`SHARED_Depressurize`
  at 37 and 81 %) on 7 creatures, where 2 to 5 points of a few hundred move by up to 18 units: the skinned points it
  starts from differ by last places only (checked point by point, `-vb` and `compare.py --raw`), and its normal of a
  point from nearly degenerate neighbouring triangles turns. No "Unable to locate"; the one log line, 16 times in
  both, is the data's own ("BindHierarchy: Could not locate bone Dummy23"). The random sequences are equal
  (`glmdump -r`).

## U2AI, U2Dialog and the game packages

- S0: `U2/Inc/U2Structs.h`: `BITFIELD bPlayed:1 GCC_PACK(4)`: GCC packs a bitfield after a `BYTE` into its unit, MSVC
  starts a new one (FSoundInfoT is 20 bytes in the stock U2.dll and the script). XMP: no (retail struct; XMP's generated
  headers already write `GCC_PACK(4)` on such bitfields).
- S0: `ParticleSystems/Src/UnForces.cpp`: `AProjector::InitializeProjector()` called as the virtual `AProjector.h`
  declares, not through slot 100 by hand (an MSVC slot number). XMP: no (retail).
- S1: one static binary holds what each DLL had to itself, so the first link stopped on duplicates between UI and
  U2Dialog: `Thirdparty/Feast/Inc/DataType.h` defines `GetGStringMap()` and the seven `DataType::As*` out of line in
  a header both include (`FeastExpressions.h`): natively they are `inline` (`DATATYPE_LINKAGE`, empty under
  `U2_STOCK_ABI` or without `__STATIC_LINK`), one copy and one string map for both. `U2Dialog/Src/ImportDialog.cpp`
  has its own `GetGFilename()` beside the UI's (`ImportUI.h`): natively renamed `GetGDialogFilename` by a macro (also
  inside ImportUI.h's `NEXT_TOKEN_LOCALIZED` expansions there), line numbers kept. XMP: the same if its UI and
  another package share FEAST's DataType.h in one binary.

## Karma

## Launcher and platform layer (SDL2)

Reference: the stock retail `WinDrv.dll`, decompiled whole into `analysis/ghidra/WinDrv.dll.c` (its own Ghidra project
`analysis/ghidra/WinDrv.dll.{gpr,rep}`); the Windows launcher of the wine build, `Source/Launch/Src/LaunchRetail.cpp`
(unchanged); engine-ut2004's `Source/SDLLaunch` (read only).

- S4a: `SDL2Drv/Inc/SDL2Drv.h`, `Src/SDL2Client.cpp`: the client's settings are the retail WinDrv's (stock
  `UWindowsClient::StaticConstructor` 0x11101090): `RemapMouseEvents` added; XMP's `Coronas`, `DecoLayers`,
  `Projectors`, `PlayerShadows`, `ReportDynamicUploads`, `TextureLODSet` are not in the retail `UClient` (#if !U2_RETAIL);
  compiled defaults from the retail `Default.ini` `[WinDrv.WindowsClient]` (800x600 windowed, 1024x768 full screen,
  MouseSpeed 1.5, MinDesiredFrameRate 25, StartupFullscreen). The WinDrv joystick settings (UseJoystick, DeadZone*,
  InvertVertical, Scale*) are DirectInput's and have no SDL counterpart yet. XMP: keeps its own (its UClient has the
  detail settings).
- S4a: `SDL2Viewport.cpp` keys: Shift, Ctrl and Alt of either side are `IK_Shift`/`IK_Ctrl`/`IK_Alt` (Windows' VK_SHIFT,
  VK_CONTROL, VK_MENU, which the stock WinDrv passes as the key): the retail `User.ini` binds Shift=Walking, Ctrl=Duck.
  XMP's map sends `IK_LShift`..`IK_RControl` (its bindings use them); kept for XMP.
- S4a: typed characters: the retail `UEngine::Key(Viewport,Key)` has no character parameter; the stock window procedure
  gives every WM_CHAR but Enter to it. Natively `USDL2Viewport::TypeKey`: SDL's UTF-8 text decoded, Latin-1 code points
  passed (WM_CHAR's code units of the stock Unicode build), plus the control characters Windows follows Backspace,
  Tab and Escape with. XMP: `Key(Viewport,Key,Unicode)`, ASCII only.
- S4a: mouse as the stock WinDrv reads it through DirectInput (`UpdateInput` 0x11104430): relative `IK_MouseX`/`IK_MouseY`
  axis events for every motion, captured or not (the retail menu cursor, `UMouseCursor`, integrates them times
  MouseSpeed while the mouse is captured: the 1.5 px per pointer px of tools/test/scenarios/u2-goals.scn); the wheel is
  an `IK_MouseW` axis event (120 a notch) then `IK_MouseWheelUp/Down` press and release; only the left, right and
  middle buttons. `WindowsMouseX/Y` follow the pointer while it is not captured (WM_MOUSEMOVE). No `MouseDelta`
  click-to-capture (XMP's): a key press or a click captures the mouse while it is not (stock WM_KEYDOWN and
  WM_xBUTTONDOWN call `SetMouseCapture(1,1,0)`). XMP: absolute GUI pointer through `bShowWindowsMouse`, X1/X2 buttons.
- S4a: `SetMouseCapture` (stock 0x11103fd0): `bWindowsMouseAvailable = !Capture` (the only place the retail driver sets
  it; `ResizeViewport` no longer does, #if !U2_RETAIL), and with FocusOnly nothing else unless the window has the focus;
  capture is SDL's relative mode. XMP: set by `ResizeViewport` from full screen.
- S4a: Legend's remaps (stock `MaybeRemapFunctionKey` 0x11102bf0, `RemappedMouseEvent` 0x11104310): Shift/Ctrl/Alt with
  F1..F12 are F13..F24, IK_Unknown92..9D, IK_UnknownA4..AF (press and release); with `RemapMouseEvents`,
  Shift/Ctrl/Alt with a mouse button are IK_UnknownB1..B9 (the game's User.ini binds them). XMP: no.
- S4a: `TryRenderDevice`: the retail level has two detail modes: `DetailChange(RenDev->HighDetailActors)` (stock
  0x111049b0). `GetLocalizedKeyName` is not in the retail viewport (#if !U2_RETAIL). XMP: its three-level detail.
- S4a: the native launcher is `Source/SDLLaunch/Src/SDLLaunch.cpp` (built as `unreal2-bin`; `Source/Launch` keeps only
  the Windows launchers). For U2_RETAIL: the program's stem `unreal2` is spelled `Unreal2`, so it reads `Unreal2.ini`
  and writes `Unreal2.log` in its folder as Unreal2.exe does (tools/test/scenario.py watches `<stem>.log`);
  `-FLUSHLOG` (each log line flushed, LaunchRetail.cpp's class); the test run (`UnLaunchTest.h`, shared with
  LaunchRetail.cpp): seed 0 right after appInit with -TESTRUN, `Init` at the loop's start, `PreTick` before and `Tick`
  after each engine tick, so -TESTSHOTS, -TESTEXIT, -TESTEXEC, -TESTRANDCHECK, -TESTPAWN work as in the wine build;
  no GStats/GEngineStats (retail has `UEngine::Stats`), no Running.ini, consolecommand= or BENCHMARK (XMP's launcher;
  the retail one has none). XMP: its branch is kept (#if !U2_RETAIL).
- S4a: device replacement (engine-ut2004's idea, by package name instead of class lookup because a static build
  registers a package's classes only when it is loaded): `[Engine.Engine] ViewportManager=WinDrv.*` becomes
  `SDL2Drv.SDL2Client`, and the keys of `[WinDrv.WindowsClient]` that `[SDL2Drv.SDL2Client]` lacks are copied there (the
  player's resolution, MouseSpeed, detail settings); `RenderDevice`, `GameRenderDevice`, `WindowedRenderDevice` naming
  `D3DDrv.*` become `OpenGLDrv.OpenGLRenderDevice`; ALAudio stays. `-NoReplaceViewport`, `-NoReplaceRenderDevice` keep
  the ini's. The change is written back to the run's Unreal2.ini (not in a test run, which detaches the inis). XMP: the
  same with U2XMP.ini's devices.
- S4a: `-ini:<File>:[<Section>]:<Key>=<Value>` (engine-ut2004's `appApplyIniOverrides`) is a static function of the
  launcher, applied right after appInit: in Core it would be an export the stock Core.dll does not have. XMP: the same.

## Rendering (OpenGLDrv, GL4ES): the retail render interface and Golem drawing

Reference throughout: the stock retail `D3DDrv.dll`, decompiled whole into `analysis/ghidra/D3DDrv.dll.c`, its account
`analysis/native-work/D3DDRV-GOLEM.md` (DG below); addresses are that DLL's. Every change is under `#if U2_RETAIL` with
XMP's code kept in the `#else`, unless it says otherwise. All in `Source/OpenGLDrv` unless named.

- S4c: the 34-slot retail `FRenderInterface` (`Engine/Inc/UnRenDev.h`). `SetMaterial` without `INT* NumPasses` (slot 14);
  no `SetNPatchTesselation` slot; slots 28-31 `LockDynamicStreamEx`, `UnlockDynamicStreamEx`, `SetVertexShaderEx`,
  `DrawGolemMesh` declared in `Inc/OpenGLRenderInterface.h`, written in the new `Src/OpenGLGolem.cpp` (below).
  XMP: its own interface (NumPasses, SetNPatchTesselation, Legend's single-stream lock slots only); keep the `#else`.
- S4c: the retail engine's classes. No `UVertexColor`, no `UOpacityModifier` (material code, `CheckMaterial`'s modifier
  chain, `HandleVertexOpacity`); `UConstantMaterial::GetColor()` and `UTexModifier::GetMatrix()` without the time
  argument (`CONSTANT_COLOR_TIME`, `OpenGLRenderInterface.h`); `EOutputBlending` without `OB_Brighten`/`OB_Darken`
  (stock SetShaderMaterial 0x10005570); no `UTexture::bTwoSided`: an unmodified texture's pass is one-sided
  (`TEXTURE_TWOSIDED`, stock SetSimpleMaterial 0x10007220); no `UViewport::PendingFrame`; `URenderDevice::SetRes` with
  five arguments, `GetStats(INT,FLOAT)` (slot 40: a resource count; the stock's Direct3D counters, 0x1000b460, have no
  OpenGL meaning), no `GetRenderCaps`/`SetEmulationMode`; `FTexture` without `GetUTexture` (the UTexture is found from a
  static texture's cache id, `CID_RenderTexture` + object index, checked by its render interface; used only to
  decompress DXT for a device without S3TC) and without `UnloadRawTextureData` (calling it would throw: it is
  `XMP_PURE`); `INDEXDATA` is `_WORD`, so `GetContents` takes typed pointers. XMP: the `#else` branches.
- S4c: the retail terrain material is one layer (`FirstLayer`, `Texture`, `AlphaMap`, `TextureMatrix`): one pass, two
  stages (stock 0x10003ad0): first layer ONE/ZERO, others SRCALPHA/INVSRCALPHA alpha-tested; stage 0 the layer texture
  by world coordinates through the matrix, `TEXTURE x DIFFUSE` doubled always; stage 1 the alpha map from texture
  coordinate set 1, its colour modulating (doubled) and its alpha the layer's (times the texture's for an
  `bAlphaTexture`). `Src/OpenGLMaterialState.cpp` `SetTerrainMaterial`. XMP: its layered/pixel-shader terrain (`#else`).
- S4c: `SetParticleMaterial` for the retail game's `UParticleMaterial` (Epic's emitters: `UnEmitterSprite.cpp` etc.),
  which this driver (from UT2004 via XMP) had dropped: Epic's UT2003 OpenGL code with the stock's differences
  (0x100030b0: no depth write, depth test, two-sidedness/alpha test/reference from the material, the subdivision blend
  turned off on two units only when projectors are wanted, stage 1's address modes). Dispatched between terrain and
  projector as the stock SetMaterial 0x10014ed0. XMP: none (no UParticleMaterial).
- S4c (both builds): `ApplyFinalBlend` Translucent ONE/ONE, Brighten ONE/INVSRCCOLOR, and ShadowBlend (8) SRCALPHA/ONE
  with black fog, as the stock retail driver (0x10007a00) and XMP's D3DDrv; the driver had UT2004's values
  (ONE/INVSRCCOLOR, SRCALPHA/ONE, no ShadowBlend). XMP: the same fix.
- S4c (both builds): `SetMaterialBlending` no longer calls `SetCullMode`: a two-sided pass left `CM_None` in
  `CurrentState->CullMode` for every later draw (Epic's OpenGL driver did the same; D3DDrv sets the render state only).
  New `ApplyCullMode` (GL only) and `SetMaterialBlending(State, PassCullMode)` (the stock retail 0x10010010 takes the
  cull mode as an argument; DrawGolemMesh passes the opposite one). XMP: the same fix.
- S4c: retail lighting (DG section 7). The device material's diffuse is 0.5 (`OpenGLRenderDevice.cpp` SetRes, as the
  stock SetRes 0x1000e890), and `SetLight` no longer halves the light under 2x lighting (XMP's D3DDrv does): every
  dynamic light is at half, doubled back by the MODULATE2X stages. Sunlight is `Color x Alpha x Scale x 3.5` with diffuse
  alpha 0 (XMP 1.75; stock 0x100127c0). `EnableLighting`: `LightingModulate2X = Modulate2X && !LightingOnly`
  (0x100126a0). Light maps (`HandleLightmap_SP`): doubled under 2x lighting whether or not static lighting is on
  (0x10007790, as UT2003; XMP: `&& !UseStaticLighting`). `HandleDiffuse_Patch` doubles colour and alpha for the caller's
  Modulate2X or 2x lighting (0x100077f0), `HandleDiffuse_Stage` the colour (0x10007860); the shader path passes the
  shader's `ModulateStaticLighting2X` (as 0x10005570). XMP: its own rules (`#else`).
- S4c: point sprites. Retail commits `D3DRS_POINTSPRITEENABLE` (0x10010540 + commit 0x10018410), so `SetPointSprite`
  enables `GL_ARB_point_sprite` with coordinate replacement on every unit (new `GL_EXT(_GL_ARB_point_sprite)` in
  `Inc/OpenGLFuncs.h`; enum values in `OpenGLDrv.h` if the headers lack them). SetPointScale unchanged (point size =
  viewport height, `GL_POINT_DISTANCE_ATTENUATION`). XMP: sprites stay off (its D3DDrv never commits the state).
- S4c: slots 28-30 (`Src/OpenGLGolem.cpp`, new `FOpenGLVertexStreamEx` in `Inc/OpenGLResource.h`). Each stream of
  `LockDynamicStreamEx` keeps a persistent system-memory copy of the whole stream (the engine's Golem vertex cache is a
  ring kept over frames and re-evaluates only some kinds of data, so a lock must give the old vertices back, as the
  stock's non-DISCARD lock does) plus, with `ARB_vertex_buffer_object`, a buffer object of the same size that gets the
  locked range at the unlock (`glBufferSubData`, never orphaned); without VBOs the copy is the client array. A copy made
  or resized sets `*OutDiscarded` and the lock starts at vertex 0 (decided for all streams first; the stock decides per
  stream, which differs only if streams were made at different times). `UnlockDynamicStreamEx` makes the copies the
  vertex streams; `SetVertexShaderEx` declares stream i = Streams(i). XMP: not needed (no multi-stream locks).
- S4c: slot 31 `DrawGolemMesh` (stock 0x100141a0, DG section 3), fixed function as the rest of the driver:
  level of detail as the stock (last level with >= Detail x model vertices; `_ftol` truncation); pass loop 0..highest
  batch material index (the stock's quirk, kept); per batch the Golem material (or the library's default material's
  values when the entity has none: flags 0, ONE/ZERO, colours 0xffffffff/0xff000000 x4, stage 0 operations 0, from
  `RGemMaterialsMat::SRecord::SRecord`), skipped unless its priority is the pass; the Unreal material from
  `ULegendMeshInstance::GetTexture(Index, GetActor())`: not a plain bitmap → `SetMaterial` and all its passes with the
  swapped cull mode; else a static `UFinalBlend` (Overwrite, depth on) over the bitmap, and one pass built as an
  `FOpenGLMaterialState` from that pass's unit 0 with the Golem states: blending only with FlagAlphaBlend (bit 2;
  `EEntMaterialBlend` → D3DBLEND 0x10011870 → GL), no depth write with bit 16, two-sided with bit 0 else `CM_CCW`
  absolutely, no alpha test, TFACTOR = colour 4, unit 0's combiner from the stage words (operation 0x10011910 with
  colour MODULATE promoted to MODULATE2X, arguments 0x10011950, coordinates 0x100119c0 → texgen) mapped D3DTEXTUREOP →
  GL_COMBINE (DG section 4; ADDSMOOTH and the *_ADD operations through `ATI_texture_env_combine3` when present, else
  approximated and logged; PREMODULATE/BUMPENV as SELECTARG1), units 1-7 off; lighting colours as the stock's D3D
  material: diffuse 0.5 x colour 0 (alpha whole), specular colour 1, ambient 1, emissive colour 3, and global ambient =
  colour 2 + the scene's, byte-saturated; vertex colours off for the whole draw. Wireframe (0x200000) → `GL_LINE`;
  wireframe or thrash (0x20) → one pass, lit colour only. Index lists, strips, fans → `glDrawRangeElements` from the
  bound level's indices, relative to the base vertex. Restore: SetRes's material colours, colour material on, fill, the
  cull mode, depth/alpha-test fields and GL state, the fog colour, lights and arrays re-dirtied, current material state
  cleared. An untextured Golem stage reads a white 1x1 texture (`WhiteTextureID`; DG section 9 leaves D3D8's value open).
  XMP: no Golem meshes; nothing.
- S4c: shared header `Engine/Inc/Retail/GlmLib.h`: `IEntMaterialStage` +0x14 `StageGetColorOp`, +0x1c `StageGetAlphaOp`,
  +0x24 `StageGetTexCoordSrc(BYTE*,BYTE*)`; `REntMaterial` +0x34 `MaterialGetPriority`, +0x3c/+0x40
  `MaterialGetSrcBlend`/`DstBlend`, +0x48 `MaterialGetColor(EEntMaterialColor)` (were `RetailSlotNN` placeholders; names
  as `Source/GlmLib/Inc/GlmGemNode.h`), and opaque `enum EEntMaterialBlend : int; enum EEntMaterialColor : int;`.
  Layout and slot order unchanged. When Engine switches to Golem's own headers (S1/S2), OpenGLGolem.cpp needs one
  change: `GOLEM_MATERIAL_FLAGS` → `MaterialGetFlags()` (Engine's header calls slot +0x2c `MaterialGetBlendMode`).
  The prims structs are OpenGLGolem.cpp's own (`FGolemPrimsBatch`, `FGolemPrimsCommand`) so either header works.
- S4c: debug switch: `-GLGOLEMDEBUG=<n>` on the command line or the console command `GLGOLEMDEBUG [n]` (default 32)
  logs the next n `DrawGolemMesh` calls: instance, actor, level chosen, cull mode, base vertex, lighting, then per
  drawn batch the path, the Golem values in the stock driver's Direct3D codes (D3DBLEND, D3DTOP, D3DTA, TEXCOORDINDEX)
  next to the GL combiner it became, colours, command count; and the triangle total.
- S4c, GL4ES: everything above is OpenGL 1.3 fixed function plus extensions OpenGLDrv already uses
  (texture_env_combine incl. SUBTRACT/DOT3, ARB_vertex_buffer_object, glDrawRangeElements, glTexGen
  NORMAL_MAP/REFLECTION_MAP). New: `ARB_point_sprite` (gl4es maps it to GLES point sprites), `glPolygonMode(GL_LINE)`
  for wireframe Golem meshes (gl4es emulates it; editor/wireframe view only), `ATI_texture_env_combine3`'s
  MODULATE_ADD (only if a Golem stage uses ADDSMOOTH-like operations; gl4es's fixed-function shaders know it, otherwise
  the ADD approximation). Nothing desktop-only beyond what the driver already needed.

## Audio (OpenAL) and music (the DirectMusic replacement)

Reference: the stock retail `ALAudio.dll`, decompiled whole into `analysis/ghidra/ALAudio.dll.c` (its own Ghidra
project `analysis/ghidra/ALAudio.dll.{gpr,rep}`). It is Epic's ALAudio of build 829 with Legend's changes; XMP's
ALAudio (our `ALAudioSubsystem.cpp`) is a later Epic version of the same code.

- S4b: the retail subsystem is a file of its own, `ALAudio/Src/ALAudioRetail.cpp` (every function with its stock
  address), its class declared beside XMP's in `ALAudio/Inc/ALAudioSubsystem.h` (#if U2_RETAIL);
  `ALAudioSubsystem.cpp` is XMP's and compiles to nothing under U2_RETAIL. XMP: keeps its files.
- S4b: the retail interface (`Engine/Inc/UnAudio.h`): `PauseAudio(bPauseMusic)`/`UnPauseAudio` (pause every voice, music
  only when asked), `StopSound(Actor,Sound,FadeOutTime)` (stops music too when both are NULL), `StopSoundSlot` (a slot's
  voices, the not-interruptable ones only with bStopNoOverrideSounds), `GetOggDuration` (ov_time_total of
  `..\Voice\<file>`), `PlayVoice`/`StopVoice`/`StopVoiceFile` (speech streamed from `..\Voice\`, one voice per actor),
  `PrintStats` (two lines per voice through the UI's `FDefaultUIRenderer`, as the engine's statistics; header only, so
  ALAudio includes `UI/Inc/UnUIRender.h` as Engine's UnStats.cpp does); no voice chat, no `LowQualitySound`. XMP: its own
  interface (voice chat, LowQualitySound, `StopSound(Actor,Sound)`).
- S4b: no `GStats` (retail has `UEngine::Stats`): the stock audio statistics' Init is empty and its ten indices are never
  read; the counters are gone. XMP: registers them with GStats.
- S4b: music, retail: `PlayMusic(Song)` streams `..\Music\<Song>` (LevelInfo.Song names the file with its .ogg) as a
  looping Ogg at volume 1, flags Streaming|Music|No3D|NoUpdates, priority 100, regardless of the music volume (no
  PendingSong, no MusicVolumeOverride: the retail `ALevelInfo` has Song, DMSong and DMScript only); a new viewport
  plays its PlayerController's Song; music keeps playing across `SetViewport`. XMP: appends ".ogg", defers a song while
  the volume is 0, reads `LevelInfo.MusicVolumeOverride`, LOCKMUSIC.
- S4b: gains are the stock's: a voice's volume times the square of SoundVolume or MusicVolume (XMP: linear, with the
  Linux-only fourth power for music); `SoundPriority` uses the squared distance and adds 3 for music, 2 streamed, 1 for
  No3D and 1 for flag 0x80 ("HiPri" in PrintStats); a streamed sound never takes the first voice; pitch 0.1..2.0.
  Ambient sounds: every actor of the level (no static-actor cache), the view target's own weapon without 3D, volume
  SoundVolume/255 (no AmbientVolume setting); every actor sound's pitch follows SoundPitch when it is not 64; under
  water (the sound's PhysicsVolume or the listener pawn's HeadVolume) volume x0.9 and pitch x0.77 (Legend's); the
  listener's velocity is set when under 50 m/s; "up" is never flipped. Two stock oddities are kept and marked: leaving
  real time (and the ROLLOFF command) stops only the first voice (XMP's `StopSound(NULL,NULL)` meets the retail
  overloads as `StopSound(INT,FLOAT)`), and the listener's orientation is at=camera up, up=front (stereo panning is
  the same as XMP's at=front). XMP: its own.
- S4b: streaming: two buffers of 64 KB per stream (XMP four), `ALStream` without Looped; a finished streamed sound is
  unregistered; an underrun logs "WARNING: audio buffer underrun" and restarts. Config of `[ALAudio.ALAudioSubsystem]`
  (stock StaticConstructor 0x10001c80): Use3DSound, UseEAX, CompatibilityMode, UsePrecache, ReverseStereo,
  UseDefaultDriver, Channels, MusicVolume, SoundVolume, DopplerFactor, RollOff, TimeBetweenHWUpdates. `ShutdownAfterError`
  calls the Engine's `DMShutdown()` first, as the stock code does.
- S4b: natively only: OpenAL by soname (`libopenal.so.1`, dlopen'd, never linked) on the default device (the stock asked
  OpenAL32.dll for DirectSound3D/DirectSound/MMSYSTEM); EAX only where `__EAX__` (Windows) is defined; `.ogg` paths
  through `appUnixPath` (backslashes, case). XMP: the same (its Linux port).
- S4b: `Core/Src/UnUnix.cpp` (shared, #if U2_RETAIL): the Linux FFileStream had no Ogg cases (taken from engine-uc2, whose
  Core never streams Ogg), so music and speech could not stream natively; ST_Ogg/ST_OggLooping in Read/Create/Destroy as
  `UnVcWin32.cpp` has them (ov_read 16-bit little-endian, rewind of a looping stream, silence at the end), with the file
  closed when ov_open fails. Core links vorbisfile natively, as the stock Core.dll imports it. XMP: needs it too (its
  Linux build never streamed music).
- S4b: the hook for the portable DirectMusic replacement (`Engine/Inc/UnAudio.h`, shared, `#if U2_RETAIL &&
  !U2_STOCK_ABI`, so the wine build and the stock layout are untouched): `class FAudioStreamSource` (`StreamRate`,
  `StreamRender(SWORD*,Frames)` interleaved stereo 16-bit pulled in order, `StreamHeard(Frames)` the frames played out,
  for timing events) and `UAudioSubsystem::SetMusicStream(FAudioStreamSource*)` (empty default). ALAudio plays it on an AL
  source of its own (4 buffers of 4096 frames, unity gain, relative, untouched by PauseAudio/StopSound: the music volume is
  the source's, as DirectMusic's was), refilled in `Update` on the game thread; while Update does not run (a level
  loads) it runs dry and restarts. Coordinated in `analysis/native-work/music/STATE.md`. XMP: no (XMP's music is .ogg).
- Music: what DirectMusic played. Besides `.ogg` (ALAudio above) the retail game plays 8 DirectMusic containers,
  `Music/*.con` (Intro, M01, M08, AcheronE3, Angels, Body, DrakkBoss, Sulferon), through `Retail/UnMusicScript.cpp`
  (stock `DMCallRoutine`/`DMSendEvents`/`DMShutdown`, MusicScriptEvent's natives). Each holds one script (DMSC; 5 say
  AudioVBScript, Angels/Body/Sulferon say VBScript but use the same subset), 6 to 27 segments (DMSG, 101 in all) and 97
  waves (95 MS ADPCM 44.1 kHz stereo with 2036 frames a block, 2 PCM). The segments' tracks are only wave (one wave at
  0, music or clock time), tempo and time signature (one each, at 0), play markers, lyrics (Intro: 1,186) and script
  tracks (65 routine calls, all "queue" timed): no DLS, styles, bands, sequences, no MIDI. The scripts use: `Dim`, `Sub`,
  routine calls, assignments (also to undeclared variables), `If/Then/End If`, `Not`, `Select Case`, `Rand(n)`,
  `SetMasterVolume v[, ms]`, `Segment.Play [flags]`, `Segment.Stop`, the flags `PlayIntro`, `AtMarker`, `AtMeasure`,
  `AtBeat`, `NoCutOff`. The game reads only lyric and script-lyric messages (a tool in the performance graph), and
  only from a script whose name has "Intro": they become `GameInfo.DispatchMusicEvent` (the attract mode's UI events);
  segment notifications are not read. Dumps: `analysis/native-work/music/dump/` (`dmdump.py`). XMP: no DirectMusic.
- Music: existing libraries checked first (owner's instruction; `analysis/native-work/music/STATE.md`): GothicKit
  `dmusic` (MIT, C11, active; OpenGothic uses it) plays styles, bands and DLS through a synthesizer but has no
  containers, scripts, wave tracks, lyrics or markers; frabert's `libdmusic` (MIT, archived 2024) parses the track
  forms only; wine's dmime/dmscript are LGPL and COM, and wine 10's script `CallRoutine` is a stub (its loader does not
  even give these containers' scripts). None plays script-driven wave music, so U2Music was written.
- Music: **U2Music** (`Thirdparty/U2Music`, MIT, its own CMakeLists, no dependency on the engine): the container,
  segment, script and wave parser (`src/Container.cpp`; anything it cannot play fails the load with its name), the MS
  ADPCM decoder (`src/Adpcm.cpp`), an interpreter of that script subset (`src/Script.cpp`; anything else is an error
  with its line), the segment scheduler and the mixer (`src/Player.cpp`), API `include/u2music/u2music.h`
  (`FPlayer::Load/CallRoutine/Render/Render16/Advance/PopEvent/SetMasterVolume`): 44.1 kHz stereo pulled in blocks,
  events stamped with their output frame. Plain C++: no standard library (the stock-ABI build has none), no
  exceptions, no threads, no virtual tables; one thread at a time. Tools: `tools/u2music-render` (routine calls at
  times → WAV and event timeline), `tests/u2music-tests` (every routine of every script runs without a script error;
  the boundaries against DirectMusic's), `tests/adpcm-check.sh` (every wave against ffmpeg's decoder: 97 of 97 equal
  byte for byte), `tools/dmref` (the DirectMusic reference, below). XMP: no.
- Music: DirectMusic's behaviour, measured with Microsoft's own DLLs (the game's `directx9c/dxnt.cab`: dmscript,
  dmime, dmloader, dswave, dmusic, dmsynth... and dsound, since native dmime asks dsound for IDirectSoundPrivate, which
  wine's lacks) in a private wine prefix (`.cache/wine-music`), driven by `tools/dmref` (clang as Visual C++ against
  wine's headers, as build.py): it calls the routines through IDirectMusicScript::CallRoutine on a performance made as
  the stock engine makes it, logs notifications, lyrics (taken when due, as the engine's tool) and wave messages, and
  records what dsound sends to the device (dsound.dll's `waveOutWrite` import redirected, the blocks then silenced).
  What U2Music therefore does: a play or stop without a timing flag uses the segment's own default resolution
  (DMUS_SEGF_DEFAULT); AtMarker is the next play marker of the primary segment searched through its loop
  repetitions (Intro01 hands over at its loop end, the marker at 0 of the next repetition), and with no marker left the
  next measure (Angels has no markers at all); AtMeasure/AtBeat count from the time signature in the segment; a
  segment plays to its loop end, repeats (header count or for ever), then on to its length (in reference time when
  its header says so); "queue" script events fire the queue latency before their time, so that what they play
  "at once" starts at the event's time (Intro23_end's dmAllStop stops it exactly at 6144); a new primary segment ends
  the old one at its start and **its waves stop there even with NoCutOff** (in DirectMusic the flag keeps queued
  messages only; the capture shows Intro01's wave cut when IntroFadeout starts); a replaced pending segment gets an
  abort; music start/stop notifications as DirectMusic gives them; the level is DirectMusic's default for a wave, the
  pchannel's MIDI volume 100/127 through the DLS curve (-4.15 dB; measured -4.10). The script's `SetMasterVolume`
  changes neither the performance's master volume nor the buffer's (both logged): it is the audio path's volume, at
  most 0 dB (Body's `SetMasterVolume 100` changes nothing), faded like a MIDI volume curve: a level ramps linearly
  and the gain is its square (Body's `SetMasterVolume -10000, 3000` follows (1-t/3 s)^2 in the capture: -7 dB after a
  second, -19 after two); U2Music applies it so, as a gain of its own beside the master volume. Differences kept on
  purpose: U2Music mixes at 44.1 kHz (DirectMusic's synthesizer runs at its default 22.05 kHz and resamples the waves
  linearly), starts the first wave on time (DirectMusic starts a streamed wave it had no time to read ahead about
  0.5 s late: the first segment's lyrics come before its sound), and has no queue latency of its own (0; DirectMusic's
  was 0.33-0.46 s, `SetQueueLatency` sets one). XMP: no.
- Music: the comparison (`analysis/native-work/music/ref/`: `scenarios.txt` (15 scenarios, every container),
  `run-ref.sh`, `compare.py`, results `<name>.compare.txt`; captures in `.cache/music-cap/`), each later call made at
  the reference's distance from the first segment start and U2Music given a 0.35 s queue latency: segment starts,
  ends, aborts and loops, and all lyrics (Intro: 1,186), are at DirectMusic's times within 1 ms, except (a) where a
  call falls within a few tens of milliseconds of a boundary, DirectMusic's varying latency (0.0-0.46 s) picks the
  next one (M01 a beat, Sulferon a measure), or a segment started with nothing playing comes that much later, and
  (b) after a `Rand` (Angels, Body), where the two generators choose differently. The audio, rendered at 22.05 kHz,
  equals the capture to -60...-70 dB of residual over whole segments, after every switch, with the gain +0.05 dB;
  what differs is the first segment (DirectMusic's late first wave, 0.12-0.5 s), the second of each switch,
  sub-millisecond jitter and dropouts of the capture (a capture made while the machine was busy drifted: M08 was
  recorded again). The Angels and body2 captures could not be aligned by `compare.py` (repetitive music); their
  timelines match up to the random choices. Wine's own DirectMusic cannot be compared: its loader does not give the
  script (0x80004005), and its CallRoutine is a stub.
- Music, portability checked: the library and `u2music-render` build with g++ -m32 (x87) and 64-bit, with
  Emscripten (run under node) and with the Android NDK (arm64-v8a, armeabi-v7a, x86_64; no warnings); the native
  32-bit, 64-bit and wasm renders of the whole Intro are identical byte for byte (WAV and timeline). arm64: Player.cpp
  has one scalar `fcvtzs` (the emulator gap): the arm64 build's `-march=armv8-a+nosimd` covers it. The glue and the
  library compile with the native CMake build's own commands (32-bit: no diagnostics in these files; 64-bit: the
  glue only stops on the shared `UnTemplate.h` LP64 cast, S5) and with the stock-ABI flags (build.py, both settings
  of the switch).
- Music: the engine glue (`Engine/Src/Retail/UnMusicScript.cpp`, `#if U2_PORTABLE_MUSIC`; the DirectMusic code is the
  `#else`): the same entry points and stock behaviour (one script, `..\Music\<Container>.con`, DirectMusic shut down and
  started again for a new song, the volume from `[ALAudio.ALAudioSubsystem] MusicVolume` as Blend(-1500,100,V), lyric
  events only for "Intro" scripts, at most 16 a frame as the stock tool keeps). Output: natively the level's audio
  subsystem gets the player as its `FAudioStreamSource` (S4b's `SetMusicStream`; given again when the subsystem is
  made anew), and events go to the game when their frames have been played out (`StreamHeard`); the stock-ABI build
  plays through winmm's waveOut, 8 buffers of 2048 frames filled from `DMSendEvents` (no thread); with no output (no
  audio device, `-nosound`, a sink that stopped pulling for 0.5 s) the player is advanced by the clock without mixing,
  so the intro's events still come. Natively `windows.h` is no longer included (S0's "left" item). Switch:
  `U2_PORTABLE_MUSIC=1` on Engine in every native build (S1's CMake, when `Thirdparty/U2Music` is there); in the wine
  build `U2_PORTABLE_MUSIC=1 python3 tools/msvcabi/build.py --retail --out <its own folder> ...` links the `u2music`
  static library into Engine.dll (default: DirectMusic, as the stock), for an A/B in the game; a separate `--out`
  folder, because a define change does not make build.py recompile. Not done: no game run with either (no wine here);
  native link left to the build stages. XMP: no.

## 64-bit (LP64)

- S0 (observation, nothing changed): with the stock-size asserts under `U2_STOCK_ABI`, the 64-bit GCC census of Core,
  Engine, Fire, Legend, ParticleSystems, UI, U2, U2AI, U2Dialog, feast has one error left besides UnMusicScript.cpp:
  `UnTemplate.h:2119` `TMapBase::FindRef`'s `return (TI) NULL;` with `TI=FString` is ambiguous where `NULL` is a
  `long` (UI, U2Dialog). Pointer truncations are only warnings under `-fpermissive` and were not counted. XMP: the same.

## Android (Gradle project, JNI bridge, emulator)

## ARM (armeabi-v7a, arm64-v8a) and the emulator's missing instructions

## Validation: how each target was checked

- S0 (GCC hygiene), 2026-11-25. Census: `g++ -fsyntax-only -m32` of every retail source set as build.py lists it
  (STUDY.md appendix script, plus `-ftemplate-depth=8192`; it also counts "fatal error:", which the appendix's regex
  misses): Core, Engine, Fire, Legend, ParticleSystems, UI, U2, U2AI, U2Dialog, feast 0 errors, except
  `Engine/Src/Retail/UnMusicScript.cpp` (DirectMusic, `windows.h`), left to the music work. Wine build: built before
  and after (`build.py --retail`, all 12 targets link); 293 of 296 objects byte-identical, `UnMisc.cpp`/`UnCamera.cpp`
  differ only by `__TIME__`, `KarmaSupport.cpp` by the declared-virtual call (`EntitySetChannelProcess` gets
  `Which!=0` as its bool) and a `check()` text; every DLL/EXE but Engine.dll identical apart from the clock; Engine.dll's
  code addresses unchanged (only .rdata shifts after the shorter `check()` text). `exports.py` of every DLL against the
  stock one, `--vtables` and `--layout` of every package: unchanged.
- S4c (OpenGLDrv on the retail interface), 2026-11-25. Compile only, no game run: the six OpenGLDrv sources with the
  census flags (`g++ -m32`, `U2_RETAIL=1`, no `U2_STOCK_ABI`): 76 errors before, 0 after; again with the CMake
  `native` build's own compile commands (`build-native/compile_commands.json`, -O2, objects written outside the tree):
  0 errors; no symbol of the driver referenced and undefined across its objects (`nm`). The shared `Retail/GlmLib.h`
  edit: `UnActor.cpp` and `Retail/UnLegendMeshRender.cpp` syntax-checked with GCC (native) and with the wine build's
  clang/MSVC-ABI flags: 0 errors (the wine build itself not rebuilt by S4c). The picture check (Golem characters
  in the game) waits for the client link: what to look at is in `analysis/native-work/S4c-STATE.md`.
- S2 (Golem portable, 32 bits), 2026-11-25. Native: `g++ -m32 -fsyntax-only` of the native Golem set, 0 errors also
  without `-fpermissive`; `Source/GlmLib/test` (glmdump, FEAST, portable Karma) links and runs; native against wine
  glmdump: see "Golem (GlmLib) and FEAST". Wine build (`build.py --retail GlmLib GlmLibSA Engine`, before = HEAD):
  every GlmLib/GlmLibSA object byte-identical (the two new files compile to empty objects there), both DLLs identical
  but the clock; Engine: every object identical to the baseline's but `UnCamera.cpp` (clock), and the Golem users
  (`UnLegendMesh*.cpp`, `KScript.cpp`, `KarmaSupport.cpp`, `UnPhysicRetail.cpp`, `UnActor.cpp`) plus controls
  compiled from HEAD's sources (`-fno-file-reproducible -fmacro-prefix-map` so that `__FILE__` texts agree)
  byte-identical, which covers S4c's `Retail/GlmLib.h` edit too; `Engine.dll` differs only in 67 bytes from the
  clock text's literal; Engine.dll's 79 imports from GlmLib.dll the same names. `exports.py` GlmLibSA against the
  stock GlmLib.dll: 2838, 0 missing (18 extra, as before); `checkhooks.py` of the hybrid: 1971 hooks, 0 wrong;
  `--namespace GLM --vtables GlmLib.h` (GlmLib and GlmLibSA: 102 as the stock, 3 differ, the window classes) and
  Engine's view (`--namespace GLM --vtables Engine.h <stock GlmLib.dll> Fire`: 8 as the stock, 6 differ) print
  the same text as from HEAD's sources.
- S1 (CMake for the retail game), 2026-11-25. `cmake --preset native`, `native64` and `native-sse` configure with
  the network cut off (`unshare -rn`), every fetched library from `/home/ion/WorkUnreal2/deps`. `make -k all` of
  `native`: every package compiles at 32 bits (Feast, GlmLib, Core, Engine, Fire, IpDrv, UWeb, Legend,
  ParticleSystems, UI, U2, U2AI, U2Dialog, u2music, SDL2Drv, OpenGLDrv, ALAudio, SDL2, OpenAL Soft, the recovered
  Karma), and `unreal2-bin` and `ucc-bin` link (ELF i386; no undefined symbol; `GLoaded<Package>` of every package
  exported; `libopenal.so`/`.so.1` beside them), with the other workers' Golem and drivers as of 16:20. gl4es is
  not built (out of `all`). build.py's lists: every package's list from HEAD's build.py and the new one identical in
  both modes but IpDrv's retail list (not built by the wine build). Wine build (`build.py --retail ... UCC Launch
  GlmLibSA` into `build-retail-s1`, all 12 link) against S0's `build-retail`: UI.dll and U2Dialog.dll (DataType.h,
  ImportDialog.cpp) and every other image identical but the clock; Engine.dll differs only in UnCamera.cpp's
  `__TIME__`/`__DATE__` literals changing places (25 bytes); `exports.py --list` of every DLL/EXE: the same text as
  S0's `build-retail/exports.txt`.
