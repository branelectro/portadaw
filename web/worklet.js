import { createEngine, chCtl, CH, G, IN, OUT, VOLTS } from './engine-host.js';

class PortadawProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const { module, tapeSeconds } = options.processorOptions;
    this.e = createEngine(module, sampleRate, tapeSeconds);
    this.tone = false; this.phase = 0; this.micOn = false; this.count = 0;
    this.port.onmessage = ({ data: m }) => {
      if (m.set) this.e.set(m.set[0], m.set[1]);
      else if (m.send !== undefined) this.e.send(m.send);
      else if (m.tone !== undefined) this.tone = m.tone;
      else if (m.mic !== undefined) { this.micOn = m.mic; this.e.patch(IN.ML1, m.mic || this.tone, VOLTS.MIC); }
      else if (m.latency !== undefined) this.e.latency(m.latency);
    };
    this.e.patch(IN.ML1, 1, VOLTS.MIC);
  }
  process(inputs, outputs) {
    const out = outputs[0];
    const n = out[0].length;
    const mic = inputs[0] && inputs[0][0];
    const dst = this.e.input(IN.ML1, n);
    for (let i = 0; i < n; i++) {
      let s = this.micOn && mic ? mic[i] : 0;
      if (this.tone) s += 0.35 * Math.sin(2 * Math.PI * 440 * (this.phase + i) / sampleRate);
      dst[i] = s;
    }
    this.phase += n;
    this.e.process(n);
    out[0].set(this.e.output(OUT.PHONES_L, n));
    if (out[1]) out[1].set(this.e.output(OUT.PHONES_R, n));
    if ((this.count += n) >= sampleRate / 20) { this.count = 0; this.port.postMessage({ status: Array.from(this.e.status()) }); }
    return true;
  }
}
registerProcessor('portadaw', PortadawProcessor);
