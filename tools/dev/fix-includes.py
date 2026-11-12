#!/usr/bin/env python3
"""Makes #include directives portable: backslashes become slashes and the spelling of each path follows the
file on disk (the sources were written on a case-insensitive file system).
usage: fix-includes.py [--check] <dir>...   (searches the whole repo's Source/ and Thirdparty/ for targets)"""
import os
import re
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
INC = re.compile(r'^(\s*#\s*include\s*)(["<])([^">]+)([">])', re.M)

# every directory, keyed by lower-case path
dirs = {}
files_by_name = {}
for root in ("Source", "Thirdparty"):
    for cur, dnames, fnames in os.walk(os.path.join(REPO, root)):
        dirs[cur.lower()] = cur
        for f in fnames:
            files_by_name.setdefault(f.lower(), []).append(os.path.join(cur, f))


def real_case(path):
    """The on-disk spelling of an existing path given in any case, or None."""
    parts = os.path.normpath(path).split(os.sep)
    cur = os.sep
    for part in parts[1:]:
        try:
            names = os.listdir(cur)
        except OSError:
            return None
        hit = [n for n in names if n.lower() == part.lower()]
        if not hit:
            return None
        cur = os.path.join(cur, part if part in names else hit[0])
    return cur


def fix(path, check):
    with open(path, encoding="latin-1", newline="") as f:
        text = f.read()
    here = os.path.dirname(path)
    changed = []

    def repl(m):
        inc = m.group(3)
        new = inc.replace("\\", "/")
        if m.group(2) == '"' or "/" in new or new.lower() in files_by_name:
            # relative to the including file first
            cand = real_case(os.path.join(here, new))
            if cand and os.path.isfile(cand):
                rel = os.path.relpath(cand, here).replace(os.sep, "/")
                # keep the author's leading ../ structure, only correct the spelling
                if rel.lower() == os.path.normpath(new).replace(os.sep, "/").lower():
                    new = rel
            else:
                # found through an include directory: correct the spelling of the tail that matches a file
                base = new.split("/")[-1].lower()
                for full in files_by_name.get(base, []):
                    tail = full.replace(os.sep, "/")
                    if tail.lower().endswith("/" + new.lower().lstrip("./")) or "/" not in new:
                        k = len(new.lstrip("./")) if "/" in new else len(base)
                        fixed = tail[-k:]
                        prefix = new[:len(new) - k]
                        new = prefix + fixed
                        break
        if new != inc:
            changed.append((inc, new))
        return m.group(1) + m.group(2) + new + m.group(4)

    out = INC.sub(repl, text)
    if changed and not check:
        with open(path, "w", encoding="latin-1", newline="") as f:
            f.write(out)
    return changed


def main(argv):
    check = "--check" in argv
    total = 0
    for d in [a for a in argv[1:] if a != "--check"]:
        for cur, _, names in os.walk(d):
            for n in sorted(names):
                if n.lower().endswith((".h", ".cpp", ".c", ".inl", ".hpp")):
                    ch = fix(os.path.join(cur, n), check)
                    total += len(ch)
                    for a, b in ch:
                        print(f"{os.path.join(cur, n)}: {a} -> {b}")
    print(f"{total} includes fixed")


if __name__ == "__main__":
    main(sys.argv)
