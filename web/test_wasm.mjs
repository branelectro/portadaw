// Same scenario as parity.cpp, run through the WebAssembly build.
import { readFileSync } from 'node:fs';
import { createEngine, chCtl, CH, G, IN, OUT, CMD, INPUT, REC, VOLTS, VOLTS_PER_FULL_SCALE_OUT } from './engine-host.js';
const e = createEngine(new WebAssembly.Module(readFileSync(new URL('./portadaw.wasm', import.meta.url))), 48000, 900);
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
const x = e.raw;
console.log(`C-60 tape: ${x.pd_tape_chunks()} chunks/track, ${x.pd_tape_resident_chunks()} resident after the take, wasm memory ${(x.memory.buffer.byteLength / 1048576).toFixed(0)} MB`);
