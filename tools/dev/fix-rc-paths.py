#!/usr/bin/env python3
"""Makes the file names in resource scripts portable: `..\\\\res\\\\Unreal.ico` becomes `../Res/Unreal.ico`, with the
spelling of the file on disk (windres runs on a case-sensitive file system and does not take backslashes).
usage: fix-rc-paths.py [--check] <file.rc>..."""
import os
import re
import sys

STMT = re.compile(r'^(\s*\S+\s+(?:ICON|BITMAP|CURSOR|RT_MANIFEST|24)\s+(?:DISCARDABLE\s+|MOVEABLE\s+|PURE\s+)*)"([^"]+)"', re.I)
INCL = re.compile(r'^(\s*#\s*include\s*)"([^"]+)"')


def real_case(base, rel):
    cur = base
    out = []
    for part in rel.split('/'):
        if part in ('.', '..'):
            cur = os.path.normpath(os.path.join(cur, part))
            out.append(part)
            continue
        try:
            names = os.listdir(cur)
        except OSError:
            return None
        hit = [n for n in names if n.lower() == part.lower()]
        if not hit:
            return None
        name = part if part in names else hit[0]
        out.append(name)
        cur = os.path.join(cur, name)
    return '/'.join(out)


def main(argv):
    check = '--check' in argv
    for path in [a for a in argv[1:] if a != '--check']:
        base = os.path.dirname(os.path.abspath(path))
        with open(path, encoding='latin-1', newline='') as f:
            lines = f.read().split('\n')
        changed = 0
        missing = []
        for i, line in enumerate(lines):
            for rx in (STMT, INCL):
                m = rx.match(line)
                if not m:
                    continue
                rel = m.group(2).replace('\\\\', '/').replace('\\', '/')
                fixed = real_case(base, rel)
                if fixed is None:
                    if rx is STMT:
                        missing.append(rel)
                    fixed = rel
                if fixed != m.group(2):
                    lines[i] = line[:m.start(2)] + fixed + line[m.end(2):]
                    changed += 1
        if changed and not check:
            with open(path, 'w', encoding='latin-1', newline='') as f:
                f.write('\n'.join(lines))
        print(f'{path}: {changed} paths fixed' + (f'; missing: {", ".join(missing)}' if missing else ''))


if __name__ == '__main__':
    main(sys.argv)
