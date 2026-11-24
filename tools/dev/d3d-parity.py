#!/usr/bin/env python3
"""What Unreal II's Direct3D driver does differently from UT2004's.

OpenGLDrv comes from the UT2004 engine, where it mirrors that engine's D3DDrv. The picture this game was made
for is the one Source/D3DDrv draws, so every place where Source/D3DDrv differs from UT2004's D3DDrv is a place
where OpenGLDrv has to follow Source/D3DDrv. This prints those places: a diff of the two Direct3D drivers with
comments, blank lines and the UT2004 material type hints taken out.

  d3d-parity.py <UT2004 D3DDrv/Src dir> [file.cpp ...] [--function <name>]

<UT2004 D3DDrv/Src dir> is Epic's v3369 drop (the reference is not part of this repository). Without files:
D3DMaterialState.cpp and D3DRenderInterface.cpp. --function limits the output to hunks inside one function
(a name such as SetLight).
"""
import difflib, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
OURS = os.path.join(HERE, '..', '..', 'Source', 'D3DDrv', 'Src')


def normalize(path):
    out, func = [], ''
    for line in open(path, errors='replace').read().replace('\r', '').split('\n'):
        m = re.match(r'^[A-Za-z_][\w \*&<>:]*?FD3D\w+::(\w+)\s*\(', line)
        if m:
            func = m.group(1)
        line = re.sub(r'/\*.*?\*/', '', line)
        line = re.sub(r'//.*$', '', line)
        line = re.sub(r',MT_\w+>', '>', line)
        line = re.sub(r'\s+', ' ', line).strip()
        if line:
            out.append((line, func))
    return out


def main():
    args = sys.argv[1:]
    only = None
    if '--function' in args:
        i = args.index('--function'); only = args[i + 1]; del args[i:i + 2]
    if not args:
        sys.exit(__doc__)
    ref, files = args[0], args[1:] or ['D3DMaterialState.cpp', 'D3DRenderInterface.cpp']
    for f in files:
        a, b = normalize(os.path.join(ref, f)), normalize(os.path.join(OURS, f))
        sm = difflib.SequenceMatcher(None, [x[0] for x in a], [x[0] for x in b], autojunk=False)
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag == 'equal':
                continue
            func = (b[j1][1] if j1 < len(b) else '') or (a[i1][1] if i1 < len(a) else '')
            if only and func != only:
                continue
            print(f'--- {f}: {func or "(file scope)"}')
            for x in a[i1:i2]:
                print('  ut2004  ' + x[0])
            for x in b[j1:j2]:
                print('  u2      ' + x[0])


if __name__ == '__main__':
    main()
