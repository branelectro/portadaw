// The round-trip measurement, checked against a simulated audio path with a known delay.
import { LoopbackMeter, analyze } from './loopback.js';
let failures = 0;
const check = (what, ok, d = '') => { console.log(`  [${ok ? 'ok' : 'FAIL'}] ${what} ${d}`); if (!ok) failures++; };

// One frame at a time: exact for any delay. `line` carries what the meter plays; the input is the
// delayed line plus whatever the options add.
function simulate(delay, { gain = 0.5, noise = 0.003, deaf = false, hum = 0, bursts = 0, ring = 0, pings = 5 } = {}) {
  const m = new LoopbackMeter(); m.start({ outCh: 1, inCh: 0, pings, rate: 48000, level: 0.3 });
  const line = new Float32Array(1 << 17); let t = 0, res = null, seed = 7, burst = 0;
  const rnd = () => ((seed = (seed * 1103515245 + 12345) >>> 0) / 4294967296 - 0.5);
  while (t < 48000 * 12 && !res) {
    let x = deaf ? 0 : line[(t - delay) & 0x1ffff] * gain;
    if (ring) x += ring * 0.5 * (line[(t - delay - 90) & 0x1ffff] + line[(t - delay - 400) & 0x1ffff]);   // echoes
    x += noise * rnd() + hum * Math.sin(2 * Math.PI * 60 * t / 48000);
    if (bursts) { if (burst > 0) { x += bursts * rnd() * 2; burst--; } else if (rnd() > 0.499) burst = 200 + Math.floor(Math.abs(rnd()) * 600); }
    const out = [new Float32Array(1), new Float32Array(1)];
    res = m.process([Float32Array.of(x)], out, 1);
    line[t & 0x1ffff] = out[1][0];
    t++;
  }
  return res ? analyze(res.captures, 48000) : null;
}
for (const d of [96, 700, 1900, 4800, 12000]) {
  const r = simulate(d);
  check(`finds a delay of ${d} frames (${(d / 48).toFixed(1)} ms)`, r && Math.abs(r.frames - d) <= 1, r && r.frames);
}
let r = simulate(4625, { gain: 0.05, noise: 0.02 });
check('finds it when the signal is weak and the line noisy', r && Math.abs(r.frames - 4625) <= 1, r && `${r.frames}, snr ${r.snr} dB`);
r = simulate(4625, { gain: 0.15, hum: 0.12, noise: 0.01 });
check('finds it through strong 60 Hz hum (larger than the signal)', r && Math.abs(r.frames - 4625) <= 1 && r.heard === 5, r && `${r.frames}, heard ${r.heard}/${r.sent}`);
r = simulate(4625, { gain: 0.15, bursts: 0.1 });
check('finds it through random noise bursts as big as the signal', r && Math.abs(r.frames - 4625) <= 1 && r.heard === 5, r && `${r.frames}, heard ${r.heard}/${r.sent}`);
r = simulate(4241, { ring: 0.5, gain: 0.5 });
check('finds the first arrival when there are echoes after it', r && Math.abs(r.frames - 4241) <= 1, r && r.frames);
r = simulate(1000, { deaf: true, noise: 0.02 });
check('reports a clear error when nothing comes back', r && r.error && r.heard === 0);
console.log(failures ? `\nFAILED (${failures})` : '\nAll loopback checks passed');
process.exit(failures ? 1 : 0);
