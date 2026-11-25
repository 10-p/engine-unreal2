Unreal II: The Awakening (single player) - with the game's DLLs built from our source
Build @REV@, packed @DATE@

WHAT THIS IS
  The retail game, unchanged except for the game's own code: these files in System\ are built from our
  source instead of being Legend's originals:
    Unreal2.exe  UCC.exe
    Core.dll  Engine.dll  Fire.dll  Legend.dll  ParticleSystems.dll  UI.dll  U2.dll
    U2AI.dll  U2Dialog.dll  GlmLib.dll (Golem, the character and animation library)
  The originals of exactly these files are in System\Original\.
  Still Legend's/Epic's originals (Windows-only parts the web version will not use): Window.dll, WinDrv.dll,
  D3DDrv.dll, ALAudio.dll, IpDrv.dll, UWeb.dll, Editor.dll and the Microsoft runtime DLLs.

HOW TO RUN
  Full package: unpack anywhere and start System\Unreal2.exe.
  Patch zip: make a copy of your installed game folder first, then unpack the zip over the copy
  (it replaces the files listed above and adds System\Original\).
  The game starts directly (our launcher has no splash screen, no log window and no first-run setup dialog).
  Unreal2.ini decides fullscreen or windowed as before. For a log that is written line by line (useful when
  something goes wrong), start it with:   Unreal2.exe -FLUSHLOG
  The log is System\Unreal2.log.

HOW TO GO BACK
  Copy the files from System\Original\ back into System\.

WHAT HAS BEEN CHECKED
  - The game from the start to the first level: attract mode, menus, the training level TutA with its
    opening cutscene and the dialogue choice (Tutorial / Return to ship), walking and looking around.
    Pictures match the original game's at the same moments.
  - Loading levels: the first level loads to exactly the same result as with the original DLLs.
  - Other levels and cutscenes: being compared with the original game (see the notes that came with this
    package for how far that got).

WHAT IS NOT DONE OR NOT CHECKED
  - Saving and loading a game has not been tested.
  - Later levels have been tested less than the first one; a difference or a crash there is likely to exist.
  - The editor (UnrealEd) and Golem's editor tools are not part of this and will not work with these DLLs.
  - Multiplayer and network play are not part of the single-player work.

IF SOMETHING GOES WRONG
  Please keep System\Unreal2.log (start with -FLUSHLOG) and note what you were doing; a screenshot helps.
