#!/usr/bin/env python3
"""Names the functions of a static library inside a DLL that was linked with it.

  libnames.py <stock.dll> <library.lib>... [--out FILE] [--min BYTES]

MathEngine's Karma is linked into the retail Engine.dll and GlmLib.dll, where its functions have no names. They
are not to be read from the DLLs and written again: Karma exists as the SDK's libraries (Windows) and as
portable source (10-p/metoolkit-karma-decomp, for the web). What the rewrites of the DLLs need is to know which
stock addresses are which Karma functions, so that a call to "FUN_103a1b20" can be written as a call to
MdtWorldStep. This finds them: every function of every object in the libraries (COFF symbols of code sections)
is searched in the DLL's code byte for byte, with the relocated places left out of the comparison.

Output, one line per function found: <address> <size> <name> <library>/<object>   (to --out or standard output),
then a summary per library on standard error. A function found at several addresses, or several functions with
the same bytes at one address (folded by the linker), are both listed. Functions shorter than --min bytes
(default 12) are skipped: too short to tell apart.
"""
import os, re, struct, subprocess, sys, tempfile, shutil


def objects(lib):
    tmp = tempfile.mkdtemp(prefix='libnames-')
    subprocess.run(['llvm-ar', 'x', os.path.abspath(lib)], cwd=tmp, capture_output=True)
    for r, _, fs in os.walk(tmp):
        for f in sorted(fs):
            yield f, open(os.path.join(r, f), 'rb').read()
    shutil.rmtree(tmp, ignore_errors=True)


def functions(d):
    """(name, code bytes, sorted relocation offsets within the function) for every function symbol of an object."""
    if len(d) < 20:
        return
    mach, nsec, _, symptr, nsym, optsz, flags = struct.unpack_from('<HHIIIHH', d, 0)
    if mach != 0x14c or symptr == 0:
        return
    strtab = symptr + 18 * nsym
    secs = []
    for i in range(nsec):
        o = 20 + optsz + 40 * i
        vs, va, size, raw, relptr, _, nrel, _, ch = struct.unpack_from('<IIIIIIHHI', d, o + 8)
        rel = sorted(struct.unpack_from('<I', d, relptr + 10 * k)[0] for k in range(nrel)) if ch & 0x20 else []
        secs.append((size, raw, rel, ch))
    syms, i = {}, 0
    while i < nsym:
        o = symptr + 18 * i
        raw, value, sec, typ, cls, naux = struct.unpack_from('<8sIhHBB', d, o)
        if raw[:4] == b'\0\0\0\0':
            p = strtab + struct.unpack_from('<I', raw, 4)[0]
            name = d[p:d.index(b'\0', p)].decode('latin-1')
        else:
            name = raw.rstrip(b'\0').decode('latin-1')
        if sec > 0 and cls in (2, 3) and secs[sec - 1][3] & 0x20 and not name.startswith('.') and not name.startswith('$'):
            syms.setdefault(sec - 1, []).append((value, name))
        i += 1 + naux
    for s, lst in syms.items():
        size, raw, rel, ch = secs[s]
        if raw == 0:
            continue
        lst = sorted(set(lst))
        for k, (value, name) in enumerate(lst):
            end = next((v for v, _ in lst[k + 1:] if v > value), size)
            code = d[raw + value:raw + end]
            # (Padding between functions is not part of one.)
            code = code.rstrip(b'\xcc').rstrip(b'\x90') if len(code) > 16 else code
            yield name, code, [r - value for r in rel if value <= r < value + len(code)]


def find(text, code, rel):
    """Offsets in text where code is, the four bytes at each relocation not compared."""
    fixed, pos = [], 0
    for r in rel:
        if r > pos:
            fixed.append((pos, code[pos:r]))
        pos = r + 4
    if pos < len(code):
        fixed.append((pos, code[pos:]))
    if not fixed:
        return []
    off, anchor = max(fixed, key=lambda f: len(f[1]))
    if len(anchor) < 6:
        return []
    out, at = [], text.find(anchor)
    while at >= 0:
        start = at - off
        if start >= 0 and all(text[start + o:start + o + len(b)] == b for o, b in fixed):
            out.append(start)
            if len(out) > 8:
                break
        at = text.find(anchor, at + 1)
    return out


def main():
    a = sys.argv[1:]
    out, least = sys.stdout, 12
    if '--out' in a:
        i = a.index('--out'); out = open(a[i + 1], 'w'); del a[i:i + 2]
    if '--min' in a:
        i = a.index('--min'); least = int(a[i + 1]); del a[i:i + 2]
    if len(a) < 2:
        sys.exit(__doc__)
    dll = open(a[0], 'rb').read()
    pe = struct.unpack_from('<I', dll, 0x3c)[0]
    base = struct.unpack_from('<I', dll, pe + 24 + 28)[0]
    o = pe + 24 + struct.unpack_from('<H', dll, pe + 20)[0]
    vs, va, rs, raw = struct.unpack_from('<IIII', dll, o + 8)     # the first section: the code
    text = dll[raw:raw + rs]
    rows = []
    for lib in a[1:]:
        tried = found = fbytes = 0
        for oname, d in objects(lib):
            for name, code, rel in functions(d):
                if len(code) < least:
                    continue
                tried += 1
                hits = find(text, code, rel)
                if hits:
                    found += 1; fbytes += len(code)
                for h in hits:
                    rows.append((base + va + h, len(code), name, os.path.basename(lib) + '/' + os.path.basename(oname.replace('\\', '/'))))
        sys.stderr.write(f'{os.path.basename(lib)}: {found} of {tried} functions found, {fbytes} bytes\n')
    for addr, size, name, where in sorted(set(rows)):
        out.write(f'{addr:#010x} {size:6} {name} {where}\n')
    addrs = {r[0] for r in rows}
    sys.stderr.write(f'{len(addrs)} addresses named, {sum(s for a_, s in {(r[0], r[1]) for r in rows})} bytes of the DLL\'s code\n')


if __name__ == '__main__':
    main()
