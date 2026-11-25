#!/usr/bin/env python3
"""Compares two runs of a scenario (tools/test/scenario.py) picture by picture.

  goals-compare.py <reference run dir> <run dir> [--max-diff 8] [--sheet out.png]

Prints, for every picture of the reference run, the mean difference in percent and the share of pixels that
differ visibly. --sheet writes both runs side by side (reference on top). Exit 1 when a picture is missing or
differs by more than --max-diff percent on average. The scenarios run in real time, so two runs of the same
game differ a little wherever something moves: the limit is a ceiling for "the same scene", not for equality.
"""
import glob, os, sys
from PIL import Image, ImageChops


def main():
    a = sys.argv[1:]
    limit, sheet = 8.0, None
    if '--max-diff' in a:
        i = a.index('--max-diff'); limit = float(a[i + 1]); del a[i:i + 2]
    if '--sheet' in a:
        i = a.index('--sheet'); sheet = a[i + 1]; del a[i:i + 2]
    if len(a) != 2:
        sys.exit(__doc__)
    ref, run = a
    names = sorted(os.path.basename(f) for f in glob.glob(os.path.join(ref, '*.png')))
    if not names:
        sys.exit(f'no pictures in {ref}')
    bad, tiles = 0, []
    for n in names:
        p = os.path.join(run, n)
        if not os.path.exists(p):
            print(f'{n[:-4]:24} MISSING'); bad += 1; continue
        x, y = Image.open(os.path.join(ref, n)).convert('RGB'), Image.open(p).convert('RGB')
        if x.size != y.size:
            print(f'{n[:-4]:24} sizes differ'); bad += 1; continue
        h = ImageChops.difference(x, y).convert('L').histogram(); tot = sum(h)
        mean = sum(i * c for i, c in enumerate(h)) / tot / 255 * 100
        over = mean > limit
        note = ''
        # A picture taken after scripted movement ("...-after", with a "...-before" beside it) depends on how
        # far the player got in real time, which a busy machine changes. It passes at up to twice the limit
        # when the run's own view moved as much as the reference's did (at least half of the reference's
        # before/after difference): the same place reached, control gained.
        before = n.replace('-after', '-before')
        if over and '-after' in n and all(os.path.exists(os.path.join(d, before)) for d in (ref, run)):
            def moved(d):
                hh = ImageChops.difference(Image.open(os.path.join(d, before)).convert('RGB'),
                                           Image.open(os.path.join(d, n)).convert('RGB')).convert('L').histogram()
                return sum(i * c for i, c in enumerate(hh)) / sum(hh) / 255 * 100
            mref, mrun = moved(ref), moved(run)
            if mean <= 2 * limit and mrun >= mref / 2:
                over = False
            note = f'   (view moved {mrun:.1f}%, reference {mref:.1f}%: ' + ('accepted)' if not over else 'not accepted)')
        bad += over
        print(f'{n[:-4]:24} mean difference {mean:5.2f}%   visibly different pixels {sum(h[17:]) / tot * 100:5.1f}%' + ('   OVER THE LIMIT' if over else '') + note)
        tiles.append((x, y))
    if sheet and tiles:
        w, h = 512, 512 * tiles[0][0].size[1] // tiles[0][0].size[0]
        m = Image.new('RGB', (w * len(tiles), h * 2))
        for i, (x, y) in enumerate(tiles):
            m.paste(x.resize((w, h)), (i * w, 0)); m.paste(y.resize((w, h)), (i * w, h))
        m.save(sheet)
    print('goals-compare:', 'OK' if not bad else f'FAILED ({bad} pictures)', f'- limit {limit}%')
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
