// The round-trip measurement, checked against a simulated audio path with a known delay.
import { LoopbackMeter } from './loopback.js';
let failures = 0;
const check = (what, ok, d = '') => { console.log(`  [${ok ? 'ok' : 'FAIL'}] ${what} ${d}`); if (!ok) failures++; };

function simulate(delay, { gain = 0.5, noise = 0.003, deaf = false } = {}) {
  const m = new LoopbackMeter(); m.start({ outCh: 1, inCh: 0, pings: 5, rate: 48000 });
  const line = new Float32Array(1 << 16); let t = 0, res = null, seed = 1;
  const rnd = () => ((seed = (seed * 1103515245 + 12345) >>> 0) / 4294967296 - 0.5);
  while (t < 48000 * 6 && !res) {                       // one frame at a time: exact for any delay
    const inp = [Float32Array.of(deaf ? noise * rnd() : line[(t - delay) & 0xffff] * gain + noise * rnd())];
    const out = [new Float32Array(1), new Float32Array(1)];
    res = m.process(inp, out, 1);
    line[t & 0xffff] = out[1][0];
    t++;
  }
  return res;
}
for (const d of [96, 700, 1900, 4800]) {
  const r = simulate(d);
  check(`finds a delay of ${d} frames (${(d / 48).toFixed(1)} ms)`, r && Math.abs(r.frames - d) <= 1, r && r.frames);
}
let r = simulate(2400, { gain: 0.2, noise: 0.01 });
check('finds it in a noisy, quiet loop', r && Math.abs(r.frames - 2400) <= 1, r && r.frames);
r = simulate(1000, { deaf: true });
check('reports a clear error when nothing comes back', r && r.error && r.heard === 0);
console.log(failures ? `\nFAILED (${failures})` : '\nAll loopback checks passed');
process.exit(failures ? 1 : 0);
