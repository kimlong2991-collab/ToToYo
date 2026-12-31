// The page "Ads at the start": pictures that open when somebody starts the game, with a skin that moves in 2D.
// The picture here moves as in game/ad_screen.cpp.
'use strict';

const AD_MOTIONS = { rise: 'Comes up', zoom: 'Falls out of the screen', flip: 'Turns around', slide: 'Flies in from the left', drop: 'Drops from above' };
const AD_TIMES = { day: 'Once a day', start: 'At every start', once: 'Only one time' };
const AD_LAYERS = ['petals', 'stars', 'coins', 'fire', 'snow'];

// Cuts off the clear rims, so that the skin stands on the ground.
function trimmed(c) {
  const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data; let x0 = c.width, y0 = c.height, x1 = -1, y1 = -1;
  for (let y = 0; y < c.height; y++) for (let x = 0; x < c.width; x++) if (d[(y * c.width + x) * 4 + 3] > 24) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
  if (x1 < 0) throw new Error('This picture is empty');
  const o = canvasOf(x1 - x0 + 1, y1 - y0 + 1); o.getContext('2d').drawImage(c, -x0, -y0); return o;
}
// A moving picture of an ad. get() gives the ad, art its pictures: back, figure.
function adView(get, art, effects) {
  const canvas = h('canvas.adview'), g = canvas.getContext('2d'); let start = performance.now();
  const spring = t => { t = Math.max(0, Math.min(1, t)) - 1; return t * t * (2.4 * t + 1.4) + 1; };
  const paint = (id, x, y, w, hi, main, t) => {
    const e = effects.find(i => i.id === id); if (!e) return;
    try { const sheet = Fx.flatPicture(e.text, { dark: blend(main, '#060414', .7), main, light: blend(main, '#ffffff', .5) }, t, .5); if (sheet) g.drawImage(sheet, 0, 0, 256, 256, x, y, w, hi); } catch { /* the studio tells what is wrong */ }
  };
  const figure = (image, v, px, py, w, hi, t) => {
    const k = Math.min(1, t / .75), left = 1 - k, come = spring(k), lying = w > hi * 1.2, wind = v.wind * (lying ? .25 : 1) * hi, all = canvas.height / 900; let dx = 0, dy = lying ? 12 * all * Math.sin(t * 1.7) : 0, sx = 1, sy = 1;
    if (v.motion === 'zoom') sx = sy = 1 + 1.6 * left * left; else if (v.motion === 'flip') sx = Math.cos(left * left * 4.5 * Math.PI); else if (v.motion === 'slide') dx = -1400 * all * (1 - come); else if (v.motion === 'drop') dy -= 1000 * all * (1 - come); else dy += 640 * all * (1 - come);
    g.save(); g.globalAlpha = Math.min(1, k * 2.5); g.translate(px + dx, py + dy); g.scale(sx, sy); if (lying) g.rotate(-.1 + .035 * Math.sin(t * 1.3));
    g.shadowColor = '#0008'; g.shadowBlur = hi * .03; g.shadowOffsetX = g.shadowOffsetY = hi * .015;
    // Stripes that go with the wind: what is at the rim moves most.
    const n = 60, step = image.height / n;
    for (let i = 0; i < n; i++) {
      const q = i / n, wave = Math.sin(t * 2.6 - q * 7) + .45 * Math.sin(t * 4.3 + q * 11), loose = .35 + .65 * Math.sin(Math.min(1, q * 1.15) * Math.PI), wide = w * (1 + v.wind * .012 * loose * wave), o = wind * (.006 * loose * wave + Math.sin(t * 1.1) * .006 * (1 - q));
      if (i === 1) g.shadowColor = 'transparent';
      g.drawImage(image, 0, i * step, image.width, Math.min(step + 1, image.height - i * step), o - wide / 2, (q - .5) * hi - (lying ? 0 : hi * .007 * Math.sin(t * 1.9) * (1 - q)), wide, hi / n + 1);
    }
    g.restore();
  };
  animate(canvas, 30, now => {
    const v = get(), w = canvas.width = Math.round(Math.min(900, canvas.clientWidth * Math.min(2, devicePixelRatio || 1))), hi = canvas.height = Math.round(w * .56), t = Math.max(0, (now - start) / 1000), all = hi / 900, main = v.color, pale = blend(main, '#ffffff', .5), open = spring(t / .35), W = 1220 * all * open, H = 640 * all * open, x = (w - W) / 2, y = 440 * all - H / 2;
    g.fillStyle = '#0a1024'; g.fillRect(0, 0, w, hi); if (W < 4) return;
    const words = v.title || v.text || v.small, right = x + W - 46 * all, area = W * .4, cy = y + H / 2;
    g.save(); g.shadowColor = main; g.shadowBlur = 40 * all; const L = g.createLinearGradient(0, y, 0, y + H); L.addColorStop(0, blend(blend(main, '#080818', .8), main, .42)); L.addColorStop(1, blend(main, '#080818', .8)); g.fillStyle = L; g.beginPath(); g.roundRect(x, y, W, H, 20 * all); g.fill(); g.shadowBlur = 0; g.clip();
    paint(v.effect, x, cy - W / 2, W, W, main, t);
    if (art.back) { const z = 1.045 + .035 * Math.sin(t * .5); g.drawImage(art.back, x + W / 2 - W * z / 2 + 10 * all * Math.sin(t * .37), cy - H * z / 2, W * z, H * z); }
    const skin = art.figure || (!art.back && art.item), lying = skin && skin.width > skin.height * 1.2, fx = x + W * (lying ? .33 : .3);
    if (skin) {
      g.save(); g.translate(fx, cy); g.rotate(-t * .25); g.fillStyle = pale + '40'; for (let i = 0; i < 18; i++) { g.rotate(Math.PI / 9); g.beginPath(); g.moveTo(0, 0); g.lineTo(760 * all, -50 * all); g.lineTo(760 * all, 50 * all); g.fill(); } g.restore();
      const G = g.createRadialGradient(fx, cy, 0, fx, cy, 330 * all); G.addColorStop(0, main); G.addColorStop(1, main + '00'); g.fillStyle = G; g.fillRect(x, y, W, H); g.strokeStyle = pale + '90'; g.lineWidth = 2; for (const r of [250, 232]) { g.beginPath(); g.arc(fx, cy, r * all * open, 0, 7); g.stroke(); }
    }
    g.restore(); g.strokeStyle = '#ffe9a8'; g.lineWidth = 4 * all; g.beginPath(); g.roundRect(x, y, W, H, 20 * all); g.stroke();
    if (skin) { const shape = skin.width / skin.height; let fh = lying ? 0 : (art.figure ? 800 : 560) * all, fw = fh * shape; const most = W * (lying ? .64 : words ? .62 : .95); if (lying || fw > most) { fw = most; fh = fw / shape; } if (fw > 1) figure(skin, v, fx, lying || fh < 700 * all ? cy - 14 * all : y + H - 6 * all - fh / 2, fw, fh, t); }
    drawRain(g, v.layers, w, hi, t, main);
    g.save(); g.beginPath(); g.roundRect(x, y, W, H, 20 * all); g.clip();
    const run2 = (t % 3.6) / 1.1; if (run2 < 1) { const b = x - 260 * all + run2 * (W + 520 * all), S = g.createLinearGradient(b, 0, b + 160 * all, 0); S.addColorStop(0, '#fff0'); S.addColorStop(.5, '#ffffff50'); S.addColorStop(1, '#fff0'); g.fillStyle = S; g.fillRect(b, y, 160 * all, H); }
    const line = (s, py, size, fill, n) => { if (!s) return; g.font = `italic 800 ${size * all}px system-ui`; size *= Math.min(1, area / g.measureText(s).width); g.font = `italic 800 ${size * all}px system-ui`; g.textAlign = 'right'; g.lineWidth = size * all * .16; g.lineJoin = 'round'; g.strokeStyle = '#0a1238'; const o = right + (1 - curve((t - .35 - .12 * n) / .35)) * (area + 80 * all); g.strokeText(s, o, py); g.fillStyle = fill; g.fillText(s, o, py); };
    if (art.back && words) { const D = g.createLinearGradient(right - area - 60 * all, 0, right, 0); D.addColorStop(0, '#08081800'); D.addColorStop(1, '#080818c0'); g.fillStyle = D; g.fillRect(right - area - 60 * all, y, area + 120 * all, H); }
    line(v.small, cy - 110 * all, 30, pale, 0); line(v.title, cy - 14 * all, 76, '#ffeeb0', 1); line(v.text, cy + 36 * all, 32, '#ffffff', 2);
    if (v.button && v.go) { g.globalAlpha = curve((t - .7) / .35); g.fillStyle = '#ffc53d'; g.beginPath(); g.roundRect(right - 300 * all, cy + 68 * all, 300 * all, 88 * all, 10 * all); g.fill(); g.fillStyle = '#1d1400'; g.textAlign = 'center'; g.font = `italic 800 ${36 * all}px system-ui`; g.fillText(v.button, right - 150 * all, cy + 125 * all, 270 * all); g.globalAlpha = 1; }
    g.restore();
    const cx = x + W, r = 34 * all; g.fillStyle = '#24387e'; g.strokeStyle = '#fff'; g.lineWidth = 3 * all; g.beginPath(); g.arc(cx, y, r, 0, 7); g.fill(); g.stroke(); g.beginPath(); for (const s of [1, -1]) { g.moveTo(cx - r * .4, y - r * .4 * s); g.lineTo(cx + r * .4, y + r * .4 * s); } g.stroke();
  });
  canvas.again = () => { start = performance.now(); }; canvas.addEventListener('click', canvas.again);
  return canvas;
}
const loadArt = (name, put2) => { if (!name) return; const i = new Image(); i.onload = () => put2(i); i.src = '/admin/file?name=' + encodeURIComponent(name); };

pages.ads = async () => {
  const [r, shop, fx, chests, own] = await Promise.all([api('ads'), api('shop'), api('effects'), api('chests'), api('entries')]), list = r.list, app = check('Show the ads of the app too (newest clothes and gun)', r.app);
  const goes = [...GOES, ...chests.boxes.map(b => ['box/' + b.id, 'Box: ' + b.name])], effects = fx.list.filter(e => Fx.read(e.text).paint.trim());
  const save = async () => { await api('ads_save', { list, app: app.input.checked }); go(); };
  app.input.addEventListener('change', run(save, 'Saved'));
  const itemArt = (key, art) => { delete art.item; if (!key || /^(sky|drop)\//.test(key)) return; const c = Show.still(() => Show.specOfKey(key, own.list)); c.className = 'adstill'; art.item = c; return c; };
  const edit = (old, n) => {
    const s = { title: '', small: 'NEW SKIN', text: '', button: 'LOOK', color: '#b060ff', on: true, go: '', motion: 'rise', every: 'day', wind: .5, layers: ['petals'], ...old }, art = {}, fresh = {};
    const f = { title: text(s.title, { maxlength: 28 }), small: text(s.small, { maxlength: 24 }), text: text(s.text, { maxlength: 40 }), button: text(s.button, { maxlength: 14 }), color: colorField(s.color) }, wind = h('input', { type: 'range', min: 0, max: 1, step: .05, value: s.wind });
    const p = { go: select(s.go || '', thingList(shop, goes)), item: select(s.item || '', thingList(shop, [['', 'none']])), effect: select(s.effect || '', [['', 'none'], ...effects.map(e => [e.id, nameOf(e)])]), motion: select(s.motion, Object.entries(AD_MOTIONS)), every: select(s.every, Object.entries(AD_TIMES)) };
    const layers = Object.fromEntries(AD_LAYERS.map(k => [k, check(LAYERS[k], s.layers.includes(k))])), on = check('On', s.on), again = check('Show it again to players who saw it', false), from = date(s.from), until = date(s.until), clear = check('Take a plain background away', true), hidden = h('div.adhide');
    const value = () => ({ ...Object.fromEntries(Object.entries({ ...f, ...p }).map(([k, i]) => [k, i.value])), wind: +wind.value, layers: AD_LAYERS.filter(k => layers[k].input.checked) });
    const files = Object.fromEntries([['figure', s.figure], ['back', s.picture]].map(([k, name]) => {
      const u = upload('image/*'), off = h('button.small', { type: 'button', onclick: () => { delete art[k]; delete fresh[k]; s[k === 'back' ? 'picture' : k] = ''; } }, 'Without'); loadArt(name, i => { if (!fresh[k]) art[k] = i; });
      u.input.addEventListener('change', run(async () => {
        if (!u.input.files[0]) return; const image = await readPicture(u.input.files[0]); let c;
        if (k === 'back') c = cover(image, 1280, 672); else { c = fit(image, 1024); if (clear.input.checked) cutOut(c); c = trimmed(c); }
        art[k] = fresh[k] = c; view.again();
      }));
      return [k, h('div', {}, u, off)];
    }));
    const view = adView(value, art, effects), pick = () => { const c = itemArt(p.item.value, art); hidden.replaceChildren(c || ''); view.again(); }; p.item.addEventListener('change', pick); p.motion.addEventListener('change', view.again); pick();
    const b = box(old ? 'Ad at the start' : 'New ad at the start', [h('div.spinview', {}, view, h('button.main', { type: 'button', onclick: view.again }, 'Play')), hidden,
      h('div.two', {}, field2('Picture of the skin (it moves)', files.figure), field2('Background picture', files.back)), clear, h('p.soft', {}, 'Best for the skin: a PNG without background, or a picture with one plain color behind it. Best for the background: 1280 x 672. Without a picture of the skin, the game shows the 3D skin that you choose here.'),
      h('div.grid', {}, field('Skin of the game', p.item), field('Title', f.title), field('Small text on top', f.small), field('Text under the title', f.text), field('Button', f.button), field('The button opens', p.go), field('How the skin comes', p.motion), field('Wind in hair and clothes', wind), field('Color', f.color), field('Moving background (Effect studio)', p.effect), field('How often', p.every), field('From (empty: now)', from), field('Until (empty: no end)', until)),
      h('div.chips', {}, Object.values(layers)), on, old && again],
      [old && h('button.red', { onclick: run(async () => { if (!confirm('Delete this ad?')) return; list.splice(n, 1); await save(); b.close(); }) }, 'Delete'), h('button.main', { onclick: run(async () => {
        const waits = Object.keys(fresh).length > 0;
        for (const k in fresh) { const name = newName('pictures/ad-') + (k === 'back' ? '-back' : '') + '.png'; await put(name, await pngOf(fresh[k])); s[k === 'back' ? 'picture' : k] = name; delete fresh[k]; }
        Object.assign(s, value(), { on: on.input.checked, from: dateOf(from), until: dateOf(until) }); if (again.input.checked) s.id = '';
        const next = [...list]; if (old) next[n] = s; else next.push(s);
        await api('ads_save', { list: next, app: app.input.checked }); go(); b.close(); toast(waits ? 'Saved. Press Publish, so that phones get the picture.' : 'Saved. Phones show it at the next start.');
      }) }, 'Save')]);
  };
  const move = (n, by) => run(async () => { const [s] = list.splice(n, 1); list.splice(n + by, 0, s); await save(); });
  const card = (s, n) => {
    const art = {}; loadArt(s.picture, i => { art.back = i; }); loadArt(s.figure, i => { art.figure = i; }); const still = !s.figure && !s.picture && itemArt(s.item, art);
    return h('div.card', {}, h('button.plain', { onclick: () => edit(s, n), 'aria-label': 'Change' }, adView(() => s, art, effects)), h('div.adhide', {}, still || ''), h('b', {}, s.title || 'Without a title'), h('div.line', {}, h('span', {}, state(s, r.now), ' ', h('span.soft', {}, AD_TIMES[s.every])), h('span', {}, h('button.small', { disabled: !n, onclick: move(n, -1), 'aria-label': 'Earlier' }, '←'), ' ', h('button.small', { disabled: n === list.length - 1, onclick: move(n, 1), 'aria-label': 'Later' }, '→'), ' ', h('button.small', { onclick: () => edit(s, n) }, 'Change'))));
  };
  return [head('Ads at the start', h('button.main', { onclick: () => list.length < 5 ? edit(null) : toast('5 ads are the most', true) }, 'New ad')), h('p.soft', {}, 'Pictures that open one after the other when somebody starts the game. Up to 5. Players close them with X.'),
    h('div.two', {}, list.map(card)), !list.length && h('div.card.soft', {}, 'No ads of your own yet. The game shows the newest clothes and the newest gun once a day.'), h('div.card', {}, app)];
};
