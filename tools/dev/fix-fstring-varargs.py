#!/usr/bin/env python3
"""Puts the missing `*` on FString objects passed to variable-argument functions ("%s", SomeFString).

Visual C++ 7 pushes the whole object and the format reads its first member, the character pointer; clang (and
the C++ standard) do not pass such an object at all. The script reads clang's diagnostics for these
("cannot pass object of non-trivial type 'FString' through variadic ...") and wraps each named argument in
*( ... ), which is what the code meant.

  fix-fstring-varargs.py < clang-errors.txt        (run from the repository root; edits the files named)
"""
import collections, re, sys

sites = collections.defaultdict(set)
for l in sys.stdin:
    m = re.match(r'(.+?):(\d+):(\d+): error: cannot pass object of non-trivial type \'FString(?:NoInit)?\' through variadic', l)
    if m:
        sites[m.group(1)].add((int(m.group(2)), int(m.group(3))))
total = 0
for path, where in sites.items():
    lines = open(path, encoding='latin-1').read().split('\n')
    for line, col in sorted(where, reverse=True):       # right to left, so earlier columns stay valid
        s = lines[line - 1]
        # clang points at the member's name in "Object.Member": the argument starts after the comma before it.
        depth = 0
        while col > 1:
            c = s[col - 2]
            if c in ')]':
                depth += 1
            elif c in '([':
                if depth == 0:
                    break
                depth -= 1
            elif c == ',' and depth == 0:
                break
            col -= 1
        while s[col - 1] in ' \t':
            col += 1
        i, depth = col - 1, 0
        while i < len(s):
            c = s[i]
            if c in '([{':
                depth += 1
            elif c in ')]}':
                if depth == 0:
                    break
                depth -= 1
            elif c == ',' and depth == 0:
                break
            i += 1
        arg = s[col - 1:i].rstrip()
        lines[line - 1] = s[:col - 1] + '*(' + arg + ')' + s[col - 1 + len(arg):]
        total += 1
    open(path, 'w', encoding='latin-1').write('\n'.join(lines))
print(f'{total} arguments in {len(sites)} files')
