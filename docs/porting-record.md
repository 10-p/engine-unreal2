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

## Core: compiler portability (GCC/clang outside MSVC)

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

## U2AI, U2Dialog and the game packages

- S0: `U2/Inc/U2Structs.h`: `BITFIELD bPlayed:1 GCC_PACK(4)`: GCC packs a bitfield after a `BYTE` into its unit, MSVC
  starts a new one (FSoundInfoT is 20 bytes in the stock U2.dll and the script). XMP: no (retail struct; XMP's generated
  headers already write `GCC_PACK(4)` on such bitfields).
- S0: `ParticleSystems/Src/UnForces.cpp`: `AProjector::InitializeProjector()` called as the virtual `AProjector.h`
  declares, not through slot 100 by hand (an MSVC slot number). XMP: no (retail).

## Karma

## Launcher and platform layer (SDL2)

## Rendering (OpenGLDrv, GL4ES): the retail render interface and Golem drawing

## Audio (OpenAL) and music (the DirectMusic replacement)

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
