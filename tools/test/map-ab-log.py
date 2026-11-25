#!/usr/bin/env python3
"""Diffs two game logs of the same scenario (map-ab.sh: the stock DLLs' run and ours).

  map-ab-log.py <stock game.log> <our game.log>

Lines that carry times are made comparable first: decimal numbers become '#', the open/close dates are dropped,
the launcher's "TestRun: tick N rand state" lines are left out (the exit line with the random number is kept), and
known, explained differences are dropped (build date, Karma SSE lines, heap statistics, the GC reference count).
The first output line is a summary ("log: same" or "log: N lines only stock, M only ours"); then the differences,
'-' stock and '+' ours, and the warnings/errors of each run that the other does not have.
"""
import difflib, re, sys

DROP = re.compile(r'^Log: Log file (open|closed)|TestRun: tick \d+ rand state|^Init: (Command line|Base directory|Computer|User|Memory|Working set|CPU)'
                  # Known and explained (analysis/engine-work/maps/STATE.md): the build date, the Karma SDK's SSE
                  # lines, the C++ heap statistics at exit.
                  r'|^Init: Compiled:|\(Karma\): (Autodetecting CPU for SSE|Using SSE Optimizations)'
                  r'|^Uninitialized: (Allocs|Curr Memory|Peak Memory|Log file closed)')
# The garbage collector's reference count is known to differ by a constant (+182, STATE.md "GC refs").
REFS = re.compile(r'refs: \d+')
NUM = re.compile(r'-?\d+\.\d+(e[-+]?\d+)?')


def lines(path):
    out = []
    for l in open(path, errors='replace').read().splitlines():
        if DROP.search(l):
            continue
        out.append(REFS.sub('refs: #', NUM.sub('#', l.rstrip())))
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    a, b = lines(sys.argv[1]), lines(sys.argv[2])
    diff = [l for l in difflib.unified_diff(a, b, 'stock', 'ours', n=0, lineterm='') if not l.startswith(('---', '+++'))]
    minus = sum(1 for l in diff if l.startswith('-'))
    plus = sum(1 for l in diff if l.startswith('+'))
    print('log: same' if not diff else f'log: {minus} lines only stock, {plus} only ours')
    for l in diff[:400]:
        print(l)
    if len(diff) > 400:
        print(f'... {len(diff) - 400} more')


if __name__ == '__main__':
    main()
