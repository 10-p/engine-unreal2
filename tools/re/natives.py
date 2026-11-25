#!/usr/bin/env python3
"""Names the functions of a "ucc nativedump" (number, dll, offset in the dll) from the DLLs' export tables, and
compares two dumps.

  natives.py <dump> <System dir of its DLLs>                      number -> function, one per line
  natives.py --compare <dump a> <System a> <dump b> <System b> [--dll Core.dll]
        numbers behind which the two games have different functions (by exported name), and numbers only one has.
        With --dll, only the numbers that dump a has in that DLL (to check one DLL of b against a).
A native ucc-bin's dump already names its functions: give any System dir (or -) for it.
"""
import os, re, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'msvcabi'))
from exports import PE
from vtables import export_rvas


def load(dump, system):
    by = {}
    out = {}
    for line in open(dump, errors='replace'):
        f = line.split()
        if len(f) != 3:
            continue
        try:
            n, dll, off = int(f[0]), f[1], int(f[2], 16)
        except ValueError:
            # A native ucc-bin's dump names the function itself ("12 ucc-bin UObject::execLet").
            out[int(f[0])] = (f[1], [f[2]])
            continue
        if dll not in by:
            path = next((os.path.join(system, e) for e in os.listdir(system) if e.lower() == dll.lower()), None)
            by[dll] = {}
            if path:
                for name, rva in export_rvas(PE(path)).items():
                    by[dll].setdefault(rva, []).append(name)
        names = sorted(n2 for n2 in by[dll].get(off, []) if '@@QAEXAAUFFrame@@' in n2) or sorted(by[dll].get(off, []))
        short = [re.sub(r'^\?(\w+)@(\w+)@@.*', r'\2::\1', x) for x in names]
        out[n] = (dll, short or ['%s+%x' % (dll, off)])
    return out


def main():
    a = sys.argv[1:]
    only = None
    if '--dll' in a:
        i = a.index('--dll'); only = a[i + 1].lower(); del a[i:i + 2]
    if len(a) == 2:
        for n, (dll, names) in sorted(load(a[0], a[1]).items()):
            if names != ['UObject::execUndefined']:
                print(n, dll, ' '.join(names))
        return
    if len(a) == 5 and a[0] == '--compare':
        x, y = load(a[1], a[2]), load(a[3], a[4])
        bad = 0
        for n in sorted(set(x) | set(y)):
            dx, nx = x.get(n, ('', ['-']))
            dy, ny = y.get(n, ('', ['-']))
            if only and dx.lower() != only:
                continue
            if not set(nx) & set(ny):
                bad += 1
                print(f'{n:5}  {" ".join(nx):50}  |  {" ".join(ny)}')
        print(f'{bad} numbers differ')
        sys.exit(1 if bad else 0)
    sys.exit(__doc__)


if __name__ == '__main__':
    main()
