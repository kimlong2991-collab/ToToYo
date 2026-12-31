'use strict';
// ------------------------------------------------------------------ how the wheel and the boxes look and move
// The same movements as in the game: game/spin_style.h.
const WAY = {
  smooth: t => 1 - (1 - t) ** 4, long: t => 1 - (1 - t) ** 6.5, bounce: (t, s) => 1 - (1 - t) ** 3 + s * .42 * Math.sin(t * t * Math.PI * 3) * t * (1 - t) * 4,
  steps: (t, s) => { if (t >= 1) return 1; const w = (1 - (1 - t) ** 3.6) / s, i = Math.floor(w); return Math.min(1, (i + (w - i) ** 4) * s); },
  back: (t, s) => { if (t < .16) return -s * .9 * Math.sin(t / .16 * Math.PI / 2); const w = 1 - (1 - (t - .16) / .84) ** 4; return -s * .9 * (1 - w) + w; },
  turbo: t => t < .55 ? t * 1.5 : 1 - .175 * ((1 - t) / .45) ** 3.86,
};
const EDGE = { pie: () => 1, round: () => 1, petals: f => .8 + .2 * Math.max(0, Math.sin(f * Math.PI)) ** .6, star: f => 1 - .24 * Math.abs(2 * f - 1) };
const STYLES = {
  shape: { pie: 'Classic', petals: 'Lotus petals', star: 'Star', round: 'Round discs' },
  motion: { smooth: 'Smooth', long: 'Long and slow end', bounce: 'Swings back', steps: 'Heavy steps', back: 'Pulls back first', turbo: 'Turbo' },
  box: { chest: 'Chest', lantern: 'Lantern', lotus: 'Lotus', egg: 'Dragon egg', crystal: 'Crystal', temple: 'Angkor temple', naga: 'Naga chest' },
  open: { shake: 'Shake', spin: 'Runs in a circle', float: 'Floats up', burst: 'Grows and beats', unlock: 'Three rings with locks', dragon: 'Two dragons' },
};
const SETS = {
  'Royal gold': { rim: '#ffe08a', deep: '#b06a14', hub: '#f08a10', lamp: '#e0483c' }, 'Pink lotus': { rim: '#ffd0e8', deep: '#8a2a5c', hub: '#ff6aa8', lamp: '#ff4a90' },
  'Ice blue': { rim: '#a8ecff', deep: '#123a7a', hub: '#3aa0ff', lamp: '#58d0ff' }, 'Naga green': { rim: '#c8ffd8', deep: '#0e5a40', hub: '#28c87a', lamp: '#ffd23c' },
  'Night violet': { rim: '#e0c8ff', deep: '#3a1a7a', hub: '#a24ae0', lamp: '#ff8cf0' }, Fire: { rim: '#ffd070', deep: '#7a1408', hub: '#ff4a1c', lamp: '#ffd23c' },
};
const nameOf = e => Fx.read(e.text).name || e.id;

const curve = v => { v = Math.max(0, Math.min(1, v)); return v * v * (3 - 2 * v); };
const BEATS = [.75, 1.2, 1.65], OPENS = 2.1;  // seconds, as in game/lucky_boxes.h

// What flies around a box that opens: rings with locks or two dragons. front: only the part before the box.
function drawAround(g, kind, x, y, s, now, main, front) {
  const pale = blend(main, '#ffffff', .5), away = curve((now - OPENS) / .4), come = curve((now - .25) / .4);
  if (away >= 1 || !come) return;
  g.save(); g.lineCap = 'round';
  if (kind === 'unlock') BEATS.forEach((beat, i) => {
    const done = now >= beat, left = done ? 0 : beat - now, turn = (i % 2 ? -1 : 1) * left * left * 6 + Math.PI / 2, w = s * (.8 + .09 * i) * (.6 + .4 * come) * (1 + away), k = w * .24, cy = y + s * (.3 - .28 * i), hue = done ? '#ffd86a' : pale;
    g.globalAlpha = (1 - away) * come * (front ? 1 : .45); g.strokeStyle = g.fillStyle = hue; g.shadowColor = hue; g.shadowBlur = s * .05; g.lineWidth = s * .008;
    g.beginPath(); g.ellipse(x, cy, w, k, 0, front ? 0 : Math.PI, front ? Math.PI : Math.PI * 2); g.stroke();
    for (let n = 0; n < 16; n++) {
      const a = turn + n * Math.PI / 8, px = x + Math.cos(a) * w, py = cy + Math.sin(a) * k; if (Math.sin(a) > 0 !== front) continue;
      if (n) { g.beginPath(); g.arc(px, py, s * (n % 4 ? .008 : .018), 0, 7); g.fill(); continue; }
      const l = s * .06; g.lineWidth = s * .014; g.beginPath(); g.arc(px, py - l * (done ? .7 : .4), l * .55, Math.PI, 0); g.stroke(); g.fillRect(px - l, py - l * .4, l * 2, l * 1.4); g.fillStyle = '#301808'; g.fillRect(px - l * .15, py, l * .3, l * .6); g.fillStyle = hue;
    }
  });
  if (kind === 'dragon') ['#ffc53d', blend(main, '#ffffff', .16)].forEach((hue, d) => {
    const head = now * 4.6 + d * Math.PI, dive = curve((now - OPENS + .3) / .45), at = u => { const a = head - u * 4.4, r = s * (.8 - .1 * u) * (1 - dive * (1 - .5 * u)) * (.4 + .6 * come); return [x + Math.cos(a) * r, y + s * (.4 - .87 * curve((now - .35 - u * .55) / 1.6)) * (1 - dive) + Math.sin(a) * r * .26]; };
    g.globalAlpha = come; g.shadowColor = hue; g.shadowBlur = s * .08;
    for (let i = 33; i >= 0; i--) { const u = i / 34; if (Math.sin(head - u * 4.4) > 0 !== front) continue; g.strokeStyle = blend(hue, i % 2 ? '#ffffff' : '#0a0a30', front ? .3 : .15); g.lineWidth = s * (.1 * (1 - u) ** .7 + .008); g.beginPath(); g.moveTo(...at(u)); g.lineTo(...at(u + .03)); g.stroke(); }
    if (Math.sin(head) > 0 === front && dive < 1) { const [px, py] = at(0), [qx, qy] = at(.03), a = Math.atan2(py - qy, px - qx); g.translate(px, py); g.rotate(a); if (Math.cos(a) < 0) g.scale(1, -1); g.fillStyle = blend(hue, '#ffffff', .4); const l = s / 350; for (const p of [[[-16, -20], [18, -22], [56, -10], [58, 0], [-16, 5]], [[-16, 5], [16, 9], [46, 21], [42, 28], [-16, 18]], [[6, -20], [-34, -52], [-8, -20]]]) { g.beginPath(); p.forEach(q => g.lineTo(q[0] * l, q[1] * l)); g.fill(); } g.fillStyle = '#ff3020'; g.beginPath(); g.arc(14 * l, -12 * l, 4 * l, 0, 7); g.fill(); g.setTransform(1, 0, 0, 1, 0, 0); }
  });
  g.restore();
}

const LAYERS = { rings: 'Rings with locks', dragons: 'Two dragons', bolts: 'Lightning', beam: 'Pillar of light', petals: 'Petals', stars: 'Stars', coins: 'Coins', fire: 'Fire', snow: 'Snow' };
const field2 = (name, inside) => h('div', {}, h('b', {}, name), inside);
const flying = v => ['unlock', 'dragon'].filter(k => v.open === k || v.layers.includes(k === 'unlock' ? 'rings' : 'dragons'));
function drawRain(g, layers, w, hi, t, main) {
  layers.filter(k => ['petals', 'stars', 'coins', 'fire', 'snow'].includes(k)).forEach((k, n) => {
    for (let i = 0; i < 30; i++) {
      const c = q => { const s = Math.sin((i * 17 + n * 991 + q) * 12.9898) * 43758.5453; return s - Math.floor(s); }, u = (t * (.16 + .16 * c(1)) + c(2)) % 1, x = c(4) * w + Math.sin(t * (1 + c(3)) + i) * hi * .05, y = (k === 'fire' ? 1 - u : u) * hi * 1.1, r = hi * (.009 + .014 * c(5)), flat = Math.cos(t * 3 * (1 + c(6)) + i);
      g.globalAlpha = Math.min(1, 6 * Math.min(u, 1 - u)); g.fillStyle = { petals: '#ff9cc8', stars: blend(main, '#ffffff', .6), coins: '#ffc53d', fire: '#ff9a3c', snow: '#ffffff' }[k]; g.beginPath();
      if (k === 'stars') { for (let q = 0; q < 10; q++) { const a = q * Math.PI / 5, e = q % 2 ? r * .45 : r; g.lineTo(x + Math.sin(a) * e, y - Math.cos(a) * e); } } else if (k === 'fire') { g.moveTo(x - r * .6, y); g.lineTo(x, y - r * 2.4); g.lineTo(x + r * .6, y); } else g.ellipse(x, y, k === 'snow' ? r * .4 : r * (k === 'coins' ? Math.abs(flat) + .1 : 1), k === 'snow' ? r * .4 : k === 'petals' ? r * (.25 + .4 * Math.abs(flat)) : r, k === 'petals' ? t + i : 0, 0, 7);
      g.fill();
    }
  });
  g.globalAlpha = 1;
}
// The whole picture in a square, with clear edges.
function fit(image, size) { const c = canvasOf(size, size), k = Math.min(size / image.width, size / image.height), w = image.width * k, q = image.height * k, g = c.getContext('2d'); g.imageSmoothingQuality = 'high'; g.drawImage(image, (size - w) / 2, (size - q) / 2, w, q); return c; }
// Takes away a background of one color: everything like the edge that can be reached from the edge.
function cutOut(c) {
  const g = c.getContext('2d'), n = c.width, m = g.getImageData(0, 0, n, n), d = m.data, clear = i => d[i * 4 + 3] < 20, seen = new Uint8Array(n * n), next = [], rim = [];
  let x0 = n, x1 = -1, y0 = n, y1 = -1; for (let i = 0; i < n * n; i++) if (!clear(i)) { const x = i % n, y = i / n | 0; x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
  if (x1 < 0) return; for (let x = x0; x <= x1; x++) rim.push(y0 * n + x, y1 * n + x); for (let y = y0; y <= y1; y++) rim.push(y * n + x0, y * n + x1);
  if (rim.filter(clear).length > rim.length * .3) return;  // it is cut out already
  const mean = [0, 1, 2].map(k => rim.map(i => d[i * 4 + k]).sort((a, b) => a - b)[rim.length >> 1]), far = i => Math.hypot(d[i * 4] - mean[0], d[i * 4 + 1] - mean[1], d[i * 4 + 2] - mean[2]);
  if (rim.filter(i => far(i) < 48).length < rim.length * .7) return;  // no plain background
  for (const i of rim) if (!seen[i] && far(i) < 48) { seen[i] = 1; next.push(i); }
  while (next.length) { const i = next.pop(), x = i % n, y = i / n | 0; for (const [a, b] of [[x - 1, y], [x + 1, y], [x, y - 1], [x, y + 1]]) { const o = b * n + a; if (a >= 0 && b >= 0 && a < n && b < n && !seen[o] && (clear(o) || far(o) < 48)) { seen[o] = 1; next.push(o); } } }
  for (let i = 0; i < n * n; i++) if (seen[i]) d[i * 4 + 3] = 0; else if ((i % n && seen[i - 1]) || seen[i + 1] || seen[i - n] || seen[i + n]) d[i * 4 + 3] = Math.min(d[i * 4 + 3], 150);
  g.putImageData(m, 0, 0);
}

function drawBox(g, kind, x, y, s, c, open, t) {
  const dark = blend(c, '#0a0618', .6), pale = blend(c, '#ffffff', .5), gold = '#ffc53d';
  const shape = (points, fill) => { g.fillStyle = fill; g.beginPath(); points.forEach(([a, b], i) => i ? g.lineTo(x + a * s, y + b * s) : g.moveTo(x + a * s, y + b * s)); g.fill(); };
  const down = (a, b) => { const l = g.createLinearGradient(0, y - s * .5, 0, y + s * .5); l.addColorStop(0, a); l.addColorStop(1, b); return l; };
  const round = (w, h, fill) => { g.fillStyle = fill; g.beginPath(); g.ellipse(x, y, s * w, s * h, 0, 0, 7); g.fill(); };
  g.save(); g.shadowColor = pale; g.shadowBlur = s * (.1 + open * .25);
  if (kind === 'lantern') {
    const o = open * .1; round(.38, .32, down(pale, c)); g.shadowBlur = 0; g.strokeStyle = dark; g.lineWidth = s * .01;
    for (const k of [.01, .13, .26]) { g.beginPath(); g.ellipse(x, y, k * s, s * .31, 0, 0, 7); g.stroke(); }
    shape([[-.2, -.4 - o], [.2, -.4 - o], [.2, -.3 - o], [-.2, -.3 - o]], gold); shape([[-.16, .3], [.16, .3], [.16, .37], [-.16, .37]], gold);
    for (let i = -2; i < 3; i++) shape([[i * .05 - .01, .37], [i * .05 + .01, .37], [i * .05 + Math.sin(t * 2 + i) * .015, .56]], gold);
  } else if (kind === 'lotus') {
    for (let row = 0; row < 3; row++) {
      const n = 7 - row * 2, spread = (1.45 - .34 * row) * (.55 + .45 * open), tall = .62 - .1 * row;
      for (let i = 0; i < n; i++) { const k = i / (n - 1) * 2 - 1, a = k * spread, at = (l, w) => [k * .1 + Math.sin(a) * tall * l + Math.cos(a) * tall * w, .28 - Math.cos(a) * tall * l + Math.sin(a) * tall * w]; shape([at(0, 0), at(.5, -.2), at(1, 0), at(.5, .2)], blend(blend(c, dark, .45 - .2 * row), '#ffffff', .15 + .15 * row + .1 * (i % 2))); }
    }
  } else if (kind === 'egg') {
    round(.34, .46, down(pale, dark)); g.shadowBlur = 0;
    for (let r = 0; r < 5; r++) for (let i = 0; i < 3 + r % 2; i++) { const px = (i - (2 + r % 2) / 2) * .17, py = -.26 + r * .13; if ((px / .3) ** 2 + (py / .42) ** 2 < 1) shape([[px - .05, py], [px, py - .035], [px + .05, py], [px, py + .055]], '#ffd88a99'); }
    if (open > .3) { g.strokeStyle = '#fff'; g.lineWidth = s * .02 * open; g.beginPath(); for (let i = 0; i < 7; i++) g.lineTo(x + (-.3 + i * .1) * s, y + (i % 2 ? .04 : -.05) * s); g.stroke(); }
  } else if (kind === 'crystal') {
    const o = open * .08;
    for (let i = 0; i < 6; i++) { const a = t * .7 + i * Math.PI / 3, b = a + Math.PI / 3, f = blend(dark, pale, .5 + .5 * Math.sin((a + b) / 2 + .8)); if (Math.cos((a + b) / 2) < 0) continue; shape([[0, -.5 - o], [Math.sin(a) * .3, -.12 - o], [Math.sin(b) * .3, -.12 - o]], f); shape([[Math.sin(a) * .3, -.12 + o], [Math.sin(b) * .3, -.12 + o], [0, .5 + o]], blend(f, dark, .35)); }
  } else if (kind === 'temple') {
    const stone = blend(c, '#c8a878', .3), o = open * .12, floor = .2;
    const tower = (tx, foot, w, h) => { for (let i = 0; i < 7; i++) { const r = v => w / 2 * Math.max(0, 1 - v * v * .94) ** .62, a = i / 7, b = (i + 1) / 7; shape([[tx - r(b), foot - h * b], [tx + r(b), foot - h * b], [tx + r(a), foot - h * a], [tx - r(a), foot - h * a]], blend(stone, i % 2 ? '#ffffff' : dark, .18)); shape([[tx - r(a), foot - h * a - .006], [tx + r(a), foot - h * a - .006], [tx + r(a), foot - h * a + .006], [tx - r(a), foot - h * a + .006]], gold); g.shadowBlur = 0; } shape([[tx - w * .04, foot - h * .99], [tx, foot - h * 1.16], [tx + w * .04, foot - h * .99]], '#ffe9a8'); };
    if (open > .02) shape([[-.11, floor - o], [.11, floor - o], [.13, floor], [-.13, floor]], '#ffffff');
    tower(-.21, floor, .17, .3); tower(.21, floor, .17, .3); tower(0, floor - o, .26, .5); tower(-.37, floor, .13, .2); tower(.37, floor, .13, .2);
    shape([[-.42, floor - .02], [.42, floor - .02], [.42, floor + .1], [-.42, floor + .1]], down(stone, dark));
    for (let i = 0; i < 12; i++) { const k = -.385 + .07 * i; if (Math.abs(k) > .12) shape([[k - .017, floor + .015], [k + .017, floor + .015], [k + .017, floor + .09], [k - .017, floor + .09]], dark); }
    for (let i = 0; i < 3; i++) { const w = .44 + .035 * i, a = floor + .095 + .045 * i; shape([[-w, a], [w, a], [w, a + .047], [-w, a + .047]], down(blend(stone, '#ffffff', .2), dark)); shape([[-w, a], [w, a], [w, a + .009], [-w, a + .009]], gold); }
    shape([[-.13, floor - .02], [0, floor - .13], [.13, floor - .02]], gold); shape([[-.055, floor], [.055, floor], [.055, floor + .1], [-.055, floor + .1]], blend(pale, '#ffffff', open));
  } else if (kind === 'naga') {
    for (const k of [-2, 2, -1, 1, 0]) {
      const a = k * .3 + .03 * Math.sin(t * 1.7 + k), h = (.62 + .1 * open) * (1 - .08 * Math.abs(k)), skin = blend('#e8a020', dark, .1 * Math.abs(k)), at = (l, w) => [k * .11 + (Math.sin(a) * l + Math.cos(a) * w) * h, .02 + (-Math.cos(a) * l + Math.sin(a) * w) * h];
      for (let i = -3; i < 4; i++) shape([at(.74, i * .055 - .04), at(1.1 - .045 * i * i, i * .085), at(.74, i * .055 + .04)], i % 2 ? gold : '#ffe9a8');
      shape([at(0, -.1), at(.32, -.12), at(.58, -.23), at(.78, -.19), at(.94, -.07), at(.94, .07), at(.78, .19), at(.58, .23), at(.32, .12), at(0, .1)], blend(skin, '#ffffff', .12)); g.shadowBlur = 0;
      for (let i = 0; i < 6; i++) { const v = .06 + .085 * i; shape([at(v, -.055), at(v + .05, -.062), at(v + .05, .062), at(v, .055)], blend(dark, pale, .35)); }
      for (const m of [-1, 1]) shape([at(.73, m * .035), at(.79, m * .115), at(.755, m * .115)], '#ff4a3a');
      shape([at(.6, -.07), at(.7, -.085), at(.7, .085), at(.6, .07)], dark); shape([at(.695, -.06), at(.625, -.045), at(.695, -.03)], '#fff'); shape([at(.695, .03), at(.625, .045), at(.695, .06)], '#fff');
    }
    g.restore(); drawBox(g, 'chest', x, y + s * .1, s * .82, c, open, t); g.save();
    const ky = .1 - open * .13; g.shadowColor = pale; g.shadowBlur = s * .05; shape([[-.055, ky], [0, ky - .07], [.055, ky], [0, ky + .07]], blend(c, '#ffffff', .35));
  } else {
    const o = open * .16; shape([[-.45, .02], [.45, .02], [.45, .42], [-.45, .42]], down(c, dark)); shape([[-.48, -o], [-.38, -.32 - o], [.38, -.32 - o], [.48, -o]], blend(c, '#ffffff', .15)); g.shadowBlur = 0;
    for (const k of [-.3, .3]) { shape([[k - .04, -.32 - o], [k + .04, -.32 - o], [k + .04, -o], [k - .04, -o]], gold); shape([[k - .04, .02], [k + .04, .02], [k + .04, .42], [k - .04, .42]], '#e0a020'); }
    shape([[-.48, -.03 - o], [.48, -.03 - o], [.48, .03 - o], [-.48, .03 - o]], '#ffd86a');
  }
  g.restore();
}

// Calls draw(now) again and again while the canvas is on the page.
function animate(canvas, each, draw) {
  let last = 0; const born = performance.now();
  const frame = now => {
    if (!canvas.isConnected) { if (!last && now - born < 20000) requestAnimationFrame(frame); return; }
    requestAnimationFrame(frame); if (now - last < each || document.hidden) return;
    const b = canvas.getBoundingClientRect(); if (last && (b.bottom < -50 || b.top > innerHeight + 50)) return;
    last = now; draw(now);
  };
  requestAnimationFrame(frame);
}

// The form for the look of a wheel or a box, with a picture of it that moves. prizes() and color() come from the page around it.
function styleForm(style, kind, effects, prizes, color) {
  const wheel = kind === 'wheel', pick = k => select(style[k], Object.entries(STYLES[k])), painted = effects.filter(e => Fx.read(e.text).paint.trim());
  const f = wheel ? { shape: pick('shape'), motion: pick('motion') } : { box: pick('box'), open: pick('open') };
  const c = Object.fromEntries(['rim', 'deep', 'hub', 'lamp'].map(k => [k, colorField(style[k] || SETS['Royal gold'][k])])), time = h('input', { type: 'range', min: 2, max: 12, step: .5, value: style.seconds || 5 });
  const e = Object.fromEntries(['back', 'face', 'win', ...(wheel ? [] : ['show'])].map(k => [k, select(style[k] || '', [['', 'none'], ...painted.map(x => [x.id, nameOf(x)])])]));
  const all = list => Object.fromEntries(Object.entries(list).map(([k, i]) => [k, i.value])), value = () => ({ ...all(f), ...all(e), ...(!wheel && { ...(took.picture && { picture: took.picture }), ...(took.opened && { opened: took.opened }), layers: Object.keys(layers).filter(k => layers[k].input.checked), time: +boxTime.value }), ...(wheel && { seconds: +time.value, ...all(c) }) });
  // Own pictures of a box. They are sent when the box is saved.
  const art = {}, fresh = {}, clear = check('Take a plain background away', true), layers = Object.fromEntries(Object.entries(LAYERS).map(([k, t]) => [k, check(t, (style.layers || []).includes(k))])), took = { picture: style.picture || '', opened: style.opened || '' }, boxTime = h('input', { type: 'range', min: 1, max: 8, step: .1, value: style.time || 2.9 });
  const files = Object.fromEntries(['picture', 'opened'].map(k => {
    const f = upload('image/*'), off = h('button.small', { type: 'button', onclick: () => { took[k] = ''; delete art[k]; delete fresh[k]; f.classList.remove('has'); } }, 'Without');
    if (took[k]) { const i = new Image(); i.onload = () => { art[k] = i; }; i.src = '/admin/file?name=' + encodeURIComponent(took[k]); }
    f.input.addEventListener('change', run(async () => { if (!f.input.files[0]) return; const c = fit(await readPicture(f.input.files[0]), 512); if (clear.input.checked) cutOut(c); art[k] = fresh[k] = c; took[k] = 'new'; }));
    return [k, h('div', {}, f, off)];
  }));
  const send = async () => { let n = 0; for (const k in fresh) { took[k] = newName('pictures/box-') + (k === 'opened' ? '-open' : '') + '.png'; await put(took[k], await pngOf(fresh[k])); delete fresh[k]; n++; } return n; };
  const canvas = h('canvas.spin'), g = canvas.getContext('2d'), note = h('p.red-text', { hidden: true }); let start = 0, at = 0, from = 0, to = 0, won = 0;
  const paint = (k, x, y, w, hi, colors, t, power, round) => {
    const x2 = effects.find(i => i.id === e[k].value); if (!x2) return false;
    try {
      const sheet = Fx.flatPicture(x2.text, colors, t, power); if (!sheet) return false;
      g.save(); if (round) { g.beginPath(); g.arc(x + w / 2, y + hi / 2, w / 2, 0, 7); g.clip(); } g.drawImage(sheet, 0, 0, 256, 256, x, y, w, hi); g.restore(); return true;
    } catch (x3) { note.textContent = `${nameOf(x2)}: ${x3.message}`; note.hidden = false; return false; }
  };
  const play = () => { const n = Math.max(1, prizes().length); won = 0; start = performance.now(); from = ((at % 1) + 1) % 1; to = 6 - (Math.floor(Math.random() * n) + .5) / n; };
  const word = (text2, x, y, size, fill) => { g.fillStyle = fill; g.font = `700 ${size}px system-ui`; g.textAlign = 'center'; g.fillText(text2, x, y + size * .35); };
  const disc = (x, y, r, fill) => { g.fillStyle = fill; g.beginPath(); g.arc(x, y, r, 0, 7); g.fill(); };
  const drawWheel = (v, w, hi, t, turning, run, speed, colors) => {
    const list = prizes(), n = Math.max(1, list.length), slice = Math.PI * 2 / n, x = w / 2, y = hi * .53, R = hi * .40;
    if (turning) at = from + (to - from) * WAY[v.motion](run / v.seconds, 1 / n / (to - from)); else if (start) at = to; else at += .0006;
    const L = g.createLinearGradient(0, y - R, 0, y + R); L.addColorStop(0, v.rim); L.addColorStop(1, v.deep);
    g.shadowColor = v.hub; g.shadowBlur = R * .12; disc(x, y, R * 1.07, L); g.shadowBlur = 0; disc(x, y, R, blend(v.deep, '#0a0420', .7));
    const faced = paint('face', x - R, y - R, R * 2, R * 2, colors, t, speed, true);
    list.forEach((p, i) => {
      const a = -Math.PI / 2 + (at * n + i) * slice, hue = p.k === 'coins' ? '#4a8fe0' : p.k === 'diamonds' ? '#a24ae0' : '#e0488c', mid = a + slice / 2, px = x + Math.cos(mid) * R * .66, py = y + Math.sin(mid) * R * .66;
      g.globalAlpha = faced && v.shape !== 'round' ? .4 : 1; g.fillStyle = blend(hue, '#1a0c40', i % 2 ? .52 : .3); g.beginPath();
      if (v.shape === 'round') g.arc(px, py, Math.min(R * .3, R * .63 * Math.sin(Math.PI / n)), 0, 7);
      else { g.moveTo(x, y); for (let k = 0; k <= 12; k++) { const r = R * EDGE[v.shape](k / 12), b = a + slice * k / 12; g.lineTo(x + Math.cos(b) * r, y + Math.sin(b) * r); } }
      g.closePath(); g.fill(); g.globalAlpha = 1; g.strokeStyle = v.rim; g.lineWidth = R * .012; g.stroke();
      word(p.k === 'coins' ? p.n + ' 🪙' : p.k === 'diamonds' ? p.n + ' 💎' : p.k.split('/')[1].slice(0, 12), px, py, R * .075, '#fff');
    });
    for (let i = 0; i < 24; i++) disc(x + Math.cos(i * .2618) * R * 1.035, y + Math.sin(i * .2618) * R * 1.035, R * .018, (i + Math.floor(t * (turning ? 14 : 3))) % 3 ? v.lamp : '#fffbe0');
    g.fillStyle = v.lamp; g.beginPath(); g.moveTo(x - R * .07, y - R * 1.13); g.lineTo(x + R * .07, y - R * 1.13); g.lineTo(x, y - R * .95); g.fill();
    const H = g.createLinearGradient(0, y - R * .23, 0, y + R * .23); H.addColorStop(0, blend(v.rim, '#ffffff', .25)); H.addColorStop(1, v.hub); disc(x, y, R * .23, H); word('SPIN', x, y, R * .13, '#1d1400');
  };
  const BOX_SECONDS = 2.9;
  const drawTheBox = (v, w, hi, t, turning, run, colors) => {
    const now = turning ? run * BOX_SECONDS / v.time : 0, busy = turning ? curve((now - .3) / 1.7) * (1 - curve((now - OPENS) / .55)) : 0, wide = curve((now - OPENS) / .55), x = w / 2, y0 = hi * .52, pale = blend(colors.main, '#ffffff', .5);
    paint('face', x - hi * .45, hi * .05, hi * .9, hi * .9, colors, t, busy, true);
    let dx = 0, dy = turning ? 0 : Math.sin(t * 1.6) * hi * .012, s = hi * .5, o = turning ? .05 + .12 * busy + wide : .16 + .1 * Math.sin(t * 2.2);
    const beat = turning ? BEATS.reduce((a, b) => a + (now >= b ? Math.exp((b - now) * 6) : 0), 0) : 0;
    if (turning) {
      // Light in the middle, energy that flies in, a circle on the ground.
      paint('show', 0, (hi - w) / 2, w, w, colors, t, Math.min(1, now / BOX_SECONDS)); drawRain(g, v.layers, w, hi, now, colors.main);
      const L = g.createRadialGradient(x, y0, 0, x, y0, hi * .7); L.addColorStop(0, colors.main + 'cc'); L.addColorStop(1, colors.main + '00'); g.globalAlpha = .25 + .75 * curve(now / 2); g.fillStyle = L; g.fillRect(0, 0, w, hi); g.globalAlpha = 1;
      g.strokeStyle = pale; for (const k of [1, .92, .7]) { g.lineWidth = hi * .004; g.beginPath(); g.ellipse(x, y0 + hi * .24, hi * .42 * k, hi * .1 * k, 0, 0, 7); g.stroke(); }
      for (const b of BEATS) { const k = (now - b) / .7; if (k > 0 && k < 1) { g.globalAlpha = 1 - k; g.beginPath(); g.ellipse(x, y0 + hi * .24, hi * (.2 + k), hi * (.05 + k * .24), 0, 0, 7); g.stroke(); g.globalAlpha = 1; } }
      for (let i = 0; i < 36; i++) { const q = (i * .618 + now * (.7 + .6 * (i * .37 % 1))) % 1, a = i * 2.4 + q, r = hi * (.95 * (1 - q * q) + .08), l = hi * (.04 + .1 * q); g.globalAlpha = busy * Math.min(1, q * 4) * .8; g.beginPath(); g.moveTo(x + Math.cos(a) * r, y0 + Math.sin(a) * r * .75); g.lineTo(x + Math.cos(a) * (r + l), y0 + Math.sin(a) * (r + l) * .75); g.stroke(); } g.globalAlpha = 1;
      if (v.open === 'shake') { dx = Math.sin(now * 62) * hi * .015 * busy; dy = -Math.abs(Math.sin(now * 15)) * hi * .035 * busy; }
      if (v.open === 'spin') { dx = Math.sin(now * now * 6) * hi * .2 * busy; s += Math.cos(now * now * 6) * hi * .09 * busy; }
      if (v.open === 'float') dy = -hi * .1 * curve((now - .3) / 1.4) * (1 - wide);
      if (v.open === 'burst') { s += hi * .12 * beat * (1 - wide); o += .5 * beat; }
      if (v.open === 'unlock') { s += hi * .045 * beat; dx = Math.sin(now * 70) * hi * .006 * beat; }
      if (v.open === 'dragon') dx = Math.sin(now * 55) * hi * .006 * busy;
      for (const k of flying(v)) drawAround(g, k, x, y0, s, now, colors.main, false);
    }
    if (art.picture) {
      const open = curve((o - .35) * 2.5), q = s * 1.2, both = [[art.picture, art.opened ? 1 - open * open : 1], [art.opened, open]];
      for (const [i, a] of both) if (i && a > 0) { g.globalAlpha = a; g.drawImage(i, x + dx - q / 2, y0 + dy - q / 2, q, q); g.globalAlpha = 1; }
    } else drawBox(g, v.box, x + dx, y0 + dy, s, colors.main, Math.min(1.2, o), t);
    if (turning) {
      for (const k of flying(v)) drawAround(g, k, x, y0, s, now, colors.main, true);
      if (v.layers.includes('bolts') && now > .4) { g.strokeStyle = '#fff'; g.shadowColor = colors.main; g.shadowBlur = hi * .03; g.lineWidth = hi * .006; for (let n = 0; n < 3; n++) { const a = Math.random() * 7; g.beginPath(); for (let i = 1; i < 8; i++) { const r = hi * (.12 + i * .09), e = a + (Math.random() - .5) * .3; g.lineTo(x + Math.cos(e) * r, y0 + Math.sin(e) * r * .8); } g.stroke(); } g.shadowBlur = 0; }
      if (wide) { const L = g.createLinearGradient(x - hi * .3 * wide, 0, x + hi * .3 * wide, 0); L.addColorStop(0, pale + '00'); L.addColorStop(.5, '#ffffffee'); L.addColorStop(1, pale + '00'); g.fillStyle = L; g.fillRect(0, 0, w, y0); }
      if (now > BOX_SECONDS - .25) { g.globalAlpha = Math.min(1, (now - BOX_SECONDS + .25) * 4); g.fillStyle = '#fff'; g.fillRect(0, 0, w, hi); g.globalAlpha = 1; }
    }
  };
  animate(canvas, 30, now => {
    const w = canvas.width = Math.round(Math.min(760, canvas.clientWidth * Math.min(2, devicePixelRatio || 1))), hi = canvas.height = Math.round(w * .62), t = now / 1000, v = value(), seconds = wheel ? v.seconds : v.time, run = start ? (now - start) / 1000 : -1, turning = run >= 0 && run < seconds, speed = turning ? 1 - run / seconds : 0;
    const main = wheel ? v.hub : color(), colors = { dark: blend(main, '#060414', .7), main, light: wheel ? v.rim : blend(main, '#ffffff', .5) };
    note.hidden = true; g.fillStyle = '#1a0e3c'; g.fillRect(0, 0, w, hi); paint('back', 0, 0, w, hi, colors, t, wheel ? speed : turning ? 1 : 0);
    if (wheel) drawWheel(v, w, hi, t, turning, run, speed, colors); else drawTheBox(v, w, hi, t, turning, run, colors);
    if (start && !turning) { won = won || now; const k = (now - won) / 2000; if (k < 1.8) paint('win', 0, (hi - w) / 2, w, w, colors, t, Math.min(1, k)); else if (!wheel) start = 0; }
  });
  const names = { shape: 'Shape', motion: 'Movement', box: 'Kind of box', open: 'How it opens', back: 'Effect behind it', face: wheel ? 'Effect on the wheel' : 'Effect around the box', win: 'Effect when somebody wins', show: 'Effect while it opens (its power goes from 0 to 1)' };
  return { value, send, form: [h('div.spinview', {}, canvas, h('button.main', { type: 'button', onclick: play }, wheel ? 'Spin' : 'Open')), note,
    wheel && h('div.chips', {}, Object.entries(SETS).map(([name, s]) => h('button.small', { type: 'button', onclick: () => { for (const k in s) c[k].value = s[k]; } }, name))),
    h('div.grid', {}, Object.entries({ ...f, ...e }).map(([k, i]) => field(names[k], i)), wheel ? field('Seconds of a turn', time) : field('Seconds until it is open', boxTime)),
    !wheel && [h('h2', {}, 'More that flies around'), h('div.chips', {}, Object.values(layers)), h('h2', {}, 'Own pictures of the box'), h('p.soft', {}, 'A square picture is best. With a second picture the box changes when it opens.'), h('div.two', {}, field2('Closed', files.picture), field2('Open', files.opened)), clear],
    wheel && h('div.colors', {}, field('Rim', c.rim), field('Rim, dark side', c.deep), field('Middle', c.hub), field('Lamps', c.lamp)),
    h('p.soft', {}, 'Write your own effects in the ', h('a', { href: '#studio', style: 'color:#62b4ff' }, 'Effect studio'), '. New effects reach the phones with Publish.')] };
}

// ------------------------------------------------------------------ effect studio: own code for skins, weapons, the wheel and the boxes
const AI_RULES = `Write an effect for my mobile game in GLSL ES 3.00. Give me only code, no explanation.

There are two functions. I may want one or both.

1) A moving picture. It covers a weapon skin, clothes, a lucky wheel or a background:
vec4 paint(vec2 p, float t, float k)
p: place from -1 to 1. t: seconds. k: power from 0 to 1 (a shot, the speed of the wheel, or how far a prize has come out).
Return rgb = color, a = how much it shines by itself (0 to 1).

2) Lights that fly around the weapon or the hero. It is called once for every light:
void spark(float n, float t, float k, inout Spark s)
n: number of the light, from 0 to count - 1. count: how many there are.
s.at = place in meters. s.size = size in meters (0.03 to 0.15). s.color = vec4(rgb, light). s.turn = angle.
s.shape = 0.0 ember, 1.0 snow, 2.0 ice, 3.0 petal, 4.0 star, 5.0 streak.
Use vec3 around(float a, float b, float r) for a place: a = angle, b = 0 to 1 along the weapon or from feet to head, r = distance in meters.

Colors that I choose: vec3 cDark, cMain, cLight. Please use them.
Helpers: float hash(float), float hash2(vec2), float noise(vec2), float cloud(vec2), vec2 turn(vec2 p, float angle), vec3 rainbow(float), float line(vec2 p, vec2 a, vec2 b), float glowing(float distance, float radius), PI, TAU.

Rules: no uniforms, no textures, no #define, no while, no discard, no gl_ names, no main().
Loops only like for (int i = 0; i < 8; i++) { } with a fixed number up to 64.
Write helper functions before they are used. All numbers as floats (1.0). Keep it light, it runs on phones.
Values that I should change with a slider: const float SPEED = 1.0; // 0 to 5

My wish: `;
const NEW_EFFECT = `name=My effect
size=256
count=60
--- paint
const float SPEED = 1.0; // 0 to 5
vec4 paint(vec2 p, float t, float k) {
    float wave = 0.5 + 0.5 * sin(p.x * 6.0 + p.y * 3.0 + t * SPEED);
    vec3 c = mix(cDark, cMain, wave);
    c = mix(c, cLight, pow(wave, 8.0));
    return vec4(c, pow(wave, 8.0) + k * 0.5);
}
--- spark
void spark(float n, float t, float k, inout Spark s) {
    float life = fract(t * 0.4 + hash(n));
    s.at = around(hash(n + 3.0) * TAU + life * 4.0, hash(n + 7.0), 0.08 + 0.12 * life);
    s.size = 0.06;
    s.shape = 4.0;
    s.color = vec4(cLight * 1.5, sin(life * PI));
}
`;
// const float NAME = 1.0; // 0 to 5     becomes a slider
const SLIDER = /^(\s*const float (\w+) = )(-?[\d.]+)(;\s*\/\/\s*(-?[\d.]+) to (-?[\d.]+).*)$/;

pages.studio = async () => {
  const { list } = await api('effects'), place = h('div');
  const card = e => {
    const look = Fx.read(e.text), c = h('canvas', { width: 160, height: 160 }), g = c.getContext('2d'), kinds = [look.paint.trim() && 'picture', look.spark.trim() && 'lights'].filter(Boolean).join(' and ');
    if (look.paint.trim()) animate(c, 66, now => { try { const s = Fx.flatPicture(e.text, { dark: '#160a34', main: '#8a3ae0', light: '#ffd070' }, now / 1000, .5 + .5 * Math.sin(now / 700), 128); if (s) { g.fillStyle = '#0b0818'; g.fillRect(0, 0, 160, 160); for (let i = 0; i < 4; i++) g.drawImage(s, 0, 0, 128, 128, 0, 0, 160, 160); } } catch { /* its own page tells what is wrong */ } });
    return h('button.card.tile2.pick', { onclick: () => edit(e.id, e.text) }, look.paint.trim() ? c : h('div.onlylights', {}, '✦'), h('b', {}, look.name || e.id), h('small.soft', {}, e.used.length ? 'used by ' + e.used.join(', ') : kinds));
  };
  const edit = (id, code) => {
    const e = Fx.read(code), area = v => h('textarea.code', { value: v, spellcheck: 'false', autocapitalize: 'off', autocomplete: 'off' });
    const name = text(e.name, { maxlength: 40 }), key = text(id, { maxlength: 24, disabled: !!id, placeholder: 'small letters and numbers' }), size2 = select(String(e.size), ['64', '128', '256', '512']), count = num(e.count, { min: 1, max: 160 }), areas = { paint: area(e.paint), spark: area(e.spark) };
    const c = { dark: colorField('#1c0a34'), main: colorField('#8a3ae0'), light: colorField('#ffd070') }, often = num(3, { min: 1, max: 40 }), metal = num(.5, { min: 0, max: 1, step: .05 }), says = h('p', { role: 'status' }, 'Testing …'), weight = h('div'), sliders = h('div.grid'), tabs = h('div.chips');
    const st = stage([]), flat = h('canvas.spin', { width: 256, height: 256 }), g = flat.getContext('2d'); let part = 'paint', shot = -9999, good = false, wait = 0, turn = 0;
    const colors = () => ({ dark: c.dark.value, main: c.main.value, light: c.light.value }), whole = () => Fx.write({ name: name.value || id || 'My effect', size: +size2.value, count: +count.value, paint: areas.paint.value, spark: areas.spark.value });
    const show = () => st.show('finish', { pattern: areas.paint.value.trim() ? 'code' : 'metal', code: whole(), ...colors(), size: often.value, metal: metal.value, quality: 'mythic' });
    // First the server says if it is safe and light enough. Only then this browser tries it.
    const test = (ms = 450) => { clearTimeout(wait); wait = setTimeout(async () => {
      const mine = ++turn, t = whole(), gl = document.createElement('canvas').getContext('webgl2'); good = false;
      try {
        if (!gl) throw new Error('This browser cannot show effects.');
        const w = await api('effect_check', { text: t }); if (mine !== turn) return; Fx.make(gl, t);
        weight.replaceChildren(...[['Picture', w.paint], ['Lights', w.spark]].filter(x => x[1] != null).map(([n, v]) => meter(n + ': work for the phone', v))); says.className = 'green'; says.textContent = 'The code works.'; good = true; show();
      } catch (x) { if (mine === turn) { says.className = 'red-text'; says.textContent = x.message; } } finally { gl?.getExtension('WEBGL_lose_context')?.loseContext(); }
    }, ms); };
    const makeSliders = () => { const box2 = areas[part]; sliders.replaceChildren(...box2.value.split('\n').map(l => SLIDER.exec(l)).filter(Boolean).map(m => {
      const r = h('input', { type: 'range', min: m[5], max: m[6], step: (m[6] - m[5]) / 200, value: m[3] }), lab = field(`${m[2]}: ${+m[3]}`, r); r.value = m[3];
      r.addEventListener('input', () => { let v = String(+(+r.value).toFixed(3)); if (!v.includes('.')) v += '.0'; lab.firstChild.textContent = `${m[2]}: ${+v}`; box2.value = box2.value.split('\n').map(l => { const q = SLIDER.exec(l); return q && q[2] === m[2] ? q[1] + v + q[4] : l; }).join('\n'); test(80); });
      return lab;
    })); };
    const showPart = p => { part = p; for (const k in areas) areas[k].hidden = k !== p; tabs.replaceChildren(...[['paint', 'Picture code'], ['spark', 'Lights code']].map(([k, t]) => h('button.small' + (k === p ? '.main' : ''), { onclick: () => showPart(k) }, t))); makeSliders(); };
    animate(flat, 33, now => { if (!good) { flat.style.visibility = 'hidden'; return; } try { const s = Fx.flatPicture(whole(), colors(), now / 1000, Math.max(0, 1 - (now - shot) / 1200)); flat.style.visibility = s ? '' : 'hidden'; if (s) { g.clearRect(0, 0, 256, 256); g.drawImage(s, 0, 0, 256, 256, 0, 0, 256, 256); } } catch { flat.style.visibility = 'hidden'; } });
    for (const i of Object.values(areas)) { i.addEventListener('input', () => { good = false; test(); makeSliders(); }); i.addEventListener('keydown', x => { if (x.key === 'Tab') { x.preventDefault(); i.setRangeText('    ', i.selectionStart, i.selectionEnd, 'end'); } }); }
    for (const i of [size2, count, name]) i.addEventListener('change', () => test(50));
    for (const i of [...Object.values(c), often, metal]) i.addEventListener('input', () => good && show());
    const save = async () => { if (!good) throw new Error(says.className === 'red-text' ? says.textContent : 'Wait until the code is tested'); const own = id || key.value.trim(); if (!own) throw new Error('Give it an ID first'); if (!id && list.some(x => x.id === own)) throw new Error('This ID is used already'); await api('effect_save', { id: own, text: whole() }); Show.forget(own); return own; };
    const skin = () => {
      const n2 = text(name.value.slice(0, 24), { maxlength: 24 }), grade = select('mythic', GRADES.map(x => [x.toLowerCase(), x])), gems = num(300);
      const b = box('Make a skin with this effect', h('div.grid', {}, field('Name of the skin', n2), field('Grade', grade), field('Price in diamonds (0: coins)', gems)), h('button.main', { onclick: run(async () => {
        if (!n2.value.trim()) throw new Error('Give it a name first');
        const own = await save(), used = new Set((await api('entries')).list.map(x => x.fields.id)), first = n2.value.toLowerCase().replace(/[^a-z0-9]/g, '').slice(0, 18) || own; let sid = first; for (let i = 2; used.has(sid); i++) sid = first + i;
        await api('entry_save', { file: '', kind: 'finish', entry: sid, fields: { name: n2.value, quality: grade.value, price: String(PRICES[grade.value]), ...(+gems.value > 0 && { diamonds: gems.value }), pattern: areas.paint.value.trim() ? 'code' : 'metal', effect: own, ...colors(), size: often.value, metal: metal.value } });
        b.close(); toast('The skin is ready. Press Publish.'); go();
      }) }, 'Make the skin'));
    };
    place.replaceChildren(h('div.two', {},
      h('div.card', {}, st, h('div.row', {}, flat, h('div', {}, h('button', { onclick: () => { shot = performance.now(); st.view.shoot(); } }, 'Shoot (power k)'), h('p.soft', {}, 'The flat picture, as on the wheel and behind boxes.')))),
      h('div.card', {}, h('div.grid', {}, field('Name', name), field('ID, never change it later', key)), h('div.colors', {}, field('cDark', c.dark), field('cMain', c.main), field('cLight', c.light)), says, weight, sliders, tabs, Object.values(areas),
        h('div.grid', {}, field('Sharpness of the picture', size2), field('How many lights', count), field('How often it repeats on a skin', often), field('Cloth or metal, 0 to 1', metal)),
        h('div.foot', {}, id && h('button.red', { onclick: run(async () => { if (!confirm('Delete this effect?')) return; await api('effect_delete', { id }); go(); }) }, 'Delete'), h('button', { onclick: () => edit('', Fx.write({ ...Fx.read(whole()), name: (name.value + ' 2').slice(0, 40) })) }, 'Copy as new'), h('button', { onclick: skin }, 'Make a skin with it'),
          h('button.main', { onclick: run(async () => { await save(); toast('Saved. Press Publish to send it to the phones.'); go(); }) }, 'Save')))));
    showPart(e.paint.trim() ? 'paint' : 'spark'); test(0); place.scrollIntoView({ behavior: 'smooth' });
  };
  const wish = text('', { placeholder: 'like: a blue water dragon that runs around the gun' });
  return [head('Effect studio', h('button.main', { onclick: () => edit('', NEW_EFFECT) }, 'New effect')), h('p.soft', {}, 'Write code for skins, weapons, clothes, the wheel and the boxes, and see it at once. Touch one to change it or to make a copy.'), h('div.cards.looks', {}, list.map(card)), place,
    h('div.card', {}, h('h2', {}, 'You cannot write code?'), h('p.soft', {}, 'Write your wish, press the button, and paste the text into an AI chat. Put the answer into a new effect: paint into Picture code, spark into Lights code.'), h('div.row', {}, field('My wish', wish), h('button', { onclick: run(async () => { await navigator.clipboard.writeText(AI_RULES + (wish.value || 'something beautiful')); }, 'Copied') }, 'Copy for an AI')))];
};

// ------------------------------------------------------------------ anti-cheat
const TRICKS = { move: 'Jumped too far', speed: 'Runs too fast', fly: 'Flies', damage: 'Too much damage', range: 'Hits from too far', rate: 'Shoots too fast', aim: 'Almost only headshots', health: 'Does not die', tools: 'Cheat tool in the app', app: 'Changed app', skin: 'Skin that is not owned', clock: 'Speed hack' };
pages.guard = async () => {
  const r = await api('guard'), rules = r.rules || {}, auto = select(rules.auto || 'kick', [['off', 'Only show me'], ['kick', 'Throw out of the match'], ['ban', 'Throw out, and ban after many points']]), days = num(rules.days || 7, { min: 1, max: 365 }), app = select(rules.app || 'note', [['note', 'Let it play, but give points'], ['block', 'Do not let it in']]), iphones = h('input', { type: 'checkbox', checked: rules.ios !== false }), keys = h('textarea', { rows: 2, placeholder: 'AB:CD:12:…', value: (rules.keys || []).join('\n') });
  const open = p => {
    const why = text('Cheating'), d = num(7, { min: 0, max: 3650 }), act = (work, good) => run(async () => { await work(); b.close(); go(); }, good);
    const b = box(`${p.name} (${p.id})`, [h('p.soft', {}, `${p.score} points now, ${p.times} times something strange. ${p.matches} matches, ${p.wins} wins.`), table(['Date', 'What', '#Points'], [...p.list].reverse().map(x => [when(x.at), h('div', { style: 'white-space:normal' }, h('b', {}, TRICKS[x.kind] || x.kind), h('div.soft', {}, x.text)), x.points])), h('br'), p.banned ? h('p.red-text', {}, p.until ? 'Banned until ' + when(p.until) : 'Banned for ever') : h('div.grid', {}, field('Reason, the player sees it', why), field('Days (0: for ever)', d))],
      [h('button', { onclick: act(() => api('guard_clear', { id: p.id }), 'The points are gone') }, 'It was no cheat'), h('button', { onclick: () => { b.close(); player(p.id, go); } }, 'Player'),
        p.banned ? h('button.main', { onclick: act(() => api('user_ban', { id: p.id, on: false }), 'Free again') }, 'Unban') : h('button.red', { onclick: act(() => api('user_ban', { id: p.id, on: true, why: why.value, days: +d.value }), 'Banned') }, 'Ban')]);
  };
  const level = s => h('span.tag' + (s >= 20 ? '.red-text' : s >= 8 ? '.gold' : ''), {}, s >= 20 ? 'very likely' : s >= 8 ? 'look at it' : 'small');
  return [head('Anti-cheat'), h('p.soft', {}, 'The server checks every match. Strange things give points, and points fade away in some days. One small thing can come from a bad connection, so look at the list before you ban.'),
    h('div.card', {}, h('h2', {}, 'Players with points'), r.list.length ? table(['Player', 'How sure', '#Points', 'Last'], r.list.map(p => [[h('span.dot' + (p.on ? '.on' : '')), p.name, p.banned && h('span.tag.red-text', {}, 'banned')], level(p.score), p.score, p.list.length ? `${TRICKS[p.list.at(-1).kind] || p.list.at(-1).kind}, ${ago(p.list.at(-1).at)}` : '']), n => open(r.list[n])) : h('p.green', {}, 'Nobody did anything strange.')),
    h('div.card', {}, h('h2', {}, 'What the server does by itself'), h('div.grid', {}, field('A player with many points', auto), field('Days of an automatic ban', days), field('A changed app, or a cheat tool in it', app)), h('label.check', {}, iphones, 'iPhones may always come in'), h('p.soft', {}, 'Every iPhone app is signed by the one who installs it, so its key cannot be checked. This matters only with "Do not let it in".'), field('More app keys (SHA-256), one in each line. For Google Play: Play Console, App signing', keys),
      h('p.soft', {}, '"Do not let it in" also closes the door for apps before 0.31. Choose it only when your players have the new app, and after the release APK is under App update: from there the server knows its key.'),
      h('div.foot', {}, h('button.main', { onclick: run(async () => { if (app.value === 'block' && !confirm('Apps before 0.31 cannot come in any more. Do your players have the new app?')) return; await api('guard_save', { auto: auto.value, app: app.value, ios: iphones.checked, days: +days.value, keys: keys.value.split(/\n+/).map(k => k.trim()).filter(Boolean) }); }, 'Saved') }, 'Save')))];
};

// The login link from the VPS. The key does not stay in the address.
const linkKey = /^#key=([0-9a-f]{64})$/.exec(location.hash);
if (linkKey) { history.replaceState(null, '', '/admin'); api('login_link', { key: linkKey[1] }).then(frame).catch(x => { login(); toast(x.message, true); }); }
else api('me').then(frame).catch(login);
