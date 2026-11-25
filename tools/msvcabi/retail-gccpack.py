#!/usr/bin/env python3
"""Post-pass of the generated class headers (retail-dump.sh "headers", after retail-structs.py): tags the first data
member of a derived class GCC_PACK(4) when its type is narrower than 4 bytes in alignment (BYTE, BITFIELD, _WORD,
SWORD, ANSICHAR, FColor, or an array of them).

The Itanium C++ ABI (GCC, clang off Windows) places such a member in the unused tail bytes of the base class
(offset < sizeof(base)); Visual C++ and the script linker start it at sizeof(base). The stock exporter tags only
members that follow a bool or a byte, so the first member of a class is never tagged. GCC_PACK is empty under
Visual C++, so the stock-ABI build compiles the same.

    retail-gccpack.py <header>...            rewrites the headers in place; prints each member tagged
    retail-gccpack.py --check <header>...    exit 1 when a header still needs it
"""
import re
import sys

NARROW = re.compile(r'^(\s+)(BYTE|BITFIELD|_WORD|SWORD|ANSICHAR|FColor)\s+(\w+)(\s*:\s*1|\s*\[[^\]]*\])?(\s*);')
CLASS = re.compile(r'^class\s+\w+_API\s+(\w+)\s*:\s*public\s+\w+')


def process(path, check):
    lines = open(path, newline='').read().split('\n')
    changed = []
    i = 0
    while i < len(lines):
        m = CLASS.match(lines[i])
        if m:
            # The first member: the first line after "{" / "public:" that declares data.
            j = i + 1
            while j < len(lines) and lines[j].strip().rstrip('\r') in ('{', 'public:', ''):
                j += 1
            if j < len(lines):
                line = lines[j]
                cr = '\r' if line.endswith('\r') else ''
                body = line[:-1] if cr else line
                n = NARROW.match(body)
                if n and 'GCC_PACK' not in body:
                    lines[j] = body[:n.end(4) if n.group(4) else n.end(3)] + ' GCC_PACK(4)' + body[n.end(4) if n.group(4) else n.end(3):] + cr
                    changed.append(f'{path}: {m.group(1)}.{n.group(3)}')
            i = j
        i += 1
    if changed and not check:
        open(path, 'w', newline='').write('\n'.join(lines))
    return changed


def main():
    args = sys.argv[1:]
    check = '--check' in args
    args = [a for a in args if a != '--check']
    if not args:
        sys.exit(__doc__)
    found = []
    for path in args:
        found += process(path, check)
    for f in found:
        print(('needs GCC_PACK(4): ' if check else 'tagged: ') + f)
    sys.exit(1 if check and found else 0)


if __name__ == '__main__':
    main()
