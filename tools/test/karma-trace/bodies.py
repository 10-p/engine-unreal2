#!/usr/bin/env python3
"""bodies.py: the bodies' state after each step ("=body" lines) of two Karma traces, step by step.

  bodies.py <A trace> <B trace> [--ticks 1240-1300]

Per step (tick and world, in order) the largest absolute difference of position, quaternion, linear and angular
velocity over the step's bodies, the largest in ULPs (a quaternion compared up to its sign), and the count of bodies whose state is bit-identical. With
a replay made with --force (karma-replay), each step starts from A's state, so a line is that step's own difference.
"""
import argparse, collections, re, struct, sys


def f32(text):
    return struct.unpack('<f', struct.pack('<f', float.fromhex(text)))[0]


def ordered(x):
    b = struct.unpack('<I', struct.pack('<f', x))[0]
    return (0x80000000 - (b & 0x7fffffff)) if b & 0x80000000 else (0x80000000 + b)


def steps(path):
    """[(tick, [state])]: the =body lines after each MdtWorldStep, in order."""
    out = []
    cur = None
    for line in open(path, errors='replace'):
        p = line.split()
        if len(p) < 3 or line.startswith('#'):
            continue
        if p[2].startswith('MdtWorldStep'):
            cur = (int(p[0]), [])
            out.append(cur)
        elif p[2] == '=body' and cur is not None:
            d = dict(t.split('=', 1) for t in p[3:] if '=' in t)
            cur[1].append({k: [f32(x) for x in d[k].split(',')] for k in ('pos', 'q', 'v', 'w')})
    return [s for s in out if s[1]]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('a'); ap.add_argument('b'); ap.add_argument('--ticks')
    o = ap.parse_args()
    lo, hi = (int(x) for x in o.ticks.split('-')) if o.ticks else (-1, 1 << 30)
    A, B = steps(o.a), steps(o.b)
    print(f'{"tick":>6} {"bodies":>6} {"same":>5}  {"pos abs":>10} {"q abs":>10} {"v abs":>10} {"w abs":>10}  {"max ULP":>10}')
    for (ta, sa), (tb, sb) in zip(A, B):
        if not (lo <= ta <= hi):
            continue
        if len(sa) != len(sb):
            print(f'{ta:6d} bodies differ: {len(sa)} / {len(sb)}')
            continue
        same = 0
        mx = collections.defaultdict(float)
        mu = 0
        for x, y in zip(sa, sb):
            eq = True
            # q and -q are the same orientation
            if sum((u + v) ** 2 for u, v in zip(x['q'], y['q'])) < sum((u - v) ** 2 for u, v in zip(x['q'], y['q'])):
                y = dict(y, q=[-v for v in y['q']])
            for k in ('pos', 'q', 'v', 'w'):
                for u, v in zip(x[k], y[k]):
                    d = abs(u - v)
                    if d:
                        eq = False
                        mx[k] = max(mx[k], d)
                        mu = max(mu, abs(ordered(u) - ordered(v)))
            same += eq
        print(f'{ta:6d} {len(sa):6d} {same:5d}  {mx["pos"]:10.3g} {mx["q"]:10.3g} {mx["v"]:10.3g} {mx["w"]:10.3g}  {mu:10d}')


if __name__ == '__main__':
    main()
