#!/usr/bin/env python3
"""Resolves every zdiff3 merge conflict in the given files to the XMP side (the text between the
`<<<<<<<` and `|||||||` markers) and reports how many it resolved."""
import sys

total = 0
for path in sys.argv[1:]:
    with open(path, "rb") as f:
        lines = f.read().split(b"\n")
    out = []
    state = 0
    n = 0
    for l in lines:
        if state == 0 and l.startswith(b"<<<<<<< "):
            state = 1
            n += 1
        elif state == 1 and (l.startswith(b"||||||| ") or l == b"======="):
            state = 2
        elif state == 2 and l.startswith(b">>>>>>> "):
            state = 0
        elif state in (0, 1):
            out.append(l)
    if n:
        with open(path, "wb") as f:
            f.write(b"\n".join(out))
        print(f"{path}: {n} conflicts resolved to xmp")
        total += n
print(f"{total} conflicts resolved")
