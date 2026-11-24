#!/usr/bin/env python3
"""Three-way merge of another engine's GCC port onto this tree.

    merge-port.py [--apply] [--pair uc2|uc2head|ut2004|best] <Module> [file...]

For every file of Source/<Module>/{Inc,Src} that also exists in an Epic drop (the base) and in the engine
ported from that drop (theirs), runs `git merge-file` with this tree's file as ours. Without --apply it only
reports, per file and pair, the number of lines the port changed and the conflicts the merge leaves. With
--apply the merged text replaces the file (conflict markers included, for hand resolution); `best` picks, per
file, the pair that leaves the fewest conflicts.

The template folder (the other UE2 ports and Epic's drops, read-only input) is $UE_TEMPLATE: it is not part of
this repository and has no default.
"""
import os
import subprocess
import sys
import tempfile

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
TEMPLATE = os.environ.get("UE_TEMPLATE") or sys.exit("merge-port.py: set UE_TEMPLATE to the folder of the template ports")
PAIRS = {
    # engine-uc2 at its Windows milestone (a469d64: GCC, Emscripten and MinGW, before the 64-bit work),
    # unpacked by `git archive` into .cache/uc2-port-m12.
    "uc2": (os.path.join(TEMPLATE, "epic-sources", "uc2-avaris-2226"),
            os.environ.get("UC2_PORT", os.path.join(REPO, "..", ".cache", "uc2-port-m12", "Source"))),
    # engine-uc2's current tree: the only port of Window, WinDrv and Launch to MinGW.
    "uc2head": (os.path.join(TEMPLATE, "epic-sources", "uc2-avaris-2226"), os.path.join(TEMPLATE, "engine-uc2", "Source")),
    "ut2004": (os.path.join(TEMPLATE, "epic-sources", "ut2004-v3369"), os.path.join(TEMPLATE, "engine-ut2004", "Source")),
}


def find_nocase(root, rel):
    cur = root
    for part in rel.split("/"):
        if not os.path.isdir(cur):
            return None
        hit = None
        for name in os.listdir(cur):
            if name.lower() == part.lower():
                hit = name
                break
        if hit is None:
            return None
        cur = os.path.join(cur, hit)
    return cur


def read_lf(path):
    with open(path, "rb") as f:
        return f.read().replace(b"\r\n", b"\n")


def merge(ours, base, theirs):
    with tempfile.TemporaryDirectory() as tmp:
        paths = []
        for name, data in (("ours", ours), ("base", base), ("theirs", theirs)):
            p = os.path.join(tmp, name)
            with open(p, "wb") as f:
                f.write(data)
            paths.append(p)
        r = subprocess.run(["git", "merge-file", "-p", "--zdiff3", "-L", "xmp", "-L", "base", "-L", "port"] + paths,
                           capture_output=True)
        return r.stdout, max(r.returncode, 0)


def main(argv):
    apply = "--apply" in argv
    argv = [a for a in argv if a != "--apply"]
    pair = "best"
    if "--pair" in argv:
        i = argv.index("--pair")
        pair = argv[i + 1]
        del argv[i:i + 2]
    if len(argv) < 2:
        print(__doc__)
        return 2
    module = argv[1]
    only = set(a.lower() for a in argv[2:])
    total = {"files": 0, "merged": 0, "conflicts": 0}
    for sub in ("Inc", "Src"):
        d = os.path.join(REPO, "Source", module, sub)
        if not os.path.isdir(d):
            continue
        for name in sorted(os.listdir(d)):
            if os.path.splitext(name)[1].lower() not in (".h", ".cpp", ".c", ".inl"):
                continue
            if only and name.lower() not in only:
                continue
            rel = f"{module}/{sub}/{name}"
            ours_path = os.path.join(d, name)
            ours = read_lf(ours_path)
            results = {}
            for key, (base_root, port_root) in PAIRS.items():
                if pair not in ("best", key):
                    continue
                b = find_nocase(base_root, rel)
                t = find_nocase(port_root, rel)
                if not b or not t:
                    continue
                base, theirs = read_lf(b), read_lf(t)
                if base == theirs:
                    results[key] = (ours, 0, 0)
                    continue
                changed = sum(1 for a, b2 in zip(base.split(b"\n"), theirs.split(b"\n")) if a != b2) \
                    + abs(base.count(b"\n") - theirs.count(b"\n"))
                out, conflicts = merge(ours, base, theirs)
                results[key] = (out, conflicts, changed)
            total["files"] += 1
            if not results:
                print(f"{rel:44s} no counterpart")
                continue
            summary = "  ".join(f"{k}: {v[2]} port lines, {v[1]} conflicts" for k, v in results.items())
            best = min(results, key=lambda k: (results[k][1], -results[k][2]))
            print(f"{rel:44s} {summary}  -> {best}")
            total["conflicts"] += results[best][1]
            if apply and results[best][0] != ours:
                with open(ours_path, "wb") as f:
                    f.write(results[best][0])
                total["merged"] += 1
    print(f"{total['files']} files, {total['merged']} rewritten, {total['conflicts']} conflicts with the best pair")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
