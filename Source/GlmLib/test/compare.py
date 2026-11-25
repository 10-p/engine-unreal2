#!/usr/bin/env python3
"""Compares two outputs of glmdump (glmdump.cpp): line by line, the words equal and each number equal or one unit of
its last place off (a digest is a rounded sum: one close to a rounding boundary may fall either side of it).
Prints the lines that differ more, the counts, and the "Unable to locate" lines of either. Exit status 0 when nothing
differs more and neither has such a line.

    compare.py <a.txt> <b.txt> [--raw]

--raw: both are verbose outputs (glmdump -v): per evaluation, the largest difference of a point (or normal), and the
points that moved more than 0.01 (the digests are not compared then)."""
import re, sys

NUM = re.compile(r'-?\d+')


def lines(path):
    return open(path, encoding='latin-1').read().replace('\r', '').split('\n')


def main():
    a, b = lines(sys.argv[1]), lines(sys.argv[2])
    raw = '--raw' in sys.argv
    bad = exact = near = 0
    for path, text in ((sys.argv[1], a), (sys.argv[2], b)):
        for l in text:
            if 'unable to locate' in l.lower():
                print(f'{path}: {l}')
                bad += 1
    if len(a) != len(b):
        print(f'line counts differ: {len(a)} {len(b)}')
        bad += 1
    section = ''
    worst = {}
    for x, y in zip(a, b):
        if x.startswith('BLUEPRINT') or x.startswith('  rest') or x.startswith('  script'):
            section = x.split(': points')[0] if not x.startswith('BLUEPRINT') else x
        if raw:
            px, py = x.split(), y.split()
            if len(px) == 5 and px[0] in ('points', 'normals') and len(py) == 5:
                d = max(abs(float(px[i]) - float(py[i])) for i in (2, 3, 4)) if 'nan' not in x + y else 0.0
                w = worst.setdefault((section, px[0]), [0.0, []])
                w[0] = max(w[0], d)
                if d > 0.01:
                    w[1].append(px[1])
                continue
        if x == y:
            exact += 1
            continue
        if NUM.sub('#', x) == NUM.sub('#', y) and all(abs(int(m) - int(n)) <= 1 for m, n in zip(NUM.findall(x), NUM.findall(y))):
            near += 1
            continue
        print(f'< {x}\n> {y}')
        bad += 1
    if raw:
        for (s, what), (d, moved) in worst.items():
            if d > 0.01:
                print(f'{s} {what}: largest difference {d:.4g}, {len(moved)} beyond 0.01: {" ".join(moved[:20])}')
        print('largest difference overall: %.4g' % max([w[0] for w in worst.values()] or [0.0]))
    print(f'{exact} lines equal, {near} equal within one unit of the last place, {bad} differ')
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
