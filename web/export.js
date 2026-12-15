// The EJECT key: mix the tape down to a stereo file and hand it to the browser
// as a download.
import { encodeWav, gainFor } from './wav.js';

export const FORMATS = {
  wav24: { label: 'WAV, 24-bit', ext: '.wav', mime: 'audio/wav' },
  wav16: { label: 'WAV, 16-bit', ext: '.wav', mime: 'audio/wav' },
  mp3: { label: 'MP3, 192 kbps', ext: '.mp3', mime: 'audio/mpeg' },
};

const ask = (node, request, reply) => new Promise(res => {
  const h = ({ data }) => { if (data[reply] !== undefined) { node.port.removeEventListener('message', h); res(data[reply]); } };
  node.port.addEventListener('message', h);
  node.port.postMessage(request);
});
export const getControls = node => ask(node, { getControls: true }, 'controls');
export const getCapture = node => ask(node, { captureGet: true }, 'capture');

function encodeMp3(mix, rate, gain, onProgress) {
  return new Promise((resolve, reject) => {
    const w = new Worker(new URL('mp3-worker.js', import.meta.url));
    w.onmessage = ({ data }) => {
      if (data.progress !== undefined) onProgress?.(data.progress);
      else { w.terminate(); resolve(data.parts); }
    };
    w.onerror = e => { w.terminate(); reject(new Error(e.message || 'MP3 encoder failed')); };
    w.postMessage({ mix, rate, gain, kbps: 192 }, [mix.buffer]);
  });
}

// kind: 'whole' (whole tape through the mixer as set) or 'last' (last playback pass).
// Returns { blob, name }. onProgress(0..1, label).
export async function runExport({ node, session, kind, format, normalise, tapeName, onProgress }) {
  node.port.postMessage({ send: 0 });                       // STOP
  await session.flush();
  let mix, rate;
  if (kind === 'last') {
    const cap = await getCapture(node);
    if (!cap || !cap.frames) throw new Error('There is no playback pass to export yet. Play the tape first.');
    mix = new Float32Array(cap.buf); rate = cap.rate;
  } else {
    const controls = await getControls(node);
    ({ mix, rate } = await new Promise((resolve, reject) => {
      const w = new Worker(new URL('export-worker.js', import.meta.url), { type: 'module' });
      w.onmessage = ({ data }) => {
        if (data.progress !== undefined) onProgress?.(data.progress * (format === 'mp3' ? 0.7 : 1), 'Mixing down…');
        else { w.terminate(); data.error ? reject(new Error(data.error)) : resolve(data); }
      };
      w.onerror = e => { w.terminate(); reject(new Error(e.message || 'Mixdown failed')); };
      w.postMessage({ tapeId: session.id, controls });
    }));
  }
  let blob;
  if (format === 'mp3') {
    const gain = gainFor(mix, normalise);
    const parts = await encodeMp3(mix, rate, gain, f => onProgress?.(0.7 + 0.3 * f, 'Encoding MP3…'));
    blob = new Blob(parts, { type: FORMATS.mp3.mime });
  } else {
    blob = new Blob([encodeWav(mix, rate, format === 'wav16' ? 16 : 24, normalise)], { type: FORMATS.wav24.mime });
  }
  const safe = (tapeName || 'Mixdown').replace(/[\\/:*?"<>|]+/g, '_');
  return { blob, name: `${safe} ${kind === 'last' ? 'pass' : 'mix'}${FORMATS[format].ext}` };
}
