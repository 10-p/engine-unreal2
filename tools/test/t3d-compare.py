#!/usr/bin/env python3
"""Compares a level export (ucc batchexport ... level t3d) with the stock game's, line by line, telling apart the
differences that are only the C runtime's printing of floats from all others.

    t3d-compare.py <stock.t3d> <ours.t3d>

The stock game printed with Visual C++ 7's runtime, a native build with glibc's: a NaN is "-1.#IND00" there and
"-nan" here (also #QNAN, #INF), and a value exactly halfway between two printed ones is rounded up there and to
even here (41757.1640625 -> .164063 against .164062). A line counts as "float printing" when its numbers differ
only so: NaN for NaN, infinity for infinity (whatever their padding), or one unit of the last printed place. Prints the
counts and the first other differences; exit status 1 when there are any.
"""
import re
import sys

NUM = re.compile(r'[-+]?(?:1\.#(?:IND|QNAN|INF)0*|(?<![A-Za-z])(?:nan|inf)(?![A-Za-z])|\d+\.\d+|\d+)', re.I)


def canon(tok):
    t = tok.lower().lstrip('+')
    neg = t.startswith('-')
    t = t.lstrip('-')
    if 'ind' in t or 'qnan' in t or t == 'nan':
        return ('nan', neg if 'ind' not in t else True)
    if '#inf' in t or t == 'inf':
        return ('inf', neg)
    return None


# A NaN or infinity printed in a padded field (%+013.6f): zeros after the sign there, spaces before it here.
SPECIAL = re.compile(r'\s*([-+]?)0*1\.#(IND|QNAN|INF)0*|\s*([-+]?)(nan|inf)(?![A-Za-z])', re.I)


def special(m):
    kind = (m.group(2) or m.group(4)).upper()
    kind = 'INF' if kind == 'INF' else 'NAN'
    return ' ' + ('-' if (m.group(1) or m.group(3)) == '-' or (m.group(2) or '').upper() == 'IND' else '') + kind


def float_only(a, b):
    a, b = SPECIAL.sub(special, a), SPECIAL.sub(special, b)
    ta, tb = NUM.split(a), NUM.split(b)
    na, nb = NUM.findall(a), NUM.findall(b)
    if ta != tb or len(na) != len(nb):
        return False
    for x, y in zip(na, nb):
        if x == y:
            continue
        cx, cy = canon(x), canon(y)
        if cx or cy:
            if cx != cy and not (cx and cy and cx[0] == cy[0] == 'nan'):
                return False
            continue
        dx = len(x.split('.')[1]) if '.' in x else 0
        dy = len(y.split('.')[1]) if '.' in y else 0
        if dx != dy or abs(float(x) - float(y)) > 1.5 * 10 ** -dx:
            return False
    return True


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    a = open(sys.argv[1], 'rb').read().decode('latin-1').split('\n')
    b = open(sys.argv[2], 'rb').read().decode('latin-1').split('\n')
    if len(a) != len(b):
        print(f'line counts differ: {len(a)} stock, {len(b)} ours')
    same = floats = other = 0
    shown = 0
    for i, (x, y) in enumerate(zip(a, b)):
        if x == y:
            same += 1
        elif float_only(x, y):
            floats += 1
        else:
            other += 1
            if shown < 10:
                print(f'line {i + 1}:\n  stock: {x.rstrip()[:200]}\n  ours:  {y.rstrip()[:200]}')
                shown += 1
    print(f'{same} lines identical, {floats} differ only in float printing, {other} differ otherwise'
          + ('' if len(a) == len(b) else ' (and the line counts)'))
    sys.exit(1 if other or len(a) != len(b) else 0)


if __name__ == '__main__':
    main()
