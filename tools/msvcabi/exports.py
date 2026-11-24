#!/usr/bin/env python3
"""Compares the exported names of a DLL built here with the original's: a name the original exports and ours does
not is something a shipped binary may import and not find; a name only ours exports is harmless.

  exports.py <our.dll> <original.dll> [--list]      (--list prints every missing name, not the first 40)
  exports.py --imports <user.dll|exe> <provider name> <our.dll>
        the names <user> imports from <provider name> (e.g. Core.dll) that <our.dll> does not export

Exit 1 when names are missing.
"""
import struct, sys


class PE:
    def __init__(self, path):
        self.d = d = open(path, 'rb').read()
        pe = struct.unpack_from('<I', d, 0x3c)[0]
        nsec, optsize = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
        opt = pe + 24
        self.dirs = [struct.unpack_from('<II', d, opt + 96 + 8 * i) for i in range(16)]
        self.secs = [struct.unpack_from('<8sIIII', d, opt + optsize + 40 * i) for i in range(nsec)]

    def off(self, rva):
        for _, vsize, va, rsize, raw in self.secs:
            if va <= rva < va + max(vsize, rsize):
                return rva - va + raw
        raise ValueError(hex(rva))

    def cstr(self, rva):
        o = self.off(rva)
        return self.d[o:self.d.index(b'\0', o)].decode('latin-1')

    def exports(self):
        rva, size = self.dirs[0]
        if not rva:
            return set()
        o = self.off(rva)
        nnames, names = struct.unpack_from('<I', self.d, o + 24)[0], struct.unpack_from('<I', self.d, o + 32)[0]
        return {self.cstr(struct.unpack_from('<I', self.d, self.off(names) + 4 * i)[0]) for i in range(nnames)}

    def imports(self):
        rva, size = self.dirs[1]
        out = {}
        o = self.off(rva)
        while True:
            ilt, _, _, name, iat = struct.unpack_from('<IIIII', self.d, o)
            if not name:
                break
            t, names = self.off(ilt or iat), []
            while True:
                v = struct.unpack_from('<I', self.d, t)[0]
                if not v:
                    break
                names.append('#%d' % (v & 0xffff) if v & 0x80000000 else self.cstr(v + 2))
                t += 4
            out.setdefault(self.cstr(name).lower(), []).extend(names)
            o += 20
        return out


def main():
    a = sys.argv[1:]
    full = '--list' in a
    a = [x for x in a if x != '--list']
    if a and a[0] == '--imports':
        need = set(PE(a[1]).imports().get(a[2].lower(), []))
        have = PE(a[3]).exports()
        missing, label = sorted(need - have), f'{a[1]} imports {len(need)} names from {a[2]}'
    elif len(a) == 2:
        ours, orig = PE(a[0]).exports(), PE(a[1]).exports()
        missing, label = sorted(orig - ours), f'original exports {len(orig)} names, ours {len(ours)} ({len(ours - orig)} only in ours)'
    else:
        sys.exit(__doc__)
    print(f'{label}; missing: {len(missing)}')
    for n in missing if full else missing[:40]:
        print('  ' + n)
    sys.exit(1 if missing else 0)


if __name__ == '__main__':
    main()
