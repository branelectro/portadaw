import { LoopbackMeter } from './loopback.js';
import { createEngine, chCtl, CH, G, IN, OUT, VOLTS } from './engine-host.js';

class PortadawProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const { module, cassette } = options.processorOptions;
    this.e = createEngine(module, sampleRate, cassette || 60);
    this.lastSend = 0; this.lastState = '';
    this.meter = new LoopbackMeter();
    this.cap = { blocks: [], frames: 0, prev: 0, cur: null, fill: 0 };      // last playback pass, LINE OUT
    this.tone = false; this.phase = 0; this.count = 0;
    // jack routing: inMap[jack] / outMap[jack] = channel of the input / output bus, or -1
    this.route = { inMap: Array(13).fill(-1), outMap: [-1, -1, -1, -1, 0, 1, -1, -1, -1], gain: Array(13).fill(VOLTS.LINE) };
    this.port.onmessage = ({ data: m }) => {
      if (m.set) this.e.set(m.set[0], m.set[1]);
      else if (m.send !== undefined) this.e.send(m.send);
      else if (m.tone !== undefined) { this.tone = m.tone; this.applyRoute(); }
      else if (m.route) { this.route = m.route; this.applyRoute(); }
      else if (m.tapeProtect !== undefined) this.e.raw.pd_tape_protect(m.tapeProtect ? 1 : 0);
      else if (m.muteLive !== undefined) this.e.raw.pd_mute_live(m.muteLive ? 1 : 0);
      else if (m.measure) this.meter.start({ ...m.measure, rate: sampleRate });
      else if (m.latency !== undefined) this.e.latency(m.latency);
      else if (m.tapeNew !== undefined) this.e.raw.pd_tape_new(m.tapeNew);
      else if (m.tapeLoadChunk) this.loadChunk(m.tapeLoadChunk);
      else if (m.tapeRestore) { const r = m.tapeRestore; this.e.raw.pd_tape_restore(r.position, r.zero, r.protect ? 1 : 0, r.used); }
      else if (m.getControls) this.port.postMessage({ controls: Array.from({ length: 49 }, (_, i) => this.e.get(i)) });
      else if (m.captureGet) this.sendCapture();
      else if (m.flushNow) { this.flush(true); this.port.postMessage({ flushed: true }); }
    };
    this.applyRoute();
  }
  applyRoute() {
    const r = this.route;
    for (let j = 0; j < 13; j++) this.e.patch(j, r.inMap[j] >= 0 || (j === 0 && this.tone) ? 1 : 0, r.gain[j]);
  }
  // The mixdown deck: LINE OUT while the tape plays (not paused). A new pass
  // starts each time PLAY is pressed from another transport state; capped at 15 min.
  captureBlock(n) {
    const st = this.e.status(), c = this.cap;
    const playing = st[0] === 1;
    if (playing && c.prev !== 1) { c.blocks = []; c.frames = 0; c.fill = 0; c.cur = null; }
    c.prev = st[0];
    if (!playing || st[1] || c.frames >= 15 * 60 * sampleRate) return;
    const l = this.e.output(OUT.LINE_L, n), r = this.e.output(OUT.LINE_R, n);
    for (let i = 0; i < n; i++) {
      if (!c.cur || c.fill === c.cur.length) { c.cur = new Float32Array(2 * sampleRate); c.blocks.push(c.cur); c.fill = 0; }
      c.cur[c.fill++] = l[i]; c.cur[c.fill++] = r[i];
    }
    c.frames += n;
  }
  sendCapture() {
    const c = this.cap, buf = new Float32Array(2 * c.frames);
    let at = 0;
    for (const b of c.blocks) { const m = Math.min(b.length, buf.length - at); buf.set(b.subarray(0, m), at); at += m; }
    this.port.postMessage({ capture: { rate: sampleRate, frames: c.frames, buf: buf.buffer } }, [buf.buffer]);
  }
  loadChunk({ t, c, buf }) {
    const x = this.e.raw, ptr = x.pd_tape_chunk_for_load(t, c);
    if (ptr) new Float32Array(x.memory.buffer, ptr, x.pd_tape_chunk_samples()).set(new Float32Array(buf));
  }
  // Send changed tape chunks (and the deck state) to the page for saving. While
  // recording, at most one chunk every two seconds so the audio is never starved.
  flush(all, force = true) {
    const x = this.e.raw, n = x.pd_tape_chunks(), size = x.pd_tape_chunk_samples();
    let sent = 0;
    for (let t = 0; t < 4; t++)
      for (let c = 0; c < n; c++) {
        if (!x.pd_tape_changed(t, c)) continue;
        const ptr = x.pd_tape_chunk(t, c);
        if (ptr) {
          const copy = new Float32Array(size); copy.set(new Float32Array(x.memory.buffer, ptr, size));
          this.port.postMessage({ chunk: { t, c, buf: copy.buffer } }, [copy.buffer]);
        }
        x.pd_tape_clean(t, c);
        if (!all && ++sent >= 1) { this.sendState(false); return; }
      }
    this.sendState(force);
  }
  sendState(force) {
    const s = new Float64Array(this.e.raw.memory.buffer, this.e.raw.pd_tape_state(), 6);
    const state = { type: s[0], position: s[1], counterZero: s[2], protect: !!s[3], used: s[4] };
    const key = JSON.stringify(state);
    if (key === this.lastState && !force) return;
    if (!force && currentTime - (this.stateAt || 0) < 1) return;      // at most once a second
    this.lastState = key; this.stateAt = currentTime;
    this.port.postMessage({ tapeState: state });
  }
  process(inputs, outputs) {
    const out = outputs[0], inp = inputs[0] || [];
    const n = out[0].length, r = this.route;
    for (let j = 0; j < 13; j++) {
      const ch = r.inMap[j], dst = this.e.input(j, n);
      const src = ch >= 0 ? inp[ch] : null;
      if (src) dst.set(src); else dst.fill(0);
      if (j === 0 && this.tone) for (let i = 0; i < n; i++) dst[i] += 0.35 * Math.sin(2 * Math.PI * 440 * (this.phase + i) / sampleRate);
    }
    this.phase += n;
    this.e.process(n);
    this.captureBlock(n);
    if (this.meter.active) { const res = this.meter.process(inputs[0] || [], out, n); if (res) { const bufs = res.captures.map(c => c.buffer); this.port.postMessage({ measured: { captures: bufs, rate: res.rate, level: res.level } }, bufs); } }
    for (let o = 0; o < 9; o++) {
      const ch = r.outMap[o];
      if (ch < 0 || !out[ch]) continue;
      const src = this.e.output(o, n), dst = out[ch];
      for (let i = 0; i < n; i++) dst[i] += src[i];
    }
    if ((this.count += n) >= sampleRate / 40) {
      this.count = 0;
      const st = Array.from(this.e.status());
      this.port.postMessage({ status: st, cap: this.cap.frames / sampleRate });
      const recording = st[0] === 2 || st[10] || st[11] || st[12] || st[13];
      if (!recording) this.flush(true, false);
      else if ((this.lastSend += 1) >= 80) { this.lastSend = 0; this.flush(false); }
    }
    return true;
  }
}
registerProcessor('portadaw', PortadawProcessor);
