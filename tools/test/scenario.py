#!/usr/bin/env python3
"""Drives a game through a scripted session: starts it on a private display (a .exe under wine), then
follows a scenario of waits, key presses, mouse actions and screenshots, and stops it.

  scenario.py <System dir> <program> <out dir> <scenario file | -> [-- program args...]

Scenario lines (blank lines and # comments are skipped):
  wait <seconds>             let the game run
  waitlog <seconds> <text>   wait until the game's log contains <text>, at most <seconds> (fails the run if not)
  waitexit <seconds>         wait until the game has ended by itself, at most <seconds> (then it is stopped)
  shot <name>                screenshot of the display to <out dir>/<name>.png
  key <name> [name...]       press and release keys (xdotool names: Escape, Return, Up, Down, space, w, F1 ...)
  keydown <name> / keyup <name>
  move <x> <y>               mouse to a position of the display
  rel <dx> <dy>              relative mouse motion (mouse look)
  click [button]             mouse button (1 left, 3 right)
  type <text>                type text

<out dir> also gets the game's log (game.log) and its console output. WINEPREFIX defaults to
<work folder>/.cache/wine; SCENARIO_SIZE (default 1024x768) is the display's size. The display is drawn by the
GPU (a rootful Xwayland) unless U2_DISPLAY=soft asks for Xvfb (see private-display.sh). Exit 1 when a waitlog fails
or the game ends before the scenario does.
"""
import glob, os, shutil, signal, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    a = sys.argv[1:]
    extra = []
    if '--' in a:
        i = a.index('--'); a, extra = a[:i], a[i + 1:]
    if len(a) != 4:
        sys.exit(__doc__)
    system, prog, out, scen = os.path.abspath(a[0]), a[1], os.path.abspath(a[2]), a[3]
    steps = [l.strip() for l in (sys.stdin if scen == '-' else open(scen)) if l.strip() and not l.strip().startswith('#')]
    os.makedirs(out, exist_ok=True)
    env = dict(os.environ)
    env.setdefault('WINEPREFIX', os.path.abspath(os.path.join(HERE, '..', '..', '..', '.cache', 'wine')))
    env.setdefault('WINEDEBUG', '-all')
    env.setdefault('ALSOFT_DRIVERS', 'null')
    # The private display: on the GPU (Xwayland) unless U2_DISPLAY=soft (Xvfb, software GL); private-display.sh.
    display_sh = os.path.join(HERE, 'private-display.sh')
    if subprocess.check_output([display_sh, '--mode'], text=True).strip() == 'soft':
        env['LIBGL_ALWAYS_SOFTWARE'] = '1'
    size = os.environ.get('SCENARIO_SIZE', '1024x768')
    disp = ':%d' % (500 + os.getpid() % 400)
    env['DISPLAY'] = disp
    xvfb = subprocess.Popen([display_sh, disp, size], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(20):
        if os.path.exists('/tmp/.X11-unix/X' + disp[1:]):
            break
        time.sleep(0.25)
    time.sleep(0.5)
    stem = os.path.splitext(prog)[0]
    stem = stem[:-4] if stem.endswith('-bin') else stem
    for old in glob.glob(os.path.join(system, '*.log')):
        if os.path.basename(old).lower() == stem.lower() + '.log':
            os.remove(old)
    cmd = (['wine', prog] if prog.lower().endswith('.exe') else ['./' + prog]) + extra
    game = subprocess.Popen(cmd, cwd=system, env=env, stdout=open(os.path.join(out, 'console.txt'), 'w'),
                            stderr=subprocess.STDOUT, start_new_session=True)

    def log_text():
        for f in glob.glob(os.path.join(system, '*.log')):
            if os.path.basename(f).lower() == stem.lower() + '.log':
                return open(f, errors='replace').read()
        return ''

    def xdo(*args):
        subprocess.call(['xdotool'] + list(args), env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    ok = True
    try:
        for step in steps:
            op, _, arg = step.partition(' ')
            if op == 'waitexit':
                end = time.time() + float(arg)
                while game.poll() is None and time.time() < end:
                    time.sleep(0.5)
                continue
            if game.poll() is not None:
                print(f'scenario: the game ended before "{step}"'); ok = False; break
            if op == 'wait':
                time.sleep(float(arg))
            elif op == 'waitlog':
                secs, _, text = arg.partition(' ')
                end = time.time() + float(secs)
                while text not in log_text():
                    if time.time() > end or game.poll() is not None:
                        print(f'scenario: "{text}" did not appear in the log within {secs} s'); ok = False; break
                    time.sleep(0.5)
                if not ok:
                    break
            elif op == 'shot':
                subprocess.call(['ffmpeg', '-loglevel', 'error', '-y', '-f', 'x11grab', '-video_size', size, '-i', disp,
                                 '-frames:v', '1', os.path.join(out, arg + '.png')], env=env)
            elif op == 'key':
                for k in arg.split():
                    xdo('key', k); time.sleep(0.15)
            elif op in ('keydown', 'keyup'):
                xdo(op, arg)
            elif op == 'move':
                xdo('mousemove', *arg.split())
            elif op == 'rel':
                xdo('mousemove_relative', '--', *arg.split())
            elif op == 'click':
                xdo('click', arg or '1')
            elif op == 'type':
                xdo('type', '--delay', '60', arg)
            else:
                print(f'scenario: unknown step "{step}"'); ok = False; break
    finally:
        text = log_text()
        open(os.path.join(out, 'game.log'), 'w').write(text)
        if game.poll() is None:
            if prog.lower().endswith('.exe'):
                subprocess.call(['wine', 'taskkill', '/IM', os.path.basename(prog)], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                time.sleep(4)
                # (wineserver is not on every PATH: wineboot ends the session too.)
                subprocess.call(['wine', 'wineboot', '-k'], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            try:
                os.killpg(game.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
        # A game that hangs on its way out (after its log's last line) ignores SIGTERM: kill what is left.
        try:
            game.wait(timeout=15)
        except subprocess.TimeoutExpired:
            pass
        try:
            os.killpg(game.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        xvfb.terminate()
        open(os.path.join(out, 'game.log'), 'w').write(log_text() or text)
    print('scenario:', 'done' if ok else 'FAILED', '-', out)
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
