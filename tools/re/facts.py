#!/usr/bin/env python3
"""Compares what two builds of a DLL say about each exported function (tools/re/scripts/FuncFacts.java: size,
texts referred to, named functions called): the stock DLL against ours, built from source by another compiler.
Functions whose texts differ were changed in the source between the two versions (an assertion, a log message,
a guard name is there on one side only); the rest is ranked by how much the size differs.

  facts.py <stock facts> <our facts> [--class Name] [--min-ratio 1.8]
  ghidra.sh run <dll> FuncFacts.java <out file>        writes a facts file (import the DLL first)

Output: per function, "T" lines for texts only one side has, then "S" for size ratios beyond --min-ratio.
"""
import re, sys


def load(path):
    out = {}
    for line in open(path, errors='replace'):
        f = line.rstrip('\n').split('\t')
        if len(f) >= 4:
            out[f[0]] = (int(f[1]), set(x for x in f[2].split('|') if x), set(x for x in f[3].split('|') if x))
    return out


def short(n):
    m = re.match(r'\?(\w+)@(\w+)@@', n)
    return f'{m.group(2)}::{m.group(1)}' if m else n[:60]


def main():
    a = sys.argv[1:]
    cls, ratio = None, 1.8
    if '--class' in a:
        i = a.index('--class'); cls = a[i + 1]; del a[i:i + 2]
    if '--min-ratio' in a:
        i = a.index('--min-ratio'); ratio = float(a[i + 1]); del a[i:i + 2]
    if len(a) != 2:
        sys.exit(__doc__)
    x, y = load(a[0]), load(a[1])
    both = sorted(set(x) & set(y))
    if cls:
        both = [n for n in both if f'@{cls}@@' in n]
    # Texts that hold a source line number or a path are compiler and tree noise.
    noise = lambda t: bool(re.search(r'\.(cpp|h)$|^[A-Za-z]:\\|^\.\.|/', t)) or len(t) < 3
    nt = ns = 0
    for n in both:
        tx = {t for t in x[n][1] if not noise(t)}
        ty = {t for t in y[n][1] if not noise(t)}
        if tx != ty:
            nt += 1
            print(f'T {short(n)}  ({n[:70]})')
            for t in sorted(tx - ty):
                print(f'    only stock: {t[:110]}')
            for t in sorted(ty - tx):
                print(f'    only ours:  {t[:110]}')
    sized = []
    for n in both:
        sx, sy = x[n][0], y[n][0]
        if min(sx, sy) >= 24:
            r = max(sx, sy) / min(sx, sy)
            if r >= ratio:
                sized.append((r, n, sx, sy))
    for r, n, sx, sy in sorted(sized, reverse=True):
        ns += 1
        print(f'S {r:5.1f}x  stock {sx:6}  ours {sy:6}  {short(n)}')
    print(f'{len(both)} functions in both; {nt} with other texts, {ns} with sizes apart by {ratio}x or more; '
          f'only stock {len(set(x) - set(y))}, only ours {len(set(y) - set(x))}')


if __name__ == '__main__':
    main()
