#!/usr/bin/env python3
"""compare.py: two Karma call traces (Source/KarmaTrace, -KARMATRACE=<file>) call by call.

  compare.py <A trace> <B trace> [--ignore <fn,...>] [--report <file>] [--max-list 20] [--window 400]

A line of a trace:  <tick> <seq> <function>[~][@E|@G] <name>=<value>... -> <name>=<value>...
(a stock site with several SDK names, code the linker folded, is "a|b|c"; '~' marks a name placed, not matched).

The two traces are aligned on their calls (same function names in the same order; a call only one side makes is a
sequence difference, and the comparison resynchronises after it). Each aligned pair is compared value by value:

  - handles (#n, +#n a new one) through a one-to-one map built as the calls go (ids differ when the order of first
    sight differs, which the map tolerates; a handle that maps to two others is a difference);
  - integers and strings exactly;
  - floats bit for bit, a difference measured in ULPs of single precision.

A difference is INPUT when it is in what the engine (or Golem) handed Karma - a call's arguments, a callback's
result, the triangles the level's generator returns - and OUTPUT when it is in what Karma handed back - a call's
results and out-parameters, the arguments Karma passes a callback, the bodies' state after a step ("=body"). The
first difference is the verdict: an INPUT difference means the engine passed other data (not Karma's doing); an
OUTPUT difference with equal inputs before it means Karma answered differently.

Functions the stock code does inline (no call to see) are left out of both sides (--ignore, default below).
Per function, the float statistics in ULPs (compared floats, bit-identical, max, mean) for inputs and outputs.
Exit 0 when the traces match bit for bit, 1 when they differ, 2 on a usage error.
"""
import argparse
import collections
import math
import re
import struct
import sys

# The stock Engine.dll and GlmLib.dll read and write these McdModel/McdTriangleList members inline (no call).
DEFAULT_IGNORE = ['McdModelSetUserData', 'McdModelGetUserData', 'McdTriangleListGetUserData']
# Values that are Karma's own function pointers (the message setters' previous handler).
# Values that are function pointers, not data: the message setters' handlers (the engine's, and the previous ones,
# Karma's defaults).
IGNORE_FIELDS = {(f'MeSet{c}{k}', v) for c in ('Info', 'Warning', 'FatalError', 'Debug') for k in ('Show', 'Handler')
                 for v in ('n', 'r')} | {('MstBridgeSetPerContactCB', 'cb'), ('McdTriangleListCreate', 'f')}

LINE = re.compile(r'^(-?\d+) (\d+) (\S+)(.*)$')


class Event:
    __slots__ = ('tick', 'seq', 'label', 'names', 'dll', 'ins', 'outs', 'line')

    def __init__(self, tick, seq, label, rest, line):
        self.tick, self.seq, self.line = tick, seq, line
        self.dll = ''
        if '@' in label and not label.startswith('='):
            label, self.dll = label.rsplit('@', 1)
        self.label = label
        base = label.rstrip('~')
        # cb:PerContact.3 -> cb:PerContact (the slot is the order of registration, compared as a value)
        if base.startswith(('cb:', 'fn:')):
            base = base.split('.')[0]
        self.names = set(base.split('|'))
        ins, _, outs = rest.partition(' ->')
        self.ins = parse_values(ins)
        self.outs = parse_values(outs)


def parse_values(text):
    out = collections.OrderedDict()
    for tok in text.split():
        name, _, value = tok.partition('=')
        out[name] = value
    return out


def read(path, ignore):
    events, fpu, notes = [], [], []
    with open(path, errors='replace') as f:
        for line in f:
            line = line.rstrip('\n')
            if not line or line.startswith('#'):
                if line.startswith('# skipped') or line.startswith('# traced'):
                    notes.append(line)
                continue
            m = LINE.match(line)
            if not m:
                continue
            tick, seq, label, rest = int(m.group(1)), int(m.group(2)), m.group(3), m.group(4)
            if label == '=fpu':
                fpu.append((tick, rest.strip()))
                continue
            e = Event(tick, seq, label, rest, line)
            if e.names & ignore:
                continue
            events.append(e)
    return events, fpu, notes


def f32_bits(text):
    if text.startswith('-nan:') or text.startswith('nan:'):
        neg = text.startswith('-')
        man = int(text.split(':')[1], 16)
        return (0x80000000 if neg else 0) | 0x7f800000 | man
    if text in ('inf', '-inf'):
        return 0xff800000 if text[0] == '-' else 0x7f800000
    v = float.fromhex(text)
    return struct.unpack('<I', struct.pack('<f', v))[0]


def ordered(b):
    # float32 bits on a line where adjacent floats differ by 1
    return (0x80000000 - (b & 0x7fffffff)) if b & 0x80000000 else (0x80000000 + b)


def is_float_list(v):
    return v and (v[0] in '-0n' or v.startswith('inf')) and ('0x' in v or 'nan' in v or 'inf' in v) and '#' not in v


class Handles:
    def __init__(self):
        self.ab, self.ba = {}, {}

    def same(self, a, b):
        """a, b: '#n' or '+#n'. True when consistent with the map (and it records them)."""
        na, nb = a.startswith('+'), b.startswith('+')
        ia, ib = int(a.lstrip('+#')), int(b.lstrip('+#'))
        if (ia == 0) != (ib == 0):
            return False
        if ia == 0:
            return True
        if na or nb:
            # a new object: it replaces what the id meant before
            self.ab.pop(ia, None)
            self.ba.pop(ib, None)
        pa, pb = self.ab.get(ia), self.ba.get(ib)
        if pa is None and pb is None:
            self.ab[ia], self.ba[ib] = ib, ia
            return na == nb
        return pa == ib and pb == ia and na == nb


class Stats:
    def __init__(self):
        self.n = 0
        self.same = 0
        self.max = 0
        self.sum = 0
        self.first = None      # (tick, field, ulp) of the first difference

    def add(self, ulp, tick, field):
        self.n += 1
        if ulp == 0:
            self.same += 1
        else:
            self.sum += ulp
            if ulp > self.max:
                self.max = ulp
            if self.first is None:
                self.first = (tick, field, ulp)


def side_of(ev, part):
    """'INPUT' when the values come from the engine, 'OUTPUT' when from Karma."""
    lab = ev.label
    if lab == '=body':
        return 'OUTPUT'
    if lab.startswith('cb:'):
        return 'OUTPUT' if part == 'ins' else 'INPUT'
    return 'INPUT' if part == 'ins' else 'OUTPUT'


def compare_values(ea, eb, handles, stats, diffs):
    """Compares two aligned events; returns the list of differing fields [(part, field, va, vb, ulp)]."""
    fn = sorted(ea.names & eb.names)[0] if ea.names & eb.names else ea.label
    found = []
    for part in ('ins', 'outs'):
        da, db = getattr(ea, part), getattr(eb, part)
        if set(da) != set(db) and len(da) == len(db):
            # a folded stock site logged with another of its names' parameter names: by place
            db = collections.OrderedDict(zip(da.keys(), db.values()))
        for field in list(da.keys()) + [k for k in db.keys() if k not in da]:
            if (fn, field) in IGNORE_FIELDS:
                continue
            va, vb = da.get(field), db.get(field)
            if va is None or vb is None:
                found.append((part, field, va, vb, None))
                continue
            key = (fn, part, field)
            if va.lstrip('+').startswith('#') or vb.lstrip('+').startswith('#'):
                if not (va.lstrip('+').startswith('#') and vb.lstrip('+').startswith('#')):
                    # a folded stock site logged with another of its names' types
                    if len(ea.names) > 1 or len(eb.names) > 1:
                        continue
                    found.append((part, field, va, vb, None))
                elif not handles.same(va, vb):
                    found.append((part, field, va, vb, None))
                continue
            if is_float_list(va) and is_float_list(vb):
                la, lb = va.split(','), vb.split(',')
                if len(la) != len(lb):
                    found.append((part, field, va, vb, None))
                    continue
                worst = 0
                for k, (x, y) in enumerate(zip(la, lb)):
                    if x == 'null' or y == 'null':
                        if x != y:
                            worst = None
                        continue
                    if x.startswith('f') and y.startswith('f'):
                        if x != y:
                            worst = None
                        continue
                    try:
                        u = abs(ordered(f32_bits(x)) - ordered(f32_bits(y)))
                    except ValueError:
                        u = 0 if x == y else None
                    if u is None:
                        worst = None
                        continue
                    stats[key].add(u, ea.tick, f'{field}[{k}]')
                    if worst is not None and u > worst:
                        worst = u
                if worst != 0:
                    found.append((part, field, va, vb, worst))
                continue
            if va != vb:
                found.append((part, field, va, vb, None))
    return found


def align(A, B, window):
    """Pairs (i, j) of aligned events, and the sequence differences [(i, j, 'A only'|'B only', n)]."""
    pairs, gaps = [], []
    i = j = 0
    while i < len(A) and j < len(B):
        if A[i].names & B[j].names:
            pairs.append((i, j))
            i += 1
            j += 1
            continue
        # resynchronise: the nearest (di, dj) with matching names, and a few calls agreeing after it
        best = None
        for d in range(1, window):
            for di in range(0, d + 1):
                dj = d - di
                if i + di < len(A) and j + dj < len(B) and A[i + di].names & B[j + dj].names:
                    ok = all(i + di + k >= len(A) or j + dj + k >= len(B) or A[i + di + k].names & B[j + dj + k].names
                             for k in range(1, 4))
                    if ok:
                        best = (di, dj)
                        break
            if best:
                break
        if not best:
            gaps.append((i, j, 'rest', (len(A) - i, len(B) - j)))
            break
        di, dj = best
        gaps.append((i, j, 'skip', (di, dj)))
        i += di
        j += dj
    if i < len(A) or j < len(B):
        if not gaps or gaps[-1][2] != 'rest':
            gaps.append((i, j, 'rest', (len(A) - i, len(B) - j)))
    return pairs, gaps


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('--ignore', default=','.join(DEFAULT_IGNORE))
    ap.add_argument('--report')
    ap.add_argument('--max-list', type=int, default=20)
    ap.add_argument('--window', type=int, default=400)
    ap.add_argument('--until-tick', type=int, help='compare only calls up to this tick')
    o = ap.parse_args()
    ignore = set(x for x in o.ignore.split(',') if x)

    A, fa, na = read(o.a, ignore)
    B, fb, nb = read(o.b, ignore)
    if o.until_tick is not None:
        A = [e for e in A if e.tick <= o.until_tick]
        B = [e for e in B if e.tick <= o.until_tick]
    out = []
    w = out.append
    w(f'A: {o.a}: {len(A)} calls; B: {o.b}: {len(B)} calls')
    for side, notes, fpu in (('A', na, fa), ('B', nb, fb)):
        for n in notes:
            w(f'  {side} {n}')
        if fpu:
            w(f'  {side} floating point modes: ' + '; '.join(f'tick {t}: {v}' for t, v in fpu[:8]) +
              (f' ... ({len(fpu)} changes)' if len(fpu) > 8 else ''))

    pairs, gaps = align(A, B, o.window)
    handles = Handles()
    stats = collections.defaultdict(Stats)
    first = None
    ndiff = collections.Counter()
    listed = []
    ncalls_diff = 0
    first_in = first_out = first_out_eq = None
    first_seq = None
    if gaps:
        i, j, kind, n = gaps[0]
        first_seq = (i, j, kind, n)
    for i, j in pairs:
        ea, eb = A[i], B[j]
        found = compare_values(ea, eb, handles, stats, None)
        if found:
            ncalls_diff += 1
            classes = set()
            for part, field, va, vb, ulp in found:
                cls = side_of(ea, part)
                classes.add(cls)
                ndiff[(sorted(ea.names & eb.names)[0], cls)] += 1
                if cls == 'INPUT' and first_in is None:
                    first_in = (i, j, part, field, va, vb, ulp)
                if cls == 'OUTPUT' and first_out is None:
                    first_out = (i, j, part, field, va, vb, ulp)
            if classes == {'OUTPUT'} and first_out_eq is None:
                f0 = [x for x in found if side_of(ea, x[0]) == 'OUTPUT'][0]
                first_out_eq = (i, j) + tuple(f0)
            if first is None:
                first = (i, j, found)
            if len(listed) < o.max_list:
                listed.append((i, j, found))

    # The verdict: the first difference in call order (a sequence difference or a value difference).
    w('')
    seq_first = first_seq[0] if first_seq else None
    val_first = first[0] if first else None
    if seq_first is None and val_first is None:
        w(f'VERDICT: MATCH - {len(pairs)} calls aligned, the same sequence, handles and integers, floats bit-identical')
    else:
        if val_first is not None and (seq_first is None or val_first <= seq_first):
            i, j, found = first
            ea, eb = A[i], B[j]
            part, field, va, vb, ulp = found[0]
            cls = side_of(ea, part)
            w(f'VERDICT: DIFFER - first difference at call {i} of A / {j} of B, tick {ea.tick}/{eb.tick}: '
              f'{ea.label}@{ea.dll or "-"} vs {eb.label}@{eb.dll or "-"}, {"argument" if part == "ins" else "result"} '
              f'"{field}": {cls} difference' + (f' of {ulp} ULP' if ulp else ''))
            w(f'  A: {ea.line[:600]}')
            w(f'  B: {eb.line[:600]}')
            # The inputs of the call that differs only in its outputs: equal?
            if cls == 'OUTPUT':
                same_in = not any(p == 'ins' for p, *_ in found) if not ea.label.startswith('cb:') else \
                    not any(p == 'outs' for p, *_ in found)
                w(f'  the inputs of this call are {"equal" if same_in else "different too"}; every earlier call matched')
        else:
            i, j, kind, n = first_seq
            ctx_a = A[i] if i < len(A) else None
            ctx_b = B[j] if j < len(B) else None
            w(f'VERDICT: DIFFER - first difference is in the call sequence at call {i} of A / {j} of B '
              f'({kind}: {n[0]} calls only in A, {n[1]} only in B before they agree again)')
            for side, E, k, cnt in (('A', A, i, n[0]), ('B', B, j, n[1])):
                for e in E[k:k + min(max(cnt, 1), 6)]:
                    w(f'  {side}: {e.line[:300]}')
    w(f'  aligned calls: {len(pairs)}; sequence differences: {len(gaps)}; calls with a value difference: {ncalls_diff}')

    def show(title, d):
        if d is None:
            w(f'  {title}: none')
            return
        i, j, part, field, va, vb, ulp = d
        ea = A[i]
        w(f'  {title}: tick {ea.tick}, call {i} of A / {j} of B, {ea.label}@{ea.dll or "-"} '
          f'{"argument" if part == "ins" else "result"} "{field}"' + (f', {ulp} ULP' if ulp else '') +
          f': {(va or "")[:160]} | {(vb or "")[:160]}')
    w('')
    w('Classification (calls in order; INPUT: what the engine or Golem handed Karma, OUTPUT: what Karma handed back):')
    show('first INPUT difference', first_in)
    show('first OUTPUT difference', first_out)
    show('first call whose inputs are equal and whose outputs differ', first_out_eq)
    if first_out is not None:
        before = first_in is None or first_out[0] < first_in[0]
        w(f'  -> the first OUTPUT difference comes {"BEFORE any INPUT difference: Karma answered differently to the same data" if before else "after an INPUT difference: the data handed to Karma differed first"}')
    if gaps:
        w('')
        w('Sequence differences (first ones):')
        for i, j, kind, n in gaps[:o.max_list]:
            ta = A[i].tick if i < len(A) else '-'
            tb = B[j].tick if j < len(B) else '-'
            na_ = ' '.join(e.label for e in A[i:i + min(n[0], 5)])
            nb_ = ' '.join(e.label for e in B[j:j + min(n[1], 5)])
            w(f'  A call {i} (tick {ta}) / B call {j} (tick {tb}): {kind}, A only {n[0]} [{na_}], B only {n[1]} [{nb_}]')

    if ndiff:
        w('')
        w('Value differences by function (count of differing fields):')
        for (fn, cls), c in sorted(ndiff.items(), key=lambda kv: -kv[1])[:40]:
            w(f'  {fn:45s} {cls:6s} {c}')
    if listed:
        w('')
        w('First calls with a value difference:')
        for i, j, found in listed:
            ea = A[i]
            for part, field, va, vb, ulp in found[:3]:
                w(f'  tick {ea.tick} A#{i} {ea.label}@{ea.dll or "-"} {side_of(ea, part)} {field}: '
                  f'{(va or "")[:120]} | {(vb or "")[:120]}' + (f' ({ulp} ULP)' if ulp else ''))

    w('')
    w('Floats per function (ULP of single precision): compared, bit-identical, max, mean of the differing, first')
    rows = collections.defaultdict(lambda: collections.defaultdict(Stats))
    for (fn, part, field), st in stats.items():
        rows[fn][part].n += st.n
        rows[fn][part].same += st.same
        rows[fn][part].sum += st.sum
        rows[fn][part].max = max(rows[fn][part].max, st.max)
        if st.first and (rows[fn][part].first is None or st.first[0] < rows[fn][part].first[0]):
            rows[fn][part].first = st.first
    for fn in sorted(rows):
        for part in ('ins', 'outs'):
            st = rows[fn].get(part)
            if not st or not st.n:
                continue
            nd = st.n - st.same
            mean = (st.sum / nd) if nd else 0
            fst = f'tick {st.first[0]} {st.first[1]} {st.first[2]}' if st.first else '-'
            cls = 'OUT' if (part == 'outs') != fn.startswith('cb:') or fn == '=body' else 'IN'
            w(f'  {fn:40s} {cls:3s} {st.n:9d} {st.same:9d} {st.max:10d} {mean:12.1f}  {fst}')
    text = '\n'.join(out) + '\n'
    if o.report:
        open(o.report, 'w').write(text)
    sys.stdout.write(text)
    sys.exit(0 if (not gaps and first is None) else 1)


if __name__ == '__main__':
    main()
