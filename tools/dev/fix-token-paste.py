#!/usr/bin/env python3
"""Removes `##` where it does not join two identifier-like tokens (`.##Arg`, `[##Arg]`, `= ##Arg`, `x##->y`):
MSVC accepts the paste and yields two tokens, the standard preprocessor rejects it.
usage: fix-token-paste.py [--check] <dir>..."""
import os
import re
import sys

IDENT = re.compile(r'[A-Za-z0-9_]')


def fix(text):
    out = []
    n = 0
    i = 0
    while True:
        j = text.find('##', i)
        if j < 0:
            out.append(text[i:])
            break
        a = j - 1
        while a >= 0 and text[a] in ' \t':
            a -= 1
        b = j + 2
        while b < len(text) and text[b] in ' \t':
            b += 1
        prev_ok = a >= 0 and IDENT.match(text[a])
        next_ok = b < len(text) and IDENT.match(text[b])
        line_start = text.rfind('\n', 0, j) + 1
        in_comment = '//' in text[line_start:j]
        if (prev_ok and next_ok) or in_comment:
            out.append(text[i:j + 2])
        else:
            out.append(text[i:j])
            n += 1
        i = j + 2
    return ''.join(out), n


def main(argv):
    check = '--check' in argv
    total = 0
    for d in [a for a in argv[1:] if a != '--check']:
        for cur, _, names in os.walk(d):
            for name in sorted(names):
                if not name.lower().endswith(('.h', '.cpp', '.inl')):
                    continue
                p = os.path.join(cur, name)
                with open(p, encoding='latin-1', newline='') as f:
                    text = f.read()
                out, n = fix(text)
                if n:
                    total += n
                    print(f'{p}: {n}')
                    if not check:
                        with open(p, 'w', encoding='latin-1', newline='') as f:
                            f.write(out)
    print(f'{total} pastes removed')


if __name__ == '__main__':
    main(sys.argv)
