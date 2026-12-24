# Engine/Config: the default inis

| File | What |
|---|---|
| `Default.ini`, `DefUser.ini` | the native set: the retail game's own `System/Default.ini` and `DefUser.ini` with the native devices and the options menus' highest settings (below), LF line endings |
| `android/Default.ini`, `android/DefUser.ini` | the Android set, generated from the native set by `tools/dev/sync-android-ini.py` (`--check` fails when they are not what it writes): the render device is `GL4ESDrv.GL4ESRenderDevice` |
| `web/Default.ini`, `web/DefUser.ini` | the web set, generated from the native set by `tools/dev/sync-web-ini.py` (`--check`): the render device is `GL4ESDrv.GL4ESRenderDevice`, and `[SDL2Drv.SDL2Client] StartupFullscreen=False` (a browser gives fullscreen to a player's gesture only) |
| the rest (`U2XMP.ini`, `User.ini`, `UnrealEd.ini`, `UDNHelpTopics.ini`, `UnrealEdTips.ini`, the `.int` files) | the XMP source drop's, as imported; no build of the retail game reads them |

## How a game gets them

The engine makes a missing `Unreal2.ini` from `Default.ini` and a missing `User.ini` from `DefUser.ini`, both read
from the game's `System/` (`Source/Core/Src/UnMisc.cpp`). So:

- **Android:** the APK carries `android/` (`Android/app/build.gradle`, task `u2SystemOverlay`) and installs both files
  into the game folder's `System/` before every start, each only where it differs (`Storage.installSystemFiles`).
  `Unreal2.ini` and `User.ini` are never installed: on a folder without them the engine derives them from these, and
  ones that exist keep the player's settings.
- **Web:** the web link preloads `web/` into the program's `/System` (`Source/SDLLaunch/CMakeLists.txt`); on a first
  start the engine makes `Unreal2.ini` and `User.ini` from them, and the frontend's page keeps those in the browser
  (its descriptor leaves the game folder's own inis out of what it serves).
- **Native:** a run tree links the game's own `System/` files and copies its inis (`tools/dev/mkrun-u2.sh`), and the
  launcher replaces the Windows devices its inis name (`Source/SDLLaunch/Src/SDLLaunch.cpp`: `WinDrv.*` becomes
  `SDL2Drv.SDL2Client`, `D3DDrv.*` `OpenGLDrv.OpenGLRenderDevice`; `-NoReplaceViewport`, `-NoReplaceRenderDevice` keep
  the ini's). `Default.ini` here is that replacement written out: copied into a game's `System/` with `Unreal2.ini`
  removed, the engine starts from it.

## What differs from the retail game's files

`Default.ini`:

- `[Engine.Engine]`: `RenderDevice`, `GameRenderDevice`, `WindowedRenderDevice` and `Editor3DRenderDevice` are
  `OpenGLDrv.OpenGLRenderDevice` (Android: the first three `GL4ESDrv.GL4ESRenderDevice`); `ViewportManager` is
  `SDL2Drv.SDL2Client`.
- `[WinDrv.WindowsClient]` is `[SDL2Drv.SDL2Client]`, without the DirectInput joystick settings (`UseJoystick`,
  `DeadZoneXYZ`, `DeadZoneRUV`, `InvertVertical`, `ScaleXYZ`, `ScaleRUV`), which SDL2Drv does not have.
  `[SDL2Drv.SDL2Client]` also reads `BorderlessFullscreen` (compiled default True), and the
  game pad's `UseGamepad`, `PadCursorSeconds` and `PadWalkTilt` (True, 2.0, 0.5; `Source/SDL2Drv/Src/SDL2Client.cpp`,
  BUILD.md "Game pads"). `WebGLVersion` is read by nothing: an `Unreal2.ini` (web or native) the client saved may
  still hold `WebGLVersion=1`.
- `[ufront.AutoFOV]` is the engine's own (`Source/Engine/Src/UnRender.cpp`): `AutoFOV` 0 draws every view with the
  FOV it is given, 1 Hor+ (the horizontal FOV widened or narrowed so the view shows the height of a view of
  `ReferenceAspect`), 2 Hor+ only for viewports wider than `ReferenceAspect` (the default); `ReferenceAspect`
  1.333333. The world and an actor with its own FOV (the first-person weapon and its effects) are widened alike: the
  weapon's effects drawn with the world's FOV are placed by the two FOVs' proportion. An ini without the section runs
  on these values; `-ini:System:[ufront.AutoFOV]:AutoFOV=0` turns it off for one start. With `-UFRONTLOG` the log
  has the mode and a `[AutoFOV]` line for each viewport size and FOV drawn.
- `[ufront.UIScale]` is the engine's own (`Source/Engine/Inc/UnUIScale.h`, `Source/Engine/Src/UnRender.cpp`): the
  viewport's canvas is the viewport's size divided by the scale, so the HUD, the menus, the console, the subtitles
  and what script draws on the canvas are laid out on it and drawn that much larger, and the menus' mouse follows.
  `UIScale` 0 (the default) picks a whole scale from the viewport's height, one step per 1080 rows rounded (1 up to
  1619 rows, 2 from 1620 to 2699, so 2 at 3840x2160); another value is the scale, at most 8, and 1 draws them at the
  viewport's pixels as the stock game does. The canvas stays at least 640x480. An ini without the section runs on 0;
  `-ini:System:[ufront.UIScale]:UIScale=1` turns it off for one start. With `-UFRONTLOG` the log has the value and a
  `[UIScale]` line for each viewport size.
- `[ufront.SaveGames]` is the engine's own, written, never read for play (`Source/Engine/Src/UnGame.cpp`): `SlotNames[0]`
  to `SlotNames[9]`, each save slot's row as the Load page shows it (the map's name and the save's date, `QuickSave:`
  before slots 0 and 1, the quick save and the one before it), blank for a slot with no `Save/Save<n>.usa`. The engine
  sets a slot's row after each `SaveGame <n>` (a quick save first moves slot 0's row to slot 1, as it moves the file)
  and, at its start, blanks the row of a slot whose file is gone. ufront's launcher lists the saves from it before the
  engine runs. A `-TESTRUN` start writes no ini (`UnLaunchTest.h` detaches both), so a test run's saves get no row.
- The options menus' settings start at their highest where the retail file has less (the menus: `UIScripts/U2Menus.ui`,
  their setters `U2.CodeMonkey`): `[Engine.LevelInfo] ObjectPoolPrecacheList` has 16 shadow bitmaps (Max Visible
  Shadows); `[SDL2Drv.SDL2Client]` `ShadowResolution=512` (Ultra High), `ShadowCullDistance=4096`,
  `ShadowTraceDistance=2048`, `LightSourceShadows=True`; `[U2.U2GameInfo]` `RagdollDetailLevel=3` (Ragdoll Hits
  Detail High), `MaxRagdollDeaths=20` (the top of the corpses patch set's Max Ragdoll Deaths, `patches/`). `MasterShadowDetail` stays 255 (Custom): the menu's High preset is 3 shadows of
  256 at 1024 and 512. The rest of the two pages (gore, fluid surfaces, actor detail, particle and deco-layer density,
  texture and skin detail, blur shadows) is at its highest in the retail file already.
- `[D3DDrv.D3DRenderDevice]` is left out, and `[OpenGLDrv.OpenGLRenderDevice]` names every option the device reads,
  its own (`Source/OpenGLDrv/Src/OpenGLRenderDevice.cpp`, `StaticConstructor`) and `URenderDevice`'s
  (`Source/Engine/Src/UnCamera.cpp`), at the compiled defaults but for `NumAASamples=0` (compiled 4): antialiasing is
  off by default, as in every port's default inis. The rest: `DetailTextures` (the video menu's highest),
  `UseTrilinear`, `UseBicubicLightmaps`, `UseVBO`, `UseRenderTargets`, `UseBGRAVertexArrays` True; `UseVSync`,
  `Use16bit` (the menu's 32-bit), `UseStencil`, `Use16bitTextures`, `ReduceMouseLag`, `ForceCompression`,
  `UsePixelShaders`, `UseHardwareGamma` False; `LevelOfAnisotropy` 16 (clamped to the GPU's maximum),
  `DetailTexMipBias` 0, `MaxTextureUnits` 8, `AppleVA` 1, `VARSize` 32, `MultisampleHint` 2, `DesiredRefreshRate` 0
  (the display's rate; only a WGL build reads it). `UseVSync` (the options' VSync box) is the swap interval natively,
  through SDL, at every mode set; the page paces the web's frames. `HighDetailActors=True` (the retail game's is
  False; no menu sets it): levels start in high-detail mode, which changes pawns' damage effects and the sky zone some
  maps' zones pick. `UseCompressedLightmaps=False` is the retail game's; nothing in this engine reads it (the retail
  engine keeps no compressed light map copy). Left out: `Description` and `DescFlags`, which nothing reads, and
  `MultisampleBuffers`/`MultisampleSamples`, read only from a section without `NumAASamples`. GL4ESDrv is a subclass:
  its defaults start from OpenGLDrv's once that class has read this section (`Source/Core/Src/UnClass.cpp`: a class
  registers its parent first and copies its defaults), then it sets `NumAASamples` 0, `UseVSync` True (no frames the
  screen never shows, on a phone) and `UseBGRAVertexArrays` False (the driver exchanges red and blue of vertex colours
  at upload, as on a context without BGRA vertex arrays), and a `[GL4ESDrv.GL4ESRenderDevice]` section overrides key
  by key: the web and Android sets' `[OpenGLDrv.OpenGLRenderDevice]` reaches GL4ESDrv but for those three. On the web
  gl4es always builds new fixed-function programs in the background, with stand-in programs meanwhile
  (`Source/GL4ESDrv/Src/GL4ESDrv.cpp`); no ini key reads it. An `Unreal2.ini` made before keeps its section as it was;
  the keys it lacks run on the compiled defaults, which are the values above but for `NumAASamples` (4).
- `[OpenGL4Drv.OpenGL4RenderDevice]` names every option that device reads (`Source/OpenGL4Drv/Src/OpenGL4RenderDevice.cpp`,
  `StaticConstructor`), with OpenGLDrv's values but for the Android set's `UseVSync=True`; `UseOpenGLES=True` asks for
  an OpenGL ES 3.0 context on the desktop, `UseGeneralShader=True` draws every pass with the general program and builds
  no other, and `ReduceMouseLag=True` lets every frame wait for the GPU before it is shown. Without the section the
  device runs on its compiled defaults, which differ in `NumAASamples` (4).
- `[ALAudio.ALAudioSubsystem] UseEAX=True` (the retail file has False, for Audigy cards): OpenAL Soft's EAX 3.0 gives
  every target the zones' reverb and the sounds' occlusion (BUILD.md "Audio and music"). An `Unreal2.ini` made
  before keeps its own value; the game's Options > Audio "EAX 3.0" box changes it.

`DefUser.ini` is the retail game's file (LF line endings) with the game pad's bindings in `[Engine.Input]` in place of
the retail file's commented-out joystick lines: `Joy1` to `Joy9`, `Joy11`, `Joy12`, `JoyX`, `JoyY`, `JoyU`, `JoyV`
(BUILD.md "Game pads"). The launcher adds those of them a `User.ini` does not have (`Source/SDLLaunch/Src/SDLLaunch.cpp`),
so a game folder whose `User.ini` was made before them gets them, where its `DefUser.ini` is this one (Android, the web).
`[Engine.PlayerController]` has `bCheatsEnabled=True`: the game's own cheats answer from the first start, as after the
retail console command `BeMyMonkey` (`U2.CheatManager`'s `God`, `Ghost`, `Fly`, `Walk`, `Summon`, `PlayersOnly`, ... and
`U2.U2PlayerTestController`'s, which ask `OKToCheat`, that flag). A `User.ini` made from an older `DefUser.ini` keeps
cheats off: without the key the class's default, false, applies, and a game that saved the controller's settings wrote
`bCheatsEnabled=false` there.

## Changing them

Edit the native files, then run `tools/dev/sync-android-ini.py` and `tools/dev/sync-web-ini.py`; a difference the
Android or web set needs goes into that script's `DELTAS`. Keep LF line endings (the script refuses a CR) and the files' Latin-1 bytes.
