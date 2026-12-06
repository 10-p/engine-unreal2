# Patch sets: changes to the retail game's own files

The game's behaviour lives partly in its script packages (`System/U2.u`, ...), its menus (`UIScripts/*.ui`) and its
text (`System/*.int`). These are the game's files, not ours: the repository holds only **unified diffs** against them,
and the cooker makes the changed files from the player's own retail Unreal II.

```
tools/cook/cook.py --game <retail game folder> --ucc <native build folder with ucc-bin> --out <cooked folder>
```

It needs the native `ucc-bin` (the UCC target of a native build). It exports each patched class's retail text
(`ucc-bin batchexport <Package>.u class uc`), applies the sets of `sets.txt` in order, each diff exactly (a context
line that does not match stops the cook), recompiles each changed package in place with `ucc-bin Editor.ScriptPatch`
and writes the changed menu and text files with the retail files' line ends. The game folder is only read: `ucc-bin`
runs in a run tree of links under `<cooked folder>/.run`. `<cooked folder>/cooked.json` lists what it made.

- **Web:** configure the web build with `-DU2_COOKED=<cooked folder>`; the artifact then carries the files and lists
  them in its `meta.json` `scripts`, and the frontend lays them over the asset tree (ufront `docs/05` §4).
- **Native:** copy the cooked files over the game folder's own (`System/U2.u`, `UIScripts/U2Menus.ui`, ...).

## The sets

| set | files | what it does |
|---|---|---|
| `corpses` | `U2/U2Pawn.uc` | A body's cleanup starts a minute after it comes to rest. Retail patch 1403 starts it after 2 s (5 s while the body still holds dropped energy) "for performance reasons"; before that patch a body lasted 30 s from death (`TimeBeforeCarcassDestroyed`), within the zone's `MaxCarcasses`, code the script still carries commented out. |
| `player-speed` | `U2/CodeMonkey.uc`, `U2/U2GameInfo.uc`, `UIScripts/U2Menus.ui`, `System/U2Menus.int` | Options > Game gets a **Player Speed** slider, 1.00 to 3.00 in steps of 0.10, kept as `[U2.CodeMonkey] PlayerSpeed` in `User.ini`. `U2GameInfo.ScaleMovementSpeeds` multiplies the player's running, swimming and climbing speed by it on every spawn, and moving the slider applies it at once. A saved game keeps the speeds it was saved with until either happens. |

## How a package is recompiled

`ucc-bin Editor.ScriptPatch <Package> <classes folder> <output file>` (`Source/Editor/Src/UScriptPatchCommandlet.cpp`)
loads the script packages whole, puts each class file of the folder in place of that class's text, recompiles every
class of the package and saves it: the textures, sounds and other objects the package holds stay the shipped ones,
which a `ucc make` rebuild from text would lose (`U2.u` holds 107 textures, 18 of them made by `#exec` lines). The
compiler is XMP's `UnScrCom.cpp` with Legend's dialect of UnrealScript added under `U2_RETAIL`.

`ucc-bin Editor.ScriptPatch <Package> -verify` recompiles a package from its own text and compares every function's,
state's and class's byte code and every property's flags with the shipped ones; every script package of the game
compiles to the shipped byte code. One property flag bit (`0x80000000`, four static arrays) is in no text, so the
commandlet carries it from the loaded property to the recompiled one.

A patch may not change what another package's classes compile to: only the patched package is saved, so a property
added to a class with subclasses in another package (whose offsets it would move) stops the commandlet.

## Writing a patch

Export the retail class (`ucc-bin batchexport U2.u class uc <dir>`), edit a copy, and write the diff with paths
relative to the game folder for a file, `<Package>/<Class>.uc` for a class:

```
diff -u --label a/U2/U2Pawn.uc --label b/U2/U2Pawn.uc <export>/U2Pawn.uc <edited>/U2Pawn.uc > patches/<set>/U2/U2Pawn.uc.diff
```

Line ends do not matter (the cooker compares lines without them). A new set goes into `sets.txt`.
