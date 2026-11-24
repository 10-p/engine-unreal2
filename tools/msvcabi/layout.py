#!/usr/bin/env python3
"""Works on layout dumps: where the running DLLs keep the data of every class and struct, written by
"ucc layoutdump <out file> <package>..." (Source/UCC/Src/UCC.cpp).

  layout.py --compare <a.txt> <b.txt> [--package Engine] [--all]
        the classes and structs both dumps have whose size or variables differ: variables only one side has,
        and variables at another offset. With the XMP game's dump as <a> (the layout our source builds) and the
        retail game's as <b>, this is the list of what the retail layout changes. Only native ones are listed
        (their layout is compiled into the DLLs); --all lists the script-only ones too.
  layout.py --summary <a.txt> <b.txt>
        counts per package: same, different, only in one

Exit 1 from --compare when anything differs.
"""
import sys


def load(path):
    out, cur = {}, None
    for line in open(path, errors='replace'):
        f = line.split()
        if not f:
            continue
        if f[0] in 'CS' and len(f) >= 5:
            cur = {'kind': f[0], 'super': f[2], 'size': int(f[3]), 'native': f[4] == 'native', 'props': []}
            out[f[1]] = cur
        elif f[0] == 'P' and cur is not None and len(f) >= 8:
            cur['props'].append({'name': f[1], 'type': f[2], 'off': int(f[3]), 'size': int(f[4]), 'dim': int(f[5]),
                                 'bit': int(f[6], 16), 'ref': f[7]})
    return out


def differs(x, y):
    if x['size'] != y['size'] or x['super'] != y['super']:
        return True
    px = [(p['name'], p['type'], p['off'], p['size'], p['dim'], p['bit']) for p in x['props']]
    py = [(p['name'], p['type'], p['off'], p['size'], p['dim'], p['bit']) for p in y['props']]
    return px != py


def describe(p):
    t = p['type'].replace('Property', '')
    s = f"{t}"
    if p['ref'] != '-':
        s += f"<{p['ref'].split('.')[-1]}>"
    if p['dim'] != 1:
        s += f"[{p['dim']}]"
    if p['bit']:
        s += f" bit {p['bit']:#x}"
    return s


def compare(a, b, package, everything):
    n = 0
    for name in sorted(set(a) & set(b)):
        x, y = a[name], b[name]
        if package and name.split('.')[0].lower() != package.lower():
            continue
        if not everything and not (x['native'] or y['native']):
            continue
        if not differs(x, y):
            continue
        n += 1
        print(f"{name}: size {x['size']} -> {y['size']}" + ('' if x['super'] == y['super'] else f"   parent {x['super']} -> {y['super']}"))
        ax = {p['name']: p for p in x['props']}
        by = {p['name']: p for p in y['props']}
        rows = []
        for p in x['props']:
            q = by.get(p['name'])
            if q is None:
                rows.append((p['off'], 0, f"  - {p['name']:32} {p['off']:5}            {describe(p)}   (only in the first)"))
            elif (p['off'], p['bit'], p['size'], p['dim'], p['type']) != (q['off'], q['bit'], q['size'], q['dim'], q['type']):
                what = describe(p) if describe(p) == describe(q) else describe(p) + ' -> ' + describe(q)
                rows.append((p['off'], 1, f"    {p['name']:32} {p['off']:5} -> {q['off']:5}   {what}   ({q['off'] - p['off']:+d})"))
        for q in y['props']:
            if q['name'] not in ax:
                rows.append((q['off'], 2, f"  + {q['name']:32}       -> {q['off']:5}   {describe(q)}   (only in the second)"))
        last = None
        for off, kind, text in sorted(rows):
            # Runs of variables shifted by the same amount: the first one tells it, the rest are noise.
            shift = text.rsplit('(', 1)[-1] if kind == 1 else None
            if kind == 1 and shift == last and '->' not in text.split('   ')[-2]:
                continue
            last = shift
            print(text)
    print(f'{n} classes and structs differ')
    return n


def summary(a, b):
    packs = {}
    for name in set(a) | set(b):
        pk = packs.setdefault(name.split('.')[0], [0, 0, 0, 0])
        if name in a and name in b:
            pk[1 if differs(a[name], b[name]) else 0] += 1
        elif name in a:
            pk[2] += 1
        else:
            pk[3] += 1
    print(f"{'package':20} {'same':>6} {'differ':>6} {'only 1st':>8} {'only 2nd':>8}")
    for k in sorted(packs):
        print(f'{k:20} {packs[k][0]:6} {packs[k][1]:6} {packs[k][2]:8} {packs[k][3]:8}')


def main():
    a = sys.argv[1:]
    package, everything = None, False
    if '--package' in a:
        i = a.index('--package'); package = a[i + 1]; del a[i:i + 2]
    if '--all' in a:
        a.remove('--all'); everything = True
    if len(a) == 3 and a[0] == '--compare':
        sys.exit(1 if compare(load(a[1]), load(a[2]), package, everything) else 0)
    if len(a) == 3 and a[0] == '--summary':
        summary(load(a[1]), load(a[2])); return
    sys.exit(__doc__)


if __name__ == '__main__':
    main()
