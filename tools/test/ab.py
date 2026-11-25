#!/usr/bin/env python3
"""A/B run: the same repeatable test run (-TESTRUN, Source/Engine/Inc/UnLaunchTest.h) on two builds, then a
comparison of their logs and of the screenshots they took at the same ticks.

  ab.py <out dir> <map> --a <System dir>:<program> --b <System dir>:<program>
        [--shots 60,150,300] [--exit 310] [--args "..."] [--exec "<tick>:<console command>"]
        [--max-diff 0.02] [--keep]

Each side runs through xrun.sh (a private display drawn by the GPU, or Xvfb with U2_DISPLAY=soft; no sound device; a .exe under wine).
<out dir> gets, per shot, A, B and their difference side by side (shot-<tick>.png), both logs, and report.json.

A shot's difference is measured on both pictures reduced four times (a renderer's own edge and filter choices
average out, a missing or misplaced object does not): the mean absolute difference of the color channels, 0 to 1.
The run fails (exit 1) when a shot is missing, a side did not reach its exit tick, a shot's difference is above
--max-diff, or the two sides end on different random numbers ("rand[...]" at the exit tick: equal when both
sides drew the same count of random numbers by then). --any-rand drops that last check (a side built without the test run's
generator, or a comparison across game versions).
"""
import argparse, json, os, re, shutil, subprocess, sys
from PIL import Image, ImageChops, ImageStat

HERE = os.path.dirname(os.path.abspath(__file__))


def run_side(name, spec, map_name, shots, exit_tick, extra, exec_cmd, out):
    system, prog = spec.rsplit(':', 1)
    system = os.path.abspath(system)
    for f in os.listdir(system):                       # the shots of earlier runs
        if re.fullmatch(r'Shot\d+\.bmp', f):
            os.remove(os.path.join(system, f))
    # -nosound: a sound's end is reported in real time, and script that waits for it then runs at another tick.
    args = [map_name, '-windowed', '-nosound', '-TESTRUN', f'-TESTEXIT={exit_tick}', '-TESTSHOTS=' + ','.join(map(str, shots))]
    args += extra
    if exec_cmd:
        args.append('-TESTEXEC=' + exec_cmd)           # last: the command runs to the end of the line
    limit = str(120 + exit_tick)
    code = subprocess.call([os.path.join(HERE, 'xrun.sh'), system, limit, prog] + args)
    stem = os.path.splitext(prog)[0]
    stem = stem[:-4] if stem.endswith('-bin') else stem
    log = next((os.path.join(system, f) for f in os.listdir(system) if f.lower() == stem.lower() + '.log'), None)
    text = open(log, errors='replace').read() if log else ''
    if log:
        shutil.copy(log, os.path.join(out, f'{name}.log'))
    side = {'spec': spec, 'exit_code': code, 'log': bool(log)}
    m = re.search(r'TestRun: tick (\d+) exit rand\[(-?\d+)\]', text)
    side['exit_tick'] = int(m.group(1)) if m else None
    side['rand'] = int(m.group(2)) if m else None
    side['critical'] = re.findall(r'^Critical: (.*)$', text, re.M)[:5]
    side['shots'] = {}
    files = sorted(f for f in os.listdir(system) if re.fullmatch(r'Shot\d+\.bmp', f))
    for tick, f in zip(shots, files):
        png = os.path.join(out, f'{name}-{tick}.png')
        Image.open(os.path.join(system, f)).convert('RGB').save(png)
        side['shots'][tick] = png
    return side


def compare(a_png, b_png, out_png):
    a, b = Image.open(a_png), Image.open(b_png)
    if a.size != b.size:
        return {'error': f'sizes differ: {a.size} and {b.size}'}
    small = (max(1, a.width // 4), max(1, a.height // 4))
    diff_small = ImageChops.difference(a.resize(small, Image.BOX), b.resize(small, Image.BOX))
    mean = sum(ImageStat.Stat(diff_small).mean) / 3 / 255
    diff = ImageChops.difference(a, b)
    exact = sum(ImageStat.Stat(diff).mean) / 3 / 255
    # Pixels whose largest channel difference is above 32 of 255.
    far = sum(diff.convert('L').point(lambda v: 255 if v > 32 else 0).histogram()[255:]) / (a.width * a.height)
    sheet = Image.new('RGB', (a.width * 3, a.height))
    sheet.paste(a, (0, 0)); sheet.paste(b, (a.width, 0))
    sheet.paste(diff.point(lambda v: min(255, v * 4)), (a.width * 2, 0))
    sheet.save(out_png)
    return {'diff': round(mean, 5), 'diff_full_size': round(exact, 5), 'far_pixels': round(far, 5), 'sheet': out_png}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('out'); ap.add_argument('map')
    ap.add_argument('--a', required=True); ap.add_argument('--b', required=True)
    ap.add_argument('--shots', default='60,150,300'); ap.add_argument('--exit', type=int, default=310)
    ap.add_argument('--args', default=''); ap.add_argument('--exec', default='')
    ap.add_argument('--max-diff', type=float, default=0.02)
    ap.add_argument('--any-rand', action='store_true')
    o = ap.parse_args()
    shots = [int(s) for s in o.shots.split(',')]
    os.makedirs(o.out, exist_ok=True)
    report = {'map': o.map, 'shots': {}, 'ok': True, 'problems': []}
    for name, spec in (('a', o.a), ('b', o.b)):
        report[name] = run_side(name, spec, o.map, shots, o.exit, o.args.split(), o.exec, o.out)
        s = report[name]
        if s['exit_tick'] != o.exit:
            report['problems'].append(f'{name} did not reach tick {o.exit} (exit code {s["exit_code"]}; {s["critical"]})')
    for tick in shots:
        a, b = report['a']['shots'].get(tick), report['b']['shots'].get(tick)
        if not a or not b:
            report['problems'].append(f'shot {tick} missing on {"a" if not a else "b"}')
            continue
        r = compare(a, b, os.path.join(o.out, f'shot-{tick}.png'))
        report['shots'][tick] = r
        if 'error' in r or r['diff'] > o.max_diff:
            report['problems'].append(f'shot {tick}: {r.get("error") or "difference %.4f above %.4f" % (r["diff"], o.max_diff)}')
    report['same_rand'] = report['a']['rand'] is not None and report['a']['rand'] == report['b']['rand']
    if not report['same_rand'] and not o.any_rand:
        report['problems'].append(f'the simulations differ: rand at exit {report["a"]["rand"]} and {report["b"]["rand"]}')
    report['ok'] = not report['problems']
    json.dump(report, open(os.path.join(o.out, 'report.json'), 'w'), indent=1)
    for tick, r in report['shots'].items():
        print(f'shot {tick}: ' + (r.get('error') or f'diff {r["diff"]:.4f}  full-size {r["diff_full_size"]:.4f}  far pixels {r["far_pixels"]:.2%}'))
    print(f'rand at exit: a {report["a"]["rand"]}  b {report["b"]["rand"]}  ({"same" if report["same_rand"] else "different"})')
    for p in report['problems']:
        print('PROBLEM:', p)
    print('OK' if report['ok'] else 'FAILED', '-', os.path.join(o.out, 'report.json'))
    sys.exit(0 if report['ok'] else 1)


if __name__ == '__main__':
    main()
