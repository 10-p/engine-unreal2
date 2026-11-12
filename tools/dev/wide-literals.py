#!/usr/bin/env python3
"""Rewrites bare wide literals (L"..." and L'x') to TEXT("...") / TEXT('x') in C++ sources, so Legend's
UNICODE-only code compiles with an ANSI TCHAR. Skips comments, #define TEXT lines and literals already
inside TEXT(). usage: wide-literals.py [--check] <file-or-dir>..."""
import os
import re
import sys

TOKEN = re.compile(r'''
    (?P<lc>//[^\n]*) |
    (?P<bc>/\*.*?\*/) |
    (?P<wide>\bL(?P<q>["'])(?:\\.|(?!(?P=q)).)*(?P=q)) |
    (?P<str>"(?:\\.|[^"\\\n])*") |
    (?P<chr>'(?:\\.|[^'\\\n])*')
''', re.S | re.X)


def convert(text):
    n = 0

    def repl(m):
        nonlocal n
        if m.group('wide'):
            line_start = text.rfind('\n', 0, m.start()) + 1
            line = text[line_start:m.start()]
            if line.lstrip().startswith('#'):
                return m.group(0)
            n += 1
            return 'TEXT(' + m.group('wide')[1:] + ')'
        return m.group(0)

    out = TOKEN.sub(repl, text)
    return out, n


def main(argv):
    check = '--check' in argv
    paths = [a for a in argv[1:] if a != '--check']
    files = []
    for p in paths:
        if os.path.isdir(p):
            for cur, _, names in os.walk(p):
                files += [os.path.join(cur, x) for x in names if x.lower().endswith(('.h', '.cpp', '.inl'))]
        else:
            files.append(p)
    total = 0
    for f in sorted(files):
        with open(f, encoding='latin-1', newline='') as fh:
            text = fh.read()
        out, n = convert(text)
        if n:
            total += n
            print(f'{f}: {n}')
            if not check:
                with open(f, 'w', encoding='latin-1', newline='') as fh:
                    fh.write(out)
    print(f'{total} wide literals')


if __name__ == '__main__':
    main(sys.argv)
