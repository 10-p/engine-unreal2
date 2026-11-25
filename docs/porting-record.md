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
- S7: repository laid out like engine-ut2004 and engine-uc2: `CLAUDE.md` (the agent guide: the work folder, the two
  switches, the stock-ABI build's checks, rules for comments, docs, names, commits), `AGENTS.md` (points at it),
  `BUILD.md` (prerequisites with the i386, stock-ABI, checks and Android apt lines; presets; options; fetched
  libraries; Karma; audio; render devices; the launcher; run trees; the stock-ABI build and its tools; checks;
  Android; layout), `README.md` rewritten for the retail game (it described XMP's CMake and MinGW builds, which are
  gone), `docs/README.md` (index; this record), `Engine/Config/README.md`. Why: the owner's goal 4 (a repository
  like the other ports). XMP: the same files, with its own build when it is ported again.
- S7: default inis tracked (the owner's choice), as both references do: `Engine/Config/Default.ini` and `DefUser.ini`
  are the retail game's own `System/` files, LF, with the native devices (`[Engine.Engine]` render devices
  `OpenGLDrv.OpenGLRenderDevice`, `ViewportManager=SDL2Drv.SDL2Client`; `[WinDrv.WindowsClient]` renamed
  `[SDL2Drv.SDL2Client]` without the six DirectInput joystick keys SDL2Drv lacks; `[D3DDrv.D3DRenderDevice]` dropped,
  so OpenGLDrv runs on its compiled defaults); `Engine/Config/android/` is generated by the new
  `tools/dev/sync-android-ini.py` (engine-ut2004's, with DELTAS for `RenderDevice`, `GameRenderDevice`,
  `WindowedRenderDevice` = `GL4ESDrv.GL4ESRenderDevice`; `--check`). The XMP files already in `Engine/Config`
  (U2XMP.ini, the .int files) are untouched. XMP: its own Default.ini set from U2XMP.ini.
- S7: Android arms of the root `CMakeLists.txt` (engine-ut2004's): option `UE_ANDROID_ARM64_NOSIMD` (below, "ARM");
  the NDK clang leniency `-fdelayed-template-parsing -Wno-writable-strings -Wno-reserved-user-defined-literal
  -Wno-incompatible-pointer-types -Wno-register` in `CMAKE_CXX_FLAGS` (openal-soft's block already strips the first);
  `GL4ESDrv` built and linked (first in `U2_CLIENT_PACKAGES`) on Android only; no `ucc-bin` on Android; the target
  `u2_android_bridge` (SHARED, from `Android/app/src/main/cpp/android_bridge.cpp`, links `android log`). The existing
  arms already fitted: `UE_PTR_BYTES` per ABI, no `-m32`, SDL2 shared, OpenAL Soft shared with OpenSL ES, no module
  build, no RTKit. `Source/SDLLaunch/CMakeLists.txt`: on Android `SDLLaunch` is a SHARED library `libUnreal2.so`
  linked whole with `SDL2 GLESv2 EGL log android dl m` (bionic has no libpthread) and `-Wl,-export-dynamic`; the
  Linux part is unchanged. `tools/msvcabi/build.py`: `NATIVE['GL4ESDrv']` (its sources and include folders, read by
  CMake). XMP: the same arms when it gets an APK.
- S7: clang (the NDK's) rejects what GCC's `-fpermissive` only warns about: an extra `Class::` qualification on a
  member declaration (`Core/Inc/FTimerManager.h` `RemoveTimer`, `Engine/Inc/AUtil.h` `TraceRecursive` and `RSLC`,
  `Engine/Inc/UnStatGraph.h` `RemoveStat`: removed, the same declarations) and, at 64 bits, a class `operator new`
  taking `unsigned int` (`Engine/Inc/Retail/GlmLib.h`, four classes: now `size_t`, which is `unsigned int` in the
  stock-ABI build, so the MSVC names stay `...@SAPAXI@Z`). No code changes in either build. XMP: the extra
  qualifications yes (same headers).
- S7: `Engine/Src/Retail/UnLegendMeshRender.cpp` `LegendDatStringPrintf` (stock 0x1039b490) hands Golem's `STR_Va` the
  place of `Format` on the stack, where 32-bit x86 has the arguments behind it; elsewhere `va_list` is a structure
  (ARM: the cast does not compile; x86_64: it read whatever lay before the va_list), so off 32-bit x86 it formats with
  `vsnprintf` (`#if defined(__i386__) || defined(_M_IX86)` keeps the stock path for the wine and native32 builds; no
  `check()` after it in the file, so no line number in the stock-ABI object moves). XMP: no (Golem is retail).
- S7: `IpDrv/Inc/UnSocket.h`: the BSD sockets' length argument is cast to `SOCKLEN*` (`socklen_t`), not `DWORD*`:
  bionic's 32-bit `socklen_t` is `int`, so armeabi-v7a found no `recvfrom`/`getsockopt` (glibc's is `unsigned int`,
  the same as before). Native only (the stock-ABI build takes the WinSock branch). XMP: yes (its IpDrv).
- S3: `Source/UCC/CMakeLists.txt` runs `tools/dev/verify-lists.py` at build time (custom command, depends on the
  generated class headers of Engine, IpDrv, Legend, ParticleSystems, UI, U2, U2AI, U2Dialog) into
  `<build>/Source/UCC/UCCVerifyRetail.h`, which `verifyclasses` includes. XMP: no (its headers carry the lists).
- S3: a native Editor package of what the level export needs, linked into `ucc-bin` only (`unreal2-bin` has no
  Editor): build.py `NATIVE['EditorExport']` (Editor.cpp, UBatchExportCommandlet.cpp, UnEdExp.cpp, UnEdTran.cpp,
  UBrushBuilder.cpp, UnEdFact.cpp, UnParams.cpp, UnPrefab.cpp, UnEdCnst.cpp and the new UnEditorExport.cpp), root
  CMakeLists `u2_package(Editor LIST EditorExport DEPS Engine DEFINES U2_EDITOR_EXPORT=1)`. Loading Editor.u needs
  the C++-only class `Editor.TransBuffer` (UnEdTran.cpp) and the natives of BrushBuilder and MaterialFactory. Source
  changes (the wine build builds no Editor): `EditorPrivate.h` and `UnEdFact.cpp`: the texture and font factories
  (and TrueType's declaration) `#if !U2_RETAIL`, since the retail game has them in Engine
  (`Retail/UnRetailClasses.cpp`); `UnEdExp.cpp`: the retail `UProperty::ExportCpp` takes four arguments (a macro maps
  XMP's five-argument calls); `UnEdFact.cpp`: no `UClass::DependentOn` in retail; under `U2_EDITOR_EXPORT` the T3D
  level import stops with `!!NOT PORTED` (its `ImportProperties` is in UnEditor.cpp, not built); `UnEditorExport.cpp`
  defines `GEditor` (NULL: no editor engine, as in a stock commandlet run). The rest of the Editor (UnEditor.cpp,
  UnEdSrv.cpp, the script compiler, mesh tools: about 130 errors under GCC, hardware shaders, `UAnimNotifyProps`,
  skeletal LOD, `GStats`) is not built natively. XMP: no (its Editor is its own).
- S3: `Editor/Inc/UnPrefab.h`: `UPrefab` registers in Editor (the stock's `Editor.Prefab`), not Engine (the static link
  takes the package from `DECLARE_CLASS`). XMP: yes.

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
- S3, found and left (`ucc layoutdump` against the retail dump): the native IpDrv's C++-only classes are XMP's:
  `UTcpNetDriver` registers four config properties the retail one has not (AllowPlayerPortUnreach, LogPortUnreach,
  MaxConnPerIPPerMinute, LogMaxConnPerIPPerMin; 188 bytes against the stock 172) and `UTcpipConnection` is 8 bytes
  larger; making them the retail ones means porting the stock IpDrv.dll (no decompile exists). Single player does not
  use them. XMP: no.

## Core: compiler portability (GCC/clang outside MSVC)

- S1: `Src/UnUnix.cpp` (the respawn-after-exit path) called XMP's `appToAnsi(Str, Buffer)`; the retail `appToAnsi`
  takes no buffer, so it copies the result (`strcpy`). The S0 census never compiled UnUnix.cpp (build.py's Core list
  has UnVcWin32.cpp). XMP: no (its appToAnsi has the buffer).
- S3: `Src/UnUnix.cpp` `stricmp`/`strnicmp` returned the difference of the original characters, so `appStricmp` matched
  case-insensitively but ordered case-sensitively (every `Sort` with an `appStricmp` compare: `ucc u2sdump` listed
  "AWeapon" before "Acheron\..."). Now the difference of the lowered characters as unsigned values, the order of
  Windows' `_stricmp`/`_wcsicmp`. XMP: yes.
- S3: `Src/UnAnsi.cpp` `appStrcpy` (the ANSI branch, native only; line count kept): `memmove` instead of `strcpy`.
  Stock code copies a string over itself to the left (`AUtil::StripSpaces`, used by U2AI's script reader), which
  MSVC's forward copy survives and glibc's `strcpy` does not ("sendevent compon" read as "senevent componn" from
  M09D\GeoSci1.u2s). XMP: yes.
- S3: `Src/UnUnix.cpp` `USystem`: the retail Core registers the config property `LicenseeMode` first (stock
  0x1015a620) and the Linux `USystem` had neither the property nor a constructor value, so natively it stayed 0
  (the ini says 3) and `ULinker::SetFileVersions` would save packages without the licensee version (saved games).
  Now the property and the value 1 of `UnVcWin32.cpp`, `#if U2_RETAIL`. (The wine build's `UnVcWin32.cpp` lacks the
  property too and keeps 1: only `==0` and `>0` are tested, so nothing differs there.) XMP: no.
- S3: the package a class registers in under the static link is the last argument of `DECLARE_CLASS` (the DLL builds
  take the DLL's and ignore it). Three named another package than the stock DLLs register them in:
  `Core/Inc/UExporter.h` `UObjectExporterT3D` (Editor → Core: it is never registered natively otherwise, since no
  Editor package loads), `ParticleSystems/Inc/UnGeneratorPrimitive.h` (Engine → ParticleSystems),
  `IpDrv/Inc/HTTPDownload.h` (Engine → IpDrv: the ini's `DownloadManagers=IpDrv.HTTPDownload`). XMP: yes.
- S3, found and left (both our builds, so not native-only): Core's Props=0 link of C++-declared properties
  (`UStruct::Link`) restores each bool's `BitMask`, the stock Core (0x1011e3d0) does not, so in the stock game the
  config bools of `URenderDevice` (DetailTextures 0x10, UseCompressedLightmaps 0x8, UseStencil 0x4, Use16bit 0x2),
  `UStaticMesh` (UseSimpleLineCollision 0x4, UseSimpleBoxCollision 0x2) and `UTrueTypeFontFactory` (Italic 0x2) carry
  shifted masks over whole-word members (reading works, exporting a C++-set 1 says False); ours give 0x1. Our Core
  also keeps XMP's `ULinker::QuickMD5Digest` (ULinker 16 bytes over the stock 164) and registers `UDelegateProperty`
  with script tokens 67-69 (the stock has neither). C++-only classes whose size differs by nature: `UClass` and
  `UFunction` +4 (an Itanium member-function pointer is 8 bytes, MSVC's 4), `UDownload`/`UChannelDownload`/
  `UFileChannel`/`UHTTPDownload` -512 (ANSI `TCHAR` buffers natively). XMP: the Link question applies to it too.
- S3: `Src/UnObj.cpp` `GetPackageLinker` names a package after its file by cutting at `PATH_SEPARATOR`, `/` and `:`;
  natively the separator is `/`, so `..\Maps\TutA.un2` (the Windows spelling the game and its tools use) became a
  package "Package0" and every reference into the map was exported as `Package0.<Object>`. Now `\` too, `#if
  !_MSC_VER`, with the block's line count kept (the wine object is unchanged). XMP: yes.
- S3: `Inc/FFileManagerUnix.h` `MakeDirectory`: the tree mode (`FFileManagerGeneric`) splits at `/` only, so a
  Windows path (`..\out`, `..\Save`) made no folder: backslashes are turned into `/` first. XMP: yes.
- S3, not done: the C runtime prints floats differently. Visual C++ 7's prints a NaN as `-1.#IND00` (glibc `-nan`) and
  rounds a value exactly halfway between two printed ones up (glibc: to even; `41757.1640625` with `%f` is
  `.164063` there, `.164062` here). Every text the engine writes with `%f` differs so (T3D exports, `SaveConfig`
  floats, logs): see Validation (level exports). Doing it as the stock: Core's `appGetVarArgs` natively formatting
  `%e/%f/%g` itself in Visual C++'s way. XMP: yes (its Linux build has the same difference).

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
- S4 check (first native run): until that switch, Engine's own declaration of Golem's interfaces must have Golem's
  slots under the Itanium C++ ABI, where a virtual destructor fills two slots (complete, deleting) and Visual C++'s
  one. Golem's `RObject` has its destructor at slot 2, so `Retail/GlmLib.h` declares natively (`#if !U2_STOCK_ABI`)
  one slot more after slot 2 in the interfaces that are RObjects in the library: `REntNode`, `REntAttachment`,
  `REntMaterial`, `REntEntity` (`CompleteDestructor` before `DeletingDestructor`: the Itanium deleting destructor takes
  no flags, the one `ULegendMeshInstance::SetEntity` passes is ignored) and `RClass`. Without it every Golem call past
  slot 2 (the entity's model, nodes, materials, the render device's material reads) reached the next function.
  Checked: every other Golem interface Engine calls (`IEntModel*`, `IEntMaterialStage`, `IGemAttrTable`, `IEntScript`,
  `IEntScriptProcess`, `IEntAgent*`, `IEntProperty`, `ILibApp`, `ILogTarget`, `IFile*`, `IEntEntityFactory`,
  `IEntKarmaEvent`, `IMemAlloc`) has no destructor and no overloads in Golem's headers (slots in declaration order on
  both ABIs); the Golem classes Engine derives from (`RObject`, `RGemTreeItem`, `RGemWorkspaceFolder`,
  `RGemBoneHierarchyNode`, `REntPropertyObject`, `RKarmaSetupProp`, `RKarmaImpulseProp`) declare their destructors in
  Engine's view too; their sizes natively (GCC, 32 bits) are the stock ones Engine's view assumes (0x14, 0xd4, 0xbc,
  0x14, 0x74, 0x24), and `IEntEntityFactory` sits at +0x90 of `RGemBlueprintBase` as with MSVC. XMP: no.
- S4 check: GCC (any Itanium-ABI compiler) puts a class's first data member inside the unused tail bytes of its base
  class when the member is narrower than 4 bytes in alignment; Visual C++ and the script linker start it at the base's
  size. The retail game's exporter tags `GCC_PACK(4)` only on members after a bool or a byte, so ten native classes had
  every member one to three bytes early natively (`ABrush.CsgOper`, `AFluidSurfaceInfo.FluidGridType`,
  `AGameInfo.Difficulty`, `AInternetLink.LinkMode`, `AInventory.InventoryGroup`, `ALight.InitialBrightness`,
  `ATrigger.TriggerType`, `AWeaponAttachment.FlashCount`, `UScriptControllerBase.ArgsByte`,
  `UTextComponentBase.FontSize`; `tools/dev/tail-padding.py` on the binary), and every class below them (volumes,
  movers, projectors...): the first native run crashed loading CS_Intro in `AFluidSurfaceInfo::Init`. New post-pass
  of the generated headers `tools/msvcabi/retail-gccpack.py` (run by `retail-dump.sh` after `retail-structs.py`, and
  once on the current headers: 27 first members tagged in `Retail/EngineClasses.h`, `Retail/IpDrvClasses.h`,
  `Retail/ParticleSystemsClasses.h`, `U2AI/Inc/U2AIClasses.h`); the two hand-written headers by hand
  (`Engine/Inc/UnFluidSurface.h`, `UI/Inc/UIComponents.h`). `GCC_PACK` is empty under Visual C++: the stock-ABI build
  compiles the same. XMP: its exporter tags them (engine-ut2004's rule).
- S5c: `Retail/GlmLib.h` declares the library's `unsigned long` as Golem does (`GlmUnsignedLong`: `unsigned int`
  where `long` is 64 bits) in its 10 declarations that had `unsigned long` (`LOG_Init`, `LOG_AddTarget`,
  `MEM_CreateMemoryFile`, `RClass::AddInterface`, `NodeSetIndex`/`NodeGetIndex`, `GemItemGetImageListIndex`,
  `GemWorkspaceFlush`): at 64 bits Golem's functions have `unsigned int` there, another Itanium name, and the link
  stopped on them. The same type as before at 32 bits and under `U2_STOCK_ABI`. XMP: no.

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
- S4 check: FEAST's node and iterator templates (`FeastNode<N>`, `TokenIterator`, `TerminalIterator`,
  `NonTerminalIterator`, `NodeIterator` in `Thirdparty/Feast/Inc/FeastExpressions.h`) are instantiated by UI
  (`ActionEvents.cpp`) and U2Dialog (`DialogCondition.cpp`) with different node sets under the same names; in one
  static program the linker kept one copy of each instance, whose inline code reads its own file's `static` parser:
  the first native run crashed in the UI console's start-up (`NonTerminalIterator<214>::Iterate`, U2Dialog's copy
  with U2Dialog's parser still NULL). In the static native build (`__STATIC_LINK`, not `U2_STOCK_ABI`) the five
  names take the package's name (`FeastNode_UI`, `FeastNode_U2Dialog`, ... by `ThisPackage`), so each package keeps
  its own instances, as each DLL did. XMP: yes if its UI and another package parse expressions in one binary.
- S5c: Golem's 32-bit integers. The stock code is Visual C++'s, where `long` is 32 bits: its `unsigned long` (counts,
  flags, offsets, hashes, every word of a `.gem` file) and `long` are now `GlmUnsignedLong` and `GlmLong`
  (`Inc/GlmPlatform.h`): `unsigned long`/`long` where `long` is 32 bits (Windows and every 32-bit system, so the stock
  build's MSVC names `K`/`J` and the 32-bit native build stay as they were), `unsigned int`/`int` where it is 64 bits
  (LP64), so layouts, file records and arithmetic (wrap-around, `(long)x > 0` sign tests, shifts) are the stock DLL's
  at every width. Every `unsigned long`/`long` in the native Golem set's code was converted mechanically (2,329 lines,
  not in comments or strings: `RegisterCommand`'s type names are parsed text); the Win32 declarations under `_WIN32`
  keep Windows' own types, their native stand-ins at global scope say `GLM::`, and the `GLM_HOOK` lines keep
  `unsigned long` (the hybrid's hook names are their text; they are empty natively). Constants lost their `l` suffix:
  `~0ul` is 64 bits on LP64 and never equals a 32-bit `~0` (19 sentinel tests and assignments: `~0u`); the `0ul` that
  picked `CGemRefString::operator=( unsigned long )` over `operator=( const char* )` is `GlmUnsignedLong( 0 )` (a
  plain `0u` is ambiguous with the pointer). FEAST keeps its own `unsigned long` (its interface; memory only): the two
  `PrsGetLastError( &Line, &Column )` calls in `GlmAgent.cpp` pass FEAST's type. The generator of `Inc/GlmClasses.h`
  (`analysis/glmlib/mkskeleton.py`) writes the same names (checked: it reproduces the converted header). XMP: no.
- S5c: every class's `operator new( unsigned int )` and `GlmCore.h`'s placement new take `size_t` (a compile error
  at 64 bits otherwise; the same MSVC name, `I`, at 32). XMP: no.
- S5c: `.gem` object fixups at 64 bits. The load writes each object number of an object's data (and of its object
  attributes) as the object's address into the 32-bit word, and the data classes read the word back as the object.
  `GemFixupValue( Object )`/`GemFixupObject( Word )` (`Inc/GlmGem.h`) are those two conversions: casts where
  addresses are 32 bits (the stock's, unchanged), elsewhere a number from 1 on per object ever put into a word, kept
  in a table with a hash of addresses (`GlmGemFile.cpp`; never given back, as a stock word keeps a freed address).
  Used by `RGemFile::GemFileApplyObjectFixup` (load and save), `GemFilePostLoad` (links), `CGemAttrTable`
  (`AttrSetObject`, `AttrPostLoad`, `AttrSyncRecords`), the scripts data (two reads, two writes) and the bone
  hierarchy's relays: their file record `{ object, count, first }` was declared with an `RObject*` and read with
  `sizeof` (16 bytes at 64 bits where the file has 8): now the word. A word that holds no number given out is
  logged (`!!GemFixupObject`) and read as no object. XMP: no.
- S5c: other places that took the stock pointer width: `CEntProperty::FromLink` stepped back 4 bytes from the link to
  the property (the table pointer's size): now the member's offset; `FEntRefArray`/`FEntChannelOwnerArray` (the
  hybrid's hooks only) allocated 4 and 8 bytes per element: `sizeof`; `RObject::Cast` and `RGemEntity`'s
  evaluation hash take an address as a number: its low 32 bits (`GlmAddressBits`); `RGemFile::SLink::mPlaces`'
  element size `sizeof(GlmUnsignedLong*)`; the agent compiler's open `random` blocks (addresses of locals on a stack
  of dwords): two dwords each at 64 bits; the ragdoll wrote a collision model's user data at the SDK's 32-bit offset
  (`McdModel` +0x74): natively `McdModelSetUserData`. `STR_Va` reads the arguments behind its format on the stack,
  which only 32-bit x86 has: elsewhere it logs `!!NOT PORTED` and returns the format; its two callers in Golem
  (`GlmAgent.cpp`'s error texts) format with a `va_list` natively (`AGENT_VA_TEXT`). The engine's
  `LegendDatStringPrintf` (`Retail/UnLegendMeshRender.cpp`) hands it the place of its own format, which works at
  32-bit x86 only: at 64 bits it must format with its `va_list` itself. XMP: no.
- S5c: `RGemBonePoints::BonePointsEval` handles a bone without a node (index `~0`) as frame -1: in the stock DLL's
  data the frames follow the 256 done-bytes, so frame -1 lies over the last 60 of them, and the stock's address
  arithmetic wraps at 32 bits. Natively the index is signed and the done-bytes and frames are one block in that
  order (`GlmBones.cpp`), so frame -1 lies where the stock's does at every width; before, the native and standalone
  builds wrote 60 bytes in front of a static array (at 64 bits the unsigned index faulted). The stock-ABI builds
  are unchanged. XMP: no.
- S5c, the check (`Source/GlmLib/test`): CMakeLists options `GLMDUMP_SSE` (32-bit SSE math) and `GLMDUMP_SANITIZE`
  (`-fsanitize=...`, without UBSan's vptr check: a few classes the game never makes have no virtual table
  natively), `-Werror=int-to-pointer-cast` at 64 bits; `glmdump.cpp` uses Golem's types and prints them as
  `unsigned long`. Results: "Validation".
- S5c: packed rotations (5 bytes each: a 24-bit axis and a 16-bit angle) were read through `unsigned long*` and
  `unsigned short*` casts at any address (`AbilUnpackRotation`, `GlmNodeAbilities1.cpp`); natively through
  `GlmReadUnaligned<T>` (`GlmPlatform.h`: a `memcpy`; the cast under `U2_STOCK_ABI`): misaligned loads are undefined
  in C++ and fault on some ARM loads. XMP: no.
- S5c, FEAST (`Source/Feast/Src/PrsMain.cpp`): `CPrsParseProd::operator==` compares this production's items with
  another's for this one's count, reading past a shorter one's array, as the stock library does (heap bookkeeping
  there, never a rule, so the answer is "not equal"; AddressSanitizer stops on it at 64 bits). Natively it answers
  that without reading past; the stock-ABI build keeps the stock read. XMP: yes, if its UI links `Source/Feast`.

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

- S4 check: a defect of the recovered Karma (`metoolkit-karma-decomp` 69ec365, also in ef0d77d), to be fixed in that
  repository's generator: `CxSmallSort`'s table (`_ZTV11CxSmallSort`, `src/McdCommon/CxSmallSort.c`) has the
  deleting destructor (D0, which ends with `operator delete(this)`) in both destructor slots, where the gcc 3.2
  library has the complete-object one (D1) first. `CxSmallSort::Delete` calls slot 0 and then frees the object with
  `MeMemoryAPI.destroy`, so every `McdSpaceDestroy` frees the space twice. UT2004 never destroys an McdSpace; the
  retail game destroys the level's (`KTermLevelKarma`) at every level change: the first native run aborted
  ("double free") leaving CS_Intro. Until the generator gives the D1 slot, Engine destroys the space through
  `KSpaceDestroy` (`KUtils.cpp`, native only; `U2_STOCK_ABI` maps it to `McdSpaceDestroy`): while the table's two
  slots are the same function, `MeMemoryAPI.destroy` skips that one block during the call; with a fixed table it is
  `McdSpaceDestroy` itself. XMP: only if it destroys McdSpaces.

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
- S4 check: on a 32-bit x87 build (`__i386__` without SSE math) the launcher sets the x87 control word to 0x27f first
  thing in `main`: 53-bit precision, round to nearest, exceptions masked, as Windows (and wine) start a process and so
  as the stock game computes (its Direct3D device keeps it: the stock D3DDrv creates the device with
  `D3DCREATE_FPU_PRESERVE`, behaviour flags `| 2` in `UD3DRenderDevice::SetRes`). Linux starts at 64-bit precision.
  `ucc-bin` does not do it yet. XMP: the same for any x87 Linux build.
- S4 check: `tools/dev/mkrun-u2.sh <build dir> <name> [--link]` makes the native run tree `run/<name>`: the retail
  game's content folders linked, its `System` copied (each time, so a run starts from the shipped inis), windowed at
  start (`StartupFullscreen=False`, as the stock reference runs), an `[OpenGLDrv.OpenGLRenderDevice]` section with the
  options the retail ini gives D3DDrv (no antialiasing, anisotropy 1, detail-texture bias 0.8, no cubic light maps,
  no hardware gamma), and `unreal2-bin`, `ucc-bin`, `libopenal.so(.1)` copied (or linked) from the build. XMP:
  `mkrun-xmp.sh`.
- S3: `ucc-bin` (`Source/UCC/Src/UCCNative.h`, new, native only; UCC.cpp includes it and kept its 730 lines, so the
  wine build's UCC.exe is unchanged): commandlets that load content ask the ini's client for its settings
  (`UClient::GetDefaultSettings`, from the particle systems' loading) and stopped on `WinDrv.WindowsClient`: as the
  launcher, the ini's WinDrv client becomes `SDL2Drv.SDL2Client` with the `[WinDrv.WindowsClient]` keys copied
  (`-NoReplaceViewport` keeps it). `verifyclasses` for the retail game: the retail headers carry no member lists, so
  `tools/dev/verify-lists.py` writes them at build time from the generated headers (`UCCVerifyRetail.h` in the build
  folder: size, every member's offset, every bitfield's word and bit, 3138 checks), every game package is loaded, the
  native classes without C++ are listed (by their `PrivateStaticClass` symbol), `DUMP=<file>` writes engine-uc2's
  layout dump for `tools/dev/layout-check.py` (DWARF). (Core's "Native class layout" warning in `UStruct::Link`
  never fires: a native class loaded from its package is destroyed and made again before it links, losing its
  C++ size.) `nativedump` natively names the function behind each number with `dladdr` and the demangler;
  `tools/re/natives.py` reads such dumps beside the Windows ones. XMP: the same tools; its exporter writes the lists.
- S4 check: SDL2Drv opens the window at the client's `WindowedOffsetX`/`WindowedOffsetY` (the retail UClient's
  settings, -1 by default: centred, as before). A run can then put the game's picture where the stock game's is in the
  reference runs: under wine without a window manager the stock window has wine's own frame, so its client area starts
  at (4,22) of the display; `-ini:System:[SDL2Drv.SDL2Client]:WindowedOffsetX=4 ...WindowedOffsetY=22` places the
  native one there. XMP: no (it never read these).
- S4 check: `-LOGTICKRATE` (launcher, U2_RETAIL): the engine's ticks per second, once a second, in the log (to see
  whether a software-GL run stays above the 2.5 ticks a second under which the level's time falls behind the clock).
  XMP: no.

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
- S4 check (both builds): `SetViewport` turns the engine's top-left rectangle into GL's bottom-left one with the height
  of the surface drawn to: a render target's (`FOpenGLSavedState::RenderTargetHeight`, set by `SetRenderTarget`), else
  the frame's at `Lock` (`UOpenGLRenderDevice::LockedHeight`). It used the locked viewport's `SizeY`, which
  `UShadowBitmapMaterial`'s shadow render (`UnShadowProjector.cpp`) sets to the shadow texture's size until after
  its `PopState`: the viewport restored there was flipped by 256 instead of 768, so in a cutscene's letterbox every
  actor drawn after a character's shadow (the characters themselves) landed in the lower band, and the next frame's
  clear left that band uncleared. XMP: the same fix (its shadows do the same).
- S4 check: `DrawGolemMesh` starts from the device's default lighting material (diffuse 0.5, ambient 1, no specular,
  no emission), as the stock driver has it before every Golem draw (SetRes's, put back after each Golem draw). With
  `GL_COLOR_MATERIAL` turned off, GL's emission kept the last vertex colour the colour material tracked for the draw
  before (the static lighting of a mesh), so a batch of the Unreal-material path was lit by it. XMP: no.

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
- S7 (observation, nothing changed): the NDK's clang at x86_64 (`-ferror-limit=0`, every engine source of the Android
  build) makes every pointer-to-smaller-integer cast an error (GCC's `-fpermissive` a warning; clang turns them into
  warnings only with `-fms-extensions`, which also makes `_rotl`/`_rotr` builtins and `__int64` a keyword, so it was not
  used). With the extra qualifications and `operator new( unsigned int )` fixed (Build system), these 32 sites are the
  only errors, 220 files failing because three are in Core headers: `Core/Inc/UnMem.h:39,47` (FMemStack alignment on
  a truncated pointer), `Core/Inc/UnTemplate.h:124` (`Align`), `STRUCT_OFFSET` (`UnTemplate.h:183`, as used at
  `Engine/Src/UnGame.cpp:1221-1224`, `UnStaticMesh.cpp:56,57`, `Fire/Src/UnFractal.cpp:3968,4052,4315,4508,4639`),
  `UI/Inc/UIComponents.h:51`, `UI/Inc/UnUIRenderTypes.h:160` (hashes), `Engine/Src/AStatLog.cpp:260,263`,
  `KPhysic.cpp:134`, `Retail/UnLegendMeshNatives.cpp:39`, `UnScript.cpp:3389`, `UnAudio.cpp:192`, `UnIn.cpp:78`,
  `UnSkeletalMesh.cpp:1058,1083`, `ParticleSystems/Src/SerializeParticles.cpp:22,57,97,121`, `UnForces.cpp:2886`,
  `UI/Src/UUIConsole.cpp:1051,1084` (STUDY C.7's list). Golem compiles at x86_64 as it is. The Android arm64-v8a and
  x86_64 builds wait for these (armeabi-v7a has none). XMP: the same sites, most of them.
- S5c (Golem at 64 bits; the changes: "Golem (GlmLib) and FEAST"): Golem itself has no 64-bit compile error, warning
  of a pointer truncation or known pointer-width assumption left (`-Werror=int-to-pointer-cast`; pointer-to-int
  narrowing is an error in C++). What the engine's side of Golem still assumes, for whoever builds the engine at 64
  bits (not changed here): `Engine/Inc/Retail/GlmLib.h`, the engine's own declaration of Golem's classes, has
  the 32-bit stock layouts in the classes the engine derives from
  (`RGemBoneHierarchyNode`, `REntPropertyObject`, `RKarmaSetupProp`, `RKarmaImpulseProp`, `RGemWorkspaceFolder`;
  `RetailUnknown`/`RetailSlot` placeholders); stock offsets into Golem objects: `(BYTE*)Blueprint + 0x90` (the
  blueprint as its entity factory) and `Model + 0x6c` (the model's attributes) in `Retail/UnLegendMesh.cpp`,
  `ImpulseProp + 0x14` in `KScript.cpp`; `LegendDatStringPrintf` (`Retail/UnLegendMeshRender.cpp`) passes
  `STR_Va` the place of its format on the stack (32-bit x86 only). The planned switch to Golem's own headers
  (Engine, S2 "not done") settles the declarations and layouts; the offsets become casts and members, and
  `LegendDatStringPrintf` must format with its own `va_list`. XMP: no.

## Android (Gradle project, JNI bridge, emulator)

- S7: `Android/` copied from engine-ut2004's (the owner's choice, STUDY A.8: an FPS touch overlay, gyro aiming and
  mouse-driven menus, as Unreal II needs) without its nine vendored `org/libsdl/app/*.java`; unchanged: `gradlew`,
  `gradlew.bat`, the wrapper (Gradle 9.6.0), `gradle/gradle-daemon-jvm.properties` (JDK 17), root `build.gradle` (AGP
  9.4.0), `gradle.properties`, `.gitignore`, the seven `touch_overlay/*.png`, the manifest's structure. Renamed:
  application id and namespace `com.unreal2.android` (package folder `java/com/unreal2/android`, every `package` line
  and intent extra `com.unreal2.android.*`), `rootProject.name 'Unreal2'`, `app_name` "Unreal II", log tag `Unreal2`
  (`GameActivity`, `MainActivity`, `GyroAim`, `Storage`), the game folder `Unreal2` (internal
  `files/Unreal2`, `/sdcard/Unreal2`, `Android/data/com.unreal2.android/files/Unreal2`, an SD card's `Unreal2`; still
  recognised by `System/Core.u`), the settings the launcher copies back `System/Unreal2.ini`, `System/User.ini`,
  `Save`, the title "UNREAL II", `getLibraries()` `{"SDL2","Unreal2"}`, the overlay class `TouchOverlayView`. Logic
  unchanged (`CPUSPEED=3000`, the ARGS extra first). Why: the APK (owner's goals 2 and 3). XMP: the same app under
  its own id.
- S7: `Android/app/build.gradle` from engine-ut2004's with engine-uc2's two pieces: SDL's Java classes compiled from
  the SDL checkout the C library is built from (`sourceSets.main.java.srcDir`, `-Psdl2Dir`, else
  `<repo>/../deps/SDL2`, else a clone into `Android/build/SDL2`; also passed as `FETCHCONTENT_SOURCE_DIR_SDL2`) and the
  engine `RelWithDebInfo` in every variant (`-PnativeDebug` opts out). New: `-PabiOnly=<abi>[,...]` (one ABI while
  porting), `-PnativeJobs=<n>` (a Ninja job pool: the machine runs several builds), `-Parm64Simd` (below, "ARM");
  `-PkarmaDir`, `-Pgl4esDir`, `-Px86abi` kept; `-PnoKarma` dropped (the root CMake has no Karma switch). Targets
  `SDLLaunch u2_android_bridge OpenAL`; task `u2SystemOverlay` puts `Engine/Config/android/{Default,DefUser}.ini` into
  the APK's assets (`system/`), which `Storage.installSystemFiles` installs into the game folder's `System/` before
  each start. Version 0.1.0 (100). Signing unchanged on purpose: `ueAndroidSigning` / `UE_ANDROID_SIGNING`, the one key
  of every port, kept outside the repositories. XMP: the same.
- S7: the JNI bridge `Android/app/src/main/cpp/android_bridge.cpp` (UT2004's, renamed):
  `Java_com_unreal2_android_GameActivity_nativePrepareProcess` makes `Cache/ Save/ Logs/`, sets `HOME`,
  `U2_ANDROID_DATA`, `U2_ANDROID_BASEDIR=<root>/System` and changes directory there; log tag `Unreal2Bridge`; library
  `libu2_android_bridge.so`. `Core/Src/UnUnix.cpp` `appBaseDir()` (its `__ANDROID__` branch from the engine-uc2 merge)
  reads `U2_ANDROID_BASEDIR` (was UT2004's name). XMP: the same.
- S7: Core's other Android pieces (all `#if defined(__ANDROID__)` or non-x86, the wine build unchanged):
  `Core/Inc/FOutputDeviceFile.h` writes every log line to logcat too (tag `Unreal2`, `WriteLogcat`, long lines split
  over entries; engine-ut2004's), which the emulator test reads; `Core/Src/UnUnix.cpp`: the system property
  `debug.unreal2.nofault` (was `debug.ut2004.nofault`) leaves hardware faults to Android's crash reporter, and its
  `<sys/system_properties.h>` include moved from the `_WIN32` branch (a merge slip) to the POSIX one;
  `Core/Src/UnAnsi.cpp`: no `<execinfo.h>`/`backtrace()` on Android (bionic has it from API 33; minSdk is 24), so
  `-TESTRANDTRACE` is a no-op there; `Core/Src/UnCorSc.cpp`: the retail script cycle clock
  (`ClockScriptCycles`) reads `__builtin_ia32_rdtsc` only on x86, `appCycles()` elsewhere (lines move only after the
  file's last `check()`, so the stock-ABI object should be unchanged; checked under "Validation"). The `setpwent` and `backtrace_symbols` cases were
  already guarded (`FFileManagerUnix.h`, `UnUnix.cpp`). XMP: the same pieces.
- S7: `Source/SDLLaunch/Src/SDLLaunchAndroid.cpp` (new, all `#if defined(__ANDROID__)`): `extern "C" SDL_main`, which
  SDLActivity looks up in `libUnreal2.so`, sends stdout and stderr to logcat (tag `Unreal2-stdio`, a pipe and a reader
  thread: engine-ut2004's) and calls the launcher's `main` (`SDLLaunch.cpp`, not edited). XMP: the same.
- S7: `Source/GL4ESDrv` (new package, `GL4ESDrv.GL4ESRenderDevice`): engine-uc2's pattern, a subclass of
  `UOpenGLRenderDevice` that changes only the binding, through the device's existing virtuals: `Init` marks the GL
  library loaded (SDL loads EGL/GLES with the window; no `libGL.so.1`), `SetRes` asks SDL for an OpenGL ES 2.0 context
  before the base class's mode set, `MakeCurrent` initialises gl4es once the first context is current (its `LIBGL_*`
  environment as engine-ut2004's GL4ESDrv and engine-uc2 set it: real VBOs, no batching, no shader archive, no FBO
  unbind; `LIBGL_NOBGRA` on the emulator), `FindProc` takes every entry point from `gl4es_GetProcAddress`. Compiled
  default `NumAASamples=0`. OpenGLDrv is not edited (the client worker owns it). XMP: the same if its OpenGLDrv keeps
  those virtuals.
- S7: the launcher's renderer selection (`MainActivity.RENDERERS`, the one change of the Java files beyond names):
  engine-ut2004's entries are its own `-GL4ESRENDERER`/`-NULLRENDERER` switches, which this engine does not have (and
  the retail engine has no NullRenderDevice); here "GL4ES" adds
  `-ini:System:[Engine.Engine]:RenderDevice=GL4ESDrv.GL4ESRenderDevice`, which the launcher (`SDLLaunch.cpp`) applies
  before its device replacement. XMP: the same.
- S7, open (other workers' areas; in `analysis/native-work/S4-STATE.md`): the launcher's device replacement maps
  `D3DDrv` to OpenGLDrv, which cannot run on Android (map to `GL4ESDrv.GL4ESRenderDevice` there; until then a game
  folder with the retail `Unreal2.ini` needs it removed, which the emulator test does); the touch overlay's natives
  (`nativeIsMenuVisible`, `nativeTouchAxis`, `nativeTouchLook`, `nativeTouchButton`, `nativeGyroLook`, engine-ut2004's
  SDL2Viewport.cpp) are not in SDL2Drv; ALAudio's `AL_DLL` is `libopenal.so.1`, the APK has `libopenal.so`.
- S7: `tools/test/android-emu-test.sh <game folder> <abi> [seconds] [map] [switches]` (from the work folder's
  template of the other ports): package `com.unreal2.android`, folder `/sdcard/Unreal2` pushed once from the given
  game folder without `directx9c/` and without the player's `System/Unreal2.ini`/`User.ini` (the engine makes them
  from the APK's Android inis), room on `/sdcard` checked first, log tag `Unreal2`, default map `TutA`, logs and
  screenshots in `<work>/run/android-emu/`. Not run yet (no emulator in this stage). XMP: the same with its folder.

## ARM (armeabi-v7a, arm64-v8a) and the emulator's missing instructions

- S7: `UE_ANDROID_ARM64_NOSIMD` (root `CMakeLists.txt`, default OFF; the Gradle build passes ON unless `-Parm64Simd`):
  for arm64-v8a `-march=armv8-a+nosimd` goes into `CMAKE_C_FLAGS`/`CMAKE_CXX_FLAGS` before the fetched libraries,
  so SDL2, OpenAL Soft, gl4es and Karma get it too. Why: the emulator's ARM translation (`libndk_translation` 0.2.2)
  dies on the AdvSIMD scalar `fcvtzs Sd, Sn` clang emits for float round trips (STUDY A.7); `+nosimd` keeps the FP unit
  and the ABI and removes AdvSIMD. Two dependencies include `<arm_neon.h>` by `__aarch64__` rather than `__ARM_NEON`
  (`arm_neon.h` then stops the build): astc-encoder (gl4es's texture transcoder, `astcenc_mathlib.h`) and OpenAL
  Soft's `common/pffft.cpp`; the same block passes `-DASTCENC_NEON=0 -DPFFFT_SIMD_DISABLE` (their scalar code).
  etcpak and OpenAL Soft's mixers test `__ARM_NEON` or its CMake probe. armeabi-v7a needs nothing (VFP conversions).
  XMP: the same.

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
- S5c (Golem at 64 bits), 2026-11-25. `Source/GlmLib/test` built four ways with GCC 15 (own build folders):
  native32 (x87), native-sse (32-bit, SSE math), native64, native64 under AddressSanitizer and UBSan (`-fsanitize=
  address,undefined`, no vptr). glmdump of the 718 blueprints: native32 before and after the change: all 8337 lines
  equal; native64 = native-sse, all 8337 lines, and `glmdump -v -r` (every point and normal of every evaluation,
  %.9g, and a random draw after each blueprint) byte-identical; native64 against native32: 8317 equal, 14 within one
  unit, 6 differ, all the Point Plumper lines (x87 against SSE: native-sse differs from native32 the same way);
  native32 against the wine build of S2: as S2 (8320, 8, 9). No "Unable to locate", no load warning; the data's own
  "Could not locate bone Dummy23" 16 times in every build. Under the sanitizers: before the fixes a heap over-read in
  FEAST's parser generation (at start-up) and misaligned packed-rotation loads; after them the run is clean (nothing
  on stderr) and its output equals native64's. Before the 64-bit fixes native64 crashed in the entity's property
  list (`FromLink`) and in the skin's frame -1. FEAST's own test (`analysis/feast-work/test/run.sh`, run on a copy
  with `FEAST_SRC` the worktree): every group of ours32 and ours64 the same as the stock library.
  Wine build (`build.py --retail --out build-retail-s5c GlmLib GlmLibSA Engine`, all three link; before =
  `build-retail-s5c-before`, HEAD's Golem): the 48 GlmLib, 48 GlmLibSA and 3 FEAST objects byte-identical but the
  COFF time stamp, both DLLs but the PE time stamp; `exports.py` GlmLibSA against the stock GlmLib.dll: 2838, 0
  missing (18 extra, as before); `checkhooks.py` (on the worktree's sources): 1971 hooks, 0 wrong; `--namespace GLM
  --vtables GlmLib.h` of GlmLib and GlmLibSA: the same text as S2's (102 as the stock, 3 differ, the window
  classes). The engine's view of Golem (`Retail/GlmLib.h`, the 10 declarations): Engine rebuilt, its 107 objects
  identical but the COFF time stamp and `UnCamera.cpp`'s `__TIME__`; natively `UnLegendMesh*.cpp` and `KScript.cpp`
  compile at 32 bits (`build-native`'s commands, `-fsyntax-only`) and at 64 bits stop only on Core's known LP64
  casts (`UnMem.h`, `UnTemplate.h`). The main CMake build's Golem (`cmake --preset native64`, target `GlmLib`): 40
  objects, 0 errors, no truncation warning.
- S3 (headless engine, 32 bits), 2026-11-25. Native `ucc-bin` (`build-native-s3`, preset `native`) in a run tree of the
  retail game (`tools/dev/mkrun-u2.sh`, `run/u2-native-s3`). `ucc-bin verifyclasses`: every game package loads (Engine,
  Fire, IpDrv, UWeb, Legend, ParticleSystems, UI, U2, Golem, U2Dialog, U2AI, U2AIOld, U2Weapons, U2Pawns, U2Vehicles,
  U2Decorations, Environment); 3138 checks of the generated headers' classes (261 sizes, 2171 member offsets, 706
  bitfields), 0 mismatches; 408 native classes, 2 without C++ (`Legend.StreakRI`, `Legend.MaxDecalsRI`, for which the
  stock Legend.dll exports no `autoclass` either). DWARF cross-check (`verifyclasses DUMP=`, `tools/dev/dwarf-layouts.py`,
  `tools/dev/layout-check.py`): 406 classes, 77 script structs, 96 event parameter structs, 3892 properties; before the
  other worker's `GCC_PACK(4)` on first members (`tools/msvcabi/retail-gccpack.py`) 273 mismatches, all a narrow first
  member in the base class's tail bytes; after it 1: `Core.Object.Alignment` is 4 bytes in script and `FAlignment` 2 in
  C++, as in the stock DLLs (MSVC gives 2 too). `ucc-bin layoutdump` of the same packages and Core against
  `analysis/layout/layout-retail.txt`: every script class and struct the same; what differs is C++-only classes and
  C++-registered properties, each explained under "Core" and "IpDrv" (bool masks, ULinker, member-function pointers,
  ANSI buffers, XMP's TcpNetDriver), the Windows classes (WinDrv, Window) against SDL2Drv, and the Editor package, not
  loaded (`Editor.u` imports the C++-only `Editor.TransBuffer`; without the Editor's C++ a NULL class crashes
  `UObjectProperty::Link`). `ucc-bin u2sdump` = `analysis/u2ai/u2s-ours.txt` = `u2s-stock.txt` byte for byte (1027
  scripts, 31118 commands; after the stricmp and appStrcpy fixes). `ucc-bin nativedump` against the stock dump
  (`analysis/layout/natives-retail.txt` named from `retail/System`'s exports with `tools/re/natives.py --compare`): 4096
  numbers, 3 differ: 67-69, the delegate tokens our Core has in both builds. FEAST: `analysis/feast-work/test/run.sh`
  with `FEAST_SRC=<wt-native>`: every group of ours32 and ours64 the same as the stock library. Wine build:
  `build.py --retail --out build-retail-s3 Core ParticleSystems UCC` links; `exports.py --list` of Core.dll,
  ParticleSystems.dll, UCC.exe the same text as S1's `build-retail-s1`; every object of the three (45) compiled again
  from copies with S3's edits undone (`-fno-file-reproducible -fmacro-prefix-map`): identical but the COFF time stamp
  and UnMisc.cpp's `__TIME__`.
- S3b (the level export natively), 2026-11-25. `ucc-bin batchexport ..\Maps\<Map>.un2 level t3d` with the native
  Editor subset, all 47 retail maps (`tools/test/maps-export-native.sh u2-native-s3`) against the stock game's exports
  (`run/stock/export-<Map>`, `tools/test/t3d-compare.py`): Entry byte for byte; every other map the same but for the C
  runtime's float printing (Core "not done"): 2,838,174 lines identical, 29,664 differ only in it (a NaN spelled
  `-1.#IND00`/`-nan`, padded with zeros or spaces; a halfway value rounded up or to even), 0 other differences. Run
  again after the last Core and Editor edits: `verifyclasses` 0 mismatches, `u2sdump` = stock, `nativedump` 3 (the
  delegate tokens), TutA as above; `layoutdump` with the Editor: Editor's script classes the same (40), its 21 C++-only
  classes not built, `Editor.TransBuffer` 80 bytes natively against the stock 84 (XMP's `UTransBuffer`). Wine build
  after `UnObj.cpp`: Core links, `exports.py --list` as S1's, `UnObj.cpp.obj` identical to the before-copy but the
  time stamp.
