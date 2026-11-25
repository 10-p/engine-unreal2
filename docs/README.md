# engine-u2 docs

- [`../README.md`](../README.md): what this engine changes from the source drop, the stock-ABI build and its checks,
  the tools.
- [`../BUILD.md`](../BUILD.md): prerequisites, presets, options, fetched libraries, run trees, checks, Android, the
  layout.
- [`../Engine/Config/README.md`](../Engine/Config/README.md): the tracked default inis (native and `android/`).
- [`../patches/README.md`](../patches/README.md): the fixes to fetched libraries (the recovered Karma) carried until
  their own repositories have them, and how one is dropped.
- [`../CLAUDE.md`](../CLAUDE.md): the rules for changing this repository.
- [`porting-record.md`](./porting-record.md): what it took to make the game build and run natively, by area: each
  change with why, where, and whether XMP needs it. A record kept as history; the current state is in the files
  above.

## Layout

`Source/` holds the engine C++ (the source drop's packages, the retail game's parts written from the stock DLLs:
U2AI, U2Dialog, Golem in `GlmLib`, FEAST in `Feast`; the native client SDL2Drv, OpenGLDrv, GL4ESDrv, ALAudio; the
launchers `SDLLaunch`, `UCC` and the Windows `Launch`), `Thirdparty/` the vendored libraries (zlib, Vorbis, the
OpenAL headers, U2Music, the source drop's SDK libraries for the stock-ABI build), `Engine/Config/` the default inis,
`Android/` the Gradle/NDK project, `cmake/` the CMake modules, `patches/` the fixes to fetched libraries, `tools/`
the stock-ABI build, the reverse-engineering
helpers, the checks and the developer scripts. Game content is never in the tree: a run reads the game folder it
starts in.
