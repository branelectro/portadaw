// End-to-end check in a real (headless) Chromium: record onto a tape, reload the
// page, and make sure the take comes back from browser storage and plays.
// Needs playwright-core (npm i playwright-core) and a Chromium binary:
//   NODE_PATH=<dir with node_modules> CHROMIUM=/usr/bin/chromium-browser node web/test_browser.mjs
import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
import { mkdtemp } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join, extname } from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
const { chromium } = createRequire(import.meta.url)('playwright-core');

const root = fileURLToPath(new URL('.', import.meta.url));
const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm' };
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
  executablePath: process.env.CHROMIUM || '/usr/bin/chromium-browser', headless: true,
  args: ['--autoplay-policy=no-user-gesture-required', '--no-sandbox'],
});
const status = page => page.evaluate(() => new Promise(res => {
  const h = ({ data }) => { if (data.status) { window.portadaw.node.port.removeEventListener('message', h); res(data.status); } };
  window.portadaw.node.port.addEventListener('message', h);
}));
async function boot(page) {
  await page.goto(url);
  await page.click('#start');
  await page.waitForFunction(() => window.portadaw && window.portadaw.session.id, null, { timeout: 20000 });
  return page.evaluate(() => window.portadaw.session.id);
}

console.log('First visit: record');
let page = await ctx.newPage();
page.on('pageerror', e => { console.log('  page error:', e.message); failures++; });
const id1 = await boot(page);
check('a first tape is created and opened', !!id1);
await page.click('#tone');
await page.selectOption('#recfn', '0');
await page.click('#rec');
await sleep(4500);
const meter = (await status(page))[6];
check('tape is recording a signal, meter', meter > 0.02, meter.toFixed(3));
await page.click('[data-cmd="0"]');                                  // STOP
await sleep(500);
await page.click('#tone');
await page.evaluate(() => window.portadaw.session.flush());
const stored = await page.evaluate(async () => {
  const s = window.portadaw.store; const m = await s.meta(window.portadaw.session.id);
  return { used: m.used, chunks: (await s.chunks(window.portadaw.session.id)).length, type: m.type };
});
check('take length is stored with the tape, s', stored.used > 3.5 * 48000, (stored.used / 48000).toFixed(1));
check('only the written chunk is stored (track 1)', stored.chunks >= 1 && stored.chunks <= 2, String(stored.chunks));
await page.close();

console.log('Second visit: reload and play it back');
page = await ctx.newPage();
page.on('pageerror', e => { console.log('  page error:', e.message); failures++; });
const id2 = await boot(page);
check('the same tape is reopened', id1 === id2);
await sleep(600);
const used = await page.evaluate(async () => (await window.portadaw.store.meta(window.portadaw.session.id)).used);
check('recorded length survived the reload', used > 3.5 * 48000);
await page.selectOption('#insel', '0');                              // CH1 INPUT = TAPE
await page.selectOption('#recfn', '1');
await page.click('[data-cmd="3"]'); await sleep(1500); await page.click('[data-cmd="0"]');   // REW to start
await page.click('[data-cmd="1"]');                                  // PLAY
await sleep(1500);
const st = await status(page);
check('the tape plays back the recording, meter', st[6] > 0.02, st[6].toFixed(3));
check('the head is moving through the take, s', st[3] > 0.5 && st[3] < 4.5, st[3].toFixed(2));
await page.click('[data-cmd="0"]');

console.log('Several tapes');
await page.selectOption('#ctype', '90');
await page.click('#new');
await page.waitForFunction(() => document.querySelectorAll('#tapes option').length === 2);
const t90 = await page.evaluate(async () => (await window.portadaw.store.meta(window.portadaw.session.id)).type);
check('a new C-90 is created', t90 === 90);
await page.selectOption('#tapes', id1); await page.click('#open');
await page.waitForFunction(id => window.portadaw.session.id === id, id1);
check('switching back to the first tape works', true);
await ctx.close(); server.close();
console.log(failures ? `\nFAILED (${failures})` : '\nAll browser checks passed');
process.exit(failures ? 1 : 0);
