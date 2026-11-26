# Patches to fetched libraries

Fixes to a library the build fetches (or takes from `U2_DEPS_DIR`) that belong in that library's own repository and
are carried here until it has them. The fetched source and the local checkout are never written to: at configure
time the build copies the parts it compiles into `<build>/_deps/<name>-patched`, applies the patches there and builds
the copy (`cmake/U2PatchedSource.cmake`). Each folder is one library: a `series` file (the patches in the order they
are applied, one file name per line) and the patches, each a `git apply` diff (paths `a/<path>`/`b/<path>` from the
library's top folder, applied without fuzz) after a header that says what it fixes, at which pointer widths, which
part of the library's generator or source has the defect, and when to drop it.

## `metoolkit-karma-decomp`: the recovered Karma

The native build's Karma is the portable C recovered by `10-p/metoolkit-karma-decomp`, pinned by
`KARMA_DECOMP_GIT_TAG` (root `CMakeLists.txt`). Its sources are generated (Ghidra's output cleaned by that
repository's tools), so a defect is fixed in its generator, never by editing a generated file there; the patches
below are what the generated files should read until the generator is fixed. `U2_KARMA_PATCHES=OFF` builds the source
without them.

| Patch | File | Width | What goes wrong without it |
|---|---|---|---|
| `0001-cxsmallsort-complete-object-destructor.patch` | `McdCommon/CxSmallSort.c` | all | the table's slot 0 is the deleting destructor: `McdSpaceDestroy` frees the space twice (every level change) |
| `0002-mdtpartition-added-constraint-index.patch` | `Mdt/MdtPartition.c` | all | `MdtUpdatePartitions` clears a flag through an uninitialised stack word: a ragdoll's first step faults |
| `0003-cxsmallsort-remove-lp64-model.patch` | `McdCommon/CxSmallSort.c` | LP64 | `CxSmallSort::Remove` reads models at the i386 record stride: a ragdoll's teardown faults |
| `0004-mstutils-contact-group-pointer-store.patch` | `Mst/MstUtils.c` | LP64 | a destroyed contact group's pointer is cleared by 4 bytes: the bridge resets a dead group and faults |
| `0005-cxsmallsort-new-lp64-free-records.patch` | `McdCommon/CxSmallSort.c` | LP64 | `CxSmallSort::New` marks the free records through their `mDynamic` byte, not their `mID`: built by clang, a model is never linked into the active list and the first freeze faults (every level with Karma actors) |

Dropping one: when a revision of the repository has the fix, move `KARMA_DECOMP_GIT_TAG` to it. The configure then
warns "already in ...; skipped" for that patch (its reverse applies); delete its line from `series` and its file. A
patch that neither applies nor reverses stops the configure: the file changed in another way, and the patch has to be
made again against the new revision (or dropped, if the generator's fix differs).
