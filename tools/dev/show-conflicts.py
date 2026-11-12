#!/usr/bin/env python3
"""Prints the merge conflicts (zdiff3 style) of the given files: the XMP side, then what the port changed
(a diff of the base section against the port section)."""
import difflib
import sys

for path in sys.argv[1:]:
    lines = open(path, encoding="latin-1").read().split("\n")
    n = 0
    i = 0
    while i < len(lines):
        if lines[i].startswith("<<<<<<< "):
            n += 1
            start = i
            ours, base, theirs = [], [], []
            cur = ours
            i += 1
            while not lines[i].startswith(">>>>>>> "):
                if lines[i].startswith("||||||| "):
                    cur = base
                elif lines[i] == "=======":
                    cur = theirs
                else:
                    cur.append(lines[i])
                i += 1
            print(f"=== {path} #{n} lines {start + 1}-{i + 1}")
            print("--- xmp:")
            for l in ours[:40]:
                print("   " + l[:200])
            if len(ours) > 40:
                print(f"   ... ({len(ours)} lines)")
            print("--- port change (base -> port):")
            shown = 0
            for l in difflib.unified_diff(base, theirs, lineterm="", n=1):
                if l.startswith(("---", "+++")):
                    continue
                print("   " + l[:200])
                shown += 1
                if shown > 60:
                    print("   ...")
                    break
        i += 1
