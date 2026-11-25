#!/usr/bin/env python3
"""Compares two Unreal packages (e.g. two save games, Save0.usa) table by table and export by export.

  pkg-diff.py <a.usa> <b.usa> [--max 30]

Prints the header fields that differ, the names/imports only in one, and for every export (matched by its full
name) a difference in class, flags, size or serialized bytes, with the offset of the first differing byte inside
the export and, when the export starts with tagged properties, the property whose data holds it. Byte comparison
of an export is meaningful when both packages have the same name, import and export tables (object references and
names are indexes into them); the report says when they do not.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'tools'))
import upkg  # noqa: E402


def prop_at(pkg, start, size, pos):
    """The tagged property of an export whose bytes contain file offset pos (None if not in the tag list)."""
    r = upkg.Reader(pkg.d, start)
    try:
        while r.p < start + size:
            tag_at = r.p
            name = pkg.names[r.index()]
            if name == 'None':
                return f'(after the properties, +{pos - r.p})' if pos >= r.p else f'(tag of {name})'
            info = r.u8()
            ptype = info & 0x0F
            if ptype == 10:
                r.index()
            sz = (info >> 4) & 7
            n = [1, 2, 4, 12, 16, None, None, None][sz]
            if n is None:
                n = r.u8() if sz == 5 else (r.u16() if sz == 6 else r.u32())
            idx = 0
            if (info & 0x80) and ptype != 3:
                b = r.u8()
                idx = b & 0x7f
                if b & 0x80:
                    r.p += 3 if b & 0x40 else 1
            if tag_at <= pos < r.p + n:
                return f'{name}[{idx}] (type {ptype}, {n} bytes, at +{pos - r.p})'
            r.p += n
    except Exception as e:  # not a tag list
        return f'(not a property list: {e})'
    return None


def props(pkg, e):
    """The tagged properties of an export as {(name, index): (type, value)}; object and name values as text so that
    two packages with other table orders compare. None when the export does not start with a tag list."""
    r = upkg.Reader(pkg.d, e[6]); end = e[6] + e[5]; out = {}
    try:
        if e[4] & 0x2000000:    # RF_HasStack: the state frame comes first (UObject::Serialize)
            node = r.index(); out[('(state)', 0)] = (0, (pkg.fullname(node), pkg.fullname(r.index())))
            r.p += 12
            if node:
                r.index()
        while r.p < end:
            name = pkg.names[r.index()]
            if name == 'None':
                out[('(rest)', 0)] = (0, pkg.d[r.p:end])
                return out
            info = r.u8(); ptype = info & 0x0F
            sname = pkg.names[r.index()] if ptype == 10 else ''
            sz = (info >> 4) & 7
            n = [1, 2, 4, 12, 16, None, None, None][sz]
            if n is None:
                n = r.u8() if sz == 5 else (r.u16() if sz == 6 else r.u32())
            idx = 0
            if (info & 0x80) and ptype != 3:
                b = r.u8(); idx = b & 0x7f
                if b & 0x80:
                    idx = ((b & 0x3f) << 8) | r.u8() if not (b & 0x40) else idx
                    if b & 0x40:
                        r.p += 3
            v = pkg.d[r.p:r.p + n]
            if ptype == 6:      # NameProperty
                v = pkg.names[upkg.Reader(pkg.d, r.p).index()]
            elif ptype in (5, 8):   # ObjectProperty, ClassProperty
                v = pkg.fullname(upkg.Reader(pkg.d, r.p).index())
            elif ptype == 3:    # BoolProperty: the value is the tag's high bit
                v = bool(info & 0x80)
            out[(name + (f'<{sname}>' if sname else ''), idx)] = (ptype, v)
            r.p += n
    except Exception:
        return None
    return out


def main():
    a = sys.argv[1:]
    mx = 30
    if '--max' in a:
        i = a.index('--max'); mx = int(a[i + 1]); del a[i:i + 2]
    if len(a) != 2:
        sys.exit(__doc__)
    A, B = upkg.Package(a[0]), upkg.Package(a[1])
    for f in ('ver', 'lic', 'flags', 'name_count', 'import_count', 'export_count'):
        if getattr(A, f) != getattr(B, f):
            print(f'header {f}: {getattr(A, f)} / {getattr(B, f)}')
    same_tables = A.names == B.names and A.imports == B.imports and \
        [e[:5] for e in A.exports] == [e[:5] for e in B.exports]
    print('tables (names, imports, exports): ' + ('the same' if same_tables else 'DIFFER'))
    if A.names != B.names:
        sa, sb = set(A.names), set(B.names)
        print(f'  names only in a: {sorted(sa - sb)[:20]}  only in b: {sorted(sb - sa)[:20]}')
        if sa == sb:
            print('  (same names, other order)')
    ia = {(i[0], i[1], A.fullname(-k - 1)) for k, i in enumerate(A.imports)}
    ib = {(i[0], i[1], B.fullname(-k - 1)) for k, i in enumerate(B.imports)}
    if ia != ib:
        print(f'  imports only in a: {sorted(ia - ib)[:20]}\n  imports only in b: {sorted(ib - ia)[:20]}')
    ea = {A.fullname(k + 1): e for k, e in enumerate(A.exports)}
    eb = {B.fullname(k + 1): e for k, e in enumerate(B.exports)}
    only_a, only_b = sorted(set(ea) - set(eb)), sorted(set(eb) - set(ea))
    if only_a or only_b:
        print(f'  exports only in a ({len(only_a)}): {only_a[:20]}\n  exports only in b ({len(only_b)}): {only_b[:20]}')
    n = 0; nsame = 0
    for k, e in enumerate(A.exports):
        name = A.fullname(k + 1)
        f = eb.get(name)
        if f is None:
            continue
        da = A.d[e[6]:e[6] + e[5]]; db = B.d[f[6]:f[6] + f[5]]
        cls = A.classname(e)
        if A.classname(e) != B.classname(f) or e[4] != f[4] or da != db:
            n += 1
            if n <= mx:
                what = []
                if A.classname(e) != B.classname(f):
                    what.append(f'class {A.classname(e)}/{B.classname(f)}')
                if e[4] != f[4]:
                    what.append(f'flags {e[4]:#x}/{f[4]:#x}')
                if len(da) != len(db):
                    what.append(f'size {len(da)}/{len(db)}')
                if da != db:
                    i = next((j for j in range(min(len(da), len(db))) if da[j] != db[j]), min(len(da), len(db)))
                    p = prop_at(A, e[6], e[5], e[6] + i) if same_tables else None
                    what.append(f'bytes from +{i}' + (f' in {p}' if p else ''))
                print(f'{cls:24} {name}: ' + '; '.join(what))
        else:
            nsame += 1
    print(f'exports: {nsame} identical, {n} differ' + (f' (first {mx} shown)' if n > mx else ''))
    # Property by property, names and objects as text: which properties differ, per class.
    import collections
    agg = collections.Counter(); ex = {}
    for k, e in enumerate(A.exports):
        name = A.fullname(k + 1); f = eb.get(name)
        if f is None:
            continue
        pa, pb = props(A, e), props(B, f)
        if pa is None or pb is None:
            continue
        for key in set(pa) | set(pb):
            if pa.get(key) != pb.get(key):
                tag = f'{A.classname(e)}.{key[0]}'
                agg[tag] += 1; ex.setdefault(tag, (name, key[1], pa.get(key), pb.get(key)))
    print(f'properties that differ (class.property: exports; an example a / b), {sum(agg.values())} in all:')
    for tag, c in agg.most_common(mx):
        nm, i, va, vb = ex[tag]
        short = lambda v: (repr(v[1])[:60] if v else 'absent')
        print(f'  {tag:44} {c:5d}  {nm}[{i}]: {short(va)} / {short(vb)}')


if __name__ == '__main__':
    main()
