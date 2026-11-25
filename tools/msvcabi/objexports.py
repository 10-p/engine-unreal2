#!/usr/bin/env python3
"""Compares what object files define with what a stock DLL exports, before the DLL can be linked.

  objexports.py <obj dir> <stock.dll> [--match REGEX] [--list]

For a package too large to link yet (Engine): which names the stock DLL exports that none of the object files in
<obj dir> defines (functions and data still to be written, or written with other parameters), and which
exportable names the objects define that the stock DLL does not export (XMP's functions the retail game has not,
or wrong parameters). --match keeps the names matching a regular expression (of the mangled name, e.g.
"@ATerrainInfo@@|@UTerrainSector@@" for two classes). --list prints every name, not the first 60 of each kind.

Names the compilers make up differently are left out: Visual C++'s numbered guard variables (?$S1@...), the
vector deleting destructors, and the scope numbers of static locals are compared without their number.
Exit 1 when a stock name is missing.
"""
import glob, os, re, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import exports


def norm(n):
    # ?__FUNC_NAME__@?4??Tick@... : the scope number differs between the compilers.
    return re.sub(r'^(\?\w+@\?)[0-9A-P]+(\?\?)', r'\1#\2', n)


def skip(n):
    return n.startswith('?$S') or n.startswith('??_E') or n.startswith('??_G') or n.startswith('??_C') or '@?$' in n and n.startswith('??_7') is False and False


def defined(objdir):
    out = set()
    objs = sorted(glob.glob(os.path.join(objdir, '*.obj')))
    for i in range(0, len(objs), 40):
        r = subprocess.run(['llvm-nm', '--defined-only', '--no-sort'] + objs[i:i + 40], capture_output=True, text=True, errors='replace')
        for line in r.stdout.split('\n'):
            f = line.split()
            if len(f) >= 3 and f[1] in 'TtDdBbRrWwVv' or len(f) >= 3 and f[1] == 'C':
                out.add(f[2])
            elif len(f) == 2 and f[0] in 'TtDdBbRrWwVvC':
                out.add(f[1])
    # (C names have the 32-bit underscore in the object files, not in a DLL's export table.)
    return out | {n[1:] for n in out if n.startswith('_') and not n.startswith('__')}


def undname(names):
    if not names:
        return {}
    r = subprocess.run(['llvm-undname'] + names, capture_output=True, text=True, errors='replace')
    res, cur = {}, None
    for line in r.stdout.split('\n'):
        if line in names:
            cur = line
        elif cur and line.strip():
            res[cur] = line.strip(); cur = None
    return res


def main():
    a = sys.argv[1:]
    match, everything = None, False
    if '--match' in a:
        i = a.index('--match'); match = re.compile(a[i + 1]); del a[i:i + 2]
    if '--list' in a:
        a.remove('--list'); everything = True
    if len(a) != 2:
        sys.exit(__doc__)
    ours = defined(a[0])
    stock = set(exports.PE(a[1]).exports())
    keep = lambda n: not skip(n) and (match is None or match.search(n))
    ours_n = {norm(n) for n in ours}
    stock_n = {norm(n) for n in stock}
    missing = sorted(n for n in stock if keep(n) and norm(n) not in ours_n)
    # Of ours, only what a DLL would export: members of classes (the API macro exports whole classes) - names with
    # a class scope - that the stock DLL's classes also have something of.
    classes = {m.group(1) for n in stock for m in [re.search(r'@(\w+)@@', n)] if m}
    extra = sorted(n for n in ours if keep(n) and norm(n) not in stock_n
                   for m in [re.match(r'\?[^@]+@(\w+)@@[QUSIAEMYF]', n)] if m and m.group(1) in classes)
    for title, names in (('stock exports no object defines', missing), ('defined here, not exported by stock', extra)):
        print(f'{title}: {len(names)}')
        shown = names if everything else names[:60]
        u = undname(shown)
        for n in shown:
            print('   ' + u.get(n, n)[:200])
        if len(names) > len(shown):
            print(f'   ... and {len(names) - len(shown)} more (--list)')
    sys.exit(1 if missing else 0)


if __name__ == '__main__':
    main()
