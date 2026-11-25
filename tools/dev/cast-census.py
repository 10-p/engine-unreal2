#!/usr/bin/env python3
"""Pointer-width cast census of a CMake build tree: every engine source of its compile_commands.json (Source/, not
the fetched libraries) compiled again syntax-only, every diagnostic that a pointer does not fit an integer counted
as an error, one line per site.

  cast-census.py <build dir> <out prefix> [gcc|clang] [--jobs N] [--only REGEX]

gcc (default): the build's own commands (GCC with -fpermissive, under which a pointer cast to a narrower integer is
only a warning, "loses precision") with -fsyntax-only; counted: those warnings, -Wint-to-pointer-cast and every
error. clang: the same commands with clang, which refuses such a cast outright, given the leniency the Android
build gives the NDK's clang; every error counted. A 64-bit tree (cmake --preset native64) is the one to census;
0 sites is the gate. Writes <out prefix>.txt (the sites) and <out prefix>.log (every file's diagnostics).
"""
import argparse, collections, concurrent.futures, json, os, re, shlex, subprocess

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')) + os.sep
WIDTH = re.compile(r'^([^:\n]+):(\d+):\d+: (?:warning|error): (.*(?:loses precision|int-to-pointer-cast|'
                   r'pointer-to-int-cast|to smaller (?:integer )?type).*)$', re.M)
ERROR = re.compile(r'^([^:\n]+):(\d+):\d+: (?:fatal )?error: (.*)$', re.M)
CLANG_LENIENCY = ['-fdelayed-template-parsing', '-Wno-writable-strings', '-Wno-reserved-user-defined-literal',
                  '-Wno-incompatible-pointer-types', '-Wno-register', '-ferror-limit=0', '-w']


def commands(build, mode, only):
    out = []
    for c in json.load(open(os.path.join(build, 'compile_commands.json'))):
        f = c['file']
        rel = f[len(REPO):] if f.startswith(REPO) else None
        if not rel or not rel.startswith('Source/') or (only and not re.search(only, rel)):
            continue
        a = shlex.split(c['command']) if 'command' in c else list(c['arguments'])
        b, i = [], 0
        while i < len(a):
            if a[i] == '-o':
                i += 2
                continue
            if a[i] != '-c':
                b.append(a[i])
            i += 1
        if mode == 'clang':
            b[0] = 'clang++' if b[0].endswith('++') else 'clang'
            b = [x for x in b if x not in ('-fno-lifetime-dse', '-fexcess-precision=standard', '-pipe')]
            b += CLANG_LENIENCY
        out.append((rel, c.get('directory', build), b + ['-fsyntax-only']))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('build')
    ap.add_argument('out')
    ap.add_argument('mode', nargs='?', default='gcc', choices=['gcc', 'clang'])
    ap.add_argument('--jobs', type=int, default=4)
    ap.add_argument('--only', help='only the sources whose path (from the repository) matches')
    o = ap.parse_args()
    work = commands(o.build, o.mode, o.only)

    def run(w):
        rel, d, b = w
        r = subprocess.run(['nice', '-n', '19'] + b, cwd=d, capture_output=True, text=True, errors='replace')
        return rel, r.returncode, r.stderr

    sites = collections.defaultdict(set)
    failing = 0
    with concurrent.futures.ThreadPoolExecutor(o.jobs) as ex, open(o.out + '.log', 'w') as log:
        for rel, rc, err in ex.map(run, work):
            log.write(f'==== {rel} rc={rc}\n{err}\n')
            hits = [(m.group(1), m.group(2), m.group(3)) for m in WIDTH.finditer(err)]
            hits += [(m.group(1), m.group(2), m.group(3)) for m in ERROR.finditer(err)]
            failing += 1 if (rc or hits) else 0
            for fl, ln, msg in hits:
                fl = os.path.normpath(os.path.join(o.build, fl))
                sites[(fl[len(REPO):] if fl.startswith(REPO) else fl, int(ln))].add(msg[:160])
    with open(o.out + '.txt', 'w') as s:
        s.write(f'{o.mode}: files {len(work)}  with a diagnostic {failing}  sites {len(sites)}\n')
        for (fl, ln), msgs in sorted(sites.items()):
            for m in sorted(msgs):
                s.write(f'{fl}:{ln}: {m}\n')
    print(open(o.out + '.txt').read(), end='')
    return 1 if sites else 0


if __name__ == '__main__':
    raise SystemExit(main())
