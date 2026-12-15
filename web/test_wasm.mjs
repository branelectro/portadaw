// Same scenario as parity.cpp, run through the WebAssembly build.
import { readFileSync } from 'node:fs';
import { MemoryBackend, TapeStore } from './tape-store.js';
import { renderWhole } from './render.js';
import { encodeWav, decodeWav } from './wav.js';
import { createEngine, chCtl, CH, G, IN, OUT, CMD, INPUT, REC, VOLTS, VOLTS_PER_FULL_SCALE_OUT } from './engine-host.js';
const module = new WebAssembly.Module(readFileSync(new URL('./portadaw.wasm', import.meta.url)));
const e = createEngine(module, 48000, 60);
let phase = 0;
function run(seconds, tone, outJack) {
  let acc = 0, n = 0;
  const blocks = Math.floor(seconds * 48000 / 128);
  for (let b = 0; b < blocks; b++) {
    const inp = e.input(IN.ML1, 128);
    for (let i = 0; i < 128; i++) inp[i] = tone ? Math.fround(0.5 * Math.sin(2 * Math.PI * 1000 * (phase + i) / 48000)) : 0;
    phase += 128;
    e.process(128);
    if (b > blocks * 2 / 5) { const o = e.output(outJack, 128); for (let i = 0; i < 128; i++) { acc += o[i] * o[i]; n++; } }
  }
  return 20 * Math.log10(Math.sqrt(acc / n) * VOLTS_PER_FULL_SCALE_OUT);
}
const line = (name, v) => console.log(`${name} phones L  ${v.toFixed(3)} dBV`);
e.patch(IN.ML1, 1, VOLTS.MIC);
e.set(chCtl(0, CH.FADER), 0.8); e.set(G.MASTER, 0.8); e.set(G.MONITOR_LEVEL, 0.8); e.set(chCtl(0, CH.PAN), 0);
line('live   ', run(1, true, OUT.PHONES_L));
e.set(chCtl(0, CH.REC_FN), REC.DIRECT);
e.send(CMD.RECORD_PLAY); e.send(CMD.PLAY);
line('record ', run(3, true, OUT.PHONES_L));
e.send(CMD.STOP); run(0.1, false, OUT.PHONES_L);
e.send(CMD.REW); run(2, false, OUT.PHONES_L); e.send(CMD.STOP); run(0.1, false, OUT.PHONES_L);
e.set(chCtl(0, CH.REC_FN), REC.SAFE); e.set(chCtl(0, CH.INPUT_SEL), INPUT.TAPE);
e.send(CMD.PLAY);
line('tape   ', run(1.5, false, OUT.PHONES_L));
e.send(CMD.STOP); run(0.1, false, OUT.PHONES_L);
// hand the recorded chunks to a store the way the page does, then render the whole tape
const x = e.raw;
const store = new TapeStore(new MemoryBackend());
const id = await store.create('t', 60);
for (let t = 0; t < 4; t++) for (let c = 0; c < x.pd_tape_chunks(); c++) {
  const p = x.pd_tape_chunk(t, c);
  if (p) await store.saveChunk(id, t, c, new Float32Array(x.memory.buffer, p, x.pd_tape_chunk_samples()).slice().buffer);
}
await store.updateState(id, { used: x.pd_tape_state_used?.() ?? new Float64Array(x.memory.buffer, x.pd_tape_state(), 6)[4] });
const controls = Array.from({ length: 49 }, (_, i) => e.get(i));
const { mix } = await renderWhole({ module, store, tapeId: id, controls });
const rms = ch => { let a = 0; for (let i = ch; i < mix.length; i += 2) a += mix[i] * mix[i]; return 10 * Math.log10(a / (mix.length / 2)); };
console.log(`export  frames ${mix.length / 2}  L ${rms(0).toFixed(3)} dBFS  R ${rms(1).toFixed(3)} dBFS`);
const back = decodeWav(encodeWav(mix, 48000, 24, false));
let err = 0; for (let i = 0; i < mix.length; i++) err = Math.max(err, Math.abs(back.samples[i] - mix[i]));
console.log(`wav24 round trip: ${back.channels} ch, ${back.rate} Hz, max error ${err.toExponential(1)}`);
e.raw.pd_mute_live(1);
e.set(chCtl(0, CH.INPUT_SEL), INPUT.MICLINE);
const liveMuted = run(1, true, OUT.PHONES_L);
e.set(chCtl(0, CH.INPUT_SEL), INPUT.TAPE); e.send(CMD.REW); run(2, false, OUT.PHONES_L); e.send(CMD.STOP); run(0.1, false, OUT.PHONES_L); e.send(CMD.PLAY);
const tapeMuted = run(1.5, false, OUT.PHONES_L);
console.log(`muted   live ${liveMuted.toFixed(1)} dBV (silent), tape ${tapeMuted.toFixed(3)} dBV (still heard)`);
console.log(`C-60 tape: ${x.pd_tape_chunks()} chunks/track, ${x.pd_tape_resident_chunks()} resident after the take, wasm memory ${(x.memory.buffer.byteLength / 1048576).toFixed(0)} MB`);
