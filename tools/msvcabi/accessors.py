#!/usr/bin/env python3
"""Where a DLL keeps the data members of its exported classes, read from its exported accessor functions.

Visual C++ exports the inline members of an exported class too, and an accessor compiles to one instruction:
"mov eax,[ecx+24h]; ret" for UObject::GetClass. So the offset of the member behind every such accessor can be
read from the binary, with no source.

  accessors.py <dll> [Class ...]            the accessors found and their offsets
  accessors.py --compare <a.dll> <b.dll>    the accessors both DLLs export whose offsets differ, by class

With the XMP DLLs as <a> (their layout is the one our source builds) and the retail game's as <b>, the output is
the list of classes whose data moved and by how much at each accessor. Exit 1 from --compare when any differ.
"""
import os, re, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from exports import PE
from vtables import export_rvas

# (bytes before the displacement, displacement size, bytes after) -> what the accessor returns
FORMS = [
    (b'\x8b\x41', 1, b'\xc3', 'value'), (b'\x8b\x81', 4, b'\xc3', 'value'), (b'\x8b\x01', 0, b'\xc3', 'value'),
    (b'\x8d\x41', 1, b'\xc3', 'address'), (b'\x8d\x81', 4, b'\xc3', 'address'), (b'\x8b\xc1', 0, b'\xc3', 'address'),
    (b'\x8a\x41', 1, b'\xc3', 'byte'), (b'\x8a\x81', 4, b'\xc3', 'byte'),
    (b'\x0f\xb6\x41', 1, b'\xc3', 'byte'), (b'\x0f\xb7\x41', 1, b'\xc3', 'word'), (b'\x66\x8b\x41', 1, b'\xc3', 'word'),
    (b'\xd9\x41', 1, b'\xc3', 'float'), (b'\xd9\x81', 4, b'\xc3', 'float'),
]


def accessors(path):
    pe = PE(path)
    out = {}
    for name, rva in export_rvas(pe).items():
        m = re.match(r'\?(\w+)@(\w+)@@[QU][AB]E', name)     # a public member function, thiscall
        if not m:
            continue
        try:
            code = pe.d[pe.off(rva):pe.off(rva) + 12]
            if code[0] == 0xe9:     # an incremental-link thunk: jmp to the function
                rva = rva + 5 + int.from_bytes(code[1:5], 'little', signed=True)
                code = pe.d[pe.off(rva):pe.off(rva) + 12]
        except ValueError:
            continue
        for head, size, tail, kind in FORMS:
            if code.startswith(head) and code[len(head) + size:len(head) + size + len(tail)] == tail:
                disp = 0 if size == 0 else int.from_bytes(code[len(head):len(head) + size], 'little', signed=True)
                out[name] = (m.group(2), m.group(1), kind, disp)
                break
    return out


def main():
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    if a[0] == '--compare':
        xa, xb = accessors(a[1]), accessors(a[2])
        by_class = {}
        for name in sorted(set(xa) & set(xb)):
            cls, fn, kind, da = xa[name]
            db = xb[name][3]
            by_class.setdefault(cls, []).append((da, fn, db))
        moved = 0
        for cls in sorted(by_class):
            rows = sorted(by_class[cls])
            if all(da == db for da, fn, db in rows):
                continue
            moved += 1
            print(f'{cls}:')
            for da, fn, db in rows:
                print(f'  {fn:34} {da:5} -> {db:5}' + ('' if da == db else f'   ({db - da:+d})'))
        print(f'{len(by_class)} classes with accessors in both, {moved} with a member at another offset')
        sys.exit(1 if moved else 0)
    x = accessors(a[0])
    want = set(a[1:])
    for name, (cls, fn, kind, disp) in sorted(x.items(), key=lambda kv: (kv[1][0], kv[1][3])):
        if not want or cls in want:
            print(f'{cls}::{fn:34} {kind:8} +{disp}')


if __name__ == '__main__':
    main()
