// MP3 encoding (lamejs, LGPL) in a worker so the page stays responsive.
importScripts('vendor/lame.min.js');
onmessage = ({ data: { mix, rate, gain, kbps } }) => {
  const enc = new lamejs.Mp3Encoder(2, rate, kbps);
  const parts = [], N = 1152 * 8, l = new Int16Array(N), r = new Int16Array(N);
  const frames = mix.length / 2;
  for (let at = 0; at < frames; at += N) {
    const n = Math.min(N, frames - at);
    for (let i = 0; i < n; i++) {
      l[i] = Math.max(-32768, Math.min(32767, Math.round(mix[2 * (at + i)] * gain * 32767)));
      r[i] = Math.max(-32768, Math.min(32767, Math.round(mix[2 * (at + i) + 1] * gain * 32767)));
    }
    const b = enc.encodeBuffer(l.subarray(0, n), r.subarray(0, n));
    if (b.length) parts.push(b);
    if ((at / N) % 32 === 0) postMessage({ progress: at / frames });
  }
  const tail = enc.flush();
  if (tail.length) parts.push(tail);
  postMessage({ parts });
};
