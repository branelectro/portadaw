// WAV writer for the stereo export. `mix` is interleaved L/R float, 1.0 = full scale.
export function peakOf(mix) {
  let p = 0;
  for (let i = 0; i < mix.length; i++) { const a = Math.abs(mix[i]); if (a > p) p = a; }
  return p;
}
// Same rule as the Linux export: optionally raise the loudest peak to -1 dBFS.
export function gainFor(mix, normalise) {
  if (!normalise) return 1;
  const p = peakOf(mix);
  return p > 1e-5 ? Math.pow(10, -1 / 20) / p : 1;
}

export function encodeWav(mix, sampleRate, bits, normalise) {
  const gain = gainFor(mix, normalise);
  const bytes = bits / 8, frames = mix.length / 2, data = mix.length * bytes;
  const out = new DataView(new ArrayBuffer(44 + data));
  const tag = (o, s) => { for (let i = 0; i < 4; i++) out.setUint8(o + i, s.charCodeAt(i)); };
  tag(0, 'RIFF'); out.setUint32(4, 36 + data, true); tag(8, 'WAVE'); tag(12, 'fmt ');
  out.setUint32(16, 16, true); out.setUint16(20, 1, true); out.setUint16(22, 2, true);
  out.setUint32(24, sampleRate, true); out.setUint32(28, sampleRate * 2 * bytes, true);
  out.setUint16(32, 2 * bytes, true); out.setUint16(34, bits, true); tag(36, 'data'); out.setUint32(40, data, true);
  const max = bits === 16 ? 32767 : 8388607;
  let o = 44;
  for (let i = 0; i < mix.length; i++) {
    const v = Math.max(-max - 1, Math.min(max, Math.round(mix[i] * gain * max)));
    if (bits === 16) { out.setInt16(o, v, true); o += 2; }
    else { out.setUint8(o, v & 255); out.setUint8(o + 1, (v >> 8) & 255); out.setUint8(o + 2, (v >> 16) & 255); o += 3; }
  }
  return new Uint8Array(out.buffer);
}

// Reads back what encodeWav wrote (used by the tests).
export function decodeWav(u8) {
  const v = new DataView(u8.buffer, u8.byteOffset, u8.byteLength);
  const bits = v.getUint16(34, true), rate = v.getUint32(24, true), n = v.getUint32(40, true) / (bits / 8);
  const out = new Float32Array(n), max = bits === 16 ? 32768 : 8388608;
  let o = 44;
  for (let i = 0; i < n; i++) {
    if (bits === 16) { out[i] = v.getInt16(o, true) / max; o += 2; }
    else { let x = v.getUint8(o) | (v.getUint8(o + 1) << 8) | (v.getInt8(o + 2) << 16); out[i] = x / max; o += 3; }
  }
  return { rate, bits, channels: v.getUint16(22, true), samples: out };
}
