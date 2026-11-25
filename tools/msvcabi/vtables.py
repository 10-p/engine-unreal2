#!/usr/bin/env python3
"""The virtual function tables of a DLL's exported classes, read from the binary.

A class that a DLL exports has its table exported too ("??_7AActor@@6B@"), and nearly every virtual function of
such a class is itself an export. So the table can be read slot by slot and each slot named: that is the class's
virtual interface in its exact order, which is what another DLL built against the class must agree on.

  vtables.py <dll> [Class ...]              print the tables (all classes, or the named ones)
  vtables.py --compare <a.dll> <b.dll>      per class in both: same, or where the two tables first differ
        [--show Class]                      the two tables of one class side by side

A slot that is no export shows as "?" (an inline or private function, a pure virtual, a thunk). --compare takes
"?" as equal to anything, and two slots as equal when they share a name (the linker folds functions with the same
code, so a slot can have several): it reports differences it can prove, a function that moved, appeared or went
away.
Exit 1 from --compare when classes differ.
"""
import os, re, struct, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from exports import PE


# Classes of a namespace (Golem's are all in GLM: "??_7RGemModel@GLM@@6BIEntModel@1@@", "?GetClass@RObject@GLM@@...").
# With a namespace set, the names of that namespace are read as if they were global ones; without, nothing changes.
NS = None
def set_namespace(ns):
    global NS
    NS = ns or None
def nsq():
    """What follows a class name in a mangled name before the closing "@": nothing, or the namespace."""
    return '(?:' + re.escape(NS) + '@)?' if NS else ''
def nsbase():
    """The same inside a table's name, where the namespace of the base may be a back-reference ("@1")."""
    return '(?:' + re.escape(NS) + r'@|\d)?' if NS else ''


def export_rvas(pe):
    rva, _ = pe.dirs[0]
    o = pe.off(rva)
    nfunc, nnames, funcs, names, ords = struct.unpack_from('<IIIII', pe.d, o + 20)
    out = {}
    for i in range(nnames):
        name = pe.cstr(struct.unpack_from('<I', pe.d, pe.off(names) + 4 * i)[0])
        ordinal = struct.unpack_from('<H', pe.d, pe.off(ords) + 2 * i)[0]
        out[name] = struct.unpack_from('<I', pe.d, pe.off(funcs) + 4 * ordinal)[0]
    return out


def tables(path):
    pe = PE(path)
    base = struct.unpack_from('<I', pe.d, struct.unpack_from('<I', pe.d, 0x3c)[0] + 24 + 28)[0]
    exp = export_rvas(pe)
    by_rva = {}
    for name, rva in exp.items():
        by_rva.setdefault(rva, []).append(name)
    code = [(va, va + max(vs, rs)) for n, vs, va, rs, raw in pe.secs if n.rstrip(b'\0') == b'.text']
    # "??_7AActor@@6B@" is a class's table; a class with several bases has one per base, "??_7UEngine@@6BUObject@@@"
    # (named Class:Base here).
    vft = {n: r for n, r in exp.items() if re.fullmatch(r'\?\?_7\w+@' + nsq() + r'@6B(\w+@' + nsbase() + r'@)?@', n)}
    starts = set(vft.values())
    out = {}
    for name, rva in vft.items():
        m = re.fullmatch(r'\?\?_7(\w+)@' + nsq() + r'@6B(?:(\w+)@' + nsbase() + r'@)?@', name)
        cls = m.group(1) + (':' + m.group(2) if m.group(2) else '')
        slots, r = [], rva
        while True:
            try:
                target = struct.unpack_from('<I', pe.d, pe.off(r))[0] - base
            except (ValueError, struct.error):
                break
            if not any(a <= target < b for a, b in code) or (r != rva and r in starts):
                break
            # Every export at the slot's address: the linker folds functions with the same code into one, so a
            # slot may answer to several names.
            names = [n for n in by_rva.get(target, []) if not n.startswith('??_7')]
            slots.append(frozenset(names))
            r += 4
        out[cls] = slots
    return out


def short(sym):
    # "?Tick@AActor@@UAEHMW4ELevelTick@@@Z" -> "AActor::Tick" plus the signature code, enough to tell overloads apart.
    m = re.match(r'\?(\w+)@(\w+)@' + nsq() + r'@(\w+)', sym)
    if m:
        return f'{m.group(2)}::{m.group(1)} [{m.group(3)[:14]}]'
    m = re.match(r'\?\?([0-9A-Z_]\w*?)@?(\w+)@@(\w+)', sym)
    return sym[:40] if not m else f'{m.group(2)}::operator?{m.group(1)}'


def name(slot, cls):
    # One name for a slot: the class's own function if it is among the folded ones, else the first.
    if not slot:
        return '?'
    own = sorted(n for n in slot if f'@{cls.split(":")[0]}@@' in n or (NS and f'@{cls.split(":")[0]}@{NS}@@' in n))
    return short((own or sorted(slot))[0]) + (f' (+{len(slot) - 1})' if len(slot) > 1 else '')


def clang_tables(dump):
    """The tables of a clang -fdump-vtable-layouts listing (Microsoft ABI): {class: [(base path, [entries])]}.
    An entry is the function's qualified name, "Class::Function"; entry 0 of the listing (the RTTI slot) is
    dropped, so the list index is the slot."""
    out, cur = {}, None
    for line in open(dump, errors='replace'):
        m = re.match(r"VFTable for (('[^']+'(?: in )?)+) \((\d+) entr", line)
        if m:
            chain = re.findall(r"'([^']+)'", m.group(1))
            cur = []
            if NS:      # ("GLM::RGemModel" is the class RGemModel here)
                chain = [c[len(NS) + 2:] if c.startswith(NS + '::') else c for c in chain]
            out.setdefault(chain[-1], []).append((chain, cur))
            continue
        m = re.match(r'\s*(\d+) \| (.*)', line)
        if m and cur is not None:
            if m.group(1) == '0' and m.group(2).endswith('RTTI'):
                continue
            text = m.group(2)
            q = re.search(r'((?:\w+::)+)(~?\w+|operator[^(]*)\(', text)
            cur.append((q.group(1)[:-2].split('::')[-1], q.group(2)) if q else ('?', text))
        elif not line.strip():
            cur = None
    return out


def llvm_tables(ll):
    """The tables of the RetailVt_<Class> classes in an LLVM text file (see build.py vtable_dump):
    {class: [(table name, [mangled function names])]}; the RTTI entry is dropped."""
    out = {}
    if not os.path.exists(ll):
        return out
    for line in open(ll, errors='replace'):
        m = re.search(r'comdat\(\$"(\?\?_7RetailVt_(\w+?)@@6B[^"]*)"\)', line)
        if not m or ' constant ' not in line:
            continue
        body = line[line.index(' constant '):]
        k = body.find('] [')
        names = re.findall(r'ptr @"?([^",\] ]+)"?', body[k:] if k >= 0 else body)
        names = [n for n in names if not n.startswith('??_R4')]
        out.setdefault(m.group(2), []).append((m.group(1), names))
    return out


def undname(names):
    names = sorted({n for n in names if n.startswith('?')})
    out = {}
    for i in range(0, len(names), 400):
        part = names[i:i + 400]
        r = subprocess.run(['llvm-undname', '--no-access-specifier', '--no-member-type'] + part, capture_output=True, text=True).stdout
        cur = None
        for line in r.split('\n'):
            if line in part:
                cur = line
            elif cur and line.strip():
                out[cur] = line.strip(); cur = None
    return out


def signature(text):
    """A demangled member function without its class and without the words that depend on who implements it:
    "void __thiscall AActor::SetBase(class AActor *, class FVector, int)" -> "void SetBase(AActor *, FVector, int)"."""
    text = re.sub(r'\[thunk\]:\s*', '', text)
    text = re.sub(r"`adjustor\{\d+\}'\s*", '', text)
    text = re.sub(r'\b(class|struct|enum|union) ', '', text)
    text = text.replace('__thiscall ', '').replace('__cdecl ', '').replace('__stdcall ', '')
    m = re.match(r'(.*?)((?:\w+::)+)(~?\w+|operator[^(]*)(\(.*)$', text)
    return (m.group(1) + m.group(3) + m.group(4)).strip() if m else text


def methods(slot):
    """The function names a stock slot answers to (several when the linker folded functions of the same code)."""
    out = set()
    for n in slot:
        m = re.match(r'\?(\w+)@(\w+)@' + nsq() + '@', n)
        if m:
            out.add(m.group(1))
    return out


def check(dump, stock, probed, asked, show=None):
    """Our headers' tables (a clang listing) against a stock DLL's, slot by slot. A slot differs when the stock
    slot has a name and ours is another function. Returns 1 when a class differs."""
    ours = clang_tables(dump)
    exact = llvm_tables(os.path.splitext(dump)[0] + '.txt.ll' if not dump.endswith('.txt') else dump + '.ll')
    dem = undname([n for t in exact.values() for _, names in t for n in names] + [n for t in stock.values() for sl in t for n in sl])
    same = bad = sigs = 0
    unknown = []
    exported = set()
    for t in stock.values():
        for sl in t:
            for n in sl:
                m = re.match(r'\?(\w+)@(\w+)@' + nsq() + '@', n)
                if m:
                    exported.add((m.group(2), m.group(1)))
    for key in sorted(stock):
        cls, _, base = key.partition(':')
        if show and cls != show:
            continue
        cand = ours.get(cls, [])
        if base:
            cand = [c for c in cand if base in c[0]]
        if not cand:
            # No listing from the destructor probe: the table of the derived probe class serves, names from its
            # mangled entries.
            for tname, names in exact.get(cls, []):
                if (base and (tname.endswith('6B' + base + '@@@') or (NS and tname.endswith('6B' + base + '@' + NS + '@@@')))) or (not base and tname.endswith('@@6B@')):
                    entry = lambda n: (lambda m: (m.group(2), m.group(1)) if m else ('?', n))(re.match(r'\?\??(\w+?)@(\w+)@' + nsq() + '@', n))
                    cand = [([cls], [entry(n) for n in names])]
        if not cand:
            unknown.append(key)
            continue
        mine, theirs = cand[0][1], stock[key]
        # The same table with full names, when the class could be derived from: slot -> signature.
        full = None
        for tname, names in exact.get(cls, []):
            if (base and (tname.endswith('6B' + base + '@@@') or (NS and tname.endswith('6B' + base + '@' + NS + '@@@')))) or (not base and len(exact[cls]) == 1) or (not base and tname.endswith('@@6B@')):
                if len(names) == len(mine):
                    full = names
        if show:
            for i in range(max(len(mine), len(theirs))):
                x = '%s::%s' % mine[i] if i < len(mine) else '-'
                y = name(theirs[i], key) if i < len(theirs) else '-'
                ok = i < len(mine) and i < len(theirs) and (not methods(theirs[i]) or mine[i][1] in methods(theirs[i]))
                note = ''
                if ok and full and theirs[i] and full[i] in dem:
                    want = {signature(dem[n]) for n in theirs[i] if n in dem}
                    if signature(dem[full[i]]) not in want:
                        same_name = sorted(w for w in want if re.search(r'\b' + re.escape(mine[i][1]) + r'\(', w))
                        note = '   SIGNATURE: ours ' + signature(dem[full[i]]) + '  |  stock ' + (same_name[0] if same_name else '?')
                print(f'{i:3} {"  " if ok else "!="} {x:44} {y}{note}')
            continue
        # A slot differs when the stock slot has a name and ours is another function. One case proves nothing: our
        # function is one the DLL exports nowhere (an inline of a class that is not exported) and the stock slot's
        # names are all of unrelated classes: the linker folded the stock function into others of the same code.
        def differs(i):
            theirs_m = methods(theirs[i])
            if not theirs_m or mine[i][1].startswith('~') or mine[i][1] in theirs_m:
                return False
            ours_exported = (mine[i][0], mine[i][1]) in exported
            rel = {m.group(1) for n in theirs[i] for m in [re.match(r'\?(\w+)@' + re.escape(cls) + '@' + nsq() + '@', n)] if m}
            # (Names of the class itself that our table has in other slots came into this one by folding as well.)
            related = bool(rel) and not rel <= {e[1] for j, e in enumerate(mine) if j != i}
            return ours_exported or related
        first = next((i for i in range(min(len(mine), len(theirs))) if differs(i)), None)
        if first is None and len(mine) > len(theirs):
            first = len(theirs)             # (the stock table cannot be longer than what was read)
        if first is None and full:
            # Order is right: now the signatures, slot by slot (a stock slot may answer to several names).
            for i in range(min(len(full), len(theirs))):
                if not theirs[i] or full[i] not in dem or full[i].startswith('??_'):
                    continue
                want = {signature(dem[n]) for n in theirs[i] if n in dem}
                got = signature(dem[full[i]])
                if want and got not in want:
                    same_name = sorted(w for w in want if re.search(r'\b' + re.escape(mine[i][1]) + r'\(', w))
                    if same_name:
                        sigs += 1
                        print(f'{key}: slot {i} signature: ours {got}  |  stock {same_name[0]}')
        if first is None:
            same += 1
        else:
            bad += 1
            x = '%s::%s' % mine[first] if first < len(mine) else '-'
            y = name(theirs[first], key) if first < len(theirs) else '(the table ends)'
            print(f'{key}: slot {first} of {len(mine)}/{len(theirs)}: ours {x}  |  stock {y}')
    if show:
        return 0
    print(f'{same} classes whose table the headers give as the DLL has it, {bad} that differ, '
          f'{len(unknown)} not compared (not declared by the header, or not derivable); '
          f'{sigs} slots in the right place with another signature')
    return 1 if bad or sigs else 0


def main():
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    if a[0] == '--compare':
        show = a[a.index('--show') + 1] if '--show' in a else None
        ta, tb = tables(a[1]), tables(a[2])
        if show:
            sa, sb = ta.get(show, []), tb.get(show, [])
            for i in range(max(len(sa), len(sb))):
                x = name(sa[i], show) if i < len(sa) else '-'
                y = name(sb[i], show) if i < len(sb) else '-'
                both = i < len(sa) and i < len(sb)
                differ = both and sa[i] and sb[i] and not (sa[i] & sb[i])
                if both and (sa[i] & sb[i]):
                    x = y = name(sa[i] & sb[i], show)
                print(f'{i:3} {"!=" if differ or not both else "  "} {x:52} {y}')
            return
        same = diff = 0
        for cls in sorted(set(ta) & set(tb)):
            sa, sb = ta[cls], tb[cls]
            first = next((i for i in range(min(len(sa), len(sb))) if sa[i] and sb[i] and not (sa[i] & sb[i])), None)
            if first is None:
                # (Where a table ends is a guess from what follows it, so two lengths alone prove nothing.)
                same += 1
                continue
            diff += 1
            if True:
                print(f'{cls}: slot {first} of {len(sa)}/{len(sb)}: {name(sa[first], cls)}  |  {name(sb[first], cls)}')
        print(f'{same} classes with the same table, {diff} that differ; only in the first: {len(set(ta) - set(tb))}, only in the second: {len(set(tb) - set(ta))}')
        sys.exit(1 if diff else 0)
    t = tables(a[0])
    for cls in a[1:] or sorted(t):
        print(f'{cls}: {len(t.get(cls, []))} slots')
        for i, s in enumerate(t.get(cls, [])):
            print(f'  {i:3} {name(s, cls)}')


if __name__ == '__main__':
    main()
