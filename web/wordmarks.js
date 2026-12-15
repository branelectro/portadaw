// The name badges on the panel, drawn as stroked letters so they look the same
// everywhere. A direct port of src/wordmark.h (keep the two in step).
// A glyph is { w, s: [stroke...] }; a stroke is { p: [[x, y, r?]...], closed? } on a grid
// 10 units tall (y = 0 is the cap line, 10 the baseline); r rounds the corner at that point.

const R = 3.2;
const st = (p, closed = false) => ({ p, closed });
const box = (w, r) => st([[0, 0, r], [w, 0, r], [w, 10, r], [0, 10, r]], true);

function model(c) {
  switch (c) {
    case 'P': return { w: 12, s: [st([[0, 0], [12, 0, R], [12, 5.6, R], [0, 5.6]]), st([[0, 3.3], [0, 10]])] };
    case 'R': return { w: 12, s: [st([[0, 0], [12, 0, R], [12, 5.6, R], [0, 5.6]]), st([[0, 3.3], [0, 10]]), st([[6, 5.6], [12, 10]])] };
    case 'D': return { w: 12.5, s: [st([[0, 0], [12.5, 0, 4], [12.5, 10, 4], [0, 10]]), st([[0, 3.3], [0, 10]])] };
    case 'O': return { w: 13, s: [box(13, 3.8)] };
    case 'T': return { w: 11, s: [st([[0, 0], [11, 0]]), st([[5.5, 0], [5.5, 10]])] };
    case 'A': return { w: 13, s: [st([[0, 10], [6.5, 0, 1.2], [13, 10]]), st([[3.6, 6.8], [9.4, 6.8]])] };
    case 'W': return { w: 17, s: [st([[0, 0], [4, 10], [8.5, 1], [13, 10], [17, 0]])] };
    case 'M': return { w: 13, s: [st([[0, 10], [0.8, 0], [6.5, 7], [12.2, 0], [13, 10]])] };
    case 'K': return { w: 10.5, s: [st([[0, 0], [0, 10]]), st([[10.5, 0], [1, 5.3], [10.5, 10]])] };
    case 'I': return { w: 0.6, s: [st([[0.3, 0], [0.3, 10]])] };
    case 'v': return { w: 8, s: [st([[0, 4], [4, 10], [8, 4]])] };
    case '.': return { w: 1.6, s: [st([[0.8, 9.2], [0.8, 10.6]])] };
    case '0': return { w: 9, s: [box(9, 3)] };
    case '1': return { w: 5, s: [st([[0, 3], [5, 0], [5, 10]])] };
    case '2': return { w: 9, s: [st([[0, 0], [9, 0, R], [9, 5, R], [0, 5, R], [0, 10], [9, 10]])] };
    case '3': return { w: 9, s: [st([[0, 0], [9, 0, R], [9, 10, R], [0, 10]]), st([[2, 5], [9, 5]])] };
    case '4': return { w: 11, s: [st([[8, 0], [0, 7], [11, 7]]), st([[8, 2.8], [8, 10]])] };
    case '5': return { w: 9, s: [st([[9, 0], [0, 0], [0, 4.6], [9, 4.6, R], [9, 10, R], [0, 10]])] };
    case '6': return { w: 9, s: [st([[9, 0], [0, 0, R], [0, 10, R], [9, 10, R], [9, 5, R], [0, 5]])] };
    case '7': return { w: 9, s: [st([[0, 0], [9, 0], [3, 10]])] };
    case '8': return { w: 9, s: [box(9, 3), st([[0, 5], [9, 5]])] };
    case '9': return { w: 9, s: [st([[0, 10], [9, 10, R], [9, 0, R], [0, 0, R], [0, 5, R], [9, 5]])] };
  }
  return { w: 6, s: [] };
}

function maker(c) {
  switch (c) {
    case 'B': return { w: 8.6, s: [st([[0, 0], [7.6, 0, 2.4], [7.6, 4.8, 2.4], [0, 4.8]]), st([[0, 4.8], [8.6, 4.8, 2.6], [8.6, 10, 2.6], [0, 10]]), st([[0, -1.4], [0, 11.4]])] };
    case 'R': return { w: 9, s: [st([[0, 0], [8.6, 0, 3], [8.6, 5.4, 3], [0, 5.4]]), st([[0, -1.4], [0, 11.4]]), st([[4.6, 5.4], [8.8, 11]])] };
    case 'A': return { w: 11, s: [st([[0, 11], [4.4, 0], [6.6, 0], [11, 11]]), st([[2.6, 7.2], [8.4, 7.2]])] };
    case 'N': return { w: 8.8, s: [st([[0, 11.4], [0, 0], [8.8, 10], [8.8, -1.4]])] };
    case 'E': return { w: 7, s: [st([[7, 0], [0, 0], [0, 10], [7, 10]]), st([[0, 4.9], [6.4, 4.9]])] };
    case 'L': return { w: 6.6, s: [st([[0, -1.4], [0, 10], [6.6, 10]])] };
    case 'T': return { w: 8.6, s: [st([[0, 0], [8.6, 0]]), st([[4.3, 0], [4.3, 11.4]])] };
    case 'O': return { w: 10, s: [box(10, 5)] };
    case 'b': return { w: 7.4, s: [st([[0, 0], [0, 10]]), st([[0, 3.8], [7.4, 3.8, 3.2], [7.4, 10, 3.2], [0, 10]])] };
    case 'd': return { w: 7.4, s: [st([[7.4, 0], [7.4, 10]]), st([[7.4, 3.8], [0, 3.8, 3.2], [0, 10, 3.2], [7.4, 10]])] };
    case 'x': return { w: 7.6, s: [st([[0, 3.8], [7.6, 10]]), st([[7.6, 3.8], [0, 10]])] };
    case 'C': return { w: 9.4, s: [st([[9.4, 1.6], [7.6, 0, 1.5], [0, 0, 5], [0, 10, 5], [7.6, 10, 1.5], [9.4, 8.4]])] };
  }
  return { w: 6, s: [] };
}

function trace(ctx, s) {
  const p = s.p, n = p.length;
  let first = true;
  const lineTo = (x, y) => { if (first) { ctx.moveTo(x, y); first = false; } else ctx.lineTo(x, y); };
  const toward = (a, b, d) => {
    const len = Math.hypot(b[0] - a[0], b[1] - a[1]);
    const k = len > 0 ? Math.min(d, len / 2) / len : 0;
    return [a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k];
  };
  for (let i = 0; i < n; i++) {
    const q = p[i], r = q[2] || 0;
    const end = !s.closed && (i === 0 || i === n - 1);
    if (r <= 0 || end) { lineTo(q[0], q[1]); continue; }
    const a = toward(q, p[(i + n - 1) % n], r), b = toward(q, p[(i + 1) % n], r);
    lineTo(a[0], a[1]);
    ctx.bezierCurveTo(a[0] + (q[0] - a[0]) * 0.6, a[1] + (q[1] - a[1]) * 0.6, b[0] + (q[0] - b[0]) * 0.6, b[1] + (q[1] - b[1]) * 0.6, b[0], b[1]);
  }
  if (s.closed) ctx.closePath();
}

const letterGap = heavy => (heavy ? 3.9 : 3.0);
const WORD_SPACE = 7;

// runs: [{ text, cap }]
export function width(runs, heavy, gapUnits = -1) {
  const gap = gapUnits >= 0 ? gapUnits : letterGap(heavy);
  let x = 0;
  for (const r of runs) for (const c of r.text) {
    const u = r.cap / 10;
    x += c === ' ' ? WORD_SPACE * u : ((heavy ? maker(c) : model(c)).w + gap) * u;
  }
  return runs.length ? x - gap * runs[runs.length - 1].cap / 10 : 0;
}

// Set the runs on one baseline, ending at `right`, in `colour` (a CSS colour).
export function draw(ctx, right, baseline, runs, heavy, colour, gapUnits = -1, weightUnits = -1) {
  const gap = gapUnits >= 0 ? gapUnits : letterGap(heavy);
  const weight = weightUnits > 0 ? weightUnits : heavy ? 2.9 : 2.3, slant = heavy ? 0 : 0.27;
  let x = right - width(runs, heavy, gap);
  ctx.strokeStyle = colour;
  for (const r of runs) for (const c of r.text) {
    const u = r.cap / 10;
    if (c === ' ') { x += WORD_SPACE * u; continue; }
    const g = heavy ? maker(c) : model(c);
    ctx.save();
    ctx.translate(x, baseline);
    ctx.scale(u, u);
    ctx.transform(1, 0, -slant, 1, 0, 0);
    ctx.translate(0, -10);
    if (heavy) { ctx.beginPath(); ctx.rect(-3, -weight / 2, g.w + 6, 10 + weight); ctx.clip(); }
    ctx.lineWidth = weight;
    ctx.lineCap = 'butt';
    ctx.lineJoin = heavy ? 'bevel' : 'round';
    ctx.beginPath();
    for (const s of g.s) trace(ctx, s);
    ctx.stroke();
    ctx.restore();
    x += (g.w + gap) * u;
  }
}

export const modelRuns = (version, cap) => {
  const r = [{ text: 'PORTADAW 414', cap }, { text: 'MK', cap: cap * 0.68 }, { text: 'II', cap }];
  if (version) r.push({ text: '  v' + version, cap: cap * 0.72 });
  return r;
};
export const noiseRuns = cap => [{ text: 'bdx', cap }];
export const makerRuns = cap => [{ text: 'BRANELECTRO', cap }];
