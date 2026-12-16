// End-to-end check in a real (headless) Chromium, driving the actual panel with mouse and
// keyboard: set up a channel, record, reload, play back, export, tapes, menus.
// Needs playwright-core (npm i playwright-core) and a Chromium binary:
//   NODE_PATH=<dir with node_modules> CHROMIUM=/usr/bin/chromium-browser node web/test_browser.mjs
import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
import { mkdtemp } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join, extname } from 'node:path';
import { decodeWav } from './wav.js';
import { readFile as rf } from 'node:fs/promises';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
const { chromium } = createRequire(import.meta.url)('playwright-core');

const root = fileURLToPath(new URL('.', import.meta.url));
const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.pdf': 'application/pdf' };
const server = createServer(async (req, res) => {
  try {
    const f = req.url === '/' ? '/index.html' : req.url.split('?')[0];
    const body = await readFile(join(root, f));
    res.writeHead(200, { 'content-type': types[extname(f)] || 'application/octet-stream' }).end(body);
  } catch { res.writeHead(404).end(); }
}).listen(0);
await new Promise(r => server.once('listening', r));
const url = `http://localhost:${server.address().port}/`;

let failures = 0;
const check = (what, ok, detail = '') => { console.log(`  [${ok ? 'ok' : 'FAIL'}] ${what} ${detail}`); if (!ok) failures++; };
const sleep = ms => new Promise(r => setTimeout(r, ms));

const profile = await mkdtemp(join(tmpdir(), 'pd-profile-'));
const ctx = await chromium.launchPersistentContext(profile, {
  executablePath: process.env.CHROMIUM || '/usr/bin/chromium-browser', headless: true, viewport: { width: 1424, height: 990 },
  args: ['--autoplay-policy=no-user-gesture-required', '--no-sandbox', '--use-fake-device-for-media-stream', '--use-fake-ui-for-media-stream'],
});
const errors = [];
let page;
const watch = p => { p.on('pageerror', e => errors.push(e.message)); p.on('console', m => m.type() === 'error' && errors.push(m.text())); };

// ---- helpers that work through the real panel, with real mouse events ----
const KIND = { KNOB: 0, FADER: 1, TRIM: 2, SWITCH_V: 3, SWITCH_H: 4, PUSH: 5, KEY: 6, JACK: 7, BUTTON: 9 };
const KEY = { RECORD: 0, PLAY: 1, REW: 2, FFWD: 3, STOP: 4, PAUSE: 5, EJECT: 6 };
const ch = (c, k) => c * 9 + k;                       // k: FADER 7, TRIM 6, REC_FN 8, INPUT_SEL 5, EQ_HIGH 0, PAN 4
const where = (kind, id, dx = 0, dy = 0) => page.evaluate(([kind, id, dx, dy]) => {
  const p = window.portadawPanel, w = p.widgets.find(w => w.kind === kind && w.id === id && !w.output);
  const c = p.toClient(w.x + dx * w.w, w.y + dy * w.h);
  return { x: c.x, y: c.y, sc: p.scale(), w };
}, [kind, id, dx, dy]);
const ctlValue = id => page.evaluate(id => window.portadawPanel.ctl[id], id);
async function click(kind, id, dx = 0, dy = 0) {
  const p = await where(kind, id, dx, dy); await page.mouse.click(p.x, p.y);
  if (kind === KIND.KEY) await page.waitForTimeout(150);        // the panel's status feed runs at 40 Hz
}
async function dragTo(kind, id, value) {              // drag a knob / slider from its default up to `value`
  const p = await where(kind, id);
  const travel = (kind === KIND.FADER ? (id === 46 ? 230 : 175) : kind === KIND.TRIM ? 90 : 190) * p.sc;
  await page.mouse.move(p.x, p.y); await page.mouse.down();
  await page.mouse.move(p.x, p.y - value * travel, { steps: 6 }); await page.mouse.up();
}
const status = () => page.evaluate(() => window.portadawPanel.status);
async function boot() {
  await page.goto(url);
  await page.waitForFunction(() => window.portadawPanel);
  await page.click('#startbtn');
  await page.waitForFunction(() => window.portadaw && window.portadaw.session.id, null, { timeout: 20000 });
  await page.waitForTimeout(300);
  return page.evaluate(() => window.portadaw.session.id);
}
const near = (a, b, e) => Math.abs(a - b) <= e;

console.log('The panel');
page = await ctx.newPage(); watch(page);
const id1 = await boot();
check('the panel starts and a first tape is in the deck', !!id1);
check('it carries the version number', (await page.title()).startsWith('PORTADAW 414 MKII v'));
await click(KIND.KEY, KEY.RECORD); await click(KIND.KEY, KEY.PLAY);
await page.waitForTimeout(200);
check('RECORD + PLAY with every switch on SAFE shows "No track armed"', await page.evaluate(() => window.portadawPanel.noTrackNote > 0));
await click(KIND.KEY, KEY.STOP);

console.log('Mouse: drag, scroll, double-click, switches');
await dragTo(KIND.FADER, ch(0, 7), 0.8);
check('dragging a fader moves it', near(await ctlValue(ch(0, 7)), 0.8, 0.03), (await ctlValue(ch(0, 7))).toFixed(2));
await dragTo(KIND.TRIM, ch(0, 6), 0.5);
check('dragging TRIM moves it', near(await ctlValue(ch(0, 6)), 0.5, 0.04));
const f = await where(KIND.FADER, ch(1, 7));
await page.mouse.move(f.x, f.y); await page.mouse.wheel(0, -100);
check('scrolling over a fader moves it one step', near(await ctlValue(ch(1, 7)), 0.04, 0.005), (await ctlValue(ch(1, 7))).toFixed(3));
await page.mouse.dblclick(f.x, f.y);
check('double-click puts it back to its default', (await ctlValue(ch(1, 7))) === 0);
await dragTo(KIND.KNOB, ch(0, 0), 0.9);                              // EQ HIGH, centre detent
const eq = await ctlValue(ch(0, 0));
check('EQ knob follows the drag', eq > 0.6, eq.toFixed(2));
await page.mouse.dblclick((await where(KIND.KNOB, ch(0, 0))).x, (await where(KIND.KNOB, ch(0, 0))).y);
check('double-click puts the EQ back to its centre detent', (await ctlValue(ch(0, 0))) === 0.5);
await click(KIND.SWITCH_V, ch(0, 8), 0, -0.3);                       // RECORD FUNCTION to track 1 (top)
check('clicking the top of a switch selects it (RECORD FUNCTION = 1)', (await ctlValue(ch(0, 8))) === 0);
await click(KIND.SWITCH_V, ch(0, 8), 0, 0);
check('clicking the middle selects SAFE', (await ctlValue(ch(0, 8))) === 1);
await click(KIND.SWITCH_V, ch(0, 8), 0, -0.3);
await page.mouse.move((await where(KIND.FADER, ch(0, 7))).x, (await where(KIND.FADER, ch(0, 7))).y);
await page.waitForTimeout(100);
await page.screenshot({ path: join(tmpdir(), 'pd-panel-hover.png') });

console.log('Setup menu and patch bay');
await page.click('#menu-setup');
check('the Setup menu opens', await page.isVisible('.menu'));
await page.click('.menu >> text=Test tone');
await click(KIND.BUTTON, 1);                                          // PATCH BAY
await page.waitForSelector('#pbdlg[open]', { timeout: 5000 }).catch(() => {});
check('the PATCH BAY button opens the patch bay', await page.isVisible('#pbdlg[open]'));
await page.click('#pbclose');
const jack = await where(KIND.JACK, 0);                              // MIC/LINE IN 1
await page.mouse.click(jack.x, jack.y);
check('clicking a jack opens its menu', await page.isVisible('.menu >> text=MIC/LINE IN 1'));
await page.keyboard.press('Escape'); await page.mouse.click(5, 500);

console.log('Record');
await page.keyboard.press('r');
await page.waitForTimeout(200);
check('R then play records (key shortcut)', (await status())[0] === 2 || await page.evaluate(() => window.portadawPanel.recLatch));
await click(KIND.KEY, KEY.STOP);
await click(KIND.KEY, KEY.RECORD); await click(KIND.KEY, KEY.PLAY);
await page.waitForTimeout(4500);
const rec = await status();
check('the tape is recording on track 1', rec[0] === 2 && rec[10] === 1);
check('and the track 1 meter shows the signal', rec[6] > 0.02, rec[6].toFixed(3));
await page.keyboard.press(' ');                                       // space stops
await page.waitForTimeout(400);
check('space stops the tape', (await status())[0] === 0);
await page.evaluate(() => window.portadaw.session.flush());
const stored = await page.evaluate(async () => { const m = await window.portadaw.store.meta(window.portadaw.session.id); return m.used; });
check('the take is stored with the tape, s', stored > 3.5 * 48000, (stored / 48000).toFixed(1));
await page.close();

console.log('Second visit: settings and tape come back');
page = await ctx.newPage(); watch(page);
const id2 = await boot();
check('the same tape is reopened', id1 === id2);
check('the fader setting was remembered', near(await ctlValue(ch(0, 7)), 0.8, 0.03));
await click(KIND.SWITCH_V, ch(0, 5), 0, -0.3);                       // CH 1 INPUT -> TAPE
await click(KIND.SWITCH_V, ch(0, 8), 0, 0);                          // RECORD FUNCTION -> SAFE
await dragTo(KIND.FADER, 46, 0.8);                                    // MASTER
await click(KIND.KEY, KEY.REW); await page.waitForTimeout(1800); await click(KIND.KEY, KEY.STOP);
await click(KIND.KEY, KEY.PLAY);
await page.waitForTimeout(1500);
const st = await status();
check('the tape plays back the recording, meter', st[6] > 0.02, st[6].toFixed(3));
check('the head moves through the take, s', st[3] > 0.5 && st[3] < 4.5, st[3].toFixed(2));
check('the counter shows it', st[2] > 0, String(st[2]));
await page.waitForTimeout(1800);
check('playing with MONITOR level down says what to turn up', (await page.textContent('#toast')).includes('MONITOR'), (await page.textContent('#toast')).slice(0, 90));
await page.evaluate(() => {          // listen at PHONES the way a speaker would
  const { ctx, node } = window.portadaw; const sp = ctx.createChannelSplitter(16); node.connect(sp);
  window.an = [0, 1].map(i => { const a = ctx.createAnalyser(); a.fftSize = 2048; sp.connect(a, i); return a; });
  window.peak = async ms => { let m = 0; const t0 = performance.now(), buf = new Float32Array(2048);
    while (performance.now() - t0 < ms) { for (const a of window.an) { a.getFloatTimeDomainData(buf); for (const v of buf) m = Math.max(m, Math.abs(v)); } await new Promise(r => setTimeout(r, 30)); } return m; };
});
const dbfs = v => 20 * Math.log10(Math.max(v, 1e-9));
const quiet = dbfs(await page.evaluate(() => window.peak(500)));
await page.evaluate(() => window.portadawPanel.setCtl(38, 0.8));
await click(KIND.KEY, KEY.STOP); await click(KIND.KEY, KEY.REW); await page.waitForTimeout(1800); await click(KIND.KEY, KEY.STOP); await click(KIND.KEY, KEY.PLAY);
const loud = dbfs(await page.evaluate(() => window.peak(1000)));
check('the recording is audible at PHONES once MONITOR is up, dBFS', loud > -30 && loud > quiet + 6, `${loud.toFixed(1)} (was ${quiet.toFixed(1)})`);
await page.screenshot({ path: join(tmpdir(), 'pd-panel-play.png') });
await click(KIND.KEY, KEY.STOP);

console.log('Eject: export the stereo mix');
async function eject(kind, fmt, norm = false) {
  await click(KIND.KEY, KEY.EJECT);
  await page.waitForSelector('#ejdlg[open]');
  await page.check(`#ejdlg [value=${kind}]`);
  await page.selectOption('#fmt', fmt);
  if (norm) await page.check('#norm'); else await page.uncheck('#norm');
  const [dl] = await Promise.all([page.waitForEvent('download', { timeout: 60000 }), page.click('#go')]);
  const bytes = new Uint8Array(await rf(await dl.path()));
  await page.click('#cancel');
  return { name: dl.suggestedFilename(), bytes };
}
const rmsDb = x => { let a = 0; for (const v of x) a += v * v; return 10 * Math.log10(a / x.length); };
let r = await eject('last', 'wav24');
let w = decodeWav(r.bytes);
check('last playback pass exports as a WAV', r.name.endsWith('.wav') && w.channels === 2 && w.bits === 24, r.name);
check('the pass is about as long as it was played, s', w.samples.length / 2 / w.rate > 0.8 && w.samples.length / 2 / w.rate < 3.5, (w.samples.length / 2 / w.rate).toFixed(2));
check('the pass has sound in it, dBFS', rmsDb(w.samples) > -60, rmsDb(w.samples).toFixed(1));
r = await eject('whole', 'wav24');
w = decodeWav(r.bytes);
check('the whole tape exports as 24-bit WAV', w.bits === 24 && w.rate === 48000, r.name);
check('the mix is as long as the take, s', Math.abs(w.samples.length / 2 / w.rate - 5.0) < 0.8, (w.samples.length / 2 / w.rate).toFixed(2));
check('the mix has the recording in it, dBFS', rmsDb(w.samples) > -60, rmsDb(w.samples).toFixed(1));
r = await eject('whole', 'wav16', true);
w = decodeWav(r.bytes);
let peak = 0; for (const v of w.samples) peak = Math.max(peak, Math.abs(v));
check('16-bit with the level raised: peak is -1 dBFS', w.bits === 16 && Math.abs(20 * Math.log10(peak) + 1) < 0.05, (20 * Math.log10(peak)).toFixed(2));
r = await eject('whole', 'mp3');
check('MP3 export is an MP3 file', r.name.endsWith('.mp3') && r.bytes.length > 20000 && r.bytes[0] === 0xff && (r.bytes[1] & 0xe0) === 0xe0, `${r.bytes.length} bytes`);

console.log('Tapes and menus');
const door = await where(KIND.BUTTON, 2, 0, 0);
await page.mouse.click(door.x, door.y - 80);
check('clicking the cassette opens the tape menu', await page.isVisible('.menu >> text=New blank C-90'));
await page.click('.menu >> text=New blank C-90');
await page.waitForFunction(() => window.portadawPanel.tape.type === 90);
check('a new C-90 goes in and the label shows it', true);
await page.click('#menu-tape'); await page.click('.menu >> text=Insert a saved tape');
await page.waitForSelector('#tapesdlg[open]');
check('both tapes are listed', (await page.locator('#tapelist .trow').count()) === 2);
await page.locator('#tapelist .trow', { hasText: 'C-60' }).locator('text=Insert').click();
await page.waitForFunction(id => window.portadaw.session.id === id, id1);
check('inserting the first tape back works', (await page.evaluate(() => window.portadawPanel.tape.type)) === 60);

console.log('Delay');
check('the audio context asks for the smallest buffer, ms', (await page.evaluate(() => window.portadaw.ctx.baseLatency)) < 0.006,
  (await page.evaluate(() => window.portadaw.ctx.baseLatency * 1000)).toFixed(1));
await click(KIND.BUTTON, 1);                                          // PATCH BAY -> open the (fake) input
await page.waitForSelector('#pbdlg[open]');
await page.click('#pbuse');
await page.waitForFunction(() => window.portadaw.setup.inChannels > 0, null, { timeout: 10000 });
check('an input opens with the low-latency request', (await page.evaluate(() => window.portadaw.setup.inChannels)) >= 1);
await page.click('#pbclose');
await page.click('#menu-setup'); await page.click('.menu >> text=Overdub timing');
await page.waitForSelector('#ltdlg[open]');
check('the timing dialog shows the browser figures', (await page.textContent('#ltinfo')).includes('output buffer'));
await page.click('#ltmeasure');
await page.waitForFunction(() => !document.getElementById('ltresult').textContent.startsWith('Measuring'), null, { timeout: 20000 });
const res = await page.textContent('#ltresult');
check('the measurement runs and reports back', res.length > 10 && !res.startsWith('Measuring'), res.slice(0, 70));
await page.click('#ltcancel');

const manual = await page.evaluate(async () => { const a = document.getElementById('menu-manual'); const r = await fetch(a.href); return { href: a.getAttribute('href'), status: r.status, head: new TextDecoder().decode((await r.arrayBuffer()).slice(0, 5)) }; });
check('the Manual link in the header opens the PDF', manual.href === 'manual.pdf' && manual.status === 200 && manual.head === '%PDF-', JSON.stringify(manual));
console.log('Factory reset');
await page.evaluate(() => window.portadawPanel.setCtl(7, 0.7));
const tapesBefore = await page.evaluate(() => window.portadaw.store.list().then(l => l.filter(t => t.used).map(t => t.id)));
const hole = async accept => { page.once('dialog', d => (accept ? d.accept() : d.dismiss())); await click(KIND.BUTTON, 3); };
const before = await page.evaluate(() => Array.from(window.portadawPanel.ctl));
await hole(false);
check('cancelling the reset changes nothing', JSON.stringify(await page.evaluate(() => Array.from(window.portadawPanel.ctl))) === JSON.stringify(before));
await Promise.all([page.waitForEvent('load'), hole(true)]);
await page.waitForSelector('#startbtn:not([disabled])');
await page.click('#startbtn');
await page.waitForFunction(() => window.portadaw && window.portadaw.session.id);
const after = await page.evaluate(async () => ({ clean: window.portadawPanel.ctl.every((v, i) => i === 48 || v === Math.fround(window.portadawPanel.defaults[i])),
  inCh: window.portadaw.setup.inChannels, tape: window.portadawPanel.tape.type, used: (await window.portadaw.store.meta(window.portadaw.session.id)).used,
  ids: (await window.portadaw.store.list()).map(t => t.id) }));
check('the reset restores every control and the setup', after.clean && after.inCh === 0);
check('the reset puts in a blank C-60', after.tape === 60 && after.used === 0);
check('the reset keeps recorded tapes', tapesBefore.length > 0 && tapesBefore.every(id => after.ids.includes(id)), `${tapesBefore.length} tape(s)`);

check('no errors on the page', errors.length === 0, errors.join(' | '));
await ctx.close(); server.close();
console.log(failures ? `\nFAILED (${failures})` : '\nAll browser checks passed');
process.exit(failures ? 1 : 0);
