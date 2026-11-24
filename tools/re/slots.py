#!/usr/bin/env python3
"""A class's virtual function table in a stock DLL, slot by slot, with every function of the class itself that the
slot can be (the linker folds functions of identical code into one, so a slot may answer to several names), each
with its full signature. This is what a class's virtual declarations are written from.

  slots.py <dll> <Class or Class:Base> [first slot]
"""
import sys, re, subprocess
import os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'msvcabi'))
import vtables
dll, key = sys.argv[1], sys.argv[2]
start = int(sys.argv[3]) if len(sys.argv)>3 else 0
t = vtables.tables(dll)[key]
cls = key.split(':')[0]
allnames = sorted({n for s in t for n in s})
r = subprocess.run(['llvm-undname','--no-calling-convention','--no-access-specifier','--no-member-type']+allnames,capture_output=True,text=True).stdout.split('\n')
dem = {}
cur=None
for line in r:
    if line in allnames: cur=line
    elif cur and line.strip(): dem[cur]=line.strip().replace('class ','').replace('struct ','').replace('enum ',''); cur=None
for i,s in enumerate(t):
    if i<start: continue
    own = sorted(n for n in s if f'@{cls}@@' in n)
    oth = sorted(n for n in s if f'@{cls}@@' not in n)
    names = [dem.get(n,n) for n in own] or ['(%d other: %s)'%(len(oth), dem.get(oth[0],oth[0])[:60]) if oth else '?']
    print(f'{i:3} ' + '  ||  '.join(names))
