// Measures the round trip of the audio path: a click goes out of one output channel
// and is listened for on one input channel (a cable from an interface output to an
// input, or a speaker next to the microphone). Runs inside the AudioWorklet, so the
// result is in sample frames and does not depend on any timer.
export class LoopbackMeter {
  // pings: how many clicks to send; the median of the delays is the result.
  start({ outCh, inCh, pings = 5, rate = 48000 }) {
    Object.assign(this, { outCh, inCh, pings, rate, active: true, frame: 0, sentAt: -1, next: Math.round(rate * 0.4),
      delays: [], misses: 0, noise: 0, noiseN: 0, peakNoise: 0, sent: 0, result: null });
  }
  // inputs / outputs are the worklet's channel arrays; returns the result when finished.
  process(inputs, outputs, n) {
    const inp = inputs[this.inCh], out = outputs[this.outCh];
    for (let i = 0; i < n; i++, this.frame++) {
      const x = inp ? inp[i] : 0, ax = Math.abs(x);
      if (this.sentAt < 0) {                                   // quiet part: learn the noise level
        if (ax > this.peakNoise) this.peakNoise = ax;
        if (this.frame >= this.next && this.sent < this.pings) {
          this.sentAt = this.frame; this.sent++; this.peakFloor = this.peakNoise; this.peakNoise = 0;
        }
      } else {
        const wait = this.frame - this.sentAt;
        const thr = Math.max(0.02, this.peakFloor * 6);
        if (wait > 4 && ax > thr) {                            // first clear arrival of the click
          this.delays.push(wait); this.sentAt = -1; this.next = this.frame + Math.round(this.rate * 0.4);
        } else if (wait > this.rate * 0.5) {                   // nothing came back
          this.misses++; this.sentAt = -1; this.next = this.frame + Math.round(this.rate * 0.4);
        }
      }
      if (out && this.sentAt >= 0 && this.frame - this.sentAt < 12) out[i] += 0.5 * (1 - (this.frame - this.sentAt) / 12);
    }
    if (this.sentAt < 0 && this.sent >= this.pings) {
      this.active = false;
      const d = [...this.delays].sort((a, b) => a - b);
      this.result = d.length >= Math.ceil(this.pings / 2)
        ? { frames: d[Math.floor(d.length / 2)], spread: d[d.length - 1] - d[0], heard: d.length, sent: this.pings }
        : { error: 'No signal came back. Connect an output of your interface to an input (or put the microphone next to the speaker), and turn the level up.', heard: d.length, sent: this.pings };
      return this.result;
    }
    return null;
  }
}
