// Measures the round trip of the audio path. A short chirp goes out of one output
// channel and the input channel it is wired to is recorded; the delay is where the
// recording best matches the chirp (cross-correlation), which stays reliable when
// there is hum or noise on the line. A cable from an interface output to an input
// is best; a speaker next to the microphone also works.
//
// The LoopbackMeter runs in the AudioWorklet (sample-accurate); analyze() runs in the page.

const PROBE_SECONDS = 0.01, WINDOW_SECONDS = 0.5, GAP_SECONDS = 0.25;

// Linear chirp 300 Hz -> 9 kHz with a smooth fade in and out, 1.0 peak.
export function makeProbe(rate) {
  const n = Math.round(PROBE_SECONDS * rate), f0 = 300, f1 = Math.min(9000, rate * 0.4), T = n / rate, p = new Float32Array(n);
  for (let i = 0; i < n; i++) {
    const t = i / rate, w = 0.5 - 0.5 * Math.cos(2 * Math.PI * (i + 0.5) / n);
    p[i] = w * Math.sin(2 * Math.PI * (f0 * t + (f1 - f0) * t * t / (2 * T)));
  }
  return p;
}

export class LoopbackMeter {
  // pings: how many chirps to send. level: peak amplitude of the chirp (0..1).
  start({ outCh, inCh, pings = 5, rate = 48000, level = 0.3 }) {
    Object.assign(this, { outCh, inCh, pings, rate, level, active: true, probe: makeProbe(rate), win: Math.round(WINDOW_SECONDS * rate),
      wait: Math.round(0.3 * rate), cur: null, pos: 0, captures: [] });
  }
  // Called with the worklet's channel arrays. Returns { captures, rate, level } when finished.
  process(inputs, outputs, n) {
    const inp = inputs[this.inCh], out = outputs[this.outCh];
    for (let i = 0; i < n; i++) {
      if (this.cur) {
        this.cur[this.pos] = inp ? inp[i] : 0;
        if (out && this.pos < this.probe.length) out[i] += this.probe[this.pos] * this.level;
        if (++this.pos === this.win) { this.captures.push(this.cur); this.cur = null; this.wait = Math.round(GAP_SECONDS * this.rate); }
      } else if (this.captures.length < this.pings && --this.wait <= 0) {
        this.cur = new Float32Array(this.win); this.pos = 0;
      }
    }
    if (!this.cur && this.captures.length >= this.pings) {
      this.active = false;
      return { captures: this.captures, rate: this.rate, level: this.level };
    }
    return null;
  }
}

// captures: Float32Array[] as recorded from the moment each chirp started.
// Returns { frames, spread, heard, sent, snr } or { error, heard, sent }.
export function analyze(captures, rate = 48000) {
  const probe = makeProbe(rate), N = probe.length;
  const found = [];
  for (const cap of captures) {
    const lags = cap.length - N;
    if (lags <= 0) continue;
    const corr = new Float32Array(lags);
    let best = 0, bestLag = -1;
    for (let l = 0; l < lags; l++) {
      let s = 0;
      for (let k = 0; k < N; k++) s += cap[l + k] * probe[k];
      corr[l] = s;
      if (Math.abs(s) > best) { best = Math.abs(s); bestLag = l; }
    }
    // how far the peak stands above the rest of the correlation
    let sum = 0, cnt = 0;
    for (let l = 0; l < lags; l++) if (Math.abs(l - bestLag) > N) { sum += corr[l] * corr[l]; cnt++; }
    const rms = Math.sqrt(sum / Math.max(cnt, 1)), snr = best / Math.max(rms, 1e-12);
    if (snr >= 7 && bestLag > 8) found.push({ lag: bestLag, snr });
  }
  const sent = captures.length;
  if (found.length < Math.ceil(sent / 2))
    return { error: 'No signal came back. Connect an output of your interface to an input (or put the microphone next to the speaker), and turn the level up.', heard: found.length, sent };
  const lags = found.map(f => f.lag).sort((a, b) => a - b);
  return { frames: lags[Math.floor(lags.length / 2)], spread: lags[lags.length - 1] - lags[0], heard: found.length, sent,
    snr: Math.round(20 * Math.log10(found.reduce((m, f) => Math.min(m, f.snr), 1e9))) };
}
