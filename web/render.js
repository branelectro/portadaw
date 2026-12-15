// Offline mixdown of a stored tape: the same job as renderMixdown() in
// src/export.cpp. Plays the whole tape from the start through the mixer as set,
// with every record function on SAFE and no live inputs, and collects LINE OUT.
import { createEngine, chCtl, CH, G, CMD, REC, OUT } from './engine-host.js';

export const EXPORT_RATE = 48000;

// controls: array of NUM_CTLS values (the panel as it is now).
export async function renderWhole({ module, store, tapeId, controls, rate = EXPORT_RATE, onProgress }) {
  const meta = await store.meta(tapeId);
  if (!meta) throw new Error('That tape is no longer in this browser');
  const e = createEngine(module, rate, meta.type);
  const x = e.raw, size = x.pd_tape_chunk_samples();
  for (const ch of await store.chunks(tapeId)) {
    const ptr = x.pd_tape_chunk_for_load(ch.t, ch.c);
    if (ptr) new Float32Array(x.memory.buffer, ptr, size).set(new Float32Array(await ch.get()));
  }
  x.pd_tape_restore(0, 0, 0, meta.used);
  for (let i = 0; i < controls.length; i++) e.set(i, controls[i]);
  for (let t = 0; t < 4; t++) e.set(chCtl(t, CH.REC_FN), REC.SAFE);
  e.set(G.POWER, 1); e.set(G.ZERO_RETURN, 0);
  e.send(CMD.PLAY);
  const speed = 1 + 0.1 * (2 * controls[G.PITCH] - 1);
  const total = Math.floor((meta.used / 48000 / speed + 0.5) * rate);
  const mix = new Float32Array(total * 2);
  const BLOCK = 512;
  for (let done = 0, b = 0; done < total; done += BLOCK, b++) {
    const n = Math.min(BLOCK, total - done);
    e.process(n);
    const l = e.output(OUT.LINE_L, n), r = e.output(OUT.LINE_R, n);
    for (let i = 0; i < n; i++) { mix[2 * (done + i)] = l[i]; mix[2 * (done + i) + 1] = r[i]; }
    if (onProgress && b % 64 === 0) await onProgress(done / total);
  }
  return { mix, rate };
}
