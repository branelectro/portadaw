// The front panel on a <canvas>: a port of the Cairo drawing and mouse/keyboard
// handling in src/gui.cpp. Coordinates are pixels of the reference photo scaled to
// 1600 px wide, as there. Keep the two in step when the panel changes.
import { draw as drawRuns, width as runsWidth, modelRuns, noiseRuns, makerRuns } from './wordmarks.js';
import { CH, G, CMD, chCtl } from './engine-host.js';

export const VX = 108, VY = 362, VW = 1424, VH = 948;   // visible part of the panel
const PI = Math.PI;

const KNOB = 0, FADER_W = 1, TRIM_W = 2, SWITCH_V = 3, SWITCH_H = 4, PUSH = 5, KEY = 6, JACK = 7, PITCH_W = 8, BUTTON_W = 9;
const K = { RECORD: 0, PLAY: 1, REW: 2, FFWD: 3, STOP: 4, PAUSE: 5, EJECT: 6 };
const B = { COUNTER: 0, PATCHBAY: 1, DOOR: 2, RESET: 3, PUNCH: 99 };
const T = { STOP: 0, PLAY: 1, RECORD: 2, REW: 3, FFWD: 4 };
const REC_DIRECT = 0, REC_SAFE = 1, DBX_SYNC = 0, DBX_ON = 1;
const NUM_CTLS = 49, ST56_LEVEL = 36, CH_CTLS = 9;
const { EQ_HIGH, EQ_LOW, EFF1, EFF2, PAN, INPUT_SEL, TRIM, FADER, REC_FN } = CH;
const { ST78_LEVEL, MONITOR_LEVEL, MON_LR, MON_EFF1, MON_EFF2, E2_SELECT, DBX_SW, ZERO_RETURN, PITCH, MASTER, GUITAR_TRIM, POWER } = G;

// Jack numbering, as in src/engine.h
export const IN = { ML1: 0, XLR_L: 4, XLR_R: 5, GUITAR: 6, ST56L: 7, ST56R: 8, ST78L: 9, ST78R: 10, SUB_L: 11, SUB_R: 12 };
export const OUT = { LINE_L: 0, LINE_R: 1, MON_L: 2, MON_R: 3, PHONES_L: 4, PHONES_R: 5, FX1: 6, FX2: 7, SYNC: 8 };

const hexCache = new Map();
const css = (hex, a = 1) => {
  const k = hex * 2 + (a === 1 ? 0 : 1) + ':' + a;
  let v = hexCache.get(k);
  if (!v) { v = `rgba(${(hex >> 16) & 255},${(hex >> 8) & 255},${hex & 255},${a})`; hexCache.set(k, v); }
  return v;
};

// ---- tape reel geometry (Tape::radiusSupply etc.) -------------------------------
const RATE = 48000, HUB = 0.011, THICK = 17.5e-6, SPEED = 0.095;
export const tapeSeconds = cassette => cassette * 15;
const radiusTakeUp = pos => Math.sqrt(HUB * HUB + Math.max(pos, 0) / RATE * SPEED * THICK / PI);
const radiusSupply = (pos, length) => Math.sqrt(HUB * HUB + Math.max(length - pos, 0) / RATE * SPEED * THICK / PI);

const switchPositions = ctl => (ctl === ZERO_RETURN || ctl === E2_SELECT || ctl === POWER ? 2 : 3);
const switchSlot = (ctl, v) => (ctl === ZERO_RETURN ? (v ? 0 : 1) : ctl === POWER ? (v ? 1 : 0) : v);
const slotValue = (ctl, slot) => (ctl === ZERO_RETURN ? (slot === 0 ? 1 : 0) : ctl === POWER ? (slot === 1 ? 1 : 0) : slot);

const CHX = [218, 383, 548, 712];
function buildWidgets() {
  const w = [];
  const add = (kind, id, x, y, wd, h, colour = 0, output = false) => w.push({ kind, id, x, y, w: wd, h, colour, output });
  for (let c = 0; c < 4; c++) {
    const x = CHX[c];
    add(KNOB, chCtl(c, EQ_HIGH), x, 553, 66, 66, 0);
    add(KNOB, chCtl(c, EQ_LOW), x, 636, 66, 66, 0);
    add(KNOB, chCtl(c, EFF1), x - 2, 722, 66, 66, 1);
    add(KNOB, chCtl(c, EFF2), x - 2, 805, 66, 66, 1);
    add(KNOB, chCtl(c, PAN), x - 3, 892, 66, 66, 2);
    add(SWITCH_V, chCtl(c, REC_FN), x + 81, 866, 34, 60);
    add(SWITCH_V, chCtl(c, INPUT_SEL), x - 4, 986, 34, 60);
    add(TRIM_W, chCtl(c, TRIM), x - 7, 1128, 40, 170);
    add(FADER_W, chCtl(c, FADER), x + 66, 1083, 60, 234);
  }
  add(KNOB, ST56_LEVEL, 878, 565, 66, 66, 3);
  add(KNOB, ST78_LEVEL, 1043, 565, 66, 66, 3);
  add(KNOB, MONITOR_LEVEL, 1043, 698, 66, 66, 3);
  add(PUSH, MON_LR, 959, 647, 36, 36);
  add(PUSH, MON_EFF1, 959, 693, 36, 36);
  add(PUSH, MON_EFF2, 959, 740, 36, 36);
  add(SWITCH_V, DBX_SW, 1125, 592, 30, 64);
  add(SWITCH_V, ZERO_RETURN, 1125, 700, 30, 46);
  add(SWITCH_H, E2_SELECT, 873, 833, 58, 28);
  add(PITCH_W, PITCH, 1389, 618, 104, 104);
  add(FADER_W, MASTER, 940, 1058, 60, 260);
  [1056, 1125, 1194, 1263, 1332, 1401, 1482].forEach((x, i) => add(KEY, i, x, 1252, 62, 74));
  add(BUTTON_W, B.COUNTER, 1289, 711, 30, 30);
  add(BUTTON_W, B.DOOR, 1270, 952, 500, 270);
  // rear panel strip
  add(SWITCH_H, POWER, 215, 390, 50, 28);
  add(JACK, IN.XLR_L, 352, 390, 34, 34);
  add(JACK, IN.XLR_R, 410, 390, 34, 34);
  add(JACK, IN.GUITAR, 535, 390, 34, 34);
  add(KNOB, GUITAR_TRIM, 605, 390, 42, 42, 2);
  add(BUTTON_W, B.PATCHBAY, 1390, 390, 150, 34);
  add(BUTTON_W, B.RESET, 1288, 390, 24, 24);
  const jack = (out, id, x, y) => add(JACK, id, x, y, 30, 30, 0, out);
  jack(false, IN.SUB_L, 228, 446); jack(false, IN.SUB_R, 290, 446);
  jack(true, OUT.SYNC, 379, 446);
  jack(true, OUT.LINE_L, 462, 446); jack(true, OUT.LINE_R, 522, 446);
  jack(true, OUT.MON_L, 597, 446); jack(true, OUT.MON_R, 653, 446);
  jack(true, OUT.FX1, 846, 446); jack(true, OUT.FX2, 946, 446);
  jack(false, IN.ST56L, 1025, 446); jack(false, IN.ST56R, 1059, 446);
  jack(false, IN.ST78L, 1134, 446); jack(false, IN.ST78R, 1168, 446);
  for (let c = 0; c < 4; c++) jack(false, IN.ML1 + c, CHX[c] - 48, 1263);
  jack(true, OUT.PHONES_L, 797, 1263); jack(true, OUT.PHONES_R, 828, 1263);
  add(BUTTON_W, B.PUNCH, 893, 1263, 40, 30);
  return w;
}

export class Panel {
  // hooks: setCtl(i, v), send(cmd), eject(), patchBay(), factoryReset(), jackClick(out, id, clientX, clientY),
  //        tapeMenu(clientX, clientY), jackInfo(out, id) -> {label, live, text}, helpers: {eqDb, trimDb}
  constructor(canvas, hooks, { defaults, version = '' } = {}) {
    this.canvas = canvas; this.ctx = canvas.getContext('2d'); this.hooks = hooks; this.version = version;
    this.widgets = buildWidgets();
    this.defaults = defaults || new Array(NUM_CTLS).fill(0);
    this.ctl = Float32Array.from(this.defaults);
    this.ctl[POWER] = 1;
    this.status = new Array(16).fill(0);
    this.tape = { type: 60, protect: false, name: '' };
    this.hover = -1; this.drag = -1; this.dragY = 0; this.dragValue = 0;
    this.recLatch = false; this.noTrackNote = 0; this.pressedKey = -1;
    this.reelA = 0; this.reelB = 0; this.blink = 0; this.last = 0;
    this.dirty = true;
    this.#listen();
  }

  armed() { for (let t = 0; t < 4; t++) if (Math.round(this.ctl[chCtl(t, REC_FN)]) !== REC_SAFE) return true; return false; }
  setCtl(i, v) { this.ctl[i] = v; this.hooks.setCtl(i, v); }
  // value changed from outside (settings restored): update without echoing
  loadCtl(arr) { for (let i = 0; i < NUM_CTLS; i++) if (typeof arr[i] === 'number') this.ctl[i] = arr[i]; this.ctl[POWER] = 1; for (let i = 0; i < NUM_CTLS; i++) this.hooks.setCtl(i, this.ctl[i]); }

  // ---- geometry ---------------------------------------------------------------
  size() { const r = this.canvas.getBoundingClientRect(); return { W: r.width, H: r.height, left: r.left, top: r.top }; }
  scale() { const { W, H } = this.size(); return Math.min(W / VW, H / VH); }
  toPanel(cx, cy) {
    const { W, H, left, top } = this.size(), sc = Math.min(W / VW, H / VH);
    return { x: (cx - left - (W - VW * sc) / 2) / sc + VX, y: (cy - top - (H - VH * sc) / 2) / sc + VY };
  }
  // client (viewport) position of a panel point, for tests and menus
  toClient(x, y) {
    const { W, H, left, top } = this.size(), sc = Math.min(W / VW, H / VH);
    return { x: left + (W - VW * sc) / 2 + (x - VX) * sc, y: top + (H - VH * sc) / 2 + (y - VY) * sc };
  }
  hit(x, y) {
    for (let i = this.widgets.length - 1; i >= 0; i--) {
      const w = this.widgets[i];
      if (Math.abs(x - w.x) <= w.w / 2 && Math.abs(y - w.y) <= w.h / 2) return i;
    }
    return -1;
  }
  find(kind, id) { return this.widgets.find(w => w.kind === kind && w.id === id); }

  // ---- drawing primitives --------------------------------------------------------
  rrect(x, y, w, h, r) {
    const c = this.ctx;
    c.beginPath();
    c.moveTo(x + r, y);
    c.arc(x + w - r, y + r, r, -PI / 2, 0);
    c.arc(x + w - r, y + h - r, r, 0, PI / 2);
    c.arc(x + r, y + h - r, r, PI / 2, PI);
    c.arc(x + r, y + r, r, PI, 1.5 * PI);
    c.closePath();
  }
  box(x, y, w, h, r, colour, a = 1) { this.rrect(x, y, w, h, r); this.ctx.fillStyle = css(colour, a); this.ctx.fill(); }
  text(x, y, s, size, align = 0, colour = 0xdfe8ee, bold = true, italic = false) {
    const c = this.ctx;
    c.font = `${italic ? 'italic ' : ''}${bold ? 'bold ' : ''}${size}px "DejaVu Sans", Verdana, sans-serif`;
    c.textAlign = align === 0 ? 'left' : align === 0.5 ? 'center' : 'right';
    c.fillStyle = css(colour);
    c.fillText(s, x, y);
  }
  line(x1, y1, x2, y2, colour, width = 1.5) {
    const c = this.ctx;
    c.strokeStyle = css(colour); c.lineWidth = width; c.lineCap = 'butt';
    c.beginPath(); c.moveTo(x1, y1); c.lineTo(x2, y2); c.stroke();
  }
  disc(x, y, r, colour) { const c = this.ctx; c.beginPath(); c.arc(x, y, Math.max(r, 0), 0, 2 * PI); c.fillStyle = css(colour); c.fill(); }
  led(x, y, w, h, on, colour) {
    if (on) { this.box(x - w / 2 - 3, y - h / 2 - 3, w + 6, h + 6, 5, colour, 0.28); this.box(x - w / 2, y - h / 2, w, h, 2, colour); }
    else this.box(x - w / 2, y - h / 2, w, h, 2, 0x3a3f45);
  }
  measure(s, size, bold = true) { const c = this.ctx; c.font = `${bold ? 'bold ' : ''}${size}px "DejaVu Sans", Verdana, sans-serif`; return c.measureText(s).width; }

  // ---- controls -------------------------------------------------------------------
  drawKnob(w, v) {
    const cap = [0x6f9fd8, 0x3fb8a4, 0x2e3338, 0xe79a3c], r = w.w * 0.40;
    for (let i = 0; i <= 10; i++) {
      const a = (-225 + 27 * i) * PI / 180;
      this.line(w.x + Math.cos(a) * (r + 4), w.y + Math.sin(a) * (r + 4), w.x + Math.cos(a) * (r + 9), w.y + Math.sin(a) * (r + 9), 0xc8d4dd, 1.2);
    }
    this.disc(w.x + 2, w.y + 3, r + 2, 0x1c2b3a);
    this.disc(w.x, w.y, r, 0x2b3137);
    for (let i = 0; i < 28; i++) {
      const a = i * 2 * PI / 28 + v * 4.7;
      this.line(w.x + Math.cos(a) * r * 0.74, w.y + Math.sin(a) * r * 0.74, w.x + Math.cos(a) * r * 0.97, w.y + Math.sin(a) * r * 0.97, 0x565e66, 1.6);
    }
    this.disc(w.x, w.y, r * 0.66, 0xd5d8d6);
    this.disc(w.x, w.y, r * 0.50, cap[w.colour]);
    const a = (-225 + 270 * v) * PI / 180;
    this.line(w.x + Math.cos(a) * r * 0.12, w.y + Math.sin(a) * r * 0.12, w.x + Math.cos(a) * r * 0.96, w.y + Math.sin(a) * r * 0.96, 0xffffff, 3.2);
  }
  drawFader(w, v) {
    const master = w.id === MASTER;
    const top = master ? 943 : 990, bottom = master ? 1173 : 1165;
    const slotTop = top - (master ? 14 : 18), slotBot = bottom + 26;
    this.box(w.x - 26, slotTop - 4, 52, slotBot - slotTop + 8, 3, 0x2c5071);
    this.box(w.x - 7, slotTop, 14, slotBot - slotTop, 3, 0x0d1116);
    for (let i = 0; i <= 10; i++) {
      const y = bottom - (bottom - top) * i / 10;
      this.text(w.x - 40, y + 4, String(i), 10, 1);
      this.line(w.x - 37, y, w.x - 30, y, 0xc8d4dd, 1.2);
    }
    this.box(w.x - 39, bottom - (bottom - top) * 0.8, 8, (bottom - top) * 0.1, 1, 0xc8d4dd, 0.45);
    const y = bottom - (bottom - top) * v;
    this.box(w.x - 18, y - 27, 40, 60, 4, 0x14202c, 0.45);
    this.box(w.x - 20, y - 30, 40, 60, 4, 0xd9d8ce);
    for (let i = -3; i <= 3; i++) this.line(w.x - 19, y + i * 8, w.x + 19, y + i * 8, i === 0 ? 0xc0392b : 0xaaa99f, i === 0 ? 3 : 2);
  }
  drawTrim(w, v) {
    const top = 1090, bottom = 1180;
    this.box(w.x - 8, 1040, 16, 172, 3, 0x0d1116);
    this.text(w.x - 15, top + 14, 'MIC', 9, 1);
    this.text(w.x - 15, bottom + 2, 'LINE', 9, 1);
    this.text(w.x - 12, 1208, 'TRIM', 9, 1);
    for (let i = 1; i < 10; i++) {
      const y = top + 17 + (bottom - top - 20) * i / 10;
      this.line(w.x - 14, y, w.x - 11, y, 0xc8d4dd, 1);
    }
    const y = bottom - (bottom - top) * v;
    this.box(w.x - 7, y - 30, 14, 60, 3, 0xe4e3da);
    this.line(w.x, y - 24, w.x, y + 24, 0xa9a89e, 2);
  }
  drawSwitch(w, pos, count) {
    const vert = w.kind === SWITCH_V;
    const len = vert ? w.h : w.w, th = vert ? w.w * 0.55 : w.h * 0.62;
    if (vert) this.box(w.x - th / 2, w.y - len / 2, th, len, 3, 0x14191f); else this.box(w.x - len / 2, w.y - th / 2, len, th, 3, 0x14191f);
    const cap = len / count + 6;
    const at = -len / 2 + 2 + (len - 4 - cap) * (count > 1 ? pos / (count - 1) : 0);
    if (vert) {
      this.box(w.x - th / 2 + 2, w.y + at, th - 4, cap, 2, 0xe4e3da);
      for (let i = 1; i < 4; i++) this.line(w.x - th / 2 + 3, w.y + at + cap * i / 4, w.x + th / 2 - 3, w.y + at + cap * i / 4, 0x8d8c84, 1.2);
    } else {
      this.box(w.x + at, w.y - th / 2 + 2, cap, th - 4, 2, 0xe4e3da);
      for (let i = 1; i < 4; i++) this.line(w.x + at + cap * i / 4, w.y - th / 2 + 3, w.x + at + cap * i / 4, w.y + th / 2 - 3, 0x8d8c84, 1.2);
    }
  }
  drawJack(w) {
    const live = this.hooks.jackInfo(w.output, w.id).live;
    const xlr = !w.output && (w.id === IN.XLR_L || w.id === IN.XLR_R);
    const r = xlr ? 15 : 10;
    this.disc(w.x, w.y, r + 2, 0x9fb3c2);
    this.disc(w.x, w.y, r, 0x161b21);
    if (xlr && !live) for (let i = 0; i < 3; i++) this.disc(w.x + 6 * Math.cos(i * 2.1 - 1.57), w.y + 6 * Math.sin(i * 2.1 - 1.57), 2, 0x8b97a2);
    if (live) { this.disc(w.x, w.y, r - 1, w.output ? 0xc0392b : 0xd8b13a); this.disc(w.x, w.y, r - 6, 0x23282e); }
  }
  drawKey(w, down, half) {
    const c = this.ctx, dy = down ? 6 : half ? 3 : 0;
    this.box(w.x - 34, w.y - 40, 68, 84, 3, 0x1a2531);
    const x = w.x - 30, y = w.y - 36 + dy;
    this.box(x, y, 60, 72, 3, down ? 0xc9c8bd : 0xe3e2d8);
    this.box(x, y + 64, 60, 8, 2, 0xb3b2a8);
    const cx = w.x, cy = w.y - 14 + dy, ink = 0x55585c;
    const stroke = () => { c.strokeStyle = css(ink); c.lineWidth = 1.6; c.stroke(); };
    const tri = (ox, dir) => {
      c.beginPath(); c.moveTo(cx + ox - 6 * dir, cy - 7); c.lineTo(cx + ox + 6 * dir, cy); c.lineTo(cx + ox - 6 * dir, cy + 7); c.closePath(); stroke();
    };
    switch (w.id) {
      case K.RECORD: this.disc(cx, cy, 8, 0xb53a2e); break;
      case K.PLAY: tri(0, 1); break;
      case K.REW: tri(-7, -1); tri(7, -1); break;
      case K.FFWD: tri(-7, 1); tri(7, 1); break;
      case K.STOP: c.beginPath(); c.rect(cx - 7, cy - 7, 14, 14); stroke(); break;
      case K.PAUSE: this.line(cx - 4, cy - 8, cx - 4, cy + 8, ink, 3); this.line(cx + 5, cy - 8, cx + 5, cy + 8, ink, 3); break;
      case K.EJECT:
        c.beginPath(); c.moveTo(cx, cy - 8); c.lineTo(cx + 9, cy + 2); c.lineTo(cx - 9, cy + 2); c.closePath(); stroke();
        this.line(cx - 9, cy + 7, cx + 9, cy + 7, ink, 2);
        this.text(cx, cy + 27, 'export', 9, 0.5, ink);
        break;
    }
  }
  wordmarkColour(c) { return css(c); }

  drawStaticPanel() {
    const c = this.ctx, t = (...a) => this.text(...a), b = (...a) => this.box(...a), ln = (...a) => this.line(...a);
    b(VX + 2, VY + 4, VW - 4, VH - 8, 20, 0x33597c);
    b(112, 418, 1420, 82, 26, 0x3f6a90);
    b(112, 498, 1418, 792, 8, 0x46729a);
    ln(120, 500, 1526, 500, 0x2b4a68, 3);
    b(118, 368, 1404, 46, 8, 0x2f506f);
    t(146, 395, 'POWER', 11);
    t(323, 395, 'L', 11, 0.5);
    t(381, 388, 'XLR', 9, 0.5); t(381, 401, 'IN', 9, 0.5);
    t(440, 395, 'R', 11, 0.5);
    t(514, 395, 'GUITAR IN', 11, 1);
    t(640, 395, 'TRIM', 10, 0);
    t(760, 395, 'rear panel  ·  click any jack to patch it', 11, 0, 0x9fb7ca, false);
    // The paper-clip hole.
    t(1272, 394, 'RESET', 10, 1);
    this.disc(1288, 390, 8, 0x8fa3b5); this.disc(1288, 390, 6, 0x1a2531); this.disc(1288, 390, 3, 0x05070a);
    const two = (x, a, bb) => { t(x, 473, a, 10, 0.5); t(x, 486, bb, 10, 0.5); };
    t(228, 480, 'L', 10, 0.5); two(260, 'SUB', 'IN'); t(290, 480, 'R', 10, 0.5);
    two(379, 'SYNC', 'OUT');
    t(462, 480, 'L', 10, 0.5); two(492, 'LINE', 'OUT'); t(522, 480, 'R', 10, 0.5);
    t(597, 480, 'L', 10, 0.5); two(625, 'MON', 'OUT'); t(653, 480, 'R', 10, 0.5);
    two(846, 'EFFECT 1', 'SEND');
    two(946, 'EFFECT 2 SEND/', 'TAPE CUE OUT');
    t(1042, 482, '5-6', 14, 0.5); two(1096, 'STEREO', 'INPUTS'); t(1151, 482, '7-8', 14, 0.5);
    drawRuns(c, 1500, 476, makerRuns(17), true, css(0xffffff));
    for (let ch = 0; ch < 4; ch++) {
      const x = CHX[ch], l = x - 56, n = String(ch + 1);
      t(x + 57, 524, n, 22, 0.5);
      t(l, 516, 'EQ', 9); t(l, 527, 'HIGH', 9);
      t(l, 598, 'EQ', 9); t(l, 609, 'LOW', 9);
      t(l, 683, 'EFFECT 1', 9);
      t(l, 765, 'EFFECT 2/', 9); t(l, 776, 'TAPE', 9); t(l, 787, 'CUE', 9);
      t(l, 860, 'PAN', 9);
      t(x - 36, 932, 'L', 9, 0.5); t(x + 30, 932, 'R', 9, 0.5);
      b(x + 72, 505, 22, 296, 3, 0x121820);
      const lv = ['+6', '+3', '0', '-5', '-10'], ly = [556, 592, 629, 668, 706];
      for (let i = 0; i < 5; i++) t(x + 68, ly[i] + 3, lv[i], 9, 1);
      t(x + 68, 775, 'REC', 9, 1);
      t(x + 62, 853, n, 9, 1);
      t(x + 62, 869, 'SAFE', 9, 1);
      t(x + 62, 885, ch & 1 ? 'R' : 'L', 9, 1);
      t(x + 101, 925, 'RECORD', 9, 1); t(x + 101, 937, 'FUNCTION', 9, 1);
      t(l - 4, 946, 'INPUT', 9);
      t(x - 24, 969, 'TAPE', 8, 1);
      t(x - 24, 988, 'GUITAR', 8, 1);
      t(x - 24, 1007, 'MIC/LINE', 8, 1);
      t(x + 22, 1208, n, 20, 0.5);
      t(x - 30, 1247, 'MIC/LINE IN', 9, 0.5);
    }
    t(818, 537, 'LEVEL', 9); t(929, 532, '5-6', 20, 0.5);
    t(982, 537, 'LEVEL', 9); t(1096, 532, '7-8', 20, 0.5);
    b(948, 508, 22, 102, 3, 0x3b6288);
    t(937, 650, 'L-R', 9, 1);
    t(937, 697, 'EFFECT 1', 9, 1);
    t(937, 737, 'EFFECT 2/', 9, 1); t(937, 749, 'TAPE CUE', 9, 1);
    t(983, 650, 'MONITOR', 9);
    ln(978, 647, 983, 647, 0xc8d4dd); ln(983, 660, 983, 740, 0xc8d4dd); ln(978, 740, 983, 740, 0xc8d4dd);
    t(1140, 554, 'BDX', 9);
    t(1142, 574, 'SYNC', 9); t(1142, 595, 'ON', 9); t(1142, 616, 'OFF', 9);
    t(1143, 692, 'ON', 9); t(1143, 715, 'OFF', 9);
    t(1112, 737, 'ZERO', 9); t(1112, 749, 'RETURN', 9);
    t(838, 813, 'EFFECT 2', 9, 0.5); t(907, 813, 'TAPE CUE', 9, 0.5);
    t(871, 1220, 'MASTER', 13, 0.5);
    t(812, 1245, 'PHONES', 9, 0.5);
    t(893, 1234, 'REMOTE', 8, 0.5); t(893, 1244, 'PUNCH IN/OUT', 8, 0.5);
    this.disc(893, 1263, 10, 0x161b21);
    t(893, 1281, 'key F', 8, 0.5, 0x9fb7ca);
    t(1241, 551, 'POWER', 9, 0.5);
    t(1389, 533, 'PITCH CONTROL', 9, 0.5);
    t(1330, 687, '−', 14, 0.5); t(1450, 687, '+', 14, 0.5);
    drawRuns(c, 1500, 800, modelRuns(this.version, 14), false, css(0xe8eef3));
    const mark = noiseRuns(11), mw = runsWidth(mark, true, 2.4);
    drawRuns(c, 1030 + mw, 1127, mark, true, css(0xdfe8ee), 2.4, 2.6);
    t(1030 + mw + 6, 1128.4, 'NOISE REDUCTION SYSTEM/HIGH SPEED RECORDING', 11);
    const keys = ['RECORD', 'PLAY', 'REW', 'F FWD', 'STOP', 'PAUSE', 'EJECT'], kx = [1056, 1125, 1194, 1263, 1332, 1401, 1482];
    for (let i = 0; i < 7; i++) t(kx[i], 1206, keys[i], 9, 0.5);
  }

  drawCassette() {
    const c = this.ctx, tp = this.tape, length = tapeSeconds(tp.type) * RATE;
    this.box(1018, 815, 506, 278, 6, 0x0f1b2b);
    this.box(1026, 822, 490, 262, 4, 0x1b2c44);
    this.box(1070, 848, 400, 218, 12, 0x28303b);
    this.box(1088, 862, 364, 62, 5, 0xe7e1cf);
    c.save(); c.beginPath(); c.rect(1094, 864, 352, 58); c.clip();
    this.text(1100, 884, tp.name || 'untitled', 17, 0, 0x26304a, false, true);
    this.line(1096, 892, 1444, 892, 0x9aa0ae, 1);
    this.text(1100, 914, `C-${tp.type}   HIGH BIAS   TYPE II${tp.protect ? '   (tabs out)' : ''}`, 11, 0, 0x8a3b2e);
    c.restore();
    this.box(1128, 936, 284, 76, 36, 0x0d1117);
    const pos = this.status[3] * RATE, scale = 62 / 0.0265;
    const rs = Math.min(radiusSupply(pos, length) * scale, 62), rt = Math.min(radiusTakeUp(pos) * scale, 62);
    c.save(); this.rrect(1128, 936, 284, 76, 36); c.clip();
    this.disc(1172, 974, rs, 0x4a3226);
    this.disc(1368, 974, rt, 0x4a3226);
    c.restore();
    const hub = (x, a) => {
      this.disc(x, 974, 24, 0xd9dbd8);
      this.disc(x, 974, 15, 0x0d1117);
      for (let i = 0; i < 6; i++) {
        const q = a + i * PI / 3;
        this.line(x + 8 * Math.cos(q), 974 + 8 * Math.sin(q), x + 16 * Math.cos(q), 974 + 16 * Math.sin(q), 0xd9dbd8, 4);
      }
    };
    hub(1172, this.reelA); hub(1368, this.reelB);
    this.box(1236, 950, 68, 48, 3, 0x9ea6ad, 0.5);
    c.beginPath(); c.moveTo(1150, 1066); c.lineTo(1172, 1024); c.lineTo(1368, 1024); c.lineTo(1390, 1066); c.closePath();
    c.fillStyle = css(0x1b222c); c.fill();
    for (const x of [1190, 1222, 1318, 1350]) this.disc(x, 1046, 7, 0x0d1117);
    this.box(1250, 1040, 40, 22, 2, 0x6b737c);
    this.box(1026, 822, 490, 262, 4, 0x1d3d66, 0.20);
    c.beginPath(); c.moveTo(1040, 824); c.lineTo(1180, 824); c.lineTo(1060, 1082); c.lineTo(1030, 1082); c.closePath();
    c.fillStyle = css(0xffffff, 0.05); c.fill();
  }

  // ---- text shown when pointing at a control -------------------------------------------
  describe(w) {
    const h = this.hooks;
    if (w.kind === JACK) { const j = h.jackInfo(w.output, w.id); return j.text; }
    if (w.kind === KEY) {
      if (w.id === K.RECORD) return 'RECORD: press, then PLAY. While playing, punches in.';
      if (w.id === K.EJECT) return 'EJECT: export the stereo mixdown, or change tape';
      return '';
    }
    if (w.kind === BUTTON_W) {
      if (w.id === B.COUNTER) return 'Reset the tape counter';
      if (w.id === B.DOOR) return 'Cassette door: click for tape options';
      if (w.id === B.RESET) return 'Factory reset: poke the hole (it asks first; tapes are kept)';
      if (w.id === B.PUNCH) return 'Footswitch: the F key punches in and out';
      return '';
    }
    const v = this.ctl[w.id], f1 = x => x.toFixed(1), f0 = x => x.toFixed(0), sg = x => (x >= 0 ? '+' : '') + x.toFixed(1);
    if (w.id < ST56_LEVEL) {
      const ch = Math.floor(w.id / CH_CTLS) + 1;
      switch (w.id % CH_CTLS) {
        case EQ_HIGH: case EQ_LOW: {
          const hi = w.id % CH_CTLS === EQ_HIGH;
          const db = h.helpers ? h.helpers.eqDb(hi ? v : 0.5, hi ? 0.5 : v, hi ? 10000 : 100) : 0;
          return `CH ${ch} EQ ${hi ? 'HIGH' : 'LOW'}: ${sg(db)} dB at ${hi ? '10 kHz' : '100 Hz'}`;
        }
        case EFF1: return `CH ${ch} EFFECT 1 send: ${f1(v * 10)}`;
        case EFF2: return `CH ${ch} EFFECT 2 / TAPE CUE: ${f1(v * 10)}`;
        case PAN: return Math.abs(v - 0.5) < 0.005 ? `CH ${ch} PAN: centre` : `CH ${ch} PAN: ${v < 0.5 ? 'L' : 'R'} ${f0(Math.abs(v - 0.5) * 200)}`;
        case TRIM: return `CH ${ch} TRIM: ${f0(h.helpers ? h.helpers.trimDb(0, v) : 0)} dB of gain`;
        case FADER: return `CH ${ch} fader: ${f1(v * 10)}`;
        case REC_FN: {
          const p = Math.round(v);
          return p === REC_SAFE ? `Track ${ch}: SAFE` : p === REC_DIRECT ? `Track ${ch} records channel ${ch} only` : `Track ${ch} records the ${ch & 1 ? 'LEFT' : 'RIGHT'} mix bus`;
        }
        case INPUT_SEL: return `CH ${ch} input: ${['TAPE', 'GUITAR', 'MIC/LINE'][Math.round(v)]}`;
      }
      return '';
    }
    switch (w.id) {
      case ST56_LEVEL: return `Stereo 5-6 level: ${f1(v * 10)}`;
      case ST78_LEVEL: return `Stereo 7-8 level: ${f1(v * 10)}`;
      case MONITOR_LEVEL: return `Monitor level: ${f1(v * 10)}`;
      case MON_LR: return 'Monitor the L-R mix';
      case MON_EFF1: return 'Monitor EFFECT 1 send';
      case MON_EFF2: return 'Monitor EFFECT 2 send / TAPE CUE';
      case E2_SELECT: return v > 0.5 ? 'EFFECT 2 knobs are TAPE CUE' : 'EFFECT 2 knobs are effect sends';
      case DBX_SW: return Math.round(v) === DBX_SYNC ? 'BDX: SYNC (off on track 4)' : Math.round(v) === DBX_ON ? 'BDX: ON' : 'BDX: OFF';
      case ZERO_RETURN: return v > 0.5 ? 'Zero return: ON' : 'Zero return: OFF';
      case PITCH: return `Pitch control: ${sg((v - 0.5) * 20)} %`;
      case MASTER: return `MASTER: ${f1(v * 10)}`;
      case GUITAR_TRIM: return `Guitar TRIM: ${f0(h.helpers ? h.helpers.trimDb(1, v) : 0)} dB of gain`;
      case POWER: return v > 0.5 ? 'Power: ON' : 'Power: OFF';
    }
    return '';
  }

  // ---- one frame ---------------------------------------------------------------------------
  tick(now) {
    const dt = this.last ? Math.min((now - this.last) / 1000, 0.1) : 0.03;
    this.last = now;
    this.blink += dt;
    this.noTrackNote = this.armed() ? 0 : Math.max(0, this.noTrackNote - dt);
    const st = this.status;
    if (!st[1]) {
      const pos = st[3] * RATE, v = st[4] * SPEED, length = tapeSeconds(this.tape.type) * RATE;
      this.reelA += v / radiusSupply(pos, length) * dt;
      this.reelB += v / radiusTakeUp(pos) * dt;
    }
  }

  paint() {
    const cv = this.canvas, c = this.ctx, dpr = window.devicePixelRatio || 1;
    const { W, H } = this.size();
    if (cv.width !== Math.round(W * dpr) || cv.height !== Math.round(H * dpr)) { cv.width = Math.round(W * dpr); cv.height = Math.round(H * dpr); }
    c.setTransform(dpr, 0, 0, dpr, 0, 0);
    c.fillStyle = css(0x171b20); c.fillRect(0, 0, W, H);
    const sc = Math.min(W / VW, H / VH);
    c.translate((W - VW * sc) / 2, (H - VH * sc) / 2);
    c.scale(sc, sc);
    c.translate(-VX, -VY);
    c.beginPath(); c.rect(VX, VY, VW, VH); c.clip();

    this.drawStaticPanel();
    this.drawCassette();

    const st = this.status, tr = st[0], power = this.ctl[POWER] > 0.5;
    const ly = [556, 592, 629, 668, 706], th = [6, 3, 0, -5, -10];
    const blinkOn = this.blink % 0.5 < 0.25;
    for (let ch = 0; ch < 4; ch++) {
      const db = 20 * Math.log10(Math.max(st[6 + ch], 1e-9));
      for (let i = 0; i < 5; i++) this.led(CHX[ch] + 83, ly[i], 7, 24, power && db >= th[i] - 0.3, i < 2 ? 0xff3b30 : i === 2 ? 0xffc43d : 0xff6a4d);
      const armedSw = Math.round(this.ctl[chCtl(ch, REC_FN)]) !== REC_SAFE;
      this.led(CHX[ch] + 83, 772, 9, 9, power && (st[10 + ch] ? true : armedSw && blinkOn), 0xff3b30);
    }
    this.led(1241, 583, 9, 9, power, 0xff3b30);
    this.led(1163, 674, 8, 8, power && (st[14] || (st[15] && blinkOn)), 0xff3b30);

    this.box(1196, 688, 112, 46, 4, 0x2b4a68);
    const n = Math.round(st[2]);
    for (let i = 0; i < 3; i++) {
      const digit = (i === 0 ? Math.floor(n / 100) : i === 1 ? Math.floor(n / 10) : n) % 10;
      this.box(1202 + i * 22, 697, 20, 29, 2, 0x0c0e11);
      this.text(1212 + i * 22, 719, String(Math.abs(digit)), 21, 0.5, 0xf2f2ea);
    }
    this.box(1275, 697, 29, 29, 3, this.pressedKey === 100 ? 0x05070a : 0x161b21);

    this.widgets.forEach((w, i) => {
      switch (w.kind) {
        case KNOB: this.drawKnob(w, this.ctl[w.id]); break;
        case FADER_W: this.drawFader(w, this.ctl[w.id]); break;
        case TRIM_W: this.drawTrim(w, this.ctl[w.id]); break;
        case SWITCH_V: case SWITCH_H: this.drawSwitch(w, switchSlot(w.id, Math.round(this.ctl[w.id])), switchPositions(w.id)); break;
        case PUSH: {
          const on = this.ctl[w.id] > 0.5;
          this.box(w.x - 16, w.y - 16, 32, 32, 3, 0x1a2531);
          const d = on ? 3 : 0;
          this.box(w.x - 13 + d / 2, w.y - 13 + d / 2, 26 - d, 26 - d, 2, on ? 0x6d757d : 0xa4aaac);
          break;
        }
        case PITCH_W: {
          this.disc(w.x, w.y, 60, 0x2f5377); this.disc(w.x + 2, w.y + 4, 46, 0x1c2b3a);
          this.disc(w.x, w.y, 46, 0xc9c9bf); this.disc(w.x, w.y, 33, 0xe6e5dc);
          const a = (-90 + (this.ctl[w.id] - 0.5) * 270) * PI / 180;
          this.line(w.x + 14 * Math.cos(a), w.y + 14 * Math.sin(a), w.x + 32 * Math.cos(a), w.y + 32 * Math.sin(a), 0x3a3f45, 4);
          this.line(w.x, w.y - 58, w.x, w.y - 50, 0xdfe8ee, 2);
          break;
        }
        case KEY: {
          let down = this.pressedKey === w.id, half = false;
          if (w.id === K.RECORD) { down = down || tr === T.RECORD; half = this.recLatch; }
          if (w.id === K.PLAY) down = down || tr === T.PLAY || tr === T.RECORD;
          if (w.id === K.REW) down = down || tr === T.REW;
          if (w.id === K.FFWD) down = down || tr === T.FFWD;
          if (w.id === K.PAUSE) down = down || !!st[1];
          this.drawKey(w, down, half);
          break;
        }
        case JACK: this.drawJack(w); break;
        case BUTTON_W:
          if (w.id === B.PATCHBAY) {
            this.box(w.x - 72, w.y - 15, 144, 30, 6, i === this.hover ? 0x5b86ad : 0x46729a);
            this.text(w.x, w.y + 5, 'PATCH BAY…', 12, 0.5, 0xffffff);
          }
          break;
      }
    });

    if (this.hooks.noAudio?.()) this.text(1100, 395, 'AUDIO OFF', 12, 0, 0xff8070);

    if (this.noTrackNote > 0) {
      const w = this.find(KEY, K.RECORD), bx = w.x - w.w / 2, by = w.y - w.h / 2 - 66;
      this.box(bx, by, 470, 36, 6, 0x10151b, 0.94);
      this.text(bx + 235, by + 24, 'No track armed: set a RECORD FUNCTION switch', 16, 0.5, 0xffc43d);
    }
    const tip = this.drag >= 0 ? this.drag : this.hover;
    if (tip >= 0 && tip < this.widgets.length) {
      const w = this.widgets[tip], s = this.describe(w);
      if (s) {
        const bw = this.measure(s, 15) + 18;
        const bx = Math.min(Math.max(w.x - bw / 2, VX + 4), VX + VW - bw - 4);
        let by = w.y - Math.min(w.h / 2, 80) - 36;
        if (by < VY + 2) by = w.y + Math.min(w.h / 2, 80) + 10;
        this.box(bx, by, bw, 26, 6, 0x10151b, 0.94);
        this.text(bx + 9, by + 18, s, 15, 0, 0xffffff);
      }
    }
  }

  // ---- input ---------------------------------------------------------------------------------
  noteIfUnarmed() { if (!this.armed()) this.noTrackNote = 4; }
  send(cmd) { this.hooks.send(cmd); }
  transportKey(key) {
    const st = this.status, powered = this.ctl[POWER] > 0.5;
    if (!powered && key !== K.EJECT) return;
    switch (key) {
      case K.RECORD:
        if (st[0] === T.PLAY) { this.noteIfUnarmed(); this.send(CMD.PUNCH); }
        else if (st[0] !== T.RECORD) this.recLatch = !this.recLatch;
        break;
      case K.PLAY:
        if (this.recLatch) this.noteIfUnarmed();
        this.send(this.recLatch ? CMD.RECORD_PLAY : CMD.PLAY);
        this.recLatch = false;
        break;
      case K.REW: this.recLatch = false; this.send(CMD.REW); break;
      case K.FFWD: this.recLatch = false; this.send(CMD.FFWD); break;
      case K.STOP: this.recLatch = false; this.send(CMD.STOP); break;
      case K.PAUSE: this.send(CMD.PAUSE); break;
      case K.EJECT: this.hooks.eject(); break;
    }
  }
  continuous(w) { return w.kind === KNOB || w.kind === FADER_W || w.kind === TRIM_W || w.kind === PITCH_W; }
  setContinuous(w, v) {
    v = Math.min(Math.max(v, 0), 1);
    const detent = w.id === PITCH || (w.id < ST56_LEVEL && [EQ_HIGH, EQ_LOW, PAN].includes(w.id % CH_CTLS));
    if (detent && Math.abs(v - 0.5) < 0.018) v = 0.5;
    this.setCtl(w.id, v);
  }

  #listen() {
    const cv = this.canvas;
    cv.style.touchAction = 'none';
    cv.addEventListener('pointerdown', e => {
      cv.focus?.();
      const { x, y } = this.toPanel(e.clientX, e.clientY), i = this.hit(x, y);
      if (i < 0) return;
      const w = this.widgets[i];
      if (w.kind === JACK) { this.hooks.jackClick(w.output, w.id, e.clientX, e.clientY); return; }
      if (this.continuous(w)) {
        this.drag = i; this.dragY = e.clientY; this.dragValue = this.ctl[w.id];
        cv.setPointerCapture(e.pointerId);
      } else if (w.kind === SWITCH_V || w.kind === SWITCH_H) {
        const n = switchPositions(w.id);
        let slot = switchSlot(w.id, Math.round(this.ctl[w.id]));
        const off = w.kind === SWITCH_V ? (y - w.y) / w.h : (x - w.x) / w.w;
        slot = n === 2 ? 1 - slot : Math.min(Math.max(Math.floor((off + 0.5) * n), 0), n - 1);
        this.setCtl(w.id, slotValue(w.id, slot));
      } else if (w.kind === PUSH) {
        this.setCtl(w.id, this.ctl[w.id] > 0.5 ? 0 : 1);
      } else if (w.kind === KEY) {
        if (e.button !== 0) return;
        this.pressedKey = w.id;
        if (w.id === K.EJECT) this.pressedKey = -1;
        cv.setPointerCapture(e.pointerId);
        this.transportKey(w.id);
      } else if (w.kind === BUTTON_W) {
        if (w.id === B.COUNTER) { this.pressedKey = 100; this.send(CMD.COUNTER_RESET); cv.setPointerCapture(e.pointerId); }
        else if (w.id === B.PATCHBAY) this.hooks.patchBay();
        else if (w.id === B.DOOR) this.hooks.tapeMenu(e.clientX, e.clientY);
        else if (w.id === B.RESET) { if (e.button === 0) this.hooks.factoryReset(); }
        else { if (this.status[0] === T.PLAY) this.noteIfUnarmed(); this.send(CMD.PUNCH_TOGGLE); }
      }
    });
    cv.addEventListener('dblclick', e => {              // double click resets a control
      const { x, y } = this.toPanel(e.clientX, e.clientY), i = this.hit(x, y);
      if (i < 0 || e.button !== 0) return;
      const w = this.widgets[i];
      if (this.continuous(w)) { this.setCtl(w.id, this.defaults[w.id]); this.drag = -1; }
    });
    const release = () => { this.drag = -1; this.pressedKey = -1; };
    cv.addEventListener('pointerup', release);
    cv.addEventListener('pointercancel', release);
    cv.addEventListener('pointermove', e => {
      if (this.drag >= 0) {
        const w = this.widgets[this.drag], sc = this.scale();
        let travel = (w.kind === FADER_W ? (w.id === MASTER ? 230 : 175) : w.kind === TRIM_W ? 90 : 190) * sc;
        if (e.shiftKey) travel *= 6;
        this.dragValue = Math.min(Math.max(this.dragValue + (this.dragY - e.clientY) / travel, 0), 1);
        this.dragY = e.clientY;
        this.setContinuous(w, this.dragValue);
      } else {
        const { x, y } = this.toPanel(e.clientX, e.clientY);
        this.hover = this.hit(x, y);
        cv.style.cursor = this.hover >= 0 ? 'pointer' : 'default';
      }
    });
    cv.addEventListener('pointerleave', () => { this.hover = -1; });
    cv.addEventListener('wheel', e => {
      const { x, y } = this.toPanel(e.clientX, e.clientY), i = this.hit(x, y);
      if (i < 0 || !this.continuous(this.widgets[i])) return;
      e.preventDefault();
      const w = this.widgets[i];
      const dy = Math.max(-3, Math.min(3, e.deltaMode === 0 ? e.deltaY / 100 : e.deltaY));
      const step = e.shiftKey ? 0.005 : 0.04;
      let v = Math.min(Math.max(this.ctl[w.id] - dy * step, 0), 1);
      if (Math.abs(v - 0.5) < 0.004) v = 0.5;
      this.setCtl(w.id, v);
    }, { passive: false });
    this.onKey = e => {
      if (e.ctrlKey || e.altKey || e.metaKey) return;
      if (e.target.closest?.('input, select, textarea, dialog, [contenteditable]')) return;
      const st = this.status;
      switch (e.key.toLowerCase()) {
        case ' ': this.transportKey(st[0] === T.STOP ? K.PLAY : K.STOP); break;
        case 'r':
          if (st[0] === T.PLAY) { this.noteIfUnarmed(); this.send(CMD.PUNCH); }
          else if (st[0] === T.STOP) { this.recLatch = true; this.transportKey(K.PLAY); }
          break;
        case 'p': this.transportKey(K.PAUSE); break;
        case 's': this.transportKey(K.STOP); break;
        case 'arrowleft': this.transportKey(K.REW); break;
        case 'arrowright': this.transportKey(K.FFWD); break;
        case 'f': if (st[0] === T.PLAY) this.noteIfUnarmed(); this.send(CMD.PUNCH_TOGGLE); break;
        case 'e': this.hooks.eject(); break;
        case '0': this.send(CMD.COUNTER_RESET); break;
        default: return;
      }
      e.preventDefault();
    };
    window.addEventListener('keydown', this.onKey);
  }
}
