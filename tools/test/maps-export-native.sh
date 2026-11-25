#!/bin/sh
# The level export check of a native build: `ucc-bin batchexport ..\Maps\<Map>.un2 level t3d` in a native run tree
# (tools/dev/mkrun-u2.sh) against the stock game's export of the same map (<work>/run/stock/export-<Map>, made by
# tools/test/maps-export.sh under wine), compared by tools/test/t3d-compare.py (byte for byte, apart from the C
# runtime's printing of floats).
#   maps-export-native.sh <run tree name> [<Map> ...]      default: every map that has a stock export
# One line per map (SAME / FLOATS / DIFF / FAIL), also appended to <work>/run/<tree>/maps-export.txt.
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(cd "$repo/.." && pwd)
tree=$work/run/$1; shift
[ -x "$tree/System/ucc-bin" ] || { echo "no ucc-bin in $tree/System" >&2; exit 2; }
if [ $# -eq 0 ]; then
  set -- $(ls -d "$work"/run/stock/export-* | sed 's|.*/export-||')
fi
for map in "$@"; do
  out=$tree/maps-export/$map; rm -rf "$out"; mkdir -p "$out"
  ref=$work/run/stock/export-$map/MyLevel.t3d
  ( cd "$tree/System" && timeout 900 ./ucc-bin batchexport "..\\Maps\\$map.un2" level t3d "..\\maps-export\\$map" >"$out/ucc.out" 2>&1 )
  cp "$tree/System/ucc.log" "$out/ucc.log" 2>/dev/null
  ours=$out/MyLevel.t3d
  if [ ! -s "$ours" ] || [ ! -s "$ref" ]; then
    res="FAIL $( [ -s "$ref" ] || echo 'no stock export; ')$( [ -s "$ours" ] || echo 'no export; ')$(grep -a -m1 -E '^Critical|Error:' "$out/ucc.log" 2>/dev/null)"
  elif cmp -s "$ref" "$ours"; then
    res="SAME $(wc -c <"$ours") bytes"
  elif python3 "$repo/tools/test/t3d-compare.py" "$ref" "$ours" >"$out/compare.txt" 2>&1; then
    res="FLOATS $(tail -1 "$out/compare.txt")"
  else
    res="DIFF $(tail -1 "$out/compare.txt")"
  fi
  printf '%-22s %s\n' "$map" "$res" | tee -a "$tree/maps-export.txt"
done
