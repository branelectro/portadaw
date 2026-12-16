// PORTADAW 414 MKII in the browser: wires the panel to the engine (AudioWorklet),
// browser audio devices, tape storage and the stereo export.
import { VERSION } from './version.js';
import { Panel, IN, OUT } from './panel.js';
import { createHelpers, VOLTS } from './engine-host.js';
import { TapeStore, IndexedDbBackend } from './tape-store.js';
import { TapeSession } from './tape-session.js';
import { runExport } from './export.js';
import { analyze } from './loopback.js';

const $ = id => document.getElementById(id);
const NUM_IN = 13, NUM_OUT = 9, BUS = 16;
const IN_LABEL = ['MIC/LINE IN 1', 'MIC/LINE IN 2', 'MIC/LINE IN 3', 'MIC/LINE IN 4', 'INPUT L (XLR)', 'INPUT R (XLR)', 'GUITAR IN',
  'STEREO INPUT 5-6 L/MONO', 'STEREO INPUT 5-6 R', 'STEREO INPUT 7-8 L', 'STEREO INPUT 7-8 R', 'SUB IN L', 'SUB IN R'];
const OUT_LABEL = ['LINE OUT L', 'LINE OUT R', 'MON OUT L', 'MON OUT R', 'PHONES L', 'PHONES R', 'EFFECT 1 SEND', 'EFFECT 2 SEND / TAPE CUE OUT', 'SYNC OUT'];
const KINDS = ['Microphone (needs TRIM up)', 'Line-level source (TRIM down)', 'Instrument / pickup'];
const kindVolts = k => (k === 0 ? VOLTS.MIC : k === 1 ? VOLTS.LINE : VOLTS.INSTRUMENT);

document.title = `PORTADAW 414 MKII v${VERSION}`;
$('title').textContent = `PORTADAW 414 MKII v${VERSION}`;

// ---- saved setup ---------------------------------------------------------------------
const SETTINGS_KEY = 'portadaw.settings';
const setup = {
  inDevice: '', outDevice: '', inChannels: 0, outChannels: 2,
  inMap: Array(NUM_IN).fill(-1), outMap: [-1, -1, -1, -1, 0, 1, -1, -1, -1],
  kind: Array.from({ length: NUM_IN }, (_, i) => (i <= 5 ? 0 : i === 6 ? 2 : 1)),
  trimDb: Array(NUM_IN).fill(0), latencyOffsetMs: 0, muteLive: true, ctl: null, firstRun: true,
};
try { Object.assign(setup, JSON.parse(localStorage.getItem(SETTINGS_KEY) || '{}'), {}); } catch { /* start fresh */ }
let saveTimer = 0;
const saveSetup = () => { clearTimeout(saveTimer); saveTimer = setTimeout(() => { setup.ctl = Array.from(panel.ctl); setup.firstRun = false; localStorage.setItem(SETTINGS_KEY, JSON.stringify(setup)); }, 400); };

// ---- state ---------------------------------------------------------------------------------
let ctx, node, session, store, module, helpers, panel, stream, source, lastCap = 0, inputLatency = 0, groupId = '';
const post = m => node && node.port.postMessage(m);

const hooks = {
  setCtl: (i, v) => { post({ set: [i, v] }); saveSetup(); },
  send: cmd => post({ send: cmd }),
  eject: () => ejectDialog(),
  patchBay: () => openPatchBay(),
  factoryReset: () => factoryReset(),
  tapeMenu: (x, y) => tapeMenu(x, y),
  jackClick: (out, id, x, y) => jackMenu(out, id, x, y),
  jackInfo: (out, id) => {
    const ch = out ? setup.outMap[id] : setup.inMap[id];
    const label = out ? OUT_LABEL[id] : IN_LABEL[id];
    const live = ch >= 0 && !!node;
    return { live, text: label + (live ? ` ⇄ ${out ? 'output' : 'input'} ${ch + 1}` : ' — empty (click to patch)') };
  },
  noAudio: () => !ctx || ctx.state !== 'running',
  helpers: null,
};

// ---- audio ---------------------------------------------------------------------------------
function pushRoute() {
  const gain = setup.kind.map((k, i) => kindVolts(k) * Math.pow(10, setup.trimDb[i] / 20));
  post({ route: { inMap: setup.inMap, outMap: setup.outMap, gain } });
  saveSetup();
}
function updateLatency() {
  if (!ctx || !node) return;
  const measured = setup.measured && setup.measured.key === routeKey() ? setup.measured.frames : null;
  const estimate = (ctx.baseLatency + (ctx.outputLatency || 0) + inputLatency) * ctx.sampleRate;
  const frames = (measured ?? estimate) + setup.latencyOffsetMs * ctx.sampleRate / 1000;
  post({ latency: Math.max(0, Math.round(frames)) });
}
const routeKey = () => `${setup.inDevice}|${setup.outDevice}|${ctx ? ctx.sampleRate : 0}`;
async function listDevices() {
  const all = await navigator.mediaDevices.enumerateDevices();
  return { ins: all.filter(d => d.kind === 'audioinput'), outs: all.filter(d => d.kind === 'audiooutput') };
}
// Open an audio interface for the inputs (needs a click, and asks permission the first time).
async function openInput(deviceId) {
  if (source) { source.disconnect(); stream.getTracks().forEach(t => t.stop()); source = stream = null; }
  stream = await navigator.mediaDevices.getUserMedia({ audio: {
    deviceId: deviceId ? { exact: deviceId } : undefined, channelCount: { ideal: BUS },
    latency: { ideal: 0 }, sampleRate: { ideal: ctx.sampleRate },      // small input buffer, and no resampling
    echoCancellation: false, noiseSuppression: false, autoGainControl: false, voiceIsolation: false } });
  const track = stream.getAudioTracks()[0], s = track.getSettings();
  setup.inDevice = s.deviceId || deviceId || '';
  setup.inChannels = Math.min(s.channelCount || 1, BUS);
  inputLatency = s.latency || 0;
  source = ctx.createMediaStreamSource(stream);
  source.connect(node);
  // a freshly opened interface: its first channels go to MIC/LINE 1-4 unless already patched
  for (let i = 0; i < 4; i++) if (setup.inMap[i] < 0 || setup.inMap[i] >= setup.inChannels) setup.inMap[i] = i < setup.inChannels ? i : -1;
  groupId = s.groupId || '';
  pushRoute(); updateLatency();
  await pairOutput();
}
// Input and output on the same physical interface share one clock; with two different devices
// the browser has to buffer extra audio to keep them in step. So follow the input's interface.
async function pairOutput() {
  if (!ctx.setSinkId || !groupId) return;
  const { outs } = await listDevices();
  const mate = outs.find(d => d.groupId === groupId && d.deviceId !== 'default' && d.deviceId !== 'communications');
  if (mate && mate.deviceId !== setup.outDevice) {
    try { await openOutput(mate.deviceId); toast(`Output switched to ${mate.label || 'the same interface'}: using one device for in and out keeps the delay lowest.`); } catch { /* keep the current output */ }
  }
}
async function openOutput(deviceId) {
  if (!ctx.setSinkId) throw new Error('This browser cannot choose an output device. Use the system sound settings.');
  await ctx.setSinkId(deviceId || '');
  setup.outDevice = deviceId || '';
  setup.outChannels = Math.min(ctx.destination.maxChannelCount || 2, BUS);
  ctx.destination.channelCount = ctx.destination.maxChannelCount;
  ctx.destination.channelInterpretation = 'discrete';
  for (let o = 0; o < NUM_OUT; o++) if (setup.outMap[o] >= setup.outChannels) setup.outMap[o] = -1;
  pushRoute(); updateLatency();
}

async function start(useInput) {
  $('startbtn').disabled = $('startmic').disabled = true;
  try {
    ctx = new AudioContext({ latencyHint: 0 });          // the smallest buffer the browser will give
    await ctx.audioWorklet.addModule('worklet.js');
    node = new AudioWorkletNode(ctx, 'portadaw', { numberOfInputs: 1, numberOfOutputs: 1, channelCount: BUS, channelCountMode: 'explicit',
      channelInterpretation: 'discrete', outputChannelCount: [BUS], processorOptions: { module, cassette: 60 } });
    node.connect(ctx.destination);
    ctx.destination.channelCount = Math.max(2, ctx.destination.maxChannelCount);
    ctx.destination.channelInterpretation = 'discrete';
    setup.outChannels = Math.min(ctx.destination.maxChannelCount || 2, BUS);
    node.port.addEventListener('message', ({ data }) => { if (data.status) { panel.status = data.status; lastCap = data.cap; hearHint(data.status); } });
    node.port.start();
    panel.loadCtl(panel.ctl);
    post({ muteLive: setup.muteLive });
    pushRoute(); updateLatency();
    setInterval(updateLatency, 1000);
    store = new TapeStore(new IndexedDbBackend());
    session = new TapeSession(node, store);
    session.onSaved = () => { savedAt = Date.now(); };
    navigator.storage?.persist?.();
    const last = localStorage.getItem('portadaw.lastTape');
    const tapes = await store.list();
    if (last && tapes.some(t => t.id === last)) await openTape(last); else await newTape(60);
    window.portadaw = { panel, ctx, node, session, store, setup, openInput, openOutput, measureLoop };
    $('overlay').hidden = true;
    if (useInput) {
      try {
        await openInput(setup.inDevice);
        if (setup.muteLive) toast('Live inputs are muted in the monitor: use your interface\'s direct monitoring to hear yourself. The tape is still heard, and you can change this in Setup.');
      } catch (err) { toast('Could not open the input: ' + err.message); }
    }
  } catch (err) {
    $('startmsg').textContent = 'Could not start audio: ' + err.message;
    $('startbtn').disabled = $('startmic').disabled = false;
  }
}

// ---- tapes -------------------------------------------------------------------------------------
let savedAt = 0;
async function syncPanelTape() {
  const m = session.id && await store.meta(session.id);
  if (m) { panel.tape = { type: m.type, protect: !!m.protect, name: m.name }; localStorage.setItem('portadaw.lastTape', session.id); }
}
async function openTape(id) { await session.open(id); await syncPanelTape(); }
async function newTape(type) {
  const n = (await store.list()).length;
  await session.newTape(`Tape ${n + 1}`, type); await syncPanelTape();
}

async function tapesDialog() {
  node.port.postMessage({ send: 0 });
  await session.flush();
  const dlg = $('tapesdlg'), list = $('tapelist');
  const render = async () => {
    const tapes = await store.list();
    list.innerHTML = '';
    for (const t of tapes) {
      const row = document.createElement('div'); row.className = 'trow';
      const label = document.createElement('span');
      label.textContent = `${t.name}  ·  C-${t.type}  ·  ${(t.used / 48000 / 60).toFixed(1)} min${t.id === session.id ? '  ·  in the deck' : ''}`;
      const open = document.createElement('button'); open.textContent = 'Insert'; open.disabled = t.id === session.id;
      open.onclick = async () => { dlg.close(); await openTape(t.id); };
      const del = document.createElement('button'); del.textContent = 'Delete';
      del.onclick = async () => {
        if (!confirm(`Delete "${t.name}" from this browser? Its recording cannot be recovered.`)) return;
        const was = t.id === session.id;
        await session.remove(t.id);
        if (was) { const left = await store.list(); if (left.length) await openTape(left[0].id); else await newTape(60); }
        render();
      };
      row.append(label, open, del); list.append(row);
    }
    $('tapesinfo').textContent = '';
    const e = await navigator.storage?.estimate?.();
    if (e) $('tapesinfo').textContent = `Browser storage: ${(e.usage / 1048576).toFixed(0)} MB used of ${(e.quota / 1048576).toFixed(0)} MB. Tapes are kept in this browser only; clearing site data deletes them.`;
  };
  await render();
  dlg.showModal();
}

// ---- factory reset -------------------------------------------------------------------------------
// Forget every setting and start again as on a first visit. Saved tapes are kept: the one in the
// deck is saved, and the reload puts in a fresh blank C-60.
async function factoryReset() {
  if (!confirm('Factory reset?\n\nEvery knob, fader and switch, the patching and all setup go back to how they were on your first visit, and a new blank C-60 goes in the deck.\n\nYour recorded tapes are kept. You will need to press Power up again.')) return;
  if (session) {
    post({ send: 0 });
    await new Promise(r => setTimeout(r, 200));                       // let a take finish
    await session.flush();
    // An untouched blank would only pile up in the tape list.
    const m = await store.meta(session.id);
    if (m && !m.used && /^Tape \d+$/.test(m.name)) await session.remove(session.id);
  }
  clearTimeout(saveTimer);
  localStorage.removeItem(SETTINGS_KEY);
  localStorage.removeItem('portadaw.lastTape');
  location.reload();
}

// ---- menus --------------------------------------------------------------------------------------
function popupMenu(items, x, y) {
  closeMenus();
  const m = document.createElement('div'); m.className = 'menu';
  for (const it of items) {
    if (it.sep) { m.append(document.createElement('hr')); continue; }
    const row = document.createElement(it.header ? 'div' : 'button');
    row.className = it.header ? 'mhead' : 'mitem';
    row.textContent = (it.checked === undefined ? '' : it.checked ? '● ' : '○ ') + it.label;
    if (it.disabled) row.disabled = true;
    if (!it.header) row.onclick = () => { closeMenus(); it.action?.(); };
    m.append(row);
  }
  document.body.append(m);
  const r = m.getBoundingClientRect();
  m.style.left = Math.max(4, Math.min(x, innerWidth - r.width - 4)) + 'px';
  m.style.top = Math.max(4, Math.min(y, innerHeight - r.height - 4)) + 'px';
  setTimeout(() => addEventListener('pointerdown', closeOnOutside, { once: true, capture: true }));
}
const closeOnOutside = e => { if (!e.target.closest('.menu')) closeMenus(); else addEventListener('pointerdown', closeOnOutside, { once: true, capture: true }); };
function closeMenus() { document.querySelectorAll('.menu').forEach(m => m.remove()); }
// While the tape is playing and a track has signal, say what keeps it from being heard.
let hintSince = 0, hintAt = -1e9;
function hearHint(st) {
  const tracks = [6, 7, 8, 9].map(i => st[i] || 0);
  if (st[0] !== 1 || Math.max(...tracks) < 0.02) { hintSince = 0; return; }
  const now = performance.now(); if (!hintSince) hintSince = now;
  if (now - hintSince < 1500 || now - hintAt < 12000) return;
  const c = panel.ctl, why = [];
  if (setup.outMap[4] < 0 && setup.outMap[5] < 0 && setup.outMap[0] < 0 && setup.outMap[1] < 0) why.push('no output is patched (click PHONES or LINE OUT and pick a channel)');
  if (c[46] < 0.05) why.push('raise the MASTER fader');
  if (c[38] < 0.05) why.push('turn up MONITOR level');
  tracks.forEach((m, n) => {
    if (m < 0.02) return;
    if (c[n * 9 + 5] !== 0) why.push(`set CH ${n + 1} INPUT to TAPE`);
    else if (c[n * 9 + 7] < 0.05) why.push(`raise the CH ${n + 1} fader`);
  });
  if (!why.length) return;
  hintAt = now; toast('The tape is playing but you won\'t hear it yet: ' + why.join(', ') + '.');
}
let toastTimer = 0;
// Fills a <select> from [value, label] pairs using DOM calls only, so device names and ids are never parsed as HTML.
function setOptions(sel, items) {
  sel.replaceChildren(...items.map(([value, label]) => { const o = document.createElement('option'); o.value = String(value); o.textContent = String(label); return o; }));
}

function toast(msg) { const t = $('toast'); t.textContent = msg; t.hidden = false; clearTimeout(toastTimer); toastTimer = setTimeout(() => { t.hidden = true; }, 6000); }

const chName = n => `${n + 1}`;
function jackMenu(out, id, x, y) {
  const cur = out ? setup.outMap[id] : setup.inMap[id], count = out ? setup.outChannels : setup.inChannels;
  const items = [{ header: true, label: out ? OUT_LABEL[id] : IN_LABEL[id] }, { sep: true }];
  if (!out && !count) items.push({ label: 'Use an audio input…', action: () => openPatchBay() });
  items.push({ label: 'Unplug', disabled: cur < 0, action: () => { (out ? setup.outMap : setup.inMap)[id] = -1; pushRoute(); } });
  for (let c = 0; c < count; c++)
    items.push({ label: `${out ? 'Output' : 'Input'} ${chName(c)}`, checked: cur === c, action: () => { (out ? setup.outMap : setup.inMap)[id] = c; pushRoute(); } });
  if (!out) {
    if (id <= IN.GUITAR) {
      items.push({ sep: true }, { header: true, label: 'What is plugged in?' });
      KINDS.forEach((k, i) => items.push({ label: k, checked: setup.kind[id] === i, action: () => { setup.kind[id] = i; pushRoute(); } }));
    }
    items.push({ sep: true }, { header: true, label: 'Source level correction' });
    for (let db = -18; db <= 18; db += 6) items.push({ label: `${db > 0 ? '+' : ''}${db} dB`, checked: Math.round(setup.trimDb[id]) === db, action: () => { setup.trimDb[id] = db; pushRoute(); } });
  }
  popupMenu(items, x, y);
}

function tapeMenu(x, y) {
  if (!session) return;
  popupMenu([
    { label: 'New blank C-46 (11.5 min)', action: () => newTape(46) },
    { label: 'New blank C-60 (15 min)', action: () => newTape(60) },
    { label: 'New blank C-90 (22.5 min)', action: () => newTape(90) },
    { sep: true },
    { label: 'Insert a saved tape…', action: tapesDialog },
    { label: 'Label this tape…', action: async () => {
      const name = prompt('Label this cassette', panel.tape.name || 'My Tape');
      if (name && name.trim()) { await store.rename(session.id, name.trim()); await syncPanelTape(); }
    } },
    { label: panel.tape.protect ? 'Cover the record-protect tabs (allow recording)' : 'Punch out the record-protect tabs', action: async () => {
      post({ send: 0 });
      panel.tape.protect = !panel.tape.protect;
      post({ tapeProtect: panel.tape.protect });
      await session.flush(); await syncPanelTape();
    } },
    { sep: true },
    { label: 'Eject: export the stereo mix…', action: ejectDialog },
  ], x, y);
}
function setupMenu(x, y) {
  popupMenu([
    { label: 'Patch bay…', action: openPatchBay },
    { label: 'Overdub timing…', action: openLatency },
    { label: 'Direct monitoring: mute live inputs in the monitor', checked: setup.muteLive, action: () => { setup.muteLive = !setup.muteLive; post({ muteLive: setup.muteLive }); saveSetup(); toast(setup.muteLive ? 'Live inputs are muted in PHONES. Monitor them on your interface (direct monitoring); the tape is still heard.' : 'Live inputs are heard in PHONES again, delayed by the browser.'); } },
    { label: 'Test tone into MIC/LINE IN 1', checked: toneOn, action: () => { toneOn = !toneOn; post({ tone: toneOn }); } },
    { label: 'Zero every control', action: () => { for (let i = 0; i < 49; i++) if (i !== 48) panel.setCtl(i, panel.defaults[i]); } },
    { sep: true },
    { label: 'Quick guide', action: () => $('guidedlg').showModal() },
  ], x, y);
}
let toneOn = false;
$('menu-tape').onclick = e => { const r = e.currentTarget.getBoundingClientRect(); tapeMenu(r.left, r.bottom); };
$('menu-setup').onclick = e => { const r = e.currentTarget.getBoundingClientRect(); setupMenu(r.left, r.bottom); };

// ---- patch bay -------------------------------------------------------------------------------
async function openPatchBay() {
  if (!ctx) return;
  const dlg = $('pbdlg');
  const fill = async () => {
    let devs = { ins: [], outs: [] };
    try { devs = await listDevices(); } catch { /* no permission yet */ }
    const sel = (el, list, cur, none) => {
      setOptions(el, [['', none], ...list.map(d => [d.deviceId, d.label || d.deviceId || 'default'])]);
      el.value = cur;
    };
    sel($('pbin'), devs.ins, setup.inDevice, source ? 'default input' : '— no input —');
    sel($('pbout'), devs.outs, setup.outDevice, 'default output');
    $('pbout').disabled = !ctx.setSinkId;
    const grid = $('pbgrid'); grid.innerHTML = '';
    const chSel = (map, idx, count) => {
      const s = document.createElement('select');
      setOptions(s, [[-1, '— not connected —'], ...Array.from({ length: count }, (_, c) => [c, c + 1])]);
      s.value = String(map[idx] < count ? map[idx] : -1);
      s.onchange = () => { map[idx] = +s.value; pushRoute(); };
      return s;
    };
    for (let i = 0; i < NUM_IN; i++) {
      const l = document.createElement('label'); l.textContent = IN_LABEL[i];
      grid.append(l, chSel(setup.inMap, i, setup.inChannels));
    }
    const og = $('pbogrid'); og.innerHTML = '';
    for (let o = 0; o < NUM_OUT; o++) {
      const l = document.createElement('label'); l.textContent = OUT_LABEL[o];
      og.append(l, chSel(setup.outMap, o, setup.outChannels));
    }
    $('pbinfo').textContent = source ? `Input: ${setup.inChannels} channel${setup.inChannels === 1 ? '' : 's'}.` : 'No input is open yet. Choose one, or press "Use input".';
    $('pboutinfo').textContent = `Output: ${setup.outChannels} channel${setup.outChannels === 1 ? '' : 's'}.`;
  };
  $('pbuse').onclick = async () => {
    try { await openInput($('pbin').value); } catch (err) { toast('Could not open the input: ' + err.message); }
    await fill();
  };
  $('pbout').onchange = async () => { try { await openOutput($('pbout').value); } catch (err) { toast(err.message); } await fill(); };
  await fill();
  dlg.showModal();
}
$('pbclose').onclick = e => { e.preventDefault(); $('pbdlg').close(); };

function chOptions(sel, count, cur) {
  setOptions(sel, Array.from({ length: Math.max(count, 1) }, (_, c) => [c, c + 1]));
  sel.value = String(cur >= 0 && cur < count ? cur : 0);
}
function latencyText() {
  const ms = x => `${(x * 1000).toFixed(1)} ms`;
  const m = setup.measured && setup.measured.key === routeKey() ? setup.measured : null;
  return `Browser reports: output buffer ${ms(ctx.baseLatency)}, output device ${ms(ctx.outputLatency || 0)}, input device ${ms(inputLatency)} (about ${ms(ctx.baseLatency + (ctx.outputLatency || 0) + inputLatency)} in all). ` +
    (m ? `Measured round trip: ${ms(m.frames / ctx.sampleRate)}, and overdubs use that.` : 'Not measured yet: overdubs use the browser\'s estimate, which is often too low.');
}
function openLatency() {
  $('ltinfo').textContent = latencyText();
  $('ltms').value = setup.latencyOffsetMs;
  chOptions($('ltout'), setup.outChannels, setup.outMap[4]);
  chOptions($('ltin'), setup.inChannels, setup.inMap[0]);
  $('ltresult').textContent = '';
  $('ltdlg').showModal();
}
// Send chirps out of one output channel and listen on one input channel; resolves with the analysis.
function measureLoop(outCh, inCh, level = 0.3, pings = 5) {
  return new Promise(resolve => {
    post({ send: 0 });
    const done = ({ data }) => {
      if (!data.measured) return;
      node.port.removeEventListener('message', done);
      resolve(analyze(data.measured.captures.map(b => new Float32Array(b)), data.measured.rate));
    };
    node.port.addEventListener('message', done);
    post({ measure: { outCh, inCh, level, pings } });
  });
}
$('ltmeasure').onclick = async () => {
  if (!source) { $('ltresult').textContent = 'Open an audio input first (PATCH BAY).'; return; }
  $('ltmeasure').disabled = true; $('ltresult').textContent = 'Measuring…';
  const r = await measureLoop(+$('ltout').value, +$('ltin').value);
  $('ltmeasure').disabled = false;
  if (r.error) { $('ltresult').textContent = r.error; return; }
  setup.measured = { key: routeKey(), frames: r.frames };
  updateLatency(); saveSetup();
  $('ltresult').textContent = `Round trip ${(r.frames / ctx.sampleRate * 1000).toFixed(1)} ms (${r.heard} of ${r.sent} chirps heard, spread ${(r.spread / ctx.sampleRate * 1000).toFixed(1)} ms, ${r.snr} dB above the noise).`;
  $('ltinfo').textContent = latencyText();
};
$('ltclear').onclick = () => { setup.measured = null; updateLatency(); saveSetup(); $('ltinfo').textContent = latencyText(); $('ltresult').textContent = 'Measurement cleared.'; };
$('ltok').onclick = () => { setup.latencyOffsetMs = +$('ltms').value || 0; updateLatency(); saveSetup(); };
$('ltcancel').onclick = e => { e.preventDefault(); $('ltdlg').close(); };

// ---- eject = export ---------------------------------------------------------------------------
async function ejectDialog() {
  if (!session) return;
  const dlg = $('ejdlg');
  post({ send: 0 });
  await session.flush();
  const m = await store.meta(session.id), whole = m.used / 48000;
  const mmss = x => `(${Math.floor(x / 60)}:${String(Math.floor(x % 60)).padStart(2, '0')})`;
  $('wholeinfo').textContent = mmss(whole); $('lastinfo').textContent = mmss(lastCap || 0);
  dlg.querySelector('[value=whole]').disabled = whole < 0.2;
  dlg.querySelector('[value=last]').disabled = !(lastCap > 0.5);
  dlg.querySelector(lastCap > 0.5 ? '[value=last]' : '[value=whole]').checked = true;
  $('prog').hidden = true; $('progtxt').textContent = '';
  dlg.showModal();
}
$('cancel').onclick = e => { e.preventDefault(); $('ejdlg').close(); };
$('go').onclick = async e => {
  e.preventDefault();
  const dlg = $('ejdlg'), kind = dlg.querySelector('[name=kind]:checked').value;
  $('go').disabled = true; $('prog').hidden = false;
  try {
    const m = await store.meta(session.id);
    const { blob, name } = await runExport({ node, session, kind, format: $('fmt').value, normalise: $('norm').checked,
      tapeName: m.name, onProgress: (f, label) => { $('prog').value = f; $('progtxt').textContent = label; } });
    const a = document.createElement('a'); a.href = URL.createObjectURL(blob); a.download = name; a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 60000);
    $('progtxt').textContent = `Saved ${name} (${(blob.size / 1048576).toFixed(1)} MB)`;
  } catch (err) { $('progtxt').textContent = 'Could not export: ' + err.message; }
  $('go').disabled = false;
};
for (const id of ['tapesclose', 'guideclose']) $(id).onclick = e => { e.preventDefault(); e.target.closest('dialog').close(); };

// ---- go ---------------------------------------------------------------------------------------
module = await WebAssembly.compileStreaming(fetch('portadaw.wasm'));
helpers = createHelpers(module);
hooks.helpers = helpers;
panel = new Panel($('panel'), hooks, { defaults: helpers.defaults, version: VERSION });
if (setup.ctl) panel.loadCtl(setup.ctl);
window.portadawPanel = panel;
const frame = now => { panel.tick(now); panel.paint(); requestAnimationFrame(frame); };
requestAnimationFrame(frame);
$('startbtn').onclick = () => start(false);
$('startmic').onclick = () => start(true);
$('startbtn').disabled = $('startmic').disabled = false;
