#!/usr/bin/env python3
"""Marks functions as XMP_VIRTUAL (virtual in XMP, no slot in the retail game's table of the class) in every
hand-written header: xmp-virtual.py <function name>... Declarations that say "virtual <type> <name>(" get the
macro in place of "virtual", in the class that introduces the function and in those that redefine it."""
import glob, os, re, sys

repo = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
names = sys.argv[1:]
if not names:
    sys.exit(__doc__)
pat = re.compile(r'\bvirtual(\s+[\w:\*&<> ]+?[\s\*&])(' + '|'.join(map(re.escape, names)) + r')(\s*\()')
total = 0
for f in sorted(glob.glob(os.path.join(repo, 'Source', '*', 'Inc', '*.h')) + glob.glob(os.path.join(repo, 'Source', '*', 'Inc', 'Retail', '*.h'))):
    if os.path.basename(f).endswith('Classes.h'):
        continue
    s = open(f, encoding='latin-1', newline='').read()
    t, k = pat.subn(r'XMP_VIRTUAL\1\2\3', s)
    if k:
        open(f, 'w', encoding='latin-1', newline='').write(t)
        print(f'{os.path.relpath(f, repo)}: {k}')
        total += k
print(total, 'declarations')
