// A boot of the assembled Unreal II page in headless Chromium on the GPU (the frontend's E2E launch flags): serves the
// root, opens the launcher, fills the map and engine options, presses Start and records every console line and page
// error until the engine's ready line, a crash or the time limit; then runs the steps and keeps a picture.
//
//   node tools/web/page-boot.cjs
//
//   U2_BOOT_ROOT    the assembled root              (default <frontend>/serve-web-unreal2)
//   U2_BOOT_PORT    the static server's port        (default 24782; a server already there is used)
//   U2_BOOT_MAP     the launcher's map field        (default empty: Entry, then the attract mode)
//   U2_BOOT_OPTS    the engine options field        (default empty)
//   U2_BOOT_SECS    how long to wait for the ready line after Start (default 300)
//   U2_BOOT_READY   the ready line, a regular expression (default a level other than Entry up for play)
//   U2_BOOT_STEPS   once ready, steps divided by ';': wait <s> | key <Name> | exec <command> | shot <name>
//                   | click <x> <y> | moveto <x> <y> (canvas pixels) | rel <dx> <dy> (from the pointer, ten steps)
//                   | mousedown | mouseup | keydown <Name> | keyup <Name> | waitlog <regex> <s>
//                   | dump <path> (a file of the engine's file system, saved beside the log) | ls <dir> (its entries)
//   U2_BOOT_OUT     output folder                   (default <work>/.cache/web-boot)
//   U2_BOOT_VIEWPORT <w>x<h>                        (default 1024x768)
'use strict';
const fs = require('fs');
const path = require('path');
const { spawn } = require('child_process');

const REPO = path.resolve(__dirname, '..', '..');
const W = path.resolve(REPO, '..');
const FE = process.env.U2_FRONTEND || path.join(W, 'unreal-frontend-arch-private');
const ROOT = process.env.U2_BOOT_ROOT || path.join(FE, 'serve-web-unreal2');
const PORT = parseInt(process.env.U2_BOOT_PORT || '24782', 10);
const MAP = process.env.U2_BOOT_MAP || '';
const OPTS = process.env.U2_BOOT_OPTS || '';
const SECS = parseInt(process.env.U2_BOOT_SECS || '300', 10);
const READY = new RegExp(process.env.U2_BOOT_READY || 'Bringing Level (?!Entry\\.)\\S+ up for play');
const STEPS = (process.env.U2_BOOT_STEPS || '').split(';').map((s) => s.trim()).filter(Boolean);
const OUT = process.env.U2_BOOT_OUT || path.join(W, '.cache', 'web-boot');
const [VW, VH] = (process.env.U2_BOOT_VIEWPORT || '1024x768').split('x').map(Number);

const { chromium } = require(path.join(FE, 'node_modules', '@playwright', 'test'));
const { GPU_LAUNCH_ARGS } = require(path.join(FE, 'packages', 'e2e', 'lib', 'gpu.js'));
const { EXPAND_SECTIONS_SEAM } = require(path.join(FE, 'packages', 'e2e', 'lib', 'launcher-sections.js'));

fs.mkdirSync(OUT, { recursive: true });
const stamp = new Date().toISOString().replace(/[-:.]/g, '').slice(0, 15);
const LOG = path.join(OUT, `boot-${stamp}.log`);
const t0 = Date.now();
const seen = [];
const log = (kind, text) => {
    if (kind === 'console' || kind === 'worker' || kind === 'pageerror') seen.push(text);
    fs.appendFileSync(LOG, `+${((Date.now() - t0) / 1000).toFixed(2)}s [${kind}] ${text}\n`);
};
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function waitLine(re, secs) {
    const end = Date.now() + secs * 1000;
    for (let i = 0; Date.now() < end; ) {
        for (; i < seen.length; i++) if (re.test(seen[i])) return seen[i];
        await sleep(250);
    }
    return null;
}

async function serving() {
    try {
        return (await fetch(`http://localhost:${PORT}/ufront-target.json`)).ok;
    } catch {
        return false;
    }
}

(async () => {
    let server = null;
    if (!(await serving())) {
        server = spawn('node', [path.join(FE, 'packages/build/bin/ufront-serve.mjs'), '--root', ROOT, '--port', String(PORT)], {
            stdio: 'ignore',
        });
        for (let i = 0; i < 40 && !(await serving()); i++) await sleep(250);
    }
    const profile = fs.mkdtempSync(path.join(W, '.cache', 'web-boot-profile-'));
    const context = await chromium.launchPersistentContext(profile, {
        // As the E2E launches: the GPU args carry --headless=new, the browser that keeps the pointer unlocked, so
        // moves and clicks reach the menus as the mouse; headless: true is the headless shell, which locks it.
        headless: false,
        args: GPU_LAUNCH_ARGS,
        viewport: { width: VW, height: VH },
    });
    const page = context.pages()[0] || (await context.newPage());
    await page.addInitScript(EXPAND_SECTIONS_SEAM); // the launcher's sections open, so its fields can be filled
    page.on('console', (m) => log('console', m.text()));
    page.on('pageerror', (e) => log('pageerror', String(e && e.stack ? e.stack : e)));
    page.on('worker', (w) => w.on('console', (m) => log('worker', m.text())));
    let status = 'timeout';
    try {
        await page.goto(`http://localhost:${PORT}/`, { waitUntil: 'domcontentloaded', timeout: 60000 });
        await page.locator('#start-btn').waitFor({ state: 'visible', timeout: 120000 });
        if (MAP) await page.fill('#map-input', MAP);
        if (OPTS) {
            const field = page.locator('#engine-options');
            if (!(await field.isVisible().catch(() => false)))
                await page.locator('.p-fieldset-legend').filter({ hasText: 'Advanced' }).first().click();
            await field.fill(OPTS);
        }
        await page.locator('#start-btn').click();
        log('boot', 'Start pressed');
        // A trap or an abort ends the wait at once.
        const ready = await waitLine(new RegExp(`${READY.source}|RuntimeError|Aborted\\(`), SECS);
        status = !ready ? 'timeout' : READY.test(ready) ? 'ready' : 'trapped';
        log('boot', `status ${status}${ready ? ': ' + ready : ''}`);
        const canvas = page.locator('#canvas');
        let mouse = { x: 0, y: 0 };
        for (const step of status === 'ready' ? STEPS : []) {
            const [cmd, ...rest] = step.split(/\s+/);
            const arg = rest.join(' ');
            log('step', step);
            if (cmd === 'wait') await sleep(parseFloat(arg) * 1000);
            else if (cmd === 'key') await page.keyboard.press(arg);
            else if (cmd === 'exec') log('exec', JSON.stringify(await page.evaluate((c) => window.ueExecResult(c, 10000), arg)));
            else if (cmd === 'shot') await page.screenshot({ path: path.join(OUT, `boot-${stamp}-${arg}.png`) });
            else if (cmd === 'click') {
                const box = await canvas.boundingBox();
                await page.mouse.click(box.x + parseFloat(rest[0]), box.y + parseFloat(rest[1]));
            } else if (cmd === 'moveto') {
                const box = await canvas.boundingBox();
                mouse = { x: box.x + parseFloat(rest[0]), y: box.y + parseFloat(rest[1]) };
                await page.mouse.move(mouse.x, mouse.y);
            } else if (cmd === 'rel') {
                const [dx, dy] = rest.map(parseFloat);
                for (let i = 1; i <= 10; i++) await page.mouse.move(mouse.x + (dx * i) / 10, mouse.y + (dy * i) / 10);
                mouse = { x: mouse.x + dx, y: mouse.y + dy };
            } else if (cmd === 'mousedown') await page.mouse.down();
            else if (cmd === 'mouseup') await page.mouse.up();
            else if (cmd === 'keydown') await page.keyboard.down(arg);
            else if (cmd === 'keyup') await page.keyboard.up(arg);
            else if (cmd === 'waitlog') log('waitlog', String(await waitLine(new RegExp(rest[0]), parseFloat(rest[1] || '60'))));
            else if (cmd === 'ls')
                log(
                    'ls',
                    await page.evaluate((d) => {
                        const FS = window.FS || (window.Module && window.Module.FS);
                        try {
                            return FS.readdir(d).join(' ');
                        } catch (e) {
                            return String((e && e.message) || e);
                        }
                    }, arg),
                );
            else if (cmd === 'dump') {
                // As base64: a large file crosses to Node as one string.
                const r = await page.evaluate((p) => {
                    const FS = window.FS || (window.Module && window.Module.FS);
                    try {
                        const d = FS.readFile(p);
                        let bin = '';
                        for (let i = 0; i < d.length; i += 0x8000) bin += String.fromCharCode.apply(null, d.subarray(i, i + 0x8000));
                        return { b64: btoa(bin) };
                    } catch (e) {
                        return { err: String((e && e.message) || e) };
                    }
                }, arg);
                const file = path.join(OUT, `boot-${stamp}-${path.basename(arg)}`);
                if (r.err) log('dump', `${arg}: ${r.err}`);
                else {
                    const buf = Buffer.from(r.b64, 'base64');
                    fs.writeFileSync(file, buf);
                    log('dump', `${arg}: ${buf.length} bytes in ${file}`);
                }
            }
        }
        await page.screenshot({ path: path.join(OUT, `boot-${stamp}.png`) });
    } catch (e) {
        log('boot', 'error: ' + (e && e.stack ? e.stack : e));
        status = 'error';
    } finally {
        await context.close().catch(() => {});
        fs.rmSync(profile, { recursive: true, force: true });
        if (server) server.kill();
    }
    console.log(`${status}: ${LOG}`);
    process.exit(status === 'ready' ? 0 : 1);
})();
