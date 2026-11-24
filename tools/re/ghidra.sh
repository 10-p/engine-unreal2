#!/bin/sh
# Ghidra's headless analyzer on the retail game's binaries: one project per binary in <work>/analysis/ghidra
# (named after the file, so one binary can be analysed while another is read). Everything Ghidra writes
# (settings, caches, temporary files) is kept under <work>/.cache/ghidra: nothing lands outside the work folder.
#   ghidra.sh import <file> [<file>...]          import and analyse binaries (once each; takes minutes for Engine.dll)
#   ghidra.sh run <program> <script> [args...]   run a script of tools/re/scripts on an analysed program
#                                                (e.g. run Core.dll Decompile.java "?Find@FConfigCacheIni...")
# Ghidra is found in $GHIDRA_HOME, or in the flatpak org.ghidra_sre.Ghidra; Java in $JAVA_HOME or on PATH.
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
g=${GHIDRA_HOME:-}
if [ -z "$g" ]; then
  loc=$(flatpak info --show-location org.ghidra_sre.Ghidra 2>/dev/null) && g=$loc/files/lib/ghidra
fi
[ -x "$g/support/analyzeHeadless" ] || { echo "Ghidra not found (set GHIDRA_HOME)"; exit 2; }
c=$work/.cache/ghidra
mkdir -p "$c/home" "$c/tmp" "$c/config" "$c/cache" "$work/analysis/ghidra"
if [ ! -f "$g/support/launch.properties" ]; then
  # The flatpak's launch.properties points into its sandbox. A view of the installation with a real one: links to
  # everything, and a support folder of links plus the file.
  v=$c/install
  if [ ! -f "$v/support/launch.properties" ]; then
    rm -rf "$v"; mkdir -p "$v/support"
    for e in "$g"/*; do [ "$(basename "$e")" = support ] || ln -s "$e" "$v/$(basename "$e")"; done
    for e in "$g"/support/*; do
      case $(basename "$e") in launch.properties*) ;; *.sh|analyzeHeadless) cp "$e" "$v/support/" ;; *) ln -s "$e" "$v/support/$(basename "$e")" ;; esac
    done
    # (The flatpak brings its own JDK, next to the installation.)
    jdk=${JAVA_HOME:-$(cd "$g/../.." && pwd)/jdk}
    sed "s|^JAVA_HOME_OVERRIDE=.*|JAVA_HOME_OVERRIDE=$jdk|" "$g/support/launch.properties.orig" > "$v/support/launch.properties"
  fi
  g=$v
fi
export XDG_CONFIG_HOME=$c/config XDG_CACHE_HOME=$c/cache
export _JAVA_OPTIONS="-Duser.home=$c/home -Djava.io.tmpdir=$c/tmp"
cmd=$1; shift
case $cmd in
  import) for f in "$@"; do
            "$g/support/analyzeHeadless" "$work/analysis/ghidra" "$(basename "$f")" -import "$f" -overwrite || exit 1
          done ;;
  run)    prog=$1; script=$2; shift 2
          # (The first DLLs were imported into one shared project, "retail".)
          proj=$prog; [ -e "$work/analysis/ghidra/$prog.gpr" ] || proj=retail
          # (While "retail" is locked by an import, its snapshot "snap" serves, if there is one.)
          [ "$proj" = retail ] && [ -e "$work/analysis/ghidra/retail.lock" ] && [ -e "$work/analysis/ghidra/snap.gpr" ] && proj=snap
          exec "$g/support/analyzeHeadless" "$work/analysis/ghidra" "$proj" -process "$prog" -noanalysis -readOnly \
               -scriptPath "$repo/tools/re/scripts" -postScript "$script" "$@" ;;
  *) sed -n 2,8p "$0"; exit 2 ;;
esac
