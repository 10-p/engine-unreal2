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
  - Loading levels: every one of the 47 retail maps loads to the same level as with the original DLLs.
  - Every map and cutscene played for 60 seconds in a fixed-step test run, side by side with the original
    DLLs, comparing pictures, logs and the game's random draws: 36 maps match frame for frame or with an
    explained difference; on 8 more the pictures match but the random draws drift apart (M03A1, M03A3,
    M08A1, M12, PD_Avalon, mm_marsh, mm_waterfront, MM_Sulferon_Defend).

WHAT IS NOT DONE OR NOT CHECKED
  - Two fights go differently from the original: m01c (both sides die sooner) and M03B4 (the player dies
    at about 60 seconds). The cause is not found yet.
  - Sometimes the camera sits slightly higher or lower than in the original; the cause is not found yet.
  - A save is made in TutA; loading saves and saves in later levels have not been checked with this build.
  - The test runs cover the first minute of each map; playing a level through to its end has not been
    checked.
  - The editor (UnrealEd) and Golem's editor tools are not part of this and will not work with these DLLs.
  - Multiplayer and network play are not part of the single-player work.

IF SOMETHING GOES WRONG
  Please keep System\Unreal2.log (start with -FLUSHLOG) and note what you were doing; a screenshot helps.
