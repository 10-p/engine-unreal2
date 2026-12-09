#!/usr/bin/env python3
"""The cooker: the game files our patch sets change, made from the player's own retail Unreal II.

  tools/cook/cook.py --game <retail game folder> --ucc <native build dir with ucc-bin> --out <dir>
                     [--patches <dir>] [--sets <name,...>]

Each patch set (patches/<set>/, patches/README.md) holds unified diffs against the retail files:
  <set>/<Package>/<Class>.uc.diff   a class of System/<Package>.u, against its text as `ucc-bin batchexport` writes it
  <set>/<path>.diff                 any other text file of the game folder (UIScripts/U2Menus.ui, System/U2Menus.int)
The sets apply in patches/sets.txt order, each diff exactly (a context line that does not match stops the cook).
A package whose classes changed is recompiled in place by `ucc-bin Editor.ScriptPatch` (its textures, sounds and
every other object stay the shipped ones), in the game's build order, each with the cooked ones before it in place;
a text file is written with the retail file's line ends.

<out> gets the changed files at their game paths and cooked.json, the list
[{assetPath, path, size, sha256}] that the web artifact's meta.json `scripts` takes (tools/web/emit-artifact-meta.mjs
--scripts=<out>, the web build's -DU2_COOKED); a native game folder takes them by copying them over its own files.
The game folder is only read: ucc-bin runs in a run tree under <out>/.run (links to the game's files, copied inis).
"""
import argparse, hashlib, json, os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
CONTENT = ['Dialog', 'Help', 'Maps', 'Meshes', 'Music', 'Prefabs', 'Scripts', 'Sounds', 'StaticMeshes', 'UIScripts',
           'Voice', 'textures']


def die(msg):
    sys.exit('cook: ' + msg)


def read_text(path):
    data = open(path, 'rb').read().decode('latin-1')
    return data.replace('\r\n', '\n'), '\r\n' in data


def write_text(path, text, crlf):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'wb').write((text.replace('\n', '\r\n') if crlf else text).encode('latin-1'))


def apply_diff(text, diff, name):
    """Applies a unified diff exactly: every context and removed line must match where its hunk says (or, when the
    file moved, at one other place)."""
    lines = text.split('\n')
    out, pos = [], 0
    hunks = re.split(r'^(?=@@ )', diff.replace('\r\n', '\n'), flags=re.M)[1:]
    if not hunks:
        die(f'{name}: no hunks')
    for hunk in hunks:
        head, *body = hunk.rstrip('\n').split('\n')
        m = re.match(r'@@ -(\d+)(?:,\d+)? \+\d+(?:,\d+)? @@', head)
        if not m:
            die(f'{name}: bad hunk header {head!r}')
        old = [l[1:] for l in body if l[:1] in (' ', '-')]
        new = [l[1:] for l in body if l[:1] in (' ', '+')]
        want = max(int(m.group(1)) - 1, 0)
        at = [i for i in range(pos, len(lines) - len(old) + 1) if lines[i:i + len(old)] == old]
        if not at:
            die(f'{name}: hunk {head} does not match the retail file')
        start = want if want in at else at[0]
        if want not in at and len(at) > 1:
            die(f'{name}: hunk {head} matches at {len(at)} places')
        out += lines[pos:start] + new
        pos = start + len(old)
    return '\n'.join(out + lines[pos:])


def run_tree(game, build, root):
    """A run tree for ucc-bin: the game's content folders and System files linked (not its logs), its inis copied."""
    if os.path.exists(root):
        shutil.rmtree(root)
    system = os.path.join(root, 'System')
    os.makedirs(system)
    for d in CONTENT:
        if os.path.isdir(os.path.join(game, d)):
            os.symlink(os.path.join(game, d), os.path.join(root, d))
    os.symlink(os.path.join(game, 'textures'), os.path.join(root, 'Textures'))
    for f in os.listdir(os.path.join(game, 'System')):
        src = os.path.join(game, 'System', f)
        if f.lower().endswith('.ini'):
            shutil.copy(src, os.path.join(system, f))
        elif not f.lower().endswith('.log'):        # (the engine writes its logs; System/ParticleRes is a folder)
            os.symlink(src, os.path.join(system, f))
    shutil.copy(os.path.join(build, 'ucc-bin'), os.path.join(system, 'ucc-bin'))
    return system


def ucc(system, args, log):
    os.makedirs(os.path.dirname(log), exist_ok=True)
    with open(log, 'w') as f:
        rc = subprocess.call(['./ucc-bin'] + args, cwd=system, stdout=f, stderr=subprocess.STDOUT)
    if rc:
        die(f'ucc-bin {" ".join(args)} failed (rc {rc}), see {log}')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--game', required=True, help='the retail game folder (System, Maps, ...)')
    ap.add_argument('--ucc', required=True, help='the native build folder that has ucc-bin')
    ap.add_argument('--out', required=True)
    ap.add_argument('--patches', default=os.path.join(REPO, 'patches'))
    ap.add_argument('--sets', help='only these sets (comma separated), in sets.txt order')
    a = ap.parse_args()
    game, out = os.path.abspath(a.game), os.path.abspath(a.out)
    if not os.path.isfile(os.path.join(game, 'System', 'U2.u')):
        die(f'{game} is not an Unreal II game folder (no System/U2.u)')
    if not os.path.isfile(os.path.join(a.ucc, 'ucc-bin')):
        die(f'no ucc-bin in {a.ucc}: build the UCC target first')
    sets = [l.split('#')[0].strip() for l in open(os.path.join(a.patches, 'sets.txt'))]
    sets = [s for s in sets if s]
    if a.sets:
        only = a.sets.split(',')
        unknown = set(only) - set(sets)
        if unknown:
            die(f'no such sets: {", ".join(sorted(unknown))}')
        sets = [s for s in sets if s in only]

    system = run_tree(game, os.path.abspath(a.ucc), os.path.join(out, '.run'))
    work = os.path.join(out, '.run', 'cook')
    texts = {}      # game path or (package, class) -> [text, crlf]
    for s in sets:
        base = os.path.join(a.patches, s)
        for dirpath, _, files in os.walk(base):
            for f in sorted(files):
                if not f.endswith('.diff'):
                    continue
                rel = os.path.relpath(os.path.join(dirpath, f), base)[:-len('.diff')].replace(os.sep, '/')
                parts = rel.split('/')
                if len(parts) == 2 and parts[1].endswith('.uc') and parts[0] not in CONTENT + ['System']:
                    key = (parts[0], parts[1][:-3])
                    if key not in texts:
                        exported = os.path.join(work, 'export', parts[0])
                        if not os.path.isdir(exported):
                            ucc(system, ['batchexport', f'{parts[0]}.u', 'class', 'uc', exported],
                                os.path.join(work, f'export-{parts[0]}.log'))
                        src = os.path.join(exported, parts[1])
                        if not os.path.isfile(src):
                            die(f'{s}/{rel}: {parts[0]}.u has no class {key[1]}')
                        texts[key] = list(read_text(src))
                else:
                    key = rel
                    if key not in texts:
                        src = os.path.join(game, rel)
                        if not os.path.isfile(src):
                            die(f'{s}/{rel}: the game folder has no {rel}')
                        texts[key] = list(read_text(src))
                texts[key][0] = apply_diff(texts[key][0], open(os.path.join(dirpath, f), encoding='latin-1').read(),
                                           f'{s}/{rel}.diff')
                print(f'applied {s}/{rel}.diff')

    # The packages in the order the game builds them ([Editor.EditorEngine] EditPackages), each compiled with the
    # cooked ones before it in place of the shipped files (a patch of U2 may name what a patch of Engine adds).
    order = re.findall(r'(?im)^EditPackages=(\w+)', open(os.path.join(game, 'System', 'Default.ini'), encoding='latin-1').read())
    patched = {k[0] for k in texts if isinstance(k, tuple)}
    packages = [p for p in order if p in patched] + sorted(patched - set(order))
    cooked = []
    for pkg in packages:
        classes = os.path.join(work, 'patched', pkg)
        for key, (text, crlf) in texts.items():
            if isinstance(key, tuple) and key[0] == pkg:
                write_text(os.path.join(classes, key[1] + '.uc'), text, crlf)
        target = os.path.join(out, 'System', pkg + '.u')
        os.makedirs(os.path.dirname(target), exist_ok=True)
        ucc(system, ['Editor.ScriptPatch', pkg, classes, target], os.path.join(work, f'compile-{pkg}.log'))
        os.remove(os.path.join(system, pkg + '.u'))
        shutil.copy(target, os.path.join(system, pkg + '.u'))
        cooked.append(f'System/{pkg}.u')
        print(f'compiled System/{pkg}.u')
    for key, (text, crlf) in texts.items():
        if isinstance(key, str):
            write_text(os.path.join(out, key), text, crlf)
            cooked.append(key)
            print(f'wrote {key}')

    listing = []
    for rel in sorted(cooked):
        data = open(os.path.join(out, rel), 'rb').read()
        listing.append({'assetPath': rel, 'path': rel, 'size': len(data),
                        'sha256': 'sha256-' + hashlib.sha256(data).hexdigest()})
    # cooked.json is the web build's link input: rewritten only when the cook made other files.
    listed = json.dumps({'sets': sets, 'files': listing}, indent=2)
    path = os.path.join(out, 'cooked.json')
    if not os.path.isfile(path) or open(path).read() != listed:
        open(path, 'w').write(listed)
    print(f'cooked {len(listing)} file(s) into {out} (sets: {", ".join(sets)})')


if __name__ == '__main__':
    main()
