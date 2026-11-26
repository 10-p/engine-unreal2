#!/bin/sh
# A Karma A/B: one scenario (run.sh) on the stock DLLs and on native arms, then each native trace compared with the
# stock one call by call (compare.py), the pictures (tools/test/ab.py's measure) and the end-to-end numbers.
#   ab.sh <scenario> <out dir> [<arm>...]      (arms: default native-sse native64 native-x87)
# KAB_SKIP_RUN=1 compares what <out dir> already holds. WINEPREFIX: a prefix of your own (the stock arm).
set -u
[ $# -ge 2 ] || { sed -n 2,6p "$0"; exit 2; }
scen=$1; out=$2; shift 2
arms=${*:-native-sse native64 native-x87}
here=$(cd "$(dirname "$0")" && pwd)
export KAB_TEST_DIR=$(cd "$here/.." && pwd)
mkdir -p "$out"; out=$(cd "$out" && pwd)
if [ "${KAB_SKIP_RUN:-0}" != 1 ]; then
  for arm in stock $arms; do
    "$here/run.sh" "$scen" "$arm" "$out/$arm"
  done
fi
sum=$out/summary.txt
: >"$sum"
for arm in stock $arms; do
  log=$out/$arm/game.log
  r=$(sed -n 's/.*TestRun: tick [0-9]* exit rand\[\([0-9-]*\)\].*/\1/p' "$log" 2>/dev/null | tail -1)
  loc=$(grep -a 'Location:' "$log" 2>/dev/null | tail -1 | sed 's/^[A-Za-z]*: //')
  echo "$arm: exit rand ${r:-?}; last Where: ${loc:--}" >>"$sum"
done
for arm in $arms; do
  python3 "$here/compare.py" "$out/stock/trace.kt" "$out/$arm/trace.kt" --report "$out/compare-$arm.txt" >/dev/null 2>&1
  echo "== stock vs $arm: $(grep -m1 '^VERDICT' "$out/compare-$arm.txt")" >>"$sum"
  python3 - "$out/stock" "$out/$arm" >>"$sum" <<'EOF'
import glob, importlib.util, os, sys
a, b = sys.argv[1], sys.argv[2]
spec = importlib.util.spec_from_file_location('abpy', os.environ['KAB_TEST_DIR'] + '/ab.py')
ab = importlib.util.module_from_spec(spec); spec.loader.exec_module(ab)
rows = []
for f in sorted(glob.glob(os.path.join(a, 'shot-*.png')), key=lambda p: int(p.split('-')[-1][:-4])):
    g = os.path.join(b, os.path.basename(f))
    if not os.path.exists(g):
        rows.append(f'{os.path.basename(f)[5:-4]}: missing'); continue
    r = ab.compare(f, g, os.path.join(b, 'diff-' + os.path.basename(f)))
    rows.append(f'{os.path.basename(f)[5:-4]}: {100 * r["diff"]:.2f}%' if 'diff' in r else r['error'])
print('   pictures (mean difference, tick: %): ' + ', '.join(rows))
EOF
done
cat "$sum"
