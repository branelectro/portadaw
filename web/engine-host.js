// Loads portadaw.wasm and wraps its C API. Used by the AudioWorklet and by the
// Node parity test, so both run exactly the same code path.
// Control numbering mirrors src/engine.h (checked against the wasm at load time).
export const CH = { EQ_HIGH: 0, EQ_LOW: 1, EFF1: 2, EFF2: 3, PAN: 4, INPUT_SEL: 5, TRIM: 6, FADER: 7, REC_FN: 8, N: 9 };
export const chCtl = (ch, c) => ch * CH.N + c;
export const G = { ST56_LEVEL: 36, ST78_LEVEL: 37, MONITOR_LEVEL: 38, MON_LR: 39, MON_EFF1: 40, MON_EFF2: 41,
  E2_SELECT: 42, DBX_SW: 43, ZERO_RETURN: 44, PITCH: 45, MASTER: 46, GUITAR_TRIM: 47, POWER: 48 };
export const IN = { ML1: 0, ML2: 1, ML3: 2, ML4: 3, XLR_L: 4, XLR_R: 5, GUITAR: 6 };
export const OUT = { LINE_L: 0, LINE_R: 1, MON_L: 2, MON_R: 3, PHONES_L: 4, PHONES_R: 5 };
export const CMD = { STOP: 0, PLAY: 1, RECORD_PLAY: 2, REW: 3, FFWD: 4, PAUSE: 5, PUNCH: 6, PUNCH_TOGGLE: 7, COUNTER_RESET: 8 };
export const INPUT = { TAPE: 0, GUITAR: 1, MICLINE: 2 };
export const REC = { DIRECT: 0, SAFE: 1, BUS: 2 };
export const VOLTS = { MIC: Math.pow(10, -32 / 20), LINE: Math.pow(10, 8 / 20), INSTRUMENT: Math.pow(10, -12 / 20) };
export const VOLTS_PER_FULL_SCALE_OUT = 1.9953;

export function createEngine(module, sampleRate, tapeSeconds) {
  let mem;
  const imports = { env: { emscripten_notify_memory_growth() { mem = null; } } };
  const inst = new WebAssembly.Instance(module, imports);
  const x = inst.exports;
  if (x._initialize) x._initialize();
  if (!x.pd_init(sampleRate, tapeSeconds)) throw new Error('Not enough memory for the tape');
  if (x.pd_num_ctls() !== 49 || x.pd_num_in() !== 13 || x.pd_num_out() !== 9) throw new Error('control table out of step with engine.h');
  const f32 = () => (mem ||= new Float32Array(x.memory.buffer));
  const view = (ptr, n) => new Float32Array(x.memory.buffer, ptr, n);
  return {
    raw: x,
    set: x.pd_set, get: x.pd_get, send: x.pd_send, patch: x.pd_patch, latency: x.pd_latency,
    // write `frames` samples of input to a jack, run the engine, return output views
    input: (jack, frames) => view(x.pd_in(jack), frames),
    output: (jack, frames) => view(x.pd_out(jack), frames),
    process: x.pd_process,
    status: () => view(x.pd_status(), 16),
  };
}

// Panel readouts that need no running machine: control defaults, EQ and TRIM figures.
export function createHelpers(module) {
  const x = new WebAssembly.Instance(module, { env: { emscripten_notify_memory_growth() {} } }).exports;
  if (x._initialize) x._initialize();
  return { defaults: Array.from({ length: 49 }, (_, i) => x.pd_ctl_default(i)), eqDb: x.pd_eq_db, trimDb: x.pd_trim_db };
}
