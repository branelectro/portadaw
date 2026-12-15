// Saves tapes in the browser. A tape is a small "meta" record (name, type, head
// position, ...) plus one record per 2 MB chunk of one track; blank chunks are
// simply absent. The backend is a plain key/value store so it can be IndexedDB in
// the browser and a Map in tests.

export class MemoryBackend {
  constructor() { this.m = new Map(); }
  async get(k) { return this.m.get(k); }
  async put(k, v) { this.m.set(k, v); }
  async del(k) { this.m.delete(k); }
  async keys(prefix) { return [...this.m.keys()].filter(k => k.startsWith(prefix)).sort(); }
}

export class IndexedDbBackend {
  constructor(name = 'portadaw') {
    this.db = new Promise((resolve, reject) => {
      const r = indexedDB.open(name, 1);
      r.onupgradeneeded = () => r.result.createObjectStore('kv');
      r.onsuccess = () => resolve(r.result);
      r.onerror = () => reject(r.error);
    });
  }
  async tx(mode, fn) {
    const db = await this.db;
    return new Promise((resolve, reject) => {
      const t = db.transaction('kv', mode);
      const req = fn(t.objectStore('kv'));
      t.oncomplete = () => resolve(req && req.result);
      t.onerror = () => reject(t.error);
      t.onabort = () => reject(t.error);
    });
  }
  get(k) { return this.tx('readonly', s => s.get(k)); }
  put(k, v) { return this.tx('readwrite', s => s.put(v, k)); }
  del(k) { return this.tx('readwrite', s => s.delete(k)); }
  keys(prefix) { return this.tx('readonly', s => s.getAllKeys(IDBKeyRange.bound(prefix, prefix + '￿'))); }
}

export class TapeStore {
  constructor(backend) { this.b = backend; this.chain = Promise.resolve(); }
  // Writes run one after another, in order; idle() resolves when all are done.
  #queue(fn) { const p = this.chain.then(fn); this.chain = p.catch(() => {}); return p; }
  idle() { return this.chain; }

  async list() {
    const ids = (await this.b.keys('tape/')).filter(k => k.endsWith('/meta'));
    const out = [];
    for (const k of ids) { const m = await this.b.get(k); if (m) out.push(m); }
    return out.sort((a, b) => b.modified - a.modified);
  }
  async create(name, type) {
    const id = Date.now().toString(36) + Math.random().toString(36).slice(2, 6);
    await this.saveMeta(id, { id, name, type, position: 0, counterZero: 0, protect: false, used: 0 });
    return id;
  }
  async meta(id) { return this.b.get(`tape/${id}/meta`); }
  saveMeta(id, meta) { return this.#queue(() => this.b.put(`tape/${id}/meta`, { ...meta, id, modified: Date.now() })); }
  // Keeps name/type from the stored meta, takes the deck state from `state`.
  async updateState(id, state) {
    const old = await this.meta(id);
    if (old) await this.saveMeta(id, { ...old, ...state });
  }
  saveChunk(id, t, c, buf) { return this.#queue(() => this.b.put(`tape/${id}/c/${t}/${c}`, buf)); }
  async chunks(id) {
    const prefix = `tape/${id}/c/`;
    const out = [];
    for (const k of await this.b.keys(prefix)) {
      const [t, c] = k.slice(prefix.length).split('/').map(Number);
      out.push({ t, c, get: () => this.b.get(k) });
    }
    return out;
  }
  async rename(id, name) { const m = await this.meta(id); if (m) await this.saveMeta(id, { ...m, name }); }
  remove(id) {
    return this.#queue(async () => { for (const k of await this.b.keys(`tape/${id}/`)) await this.b.del(k); });
  }
}
