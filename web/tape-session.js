// Connects the engine (in the AudioWorklet) to the TapeStore: saves what the
// engine reports as changed, and loads a stored tape back into it.
export class TapeSession {
  constructor(node, store) {
    this.node = node; this.store = store; this.id = null;
    this.pendingFlush = [];
    this.onSaved = () => {};
    node.port.addEventListener('message', ({ data: m }) => this.#message(m));
    node.port.start?.();
  }
  #message(m) {
    if (!this.id) return;
    if (m.chunk) this.store.saveChunk(this.id, m.chunk.t, m.chunk.c, m.chunk.buf).then(() => this.onSaved());
    else if (m.tapeState) this.store.updateState(this.id, m.tapeState);
    else if (m.flushed) this.pendingFlush.shift()?.();
  }
  // Ask the engine to send everything not yet saved, and wait until it is stored.
  async flush() {
    if (!this.id) return;
    await new Promise(res => { this.pendingFlush.push(res); this.node.port.postMessage({ flushNow: true }); });
    await this.store.idle();
  }
  async #insert(id, meta, chunks) {
    this.node.port.postMessage({ send: 0 });                 // STOP
    this.node.port.postMessage({ tapeNew: meta.type });
    for (const ch of chunks) {
      const buf = await ch.get();
      this.node.port.postMessage({ tapeLoadChunk: { t: ch.t, c: ch.c, buf } }, [buf]);
    }
    this.node.port.postMessage({ tapeRestore: { position: meta.position, zero: meta.counterZero, protect: meta.protect, used: meta.used } });
    this.id = id;
  }
  async newTape(name, type) {
    await this.flush();
    this.id = null;
    const id = await this.store.create(name, type);
    await this.#insert(id, await this.store.meta(id), []);
    return id;
  }
  async open(id) {
    await this.flush();
    this.id = null;
    const meta = await this.store.meta(id);
    if (!meta) throw new Error('That tape is no longer in this browser');
    await this.#insert(id, meta, await this.store.chunks(id));
    return meta;
  }
  async remove(id) {
    if (id === this.id) this.id = null;
    await this.store.remove(id);
  }
}
