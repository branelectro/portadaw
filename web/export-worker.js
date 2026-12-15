// Runs the whole-tape mixdown off the page's thread, in its own copy of the
// engine, reading the saved tape from browser storage.
import { TapeStore, IndexedDbBackend } from './tape-store.js';
import { renderWhole } from './render.js';

self.onmessage = async ({ data }) => {
  try {
    const module = await WebAssembly.compileStreaming(fetch(new URL('portadaw.wasm', import.meta.url)));
    const { mix, rate } = await renderWhole({
      module, store: new TapeStore(new IndexedDbBackend()), tapeId: data.tapeId, controls: data.controls,
      onProgress: f => self.postMessage({ progress: f }),
    });
    self.postMessage({ mix, rate }, [mix.buffer]);
  } catch (err) { self.postMessage({ error: err.message }); }
};
