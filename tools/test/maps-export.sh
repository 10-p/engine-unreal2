#!/bin/sh
# Loading A/B of every retail map: tools/msvcabi/retail-swap-test.sh --map <Map> with all our game parts, one map
# after the other. The untouched game's export of each map is made once (<work>/run/stock/export-<Map>); ours goes
# to <work>/run/maps-export/<Map>/ (the .t3d, UCC.log, and the first differing lines when it differs).
#   maps-export.sh [<Map> ...]         default: every map in <work>/retail/Maps
# Prints one line per map (OK / DIFF / FAIL) and appends it to <work>/run/maps-export/results.txt.
# MAPS_PARTS overrides the parts swapped in (default: all ours).
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
parts=${MAPS_PARTS:-UCC.exe Core Fire Engine Legend U2Dialog ParticleSystems UI U2 U2AI GlmLibSA}
out=$work/run/maps-export
mkdir -p "$out"
if [ $# -eq 0 ]; then
  set -- $(ls "$work/retail/Maps" | sed -n 's/\.un2$//p')
fi
for map in "$@"; do
  d=$out/$map; rm -rf "$d"; mkdir -p "$d"
  start=$(date +%s)
  "$repo/tools/msvcabi/retail-swap-test.sh" --map "$map" $parts >"$d/test.txt" 2>&1; code=$?
  secs=$(( $(date +%s) - start ))
  ref=$work/run/stock/export-$map/MyLevel.t3d
  ours=$work/run/u2-swap/out/MyLevel.t3d
  cp "$work/run/u2-swap/System/UCC.log" "$d/UCC.log" 2>/dev/null
  [ -s "$ours" ] && cp "$ours" "$d/MyLevel.t3d"
  if [ $code -eq 0 ]; then
    res="OK   $(wc -c < "$ours") bytes"
  elif [ -s "$ref" ] && [ -s "$ours" ]; then
    n=$(diff "$ref" "$ours" | grep -c '^[<>]')
    diff "$ref" "$ours" | head -40 >"$d/diff-head.txt"
    # The actor the first difference is in: the last "Begin Actor" line before it.
    line=$(cmp "$ref" "$ours" | sed -n 's/.* line \([0-9]*\).*/\1/p')
    actor=$(head -n "${line:-1}" "$ref" | grep 'Begin Actor' | tail -1 | sed 's/^ *//')
    res="DIFF $n lines differ; first at line $line in: $actor"
  else
    res="FAIL $( [ -s "$ref" ] || echo 'no stock export; ')$( [ -s "$ours" ] || echo 'no export of ours; ')$(grep -a -m1 -E '^Critical|General protection|Error:' "$d/UCC.log" 2>/dev/null)"
  fi
  printf '%-22s %s (%ss)\n' "$map" "$res" "$secs" | tee -a "$out/results.txt"
done
