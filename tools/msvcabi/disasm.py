#!/usr/bin/env python3
"""Disassembly of a range of a stock binary with its calls named: calls through the import table get the
imported name (demangled), and pushed addresses inside the image that hold text get the text.

  disasm.py <pe file> <start address> [length, default 0x200]

Addresses are virtual addresses as the disassembler prints them (image base included).
"""
import os, re, struct, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from exports import PE


def iat(pe, base):
    """Virtual address of every import table slot -> 'dll!name'."""
    pehdr = struct.unpack_from('<I', pe.d, 0x3c)[0]
    imp_rva = struct.unpack_from('<I', pe.d, pehdr + 24 + 96 + 8)[0]
    out = {}
    o = pe.off(imp_rva)
    while True:
        ilt, _, _, name, first = struct.unpack_from('<5I', pe.d, o)
        if not name:
            break
        dll = pe.cstr(name)
        t = pe.off(ilt or first)
        i = 0
        while True:
            v = struct.unpack_from('<I', pe.d, t + 4 * i)[0]
            if not v:
                break
            out[base + first + 4 * i] = dll + '!' + ('#%d' % (v & 0xffff) if v & 0x80000000 else pe.cstr(v + 2))
            i += 1
        o += 20
    return out


def demangle(names):
    names = sorted(set(names))
    r = subprocess.run(['llvm-undname', '--no-calling-convention', '--no-access-specifier'] + names, capture_output=True, text=True).stdout
    out, cur = {}, None
    for line in r.split('\n'):
        if line in names:
            cur = line
        elif cur and line.strip():
            out[cur] = line.strip(); cur = None
    return out


def text_at(pe, base, va):
    try:
        o = pe.off(va - base)
    except Exception:
        return None
    w = pe.d[o:o + 160]
    s = ''
    for i in range(0, len(w) - 1, 2):
        c = w[i] | w[i + 1] << 8
        if c == 0:
            break
        if c < 32 or c > 126:
            s = ''; break
        s += chr(c)
    if len(s) >= 2:
        return 'L"' + s + '"'
    s = ''
    for c in w:
        if c == 0:
            break
        if c < 32 or c > 126:
            return None
        s += chr(c)
    return '"' + s + '"' if len(s) >= 3 else None


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    path, start = sys.argv[1], int(sys.argv[2], 16)
    length = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x200
    pe = PE(path)
    pehdr = struct.unpack_from('<I', pe.d, 0x3c)[0]
    base = struct.unpack_from('<I', pe.d, pehdr + 24 + 28)[0]
    slots = iat(pe, base)
    nice = demangle([n.split('!', 1)[1] for n in slots.values() if '!?' in n])
    d = subprocess.run(['llvm-objdump', '-d', '--no-show-raw-insn', f'--start-address={start}', f'--stop-address={start + length}', path],
                       capture_output=True, text=True).stdout
    for line in d.split('\n'):
        if '\t' not in line:
            continue
        note = ''
        for m in re.finditer(r'0x([0-9a-f]{5,8})', line):
            va = int(m.group(1), 16)
            if va in slots:
                dll, name = slots[va].split('!', 1)
                note = '   ; ' + dll + '!' + nice.get(name, name)
            elif not note and ('push' in line or 'mov' in line or 'lea' in line):
                t = text_at(pe, base, va)
                if t:
                    note = '   ; ' + t
        print(line.split('#')[0].rstrip() + note)


if __name__ == '__main__':
    main()
