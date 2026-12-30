'use strict';
// ------------------------------------------------------------------ small tools
// Every text goes into the page as text, never as HTML.
function h(tag, more, ...inside) {
  const [name, ...classes] = tag.split('.');
  const e = document.createElement(name || 'div');
  if (classes.length) e.className = classes.join(' ');
  for (const [k, v] of Object.entries(more || {})) {
    if (v === undefined || v === null || v === false) continue;
    if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (k === 'value' || k === 'checked' || k === 'disabled') e[k] = v;
    else e.setAttribute(k, v === true ? '' : v);
  }
  for (const i of inside.flat(9)) if (i !== undefined && i !== null && i !== false) e.append(i);
  return e;
}
const $ = s => document.querySelector(s);
const number = n => Number(n || 0).toLocaleString('en-US');
const when = t => t ? new Date(t).toLocaleString('en-GB', { dateStyle: 'medium', timeStyle: 'short' }) : '';
const ago = t => { const m = Math.floor((Date.now() - t) / 60000); return m < 1 ? 'now' : m < 60 ? m + ' min ago' : m < 1440 ? Math.floor(m / 60) + ' h ago' : Math.floor(m / 1440) + ' days ago'; };
const dayText = d => new Date(d * 86400000).toISOString().slice(0, 10);
const dayNumber = t => Math.floor(Date.parse(t + 'T00:00:00Z') / 86400000);
function toast(text, bad) { const t = h('div.toast' + (bad ? '.bad' : ''), {}, text); $('#toasts').append(t); setTimeout(() => t.remove(), bad ? 6000 : 3000); }
let pendingWait = 0;
async function api(action, body, raw) {
  const r = await fetch('/admin/api/' + action, { method: 'POST', headers: { 'x-totoyo': '1' }, body: raw || JSON.stringify(body || {}) });
  const j = await r.json().catch(() => ({ error: 'The server gave a strange answer' }));
  if (r.status === 401 && action !== 'login') { login(); throw new Error('Please log in again'); }
  if (!r.ok) throw new Error(j.error || 'Error ' + r.status);
  if (/^(upload|file_save|file_delete|entry_save|entry_delete|publish)/.test(action)) { clearTimeout(pendingWait); pendingWait = setTimeout(showPending, 250); }
  return j;
}
// Runs an action of a button and shows what went wrong.
const run = (work, good) => async e => {
  const b = e && e.currentTarget;
  if (e && e.preventDefault) e.preventDefault();
  if (b && 'disabled' in b) b.disabled = true;
  try { await work(e); if (good) toast(good); } catch (x) { toast(x.message, true); } finally { if (b && 'disabled' in b) b.disabled = false; }
};
const field = (name, input, extra) => h('label.field' + (extra ? '.' + extra : ''), {}, h('span', {}, name), input);
const text = (value, more) => h('input', { type: 'text', value: value ?? '', ...more });
const num = (value, more) => h('input', { type: 'number', value: value ?? 0, min: 0, ...more });
const select = (value, list) => { const s = h('select', {}, list.map(o => { const [v, t] = Array.isArray(o) ? o : [o, o]; return h('option', { value: v }, t); })); s.value = value ?? (Array.isArray(list[0]) ? list[0][0] : list[0]); return s; };
const check = (name, on, more) => { const i = h('input', { type: 'checkbox', checked: !!on, ...more }); const l = h('label.check', {}, i, name); l.input = i; return l; };
const local = t => t ? new Date(t - new Date(t).getTimezoneOffset() * 60000).toISOString().slice(0, 16) : '';
const date = t => h('input', { type: 'datetime-local', value: local(t) });
const dateOf = i => i.value ? new Date(i.value).getTime() : 0;
function table(heads, rows, click) {
  return h('div.scroll', {}, h('table', {}, h('thead', {}, h('tr', {}, heads.map(t => h('th' + (t[0] === '#' ? '.num' : ''), {}, t.replace(/^#/, ''))))),
    h('tbody', {}, rows.length ? rows.map((r, n) => h('tr' + (click ? '.click' : ''), { onclick: click && (() => click(n)) }, r.map((c, i) => h('td' + (heads[i][0] === '#' ? '.num' : ''), { 'data-h': heads[i].replace(/^#/, '') }, c)))) : h('tr', {}, h('td.soft', { colspan: heads.length }, 'Nothing here yet')))));
}
function box(title, inside, buttons) {
  const shade = h('div.shade', { onclick: e => { if (e.target === shade) shade.remove(); } }, h('div.box', { role: 'dialog', 'aria-label': title }, h('h2', {}, title), inside, h('div.foot', {}, h('button', { onclick: () => shade.remove() }, 'Close'), buttons)));
  document.body.append(shade);
  shade.close = () => shade.remove();
  return shade;
}
const chart = (points, color) => {
  const NS = 'http://www.w3.org/2000/svg', svg = document.createElementNS(NS, 'svg');
  svg.setAttribute('class', 'chart'); svg.setAttribute('viewBox', '0 0 600 180'); svg.setAttribute('preserveAspectRatio', 'none');
  const most = Math.max(1, ...points.map(p => p[1])), first = points[0]?.[0] ?? 0, span = Math.max(1, (points.at(-1)?.[0] ?? 1) - first);
  const line = document.createElementNS(NS, 'polyline');
  line.setAttribute('points', points.map(p => `${((p[0] - first) / span * 600).toFixed(1)},${(170 - p[1] / most * 155).toFixed(1)}`).join(' '));
  line.setAttribute('fill', 'none'); line.setAttribute('stroke', color); line.setAttribute('stroke-width', '2'); line.setAttribute('vector-effect', 'non-scaling-stroke');
  svg.append(line);
  return h('div', {}, h('div.soft', {}, 'Highest: ' + number(most)), svg);
};
function bars(days, key, color) {
  const most = Math.max(1, ...days.map(d => d[key] || 0));
  return h('div', { style: 'display:flex;gap:4px;align-items:end;height:110px' }, days.map(d => h('div', { title: `${dayText(d.day)}: ${number(d[key])}`, style: 'flex:1;display:flex;flex-direction:column;justify-content:end;height:100%;text-align:center;font-size:11px;color:#93a1c4' }, d[key] ? number(d[key]) : '', h('div', { style: `height:${Math.max(2, (d[key] || 0) / most * 72)}px;background:${color};border-radius:3px 3px 0 0` }), dayText(d.day).slice(8))));
}

// ------------------------------------------------------------------ signs, drawn as lines
const SIGNS = {
  home: 'M3 11l9-8 9 8M5 9.5V20h5v-6h4v6h5V9.5', players: 'M9 11a4 4 0 100-8 4 4 0 000 8zM2 20c0-4 3-6 7-6s7 2 7 6M16 3.5a4 4 0 010 7M18 14c2.5.7 4 2.6 4 6', orders: 'M4 4h13l3 3v13H4zM8 9h8M8 13h8M8 17h4', packs: 'M6 4h12l4 6-10 11L2 10zM2 10h20M9 4l-1 6 4 11 4-11-1-6',
  shop: 'M4 8h16l-1 12H5zM8 8a4 4 0 018 0', lucky: 'M12 2l2.9 6.3 6.8.8-5 4.7 1.3 6.8L12 17.3 6 20.6l1.3-6.8-5-4.7 6.8-.8z', wheel: 'M12 21a9 9 0 100-18 9 9 0 000 18zM12 3v18M3 12h18M5.6 5.6l12.8 12.8M18.4 5.6L5.6 18.4', boxes: 'M3 10h18v10H3zM5 10V7a3 3 0 013-3h8a3 3 0 013 3v3M10 10v4h4v-4',
  events: 'M4 6h16v14H4zM4 10h16M8 3v5M16 3v5M9 15l2 2 4-4', seasons: 'M7 4h10v5a5 5 0 01-10 0zM7 5H3v1a4 4 0 004 4M17 5h4v1a4 4 0 01-4 4M12 14v4M8 20h8', skins: 'M8 3L2 7l2.5 4L7 9.5V21h10V9.5l2.5 1.5L22 7l-6-4a4 4 0 01-8 0z', maker: 'M12 3a9 9 0 100 18c1.5 0 2-1 1.5-2-.8-1.6.2-3 2-3H18a3 3 0 003-3c0-6-4-10-9-10zM7.5 12h.01M9.5 7.5h.01M14.5 7.5h.01',
  zip: 'M12 15V3M7 8l5-5 5 5M4 15v5h16v-5', slides: 'M2 6h20v12H2zM6 14l3-3 3 3 2-2 4 4M8 21h8', pictures: 'M4 4h16v16H4zM4 16l5-5 4 4 2-2 5 5M15.5 9h.01', maps: 'M9 4L3 6v14l6-2 6 2 6-2V4l-6 2zM9 4v14M15 6v14', files: 'M3 5h7l2 3h9v11H3z', settings: 'M4 7h10M18 7h2M4 17h2M10 17h10M16 9.5a2.5 2.5 0 100-5 2.5 2.5 0 000 5zM8 19.5a2.5 2.5 0 100-5 2.5 2.5 0 000 5z', log: 'M12 3l8 3v6c0 5-3.5 8-8 9-4.5-1-8-4-8-9V6zM9 12l2 2 4-4', menu: 'M4 4h6v6H4zM14 4h6v6h-6zM4 14h6v6H4zM14 14h6v6h-6z', out: 'M10 4H4v16h6M9 12h12M17 8l4 4-4 4',
};
const NS = 'http://www.w3.org/2000/svg';
function sign(name) { const s = document.createElementNS(NS, 'svg'), p = document.createElementNS(NS, 'path'); s.setAttribute('viewBox', '0 0 24 24'); s.setAttribute('class', 'sign'); s.setAttribute('aria-hidden', 'true'); p.setAttribute('d', SIGNS[name] || SIGNS.menu); s.append(p); return s; }

// ------------------------------------------------------------------ frame
const GROUPS = [
  ['', { dashboard: ['Home', 'home'] }],
  ['Players', { players: ['Players', 'players'], orders: ['Top-up orders', 'orders'], packs: ['Diamond packs', 'packs'] }],
  ['Look of the game', { slides: ['Slides', 'slides'], pictures: ['Loading picture', 'pictures'], maker: ['Skin maker', 'maker'], zip: ['Upload a zip', 'zip'], skins: ['Skins & items', 'skins'], maps: ['Maps', 'maps'] }],
  ['Luck and shop', { wheel: ['Lucky wheel', 'wheel'], boxes: ['Lucky boxes', 'boxes'], lucky: ['Lucky draw', 'lucky'], shop: ['Shop prices', 'shop'] }],
  ['Time', { events: ['Events', 'events'], seasons: ['Seasons', 'seasons'] }],
  ['Server', { files: ['Files & update', 'files'], settings: ['Settings', 'settings'], log: ['Admins & log', 'log'] }],
];
const PAGES = Object.assign({ menu: ['Menu', 'menu'] }, ...GROUPS.map(g => g[1]));
// The bar at the bottom of a phone, and which pages belong to each of its signs.
const BAR = [['dashboard', 'Home'], ['players', 'Players', 'orders', 'packs'], ['maker', 'Skins', 'zip', 'skins'], ['wheel', 'Lucky', 'boxes', 'lucky'], ['menu', 'More']];
// Pages that belong together have the same row on top.
const ROWS = [['maker', 'zip', 'skins'], ['wheel', 'boxes', 'lucky'], ['slides', 'pictures'], ['players', 'orders', 'packs']];
let timer = 0;
const brand = () => h('div.brand', {}, h('b', {}, 'ToToYo'), h('span', {}, 'Admin'));
// Angkor at night: the one picture of this page.
function towers() {
  const s = document.createElementNS(NS, 'svg'); s.setAttribute('viewBox', '0 0 400 120'); s.setAttribute('preserveAspectRatio', 'xMidYMax meet'); s.setAttribute('class', 'towers'); s.setAttribute('aria-hidden', 'true');
  const tower = (x, w, t) => `M${x - w} 120V${t + 46}l${w * .25} -6 v-10 l${w * .18} -5 v-9 l${w * .2} -5 v-8 Q${x - w * .1} ${t + 6} ${x} ${t} Q${x + w * .1} ${t + 6} ${x + w * .37} ${t + 3} v8 l${w * .2} 5 v9 l${w * .18} 5 v10 l${w * .25} 6 V120z`;
  for (const [d, o] of [[tower(90, 24, 52) + tower(310, 24, 52), .35], [tower(140, 28, 32) + tower(260, 28, 32), .6], [tower(200, 36, 8) + 'M0 104h400v16H0z', 1]]) { const p = document.createElementNS(NS, 'path'); p.setAttribute('d', d); p.setAttribute('opacity', o); s.append(p); }
  return s;
}
function login() {
  clearInterval(timer);
  const name = text('', { autocomplete: 'username', required: true }), pass = h('input', { type: 'password', autocomplete: 'current-password', required: true });
  $('#app').replaceChildren(h('div.gate', {}, towers(), h('form.login', { onsubmit: run(async e => { e.preventDefault(); await api('login', { name: name.value, pass: pass.value }); frame(); }) },
    brand(), field('Name', name), field('Password', pass), h('button.main', {}, 'Log in'))));
  name.focus();
}
const logout = run(async e => { e.preventDefault(); await api('logout'); login(); });
function frame() {
  $('#app').replaceChildren(h('div.shell', {},
    h('nav', {}, brand(), GROUPS.map(([t, list]) => [t && h('div.group', {}, t), Object.entries(list).map(([k, [name, s]]) => h('a', { href: '#' + k, id: 'nav-' + k }, sign(s), h('span', {}, name)))]), h('a', { href: '#', onclick: logout }, sign('out'), h('span', {}, 'Log out'))),
    h('main', { id: 'main' }), h('div', { id: 'pending' }),
    h('div.bar', {}, BAR.map(([k, name, ...more]) => h('a', { href: '#' + k, 'data-in': [k, ...more].join(' ') }, sign(PAGES[k][1]), h('span', {}, name))))));
  go(); showPending();
}
let shownPage = '';
async function go() {
  clearInterval(timer);
  document.querySelectorAll('.shade').forEach(s => s.remove());
  const page = PAGES[location.hash.slice(1)] ? location.hash.slice(1) : 'dashboard';
  document.querySelectorAll('nav a').forEach(a => a.classList.toggle('on', a.id === 'nav-' + page));
  const known = BAR.find(b => b[0] === page || b.slice(2).includes(page)) || BAR.at(-1);
  document.querySelectorAll('.bar a').forEach(a => a.classList.toggle('on', a.dataset.in.split(' ')[0] === known[0]));
  const main = $('#main');
  if (!main) return;
  const row = ROWS.find(r => r.includes(page)), top = row && h('div.tabs', {}, row.map(k => h('a' + (k === page ? '.on' : ''), { href: '#' + k }, PAGES[k][0])));
  try { const inside = await pages[page](); main.replaceChildren(...[top, inside].flat(9).filter(Boolean)); } catch (x) { main.replaceChildren(...[top, h('div.card', {}, x.message)].filter(Boolean)); }
  if (shownPage !== page) scrollTo(0, 0);
  shownPage = page;
}
const head = (title, ...more) => h('div.head', {}, h('h1', {}, title), h('div.row', { style: 'flex:0 1 auto' }, more));
addEventListener('hashchange', go);

// What is changed here but not on the phones yet, with one button that sends it out.
async function showPending() {
  const place = $('#pending');
  if (!place) return;
  const p = await api('pending').catch(() => null), n = p ? p.new.length + p.gone.length : 0;
  place.replaceChildren(...(n ? [h('div.pill', {}, h('span', {}, h('b', {}, n === 1 ? '1 change' : n + ' changes'), h('small', {}, 'not on the phones yet')), h('button.main', { onclick: () => publish(p) }, 'Publish'))] : []));
  document.body.classList.toggle('waits', n > 0);
}
function publish(p) {
  const title = text('New things', { maxlength: 40 }), news = h('textarea', { placeholder: 'One line for each thing, up to 4 lines', maxlength: 260 });
  const nice = n => n === 'catalog-admin.txt' ? 'skins and items' : n;
  const b = box('Send the update to all phones', [h('p.soft', {}, 'Players get it inside the game. No new app is needed.'), field('Title', title), h('br'), field('What is new', news), h('br'), h('div', {}, p.new.slice(0, 12).map(n => h('span.tag.green', {}, nice(n))), p.gone.slice(0, 12).map(n => h('span.tag.red-text', {}, nice(n))))],
    [h('button.main', { onclick: run(async () => { const r = await api('publish', { title: title.value || 'New things', news: news.value.split('\n').slice(0, 4) }); b.close(); toast(`Update ${r.revision} is out`); if (['files', 'dashboard'].includes(location.hash.slice(1) || 'dashboard')) go(); }) }, 'Publish now')]);
}

const pages = {};
// ------------------------------------------------------------------ dashboard
pages.dashboard = async () => {
  const place = h('div');
  const say = text('', { placeholder: 'Message to everybody who is online', maxlength: 90 });
  const show = async () => {
    const s = await api('stats'), y = s.system;
    const orders = $('#nav-orders'); orders.replaceChildren(sign('orders'), h('span', {}, 'Top-up orders'), s.waiting ? h('span.badge', {}, s.waiting) : '');
    const tile = (t, v, c) => h('div.tile', {}, h('b' + (c ? '.' + c : ''), {}, v), h('span', {}, t));
    const maintenance = h('div.card.red-text', { hidden: !s.maintenance }, 'Maintenance is on: nobody can log in.');
    place.replaceChildren(h('div.tiles', {}, tile('Players online', number(s.online), 'green'), tile('In a match', number(s.playing)), tile('Phones connected', number(s.connections)), tile('Most online since start', number(s.most)), tile('Accounts', number(s.users)), tile('Average ping', s.ping + ' ms'), tile('Orders waiting', number(s.waiting), s.waiting ? 'gold' : ''), tile('Diamonds of all players', number(s.diamonds))),
      maintenance,
      h('div.card', {}, h('h2', {}, 'Players online, last 24 hours'), s.graph.length > 1 ? chart(s.graph, '#3ddc97') : h('p.soft', {}, 'The first points come after two minutes.')),
      h('div.two', {}, [['new', 'New accounts', '#4ea8ff'], ['active', 'Players of the day', '#3ddc97'], ['matches', 'Matches', '#ffc53d'], ['sold', 'Diamonds sold', '#c78bff']].map(([k, t, c]) => h('div.card', {}, h('h2', {}, t), bars(s.days, k, c)))),
      h('div.card', {}, h('h2', {}, 'Server'), h('p', {}, `Running since ${when(s.started)}. Update ${s.revision}. Memory ${Math.round((y.memory - y.free) / 1024)} of ${Math.round(y.memory / 1024)} MB, load ${y.load} on ${y.cores} cores.`)));
  };
  await show();
  timer = setInterval(() => show().catch(() => {}), 5000);
  const quick = [['maker', 'New skin'], ['zip', 'Upload zip'], ['slides', 'Slides'], ['wheel', 'Wheel'], ['boxes', 'Boxes'], ['pictures', 'Loading']];
  return [h('div.hero', {}, towers(), h('h1', {}, 'ToToYo'), h('p', {}, 'Everything of your game, in your hand.')), h('div.quick', {}, quick.map(([k, t]) => h('a', { href: '#' + k }, sign(PAGES[k][1]), t))), place, h('div.card', {}, h('h2', {}, 'Message to all'), h('div.row', {}, say, h('button', { onclick: run(async () => { await api('say', { text: say.value }); say.value = ''; }, 'Sent') }, 'Send')))];
};

pages.menu = async () => [head('Menu'), GROUPS.slice(1).map(([t, list]) => [h('h2.soft', {}, t), h('div.quick.wide', {}, Object.entries(list).map(([k, [name, s]]) => h('a', { href: '#' + k }, sign(s), name)))]), h('button', { onclick: logout }, 'Log out')];

// ------------------------------------------------------------------ players
pages.players = async () => {
  const q = text('', { placeholder: 'Name or player ID' }), sort = select('', [['', 'Last seen'], ['new', 'Newest'], ['diamonds', 'Most diamonds'], ['points', 'Best rank'], ['spent', 'Paid most']]);
  const online = check('Online', false), banned = check('Banned', false), place = h('div.card');
  let page = 0;
  const show = async () => {
    const r = await api('users', { q: q.value, sort: sort.value, online: online.input.checked, banned: banned.input.checked, page });
    place.replaceChildren(table(['Player', 'ID', 'Rank', '#Diamonds', '#Coins', '#Ping', 'Seen'], r.list.map(u => [[h('span.dot' + (u.on === 2 ? '.play' : u.on ? '.on' : '')), u.name, u.banned && h('span.tag.red-text', {}, 'banned')], u.id, u.rank, number(u.diamonds), number(u.coins), u.on ? u.ping + ' ms' : '', u.on ? (u.on === 2 ? 'in a match' : 'online') : ago(u.seen)]), n => player(r.list[n].id, show)),
      h('div.foot', {}, h('span.soft', { style: 'margin-right:auto' }, number(r.total) + ' players'), h('button.small', { disabled: !page, onclick: () => { page--; show(); } }, 'Back'), h('button.small', { disabled: (page + 1) * 50 >= r.total, onclick: () => { page++; show(); } }, 'Next')));
  };
  let wait = 0;
  q.addEventListener('input', () => { clearTimeout(wait); wait = setTimeout(() => { page = 0; show(); }, 250); });
  for (const i of [sort, online.input, banned.input]) i.addEventListener('change', () => { page = 0; show(); });
  await show();
  return [head('Players'), h('div.card', {}, h('div.row', {}, field('Search', q), field('Sort by', sort), online, banned)), place];
};
async function player(id, after) {
  const u = await api('user', { id });
  const again = async () => { b.close(); await player(id, after); after && after(); };
  const gems = num(0, { min: -9999999 }), coins = num(0, { min: -9999999 }), why = text('', { placeholder: 'Reason, for the log' }), item = text('', { placeholder: 'like outfit/sunking', list: 'things' }), pass = text('', { placeholder: 'New password, 8 or more' }), note = text(u.note), ban = text(u.ban, { placeholder: 'Reason, the player sees it' });
  const things = h('datalist', { id: 'things' }); api('shop').then(s => things.append(...s.list.map(i => h('option', { value: i.key }, i.name))));
  const b = box(`${u.name}  (${u.id})`, [h('p.soft', {}, `${u.on ? 'Online, ' + u.ping + ' ms, ' + u.ip : 'Seen ' + ago(u.seen)}. Since ${when(u.created)}. ${u.matches} matches, ${u.wins} wins, ${u.rank}. Paid ${u.spent.toFixed(2)}.`),
    h('div.tiles', {}, h('div.tile', {}, h('b.gold', {}, number(u.diamonds)), h('span', {}, 'Diamonds')), h('div.tile', {}, h('b', {}, number(u.coins)), h('span', {}, 'Coins')), h('div.tile', {}, h('b', {}, u.friends.length), h('span', {}, 'Friends of 300'))),
    h('h2', {}, 'Give or take'), h('div.row', {}, field('Diamonds, - takes away', gems), field('Coins', coins), field('Why', why), h('button.main', { onclick: run(async () => { await api('user_money', { id, diamonds: +gems.value, coins: +coins.value, why: why.value }); await again(); }, 'Done') }, 'Apply')),
    h('br'), h('h2', {}, 'Things'), things, h('div', {}, u.owned.map(k => h('span.tag', {}, k, ' ', h('button.small', { title: 'Take away', onclick: run(async () => { await api('user_item', { id, key: k, take: true }); await again(); }) }, '×')))), h('div.row', {}, item, h('button', { onclick: run(async () => { await api('user_item', { id, key: item.value }); await again(); }, 'Given') }, 'Give')),
    h('br'), h('h2', {}, 'Account'), h('div.row', {}, field('Note, only for admins', note), h('button', { onclick: run(() => api('user_note', { id, note: note.value }), 'Saved') }, 'Save')), h('div.row', {}, field('New password', pass), h('button', { onclick: run(async () => { await api('user_password', { id, pass: pass.value }); pass.value = ''; }, 'Changed. All phones must log in again.') }, 'Change')),
    h('div.row', {}, field('Ban', ban), h('button' + (u.banned ? '' : '.red'), { onclick: run(async () => { await api('user_ban', { id, on: !u.banned, why: ban.value }); await again(); }) }, u.banned ? 'Lift the ban' : 'Ban')),
    u.friends.length > 0 && [h('br'), h('h2', {}, 'Friends'), h('div', {}, u.friends.map(f => h('span.tag', {}, h('span.dot' + (f.on ? '.on' : '')), f.name)))],
    u.orders.length > 0 && [h('br'), h('h2', {}, 'Orders'), table(['Code', 'Pack', '#Diamonds', 'State', 'Date'], u.orders.map(o => [o.id, o.name, number(o.diamonds), o.state, when(o.at)]))]],
    [h('button.red', { onclick: run(async () => { const n = prompt(`This deletes everything of this player for ever. Write the name ${u.name} to go on.`); if (!n) return; await api('user_delete', { id, name: n }); b.close(); after && after(); toast('Deleted'); }) }, 'Delete account')]);
}

// ------------------------------------------------------------------ top-up
pages.orders = async () => {
  const state = select('waiting', [['waiting', 'Waiting'], ['paid', 'Paid'], ['refused', 'Refused'], ['cancelled', 'Cancelled'], ['', 'All']]), place = h('div.card');
  const show = async () => {
    const r = await api('orders', { state: state.value });
    const close = (o, paid) => run(async () => { if (!confirm(paid ? `Did ${o.price} ${o.currency} with the code ${o.id} arrive? ${o.player} gets ${number(o.diamonds)} diamonds.` : `Refuse order ${o.id}?`)) return; await api('order_close', { id: o.id, paid }); await show(); });
    place.replaceChildren(table(['Code', 'Player', '#Price', '#Diamonds', 'Date', 'State', ''], r.list.map(o => [h('b', {}, o.id), o.player, `${o.price} ${o.currency}`, number(o.diamonds), when(o.at), o.state, o.state === 'waiting' && [h('button.small.main', { onclick: close(o, true) }, 'Money is here'), ' ', h('button.small', { onclick: close(o, false) }, 'Refuse')]])));
  };
  state.addEventListener('change', show); await show(); timer = setInterval(() => show().catch(() => {}), 10000);
  return [head('Top-up orders', state), h('p.soft', {}, 'A player chooses a pack and gets a code. Look at your bank or wallet: when the money with this code is there, press "Money is here". The diamonds arrive at once.'), place];
};
pages.packs = async () => {
  const r = await api('packs'), pay = h('textarea', { value: r.payText, maxlength: 300 }), on = check('Players can buy diamonds', r.on);
  const edit = p => {
    const f = { name: text(p.name, { maxlength: 24 }), price: num(p.price, { step: '0.01' }), currency: text(p.currency || 'USD', { maxlength: 4 }), diamonds: num(p.diamonds), bonus: num(p.bonus), tag: text(p.tag, { placeholder: 'like BEST', maxlength: 10 }) }, a = check('On', p.on !== false), from = date(p.from), until = date(p.until);
    const b = box(p.id ? 'Pack' : 'New pack', h('div.grid', {}, field('Name', f.name), field('Price', f.price), field('Money', f.currency), field('Diamonds', f.diamonds), field('Bonus diamonds', f.bonus), field('Small sign', f.tag), field('From (empty: now)', from), field('Until (empty: no end)', until), a), [p.id && h('button.red', { onclick: run(async () => { if (!confirm('Delete this pack?')) return; await api('pack_delete', { id: p.id }); b.close(); go(); }) }, 'Delete'), h('button.main', { onclick: run(async () => { await api('pack_save', { id: p.id || '', name: f.name.value, price: +f.price.value, currency: f.currency.value, diamonds: +f.diamonds.value, bonus: +f.bonus.value, tag: f.tag.value, on: a.input.checked, from: dateOf(from), until: dateOf(until) }); b.close(); go(); }, 'Saved') }, 'Save')]);
  };
  const list = r.list.sort((a, b) => a.price - b.price);
  return [head('Diamond packs', h('button.main', { onclick: () => edit({}) }, 'New pack')), h('div.card', {}, table(['Name', '#Price', '#Diamonds', '#Bonus', 'On', 'Until'], list.map(p => [[p.name, p.tag && h('span.tag', {}, p.tag)], `${p.price} ${p.currency}`, number(p.diamonds), number(p.bonus), p.on ? h('span.green', {}, 'on') : h('span.soft', {}, 'off'), when(p.until)]), n => edit(list[n]))),
    h('div.card', {}, h('h2', {}, 'How to pay'), field('This text stands in the game below the code of the order', pay), h('p.soft', {}, 'For a QR code: put it in under Loading picture and publish. The game shows it beside this text.'), on, h('button.main', { onclick: run(() => api('cfg_save', { payText: pay.value, topup: on.input.checked }), 'Saved') }, 'Save'))];
};

// ------------------------------------------------------------------ shop
const GRADES = ['Rare', 'Epic', 'Legendary', 'Mythic'], KINDS = { outfit: 'Clothes', finish: 'Skins', pack: 'Backpacks', blade: 'Blades', hair: 'Hair', drop: 'Drop styles', sky: 'Skies', charm: 'Ornaments' };
pages.shop = async () => {
  const r = await api('shop'), kind = select('', [['', 'Everything'], ...Object.entries(KINDS)]), q = text('', { placeholder: 'Search' }), on = check('Shop is open', r.on), place = h('div.card'), chosen = new Set();
  const edit = keys => {
    const i = keys.length === 1 ? r.list.find(x => x.key === keys[0]) : {}, price = num(keys.length === 1 ? i.price : ''), gems = num(keys.length === 1 ? i.diamonds : ''), a = check('On', i.on !== false), from = date(i.from), until = date(i.until);
    const save = more => run(async () => { await api('item_save', { keys, ...more() }); b.close(); go(); }, 'Saved');
    const b = box(keys.length === 1 ? i.name : keys.length + ' things', [h('div.grid', {}, field('Coins', price), field('Diamonds (0: costs coins)', gems), field('From (empty: now)', from), field('Until (empty: no end)', until), a), h('p.soft', {}, 'Off, or outside of these dates: nobody can buy or win it. Who has it keeps it.')], [h('button', { onclick: save(() => ({ reset: true })) }, 'As in the app'), h('button.main', { onclick: save(() => ({ ...(price.value !== '' && { price: +price.value }), ...(gems.value !== '' && { diamonds: +gems.value }), on: a.input.checked, from: dateOf(from), until: dateOf(until) })) }, 'Save')]);
  };
  const show = () => {
    const list = r.list.filter(i => (!kind.value || i.key.startsWith(kind.value + '/')) && (i.name + i.key).toLowerCase().includes(q.value.toLowerCase()));
    const all = h('input', { type: 'checkbox', onclick: e => { list.forEach(i => e.target.checked ? chosen.add(i.key) : chosen.delete(i.key)); show(); } });
    place.replaceChildren(h('div.row', {}, h('label.check', {}, all, 'Choose all'), h('button', { disabled: !chosen.size, onclick: () => edit([...chosen]) }, `Change ${chosen.size} chosen`)), table(['', 'Name', 'Key', 'Grade', '#Coins', '#Diamonds', 'State', 'Until'], list.map(i => [h('input', { type: 'checkbox', checked: chosen.has(i.key), onclick: e => { e.stopPropagation(); e.target.checked ? chosen.add(i.key) : chosen.delete(i.key); show(); } }), [i.name, i.changed && h('span.tag.gold', {}, 'changed')], h('span.soft', {}, i.key), GRADES[i.quality], i.diamonds ? '' : i.price ? number(i.nowPrice) : 'free', i.diamonds ? number(i.nowDiamonds) : '', i.drawOnly ? 'only Lucky Draw' : i.open ? h('span.green', {}, 'on') : h('span.red-text', {}, 'off'), when(i.until)]), n => edit([list[n].key])));
  };
  kind.addEventListener('change', show); q.addEventListener('input', show); on.input.addEventListener('change', run(() => api('cfg_save', { shop: on.input.checked }), 'Saved')); show();
  return [head('Shop prices', on), r.sale > 0 && h('p.gold', {}, `A sale of ${r.sale}% runs now.`), h('div.card', {}, h('div.row', {}, field('Kind', kind), field('Search', q))), place];
};

// ------------------------------------------------------------------ lucky draw, events, seasons
pages.lucky = async () => {
  const c = await api('cfg');
  const one = (key, title, money) => {
    const l = c[key], on = check('On', l.on), price = num(l.one, { min: 1 }), ten = num(l.ten, { min: 1 }), sure = num(l.sure, { min: 1 }), from = date(l.from), until = date(l.until), chances = l.chances.map(n => num(n, { max: 100 })), sum = h('p.soft');
    const add = () => { const s = chances.reduce((a, i) => a + +i.value, 0); sum.textContent = `Together ${s}%` + (s === 100 ? '' : '. It must be 100%.'); sum.className = s === 100 ? 'soft' : 'red-text'; };
    chances.forEach(i => i.addEventListener('input', add)); add();
    return h('div.card', {}, h('h2', {}, title), h('div.grid', {}, field('One draw, ' + money, price), field('Ten draws, ' + money, ten), field('Legendary or better at the latest after … draws', sure), field('From (empty: now)', from), field('Until (empty: no end)', until), on), h('br'), h('div.grid', {}, GRADES.map((g, i) => field(g + ' %', chances[i]))), sum, h('button.main', { onclick: run(() => api('cfg_save', { [key]: { on: on.input.checked, one: +price.value, ten: +ten.value, sure: +sure.value, from: dateOf(from), until: dateOf(until), chances: chances.map(i => +i.value) } }), 'Saved') }, 'Save'));
  };
  return [head('Lucky draw'), h('p.soft', {}, 'The game always shows these chances to the players. What is in the draw: every thing of the shop that is on and has a price.'), one('lucky0', 'Draw with coins', 'coins'), one('lucky1', 'Draw with diamonds', 'diamonds')];
};
const EVENTS = { news: 'News', sale: 'Sale in the shop (%)', points: 'More rank points (200 = double)', coins: 'More coins for matches (200 = double)', bonus: 'More diamonds with top-ups (%)', gift: 'Gift, once for everybody' };
pages.events = async () => {
  const r = await api('events');
  const state = e => !e.on ? h('span.soft', {}, 'off') : e.from > r.now ? h('span.gold', {}, 'starts ' + when(e.from)) : e.until && e.until <= r.now ? h('span.red-text', {}, 'over') : h('span.green', {}, 'running');
  const edit = e => {
    const title = text(e.title, { maxlength: 30 }), words = text(e.text, { maxlength: 80 }), kind = select(e.kind || 'news', Object.entries(EVENTS)), value = num(e.value), coins = num(e.coins), gems = num(e.diamonds), color = h('input', { type: 'color', value: e.color || '#e8a030' }), on = check('On', e.on !== false), from = date(e.from), until = date(e.until);
    const v = field('Number', value), c = field('Coins', coins), g = field('Diamonds', gems);
    const fit = () => { v.hidden = ['news', 'gift'].includes(kind.value); c.hidden = g.hidden = kind.value !== 'gift'; }; kind.addEventListener('change', fit); fit();
    const b = box(e.id ? 'Event' : 'New event', h('div.grid', {}, field('Title', title), field('Kind', kind), field('Text', words, 'full'), v, c, g, field('Color', color), field('From (empty: now)', from), field('Until (empty: no end)', until), on), [e.id && h('button.red', { onclick: run(async () => { if (!confirm('Delete this event?')) return; await api('event_delete', { id: e.id }); b.close(); go(); }) }, 'Delete'), h('button.main', { onclick: run(async () => { await api('event_save', { id: e.id || '', title: title.value, text: words.value, kind: kind.value, value: +value.value, coins: +coins.value, diamonds: +gems.value, color: color.value, on: on.input.checked, from: dateOf(from), until: dateOf(until) }); b.close(); go(); }, 'Saved. Phones show it at once.') }, 'Save')]);
  };
  return [head('Events', h('button.main', { onclick: () => edit({}) }, 'New event')), h('div.card', {}, table(['Title', 'Kind', '#Number', 'State', 'From', 'Until'], r.list.map(e => [e.title, EVENTS[e.kind].split(' (')[0], e.kind === 'gift' ? `${number(e.coins)} coins, ${number(e.diamonds)} diamonds` : e.value || '', state(e), when(e.from), when(e.until)]), n => edit(r.list[n])))];
};
pages.seasons = async () => {
  const c = await api('cfg'), rows = c.seasons.map(s => ({ ...s })), place = h('div.card'), n = c.nowSeason;
  const show = () => place.replaceChildren(...rows.map((s, i) => { const f = [num(s.number, { min: 1 }), text(s.name, { maxlength: 24 }), h('input', { type: 'date', value: dayText(s.first) }), h('input', { type: 'date', value: dayText(s.last) })]; f[0].addEventListener('input', () => { s.number = +f[0].value; }); f[1].addEventListener('input', () => { s.name = f[1].value; }); f[2].addEventListener('input', () => { s.first = dayNumber(f[2].value) || 0; }); f[3].addEventListener('input', () => { s.last = dayNumber(f[3].value) || 0; }); return h('div.row', {}, field('Number', f[0]), field('Name', f[1]), field('First day', f[2]), field('Last day', f[3]), h('button', { onclick: () => { rows.splice(i, 1); show(); } }, 'Remove')); }), h('div.foot', {}, h('button', { onclick: () => { const last = rows.at(-1) || n; rows.push({ number: last.number + (rows.length ? 1 : 0), name: rows.length ? '' : last.name, first: rows.length ? last.last + 1 : last.first, last: rows.length ? last.last + 60 : last.last }); show(); } }, 'Add a season'), h('button.main', { onclick: run(async () => { await api('cfg_save', { seasons: rows }); go(); }, 'Saved') }, 'Save')));
  show();
  return [head('Seasons'), h('p', {}, `Now: season ${n.number}, ${n.name}, ${dayText(n.first)} to ${dayText(n.last)}.`), h('p.soft', {}, 'After the last season of this list a new one begins every 60 days by itself. At the end of a season everybody gets diamonds and starts two ranks lower. The number must go up, or nothing happens.'), place];
};

// ------------------------------------------------------------------ skins and items
const THINGS = {
  finish: { name: 'Skin for guns, clothes, cars …', fields: ['name', 'quality', 'price', 'diamonds', 'pattern', 'picture', 'dark', 'main', 'light', 'size', 'metal', 'dragon', 'body', 'draw_only'] },
  clothes: { name: 'Clothes', fields: ['name', 'like', 'dress', 'main', 'accent', 'price', 'diamonds', 'power', 'line1', 'line2', 'line3', 'model', 'body'] },
  pack: { name: 'Backpack', fields: ['name', 'like', 'main', 'accent', 'price', 'diamonds'] },
  blade: { name: 'Blade', fields: ['name', 'main', 'accent', 'price', 'diamonds'] }, hair: { name: 'Hair color', fields: ['name', 'main', 'accent', 'price', 'diamonds'] }, drop: { name: 'Drop style', fields: ['name', 'main', 'accent', 'price', 'diamonds'] },
  sky: { name: 'Sky of the lobby', fields: ['name', 'picture', 'main', 'accent', 'price', 'diamonds'] },
};
const LABELS = { name: 'Name', quality: 'Grade', price: 'Price in coins (0: free)', diamonds: 'Price in diamonds (0: coins)', pattern: 'Pattern', dark: 'Dark color', main: 'Main color', light: 'Light color', accent: 'Second color', size: 'Size of the pattern', metal: 'Metal, 0 to 1', dragon: 'Dragon of light', body: 'Body', draw_only: 'Only in the Lucky Draw', like: 'Shape of', dress: 'Covered with skin', power: 'Power', line1: 'Story, line 1', line2: 'Line 2', line3: 'Line 3', model: 'Own 3D model (characters/NAME.glb)', picture: 'Picture (sky/NAME.png, for a skin skins/NAME.png)' };
const SHAPES = { clothes: [['angkor', 'Man: Sun Warrior'], ['mage', 'Man: Fire Warlord'], ...['crimson', 'azure', 'jade', 'ink', 'sakura', 'gold', 'captain', 'snow', 'lotus', 'phoenix'].map(i => [i, 'Man: ' + i]), ['angel', 'Woman: Snow Angel'], ['firemage', 'Woman: Fire Mage']], pack: ['dragon', 'ranger', 'frost', 'volt', 'amethyst', 'bunny', 'panda', 'cat'] };
pages.skins = async () => {
  const [r, shop] = await Promise.all([api('entries'), api('shop')]), list = r.list.filter(e => THINGS[e.kind]);
  const edit = (e, fresh) => {
    const t = THINGS[e.kind], v = e.fields, id = text(v.id, { maxlength: 24, disabled: !fresh, placeholder: 'small letters and numbers' }), inputs = {};
    const make = k => {
      if (['dark', 'main', 'light', 'accent'].includes(k)) return h('input', { type: 'color', value: /^#[0-9a-f]{6}$/i.test(v[k] || '') ? v[k] : { dark: '#101828', main: '#8060c0', light: '#ffe8a0', accent: '#ffc040' }[k] });
      if (k === 'quality') return select(v[k] || 'epic', GRADES.map(g => [g.toLowerCase(), g]));
      if (k === 'pattern') return select(v[k] || 'scales', ['paint', 'camo', 'tiger', 'scales', 'carbon', 'metal', 'marble', 'galaxy', 'lava', 'circuit', 'petals', 'ice', 'picture']);
      if (k === 'like') return select(v[k], SHAPES[e.kind]);
      if (k === 'dress') return select(v[k] || '', [['', 'nothing'], ...shop.list.filter(i => i.key.startsWith('finish/')).map(i => [i.key.slice(7), i.name])]);
      if (k === 'body') return e.kind === 'clothes' ? select(v[k] || '', [['', 'as the shape'], 'man', 'woman']) : select(v[k] || '', [['', 'normal'], ['1', 'QBZ Moon Lotus'], ['2', 'AK-47 Golden Naga']]);
      if (['dragon', 'draw_only'].includes(k)) return select(v[k] || '', [['', 'no'], ['1', 'yes']]);
      if (['price', 'diamonds', 'size', 'metal'].includes(k)) return num(v[k] ?? { price: 500, size: 12, metal: 0.5 }[k] ?? 0, { step: k === 'metal' ? '0.05' : '1' });
      return text(v[k], { maxlength: k === 'name' ? 24 : 32 });
    };
    for (const k of t.fields) inputs[k] = make(k);
    const b = box(fresh ? 'New: ' + t.name : v.name, h('div.grid', {}, field('ID, never change it later', id), t.fields.map(k => field(LABELS[k], inputs[k]))), [!fresh && h('button.red', { onclick: run(async () => { if (!confirm('Delete it? Players who have it do not see it any more.')) return; await api('entry_delete', { file: e.file, kind: e.kind, entry: v.id }); b.close(); go(); }) }, 'Delete'), h('button.main', { onclick: run(async () => { const fields = {}; for (const k of t.fields) if (inputs[k].value !== '' && !(k === 'diamonds' && +inputs[k].value === 0)) fields[k] = inputs[k].value; await api('entry_save', { file: e.file || '', kind: e.kind, entry: id.value, fields }); b.close(); go(); }, 'Saved. Press Publish to send it out.') }, 'Save')]);
  };
  const kind = select('finish', Object.entries(THINGS).map(([k, t]) => [k, t.name]));
  const color = c => h('span', { style: `display:inline-block;width:16px;height:16px;border-radius:4px;margin-right:3px;vertical-align:middle;background:${/^#[0-9a-f]{6}$/i.test(c || '') ? c : 'transparent'}` });
  return [head('Skins & items', kind, h('button.main', { onclick: () => edit({ kind: kind.value, fields: {} }, true) }, 'New')), h('p.soft', {}, 'These come to the phones with the next update. Prices and dates of everything, also of things inside the app, are under Shop prices.'), h('div.card', {}, table(['Name', 'Kind', 'Colors', '#Coins', '#Diamonds', 'File'], list.map(e => [e.fields.name, THINGS[e.kind].name.split(' for')[0], [color(e.fields.dark), color(e.fields.main), color(e.fields.light || e.fields.accent)], e.fields.diamonds ? '' : e.fields.price || '', e.fields.diamonds || '', h('span.soft', {}, e.file)]), n => edit(list[n])))];
};

// ------------------------------------------------------------------ maps
const PLACES = { town: '#e0a060', harbor: '#5fb8e8', temple: '#e6d28a', camp: '#8fc26a', farm: '#d7c04e', lighthouse: '#ff8080', signal: '#c78bff', phum: '#f2a0c8', lake: '#4aa0ff' };
const LISTS = ['place', 'road', 'lake', 'avenue', 'tulips', 'ring', 'lotus', 'bridge'];
function readMap(t) {
  const m = { values: {}, list: [] };
  for (const l of t.split('\n')) { const i = l.indexOf('='); if (i < 1 || l[0] === '#') continue; const k = l.slice(0, i), v = l.slice(i + 1).trim(); if (LISTS.includes(k)) m.list.push([k, ...v.split(/\s+/)]); else m.values[k] = v; }
  return m;
}
const writeMap = m => Object.entries(m.values).map(([k, v]) => `${k}=${v}`).concat(m.list.map(([k, ...v]) => `${k}=${v.join(' ')}`)).join('\n') + '\n';
const NEW_MAP = 'id=newmap\nname=New Island\nabout=My own island\nseed=4711\ncoast=300 22 18 9\nhills=3 30 0.34\nplace=town 0 0 50 7 13 2 Center Town\nplace=phum 0 150 47 5 Phum One\nplace=camp 0 -160 28 9 North Camp\nroad=0 40 0 110\nroad=0 -40 0 -140\nhouses=14\ntrees=800\nforest=2\nbushes=400\nwild_tulips=100\nblossom=0.1\nflowers=0.1\nsugar_palms=0.2\npines_from=0.8\n';
pages.maps = async () => {
  const names = (await api('files')).list.map(f => f.name).filter(n => /^maps\/.*\.txt$/.test(n)), which = select(names[0] || '', names.length ? names : [['', 'no map yet']]), place = h('div');
  const open = async (name, content) => {
    const m = readMap(content), canvas = h('canvas.map', { width: 900, height: 900 }), g = canvas.getContext('2d'), side = h('div'), raw = h('textarea.code', { value: content });
    let chosen = null, drag = null;
    const xy = (x, z) => [(+x + 350) / 700 * 900, (+z + 350) / 700 * 900], scale = 900 / 700;
    // Which numbers of a line are points on the map.
    const points = o => ({ place: [[2, 3]], road: [[1, 2], [3, 4]], avenue: [[2, 3], [4, 5]] }[o[0]] || [[1, 2]]);
    const draw = () => {
      g.clearRect(0, 0, 900, 900);
      const c = (m.values.coast || '300 20 15 8').split(/\s+/).map(Number), colors = k => (m.values[k] || '').split(/\s+/);
      const shore = add => { g.beginPath(); for (let i = 0; i <= 240; i++) { const a = i / 240 * Math.PI * 2, r = c[0] + c[1] * Math.sin(a * 3 + 1) + c[2] * Math.sin(a * 5 - .7) + c[3] * Math.sin(a * 11) + add, [x, y] = xy(Math.cos(a) * r, Math.sin(a) * r); i ? g.lineTo(x, y) : g.moveTo(x, y); } g.fill(); };
      g.fillStyle = colors('sand')[0] || '#d8c08c'; shore(0); g.fillStyle = colors('grass')[0] || '#4e9a35'; shore(-22);
      g.lineCap = 'round';
      const flow = (m.values.river || '').split(/\s+/).map(Number);
      if (flow.length > 4) { g.strokeStyle = '#2f7fd0'; g.lineWidth = flow[0] * scale; g.lineJoin = 'round'; g.beginPath(); for (let i = 1; i + 1 < flow.length; i += 2) i > 1 ? g.lineTo(...xy(flow[i], flow[i + 1])) : g.moveTo(...xy(flow[i], flow[i + 1])); g.stroke(); }
      for (const o of m.list) if (o[0] === 'road' || o[0] === 'avenue') { const v = o[0] === 'road' ? o.slice(1) : o.slice(2); g.strokeStyle = o === chosen ? '#fff' : o[0] === 'road' ? colors('road_colors')[0] || '#9e8159' : o[1] === 'sakura' ? '#ff9cc8' : '#a98be8'; g.lineWidth = o[0] === 'road' ? 7 : 4; g.setLineDash(o[0] === 'road' ? [] : [8, 8]); g.beginPath(); g.moveTo(...xy(v[0], v[1])); g.lineTo(...xy(v[2], v[3])); g.stroke(); g.setLineDash([]); }
      g.textAlign = 'center'; g.font = '600 16px system-ui';
      for (const o of m.list) {
        if (o[0] === 'road' || o[0] === 'avenue') continue;
        const p = o[0] === 'place', [x, y] = xy(o[p ? 2 : 1], o[p ? 3 : 2]), r = (p ? +o[4] : o[0] === 'lake' ? +o[3] : o[0] === 'lotus' ? +o[3] : 12) * scale;
        g.beginPath(); g.arc(x, y, r, 0, 7); g.fillStyle = (p ? PLACES[o[1]] || '#fff' : { lake: '#4aa0ff', lotus: '#ff8fc0', tulips: '#ff6a6a', ring: '#ffb8e0', bridge: '#e2cf9a' }[o[0]]) + (p ? 'bb' : '88'); g.fill();
        g.lineWidth = o === chosen ? 4 : 1.5; g.strokeStyle = o === chosen ? '#fff' : '#0008'; g.stroke();
        if (p) { const t = o.slice(o[1] === 'town' ? 8 : 6).join(' '); g.lineWidth = 4; g.strokeStyle = '#000a'; g.strokeText(t, x, y + 5); g.fillStyle = '#fff'; g.fillText(t, x, y + 5); }
      }
    };
    const changed = () => { raw.value = writeMap(m); draw(); panel(); };
    const panel = () => {
      const v = m.values, value = (k, name, kind) => { const i = kind === 'color' ? h('input', { type: 'color', value: (v[k] || '#808080').split(' ')[0] }) : text(v[k]); i.addEventListener('change', () => { if (kind === 'color') { const two = (v[k] || '').split(' ')[1]; v[k] = i.value + ' ' + (two || i.value); } else v[k] = i.value; raw.value = writeMap(m); draw(); }); return field(name, i); };
      const add = select('place', [['place', 'Place'], ['road', 'Road'], ['lake', 'Lake'], ['avenue', 'Street of flower trees'], ['lotus', 'Lotus on water'], ['tulips', 'Tulip field'], ['ring', 'Ring of flower trees'], ['bridge', 'Bridge over the river']]);
      let inside = h('p.soft', {}, 'Touch something on the map to change it. Drag to move it.');
      if (chosen) {
        const o = chosen, set = (i, name, more) => { const f = more || text(o[i]); f.addEventListener('change', () => { o[i] = f.value.trim() || '0'; changed(); }); return field(name, f); };
        if (o[0] === 'place') {
          const town = o[1] === 'town', kind = select(o[1], Object.keys(PLACES)), name = text(o.slice(town ? 8 : 6).join(' '), { maxlength: 28 });
          kind.addEventListener('change', () => { const n = name.value; const next = [o[0], kind.value, o[2], o[3], o[4], kind.value === 'lake' ? '-2.2' : Math.abs(+o[5]) || 5]; if (kind.value === 'town') next.push('12', '2'); o.splice(0, o.length, ...next.map(String), ...n.split(' ')); changed(); });
          name.addEventListener('change', () => { o.splice(town ? 8 : 6, 99, ...(name.value.trim() || 'Place').split(/\s+/)); changed(); });
          inside = h('div.grid', {}, field('Kind', kind), field('Name', name), set(4, 'Size'), set(5, 'Height above the sea'), town && [set(6, 'Houses'), set(7, 'Floors')]);
        } else inside = h('div.grid', {}, { road: [], lake: [set(3, 'Water size'), set(4, 'End of the shore'), set(6, 'Depth, like -2')], avenue: [set(1, 'Trees', select(o[1], ['sakura', 'jacaranda']))], lotus: [set(3, 'Size'), set(4, 'How many')], tulips: [set(3, 'Columns'), set(4, 'Rows')], ring: [], bridge: [set(3, 'Length from the middle to an end')] }[o[0]]);
        inside = h('div', {}, h('h2', {}, { place: 'Place', road: 'Road: drag its ends', lake: 'Lake', avenue: 'Street: drag its ends', lotus: 'Lotus', tulips: 'Tulips', ring: 'Ring of trees', bridge: 'Bridge: goes from west to east' }[o[0]]), inside, h('div.foot', {}, h('button.red', { onclick: () => { m.list.splice(m.list.indexOf(o), 1); chosen = null; changed(); } }, 'Remove')));
      }
      side.replaceChildren(h('div.card', {}, inside), h('div.card', {}, h('h2', {}, 'Add'), h('div.row', {}, add, h('button', { onclick: () => { chosen = { place: ['place', 'camp', '0', '0', '30', '6', 'New', 'Place'], road: ['road', '-40', '0', '40', '0'], lake: ['lake', '0', '0', '14', '40', '1', '-2'], avenue: ['avenue', 'sakura', '-40', '10', '40', '10'], lotus: ['lotus', '0', '0', '30', '40'], tulips: ['tulips', '0', '0', '12', '8'], ring: ['ring', '0', '0'], bridge: ['bridge', '0', '0', '36'] }[add.value]; m.list.push(chosen); changed(); } }, 'Add in the middle'))),
        h('div.card', {}, h('h2', {}, 'Island'), h('div.grid', {}, value('id', 'ID'), value('name', 'Name'), value('about', 'About'), value('seed', 'Seed: other hills and trees'), value('coast', 'Coast: size and 3 waves'), value('hills', 'Hills: plain, height, from'), value('trees', 'Trees, up to 1000'), value('houses', 'Lonely houses'), value('river', 'River: width, then points x z from north to south'), value('grass', 'Grass', 'color'), value('sand', 'Sand', 'color'), value('road_colors', 'Roads', 'color'), value('rock', 'Rock', 'color'))));
    };
    const at = e => { const b = canvas.getBoundingClientRect(); return [(e.clientX - b.left) / b.width * 700 - 350, (e.clientY - b.top) / b.height * 700 - 350]; };
    canvas.addEventListener('pointerdown', e => {
      const [x, z] = at(e); let best = 1e9, hit = null;
      for (const o of m.list) for (const [i, k] of points(o)) { const d = Math.hypot(o[i] - x, o[k] - z) - (o[0] === 'place' ? +o[4] * .8 : o === chosen ? 8 : 0); if (d < best && d < 14) { best = d; hit = [o, i, k]; } }
      chosen = hit && hit[0]; drag = hit; if (hit) canvas.setPointerCapture(e.pointerId); draw(); panel();
    });
    canvas.addEventListener('pointermove', e => { if (!drag) return; const [x, z] = at(e); drag[0][drag[1]] = String(Math.round(Math.max(-320, Math.min(320, x)))); drag[0][drag[2]] = String(Math.round(Math.max(-320, Math.min(320, z)))); draw(); });
    canvas.addEventListener('pointerup', () => { if (drag) { drag = null; raw.value = writeMap(m); } });
    const save = run(async () => {
      const id = m.values.id || '';
      if (!/^[a-z0-9]{1,24}$/.test(id)) throw new Error('The ID needs small letters and numbers only');
      if (!m.values.name || !m.list.some(o => o[0] === 'place' && o[1] !== 'lake') || !m.list.some(o => o[0] === 'road')) throw new Error('A map needs a name, one place and one road');
      await api('file_save', { name: `maps/${id}.txt`, text: writeMap(m) }); if (!names.includes(`maps/${id}.txt`)) go();
    }, 'Saved. Press Publish to send it out.');
    draw(); panel();
    place.replaceChildren(h('div.maps', {}, h('div', {}, canvas, h('div.foot', {}, name && h('button.red', { onclick: run(async () => { if (!confirm('Delete this map?')) return; await api('file_delete', { name }); go(); }) }, 'Delete map'), h('button.main', { onclick: save }, 'Save map'))), side),
      h('div.card', {}, h('h2', {}, 'As text'), h('p.soft', {}, 'All settings are explained in CONTENT.md of the server zip.'), raw, h('div.foot', {}, h('button', { onclick: () => { const n = readMap(raw.value); m.values = n.values; m.list = n.list; chosen = null; changed(); } }, 'Use this text'))));
  };
  which.addEventListener('change', run(async () => { await open(which.value, (await api('file', { name: which.value })).text); }));
  if (names.length) await open(names[0], (await api('file', { name: names[0] })).text); else open('', NEW_MAP);
  return [head('Maps', which, h('button.main', { onclick: () => open('', NEW_MAP) }, 'New map')), h('p.soft', {}, 'The sea, hills and trees are made by the game. A picture for the lobby belongs to each map: maps/ID.png, 1280 × 600.'), place];
};

// ------------------------------------------------------------------ files, settings, log
pages.files = async () => {
  const r = await api('files'), old = readMap('').values, title = text('', { maxlength: 40, placeholder: 'like New Year update' }), news = [0, 1, 2, 3].map(() => text('', { maxlength: 64 }));
  for (const l of r.published.split('\n')) if (l.startsWith('title=')) old.title = l.slice(6);
  const file = h('input', { type: 'file', accept: '.png,.glb,.txt' }), name = text('', { placeholder: 'folder/name.png' });
  file.addEventListener('change', () => { const f = file.files[0]; if (!f) return; const n = f.name.toLowerCase().replace(/[^a-z0-9_.-]+/g, '-'); name.value = (n.endsWith('.glb') ? 'characters/' : n.endsWith('.png') ? 'pictures/' : 'maps/') + n; });
  const look = f => run(async () => {
    if (f.name.endsWith('.png')) return void box(f.name, h('img', { src: '/admin/file?name=' + encodeURIComponent(f.name), alt: f.name, style: 'max-width:100%;border-radius:8px' }));
    if (!f.name.endsWith('.txt')) return;
    const t = h('textarea.code', { value: (await api('file', { name: f.name })).text }), b = box(f.name, t, h('button.main', { onclick: run(async () => { await api('file_save', { name: f.name, text: t.value }); b.close(); go(); }, 'Saved') }, 'Save'));
  });
  return [head('Files & update'), h('div.card', {}, h('h2', {}, 'Publish an update'), h('p.soft', {}, `Phones have update ${r.revision}${old.title ? ': ' + old.title : ''}. Changes to skins, maps and files reach the players when you publish. No new app is needed.`), h('div.grid', {}, field('Title', title), news.map((n, i) => field('News ' + (i + 1), n))), h('div.foot', {}, h('button.main', { onclick: run(async () => { const p = await api('publish', { title: title.value || 'New update', news: news.map(n => n.value) }); toast(`Update ${p.revision} is out`); go(); }) }, 'Publish now'))),
    h('div.card', {}, h('h2', {}, 'Upload'), h('div.row', {}, field('PNG picture, GLB model or TXT', file), field('Name in the game', name), h('button.main', { onclick: run(async () => { if (!file.files[0]) throw new Error('Choose a file first'); await api('upload?name=' + encodeURIComponent(name.value), null, await file.files[0].arrayBuffer()); go(); }, 'Uploaded') }, 'Upload')), h('p.soft', {}, 'pictures/loading.png: loading screen. pictures/payment.png: QR code for top-ups. sky/NAME.png: sky. maps/NAME.png: picture of a map. characters/NAME.glb: 3D model.')),
    h('div.card', {}, table(['Name', '#Size', ''], r.list.map(f => [h('a', { href: '#files', onclick: look(f), style: 'color:#4ea8ff' }, f.name), Math.ceil(f.size / 1024) + ' KB', h('button.small', { onclick: run(async () => { if (!confirm(`Delete ${f.name}?`)) return; await api('file_delete', { name: f.name }); go(); }) }, 'Delete')])))];
};
pages.settings = async () => {
  const c = await api('cfg'), f = { motd: text(c.motd, { maxlength: 90 }), minVersion: text(c.minVersion), startCoins: num(c.startCoins), startDiamonds: num(c.startDiamonds), giftCoins: num(c.giftCoins), giftDiamonds: num(c.giftDiamonds), winDiamonds: num(c.winDiamonds), tz: num(c.tz, { min: 0 }) }, reg = check('New accounts are allowed', c.register), stop = check('Maintenance: nobody can log in', c.maintenance);
  return [head('Settings'), h('div.card', {}, h('div.grid', {}, field('Message in the lobby', f.motd, 'full'), field('Oldest app version that may play', f.minVersion), field('Coins of a new player', f.startCoins), field('Diamonds of a new player', f.startDiamonds), field('Daily gift: coins', f.giftCoins), field('Daily gift: diamonds', f.giftDiamonds), field('Diamonds for a win (10 each day)', f.winDiamonds), field('Minutes before UTC, Cambodia is 420', f.tz)), reg, stop, h('div.foot', {}, h('button.main', { onclick: run(async () => { const o = { register: reg.input.checked, maintenance: stop.input.checked }; for (const [k, i] of Object.entries(f)) o[k] = i.type === 'number' ? +i.value : i.value; await api('cfg_save', o); }, 'Saved') }, 'Save')))];
};
pages.log = async () => {
  const [a, l] = await Promise.all([api('admins'), api('log')]), name = text('', { placeholder: 'Name' }), pass = h('input', { type: 'password', placeholder: '10 signs or more', autocomplete: 'new-password' });
  return [head('Admins & log'), h('div.card', {}, h('h2', {}, 'Admins'), table(['Name', ''], a.list.map(n => [n, h('button.small', { onclick: run(async () => { if (!confirm(`Delete admin ${n}?`)) return; await api('admin_delete', { name: n }); go(); }) }, 'Delete')])), h('br'), h('div.row', {}, field('New admin, or a new password for an old one', name), field('Password', pass), h('button.main', { onclick: run(async () => { await api('admin_save', { name: name.value, pass: pass.value }); go(); }, 'Saved') }, 'Save'))), h('div.card', {}, h('h2', {}, 'What admins did'), table(['Date', 'Who', 'What'], l.list.map(x => [when(x.at), x.who, h('div', { style: 'white-space:normal;min-width:240px' }, x.what)])))];
};

// ------------------------------------------------------------------ pictures: every phone photo becomes what the game needs
const canvasOf = (w, h2) => { const c = document.createElement('canvas'); c.width = w; c.height = h2; return c; };
async function readPicture(file) { try { return await createImageBitmap(file); } catch { throw new Error('This picture cannot be read. Use a JPG, PNG or WebP picture.'); } }
// Fills w x h and cuts off what does not fit. fx and fy say what stays: 0 left or top, 1 right or bottom.
function cover(image, w, h2, fx = .5, fy = .5) {
  const c = canvasOf(w, h2), g = c.getContext('2d'), k = Math.max(w / image.width, h2 / image.height), sw = w / k, sh = h2 / k;
  g.imageSmoothingQuality = 'high'; g.drawImage(image, (image.width - sw) * fx, (image.height - sh) * fy, sw, sh, 0, 0, w, h2);
  return c;
}
const pngOf = c => new Promise((good, bad) => c.toBlob(b => b ? good(b) : bad(new Error('The picture is too large for this phone')), 'image/png'));
const put = async (name, blob) => api('upload?name=' + encodeURIComponent(name), null, await blob.arrayBuffer());
const upload = (accept, more) => { const i = h('input', { type: 'file', accept, ...more }), l = h('label.drop', {}, sign('zip'), h('b', {}, 'Choose a file'), h('small', {}, 'or drop it here'), i);
  for (const e of ['dragover', 'dragleave', 'drop']) l.addEventListener(e, x => { x.preventDefault(); l.classList.toggle('over', e === 'dragover'); if (e === 'drop' && x.dataTransfer.files.length) { i.files = x.dataTransfer.files; i.dispatchEvent(new Event('change')); } });
  l.input = i; return l; };
const picture = name => h('img', { src: '/admin/file?name=' + encodeURIComponent(name), alt: '', loading: 'lazy' });
const colorField = v => h('input', { type: 'color', value: v });
const newName = start => start + Date.now().toString(36);

// ------------------------------------------------------------------ slides of the lobby
const GOES = [['', 'Nothing'], ['wheel', 'Lucky wheel'], ['box', 'Lucky boxes'], ['lucky', 'Lucky draw'], ['shop', 'Diamond shop'], ['topup', 'Top up'], ['events', 'Events'], ['gift', 'Daily gift'], ['wardrobe', 'Wardrobe'], ['armory', 'Armory'], ['rank', 'Rank'], ['maps', 'Maps']];
const thingList = (shop, first) => [...first, ...shop.list.filter(i => !i.key.startsWith('pet/')).map(i => [i.key, `${KINDS[i.key.split('/')[0]] || ''}: ${i.name}`])];
const state = (e, now) => !e.on ? h('span.soft', {}, 'off') : e.from > now ? h('span.gold', {}, 'starts ' + when(e.from)) : e.until && e.until <= now ? h('span.red-text', {}, 'over') : h('span.green', {}, 'on');
pages.slides = async () => {
  const [r, shop] = await Promise.all([api('slides'), api('shop')]), list = r.list, app = check('Show the 5 slides of the app too', r.app);
  const save = async () => { await api('slides_save', { list, app: app.input.checked }); go(); };
  app.input.addEventListener('change', run(save, 'Saved'));
  const look = (s, src) => h('div.slide', { style: `--c:${s.color || '#e8a030'}` }, src || (s.picture ? picture(s.picture) : ''), s.small && h('small', {}, s.small), h('b', {}, s.title), s.button && h('i', {}, s.button));
  const edit = (old, n) => {
    const s = { button: 'LOOK', color: '#e8a030', on: true, go: '', ...old }, file = upload('image/*'), show = h('div'); let image = null;
    const f = { title: text(s.title, { maxlength: 28 }), small: text(s.small, { maxlength: 24, placeholder: 'like NEW EVENT' }), button: text(s.button, { maxlength: 12 }), color: colorField(s.color) };
    const opens = select(s.go || '', thingList(shop, GOES)), item = select(s.item || '', thingList(shop, [['', 'none']])), on = check('On', s.on), from = date(s.from), until = date(s.until), fx = h('input', { type: 'range', min: 0, max: 1, step: .05, value: .5 }), fy = h('input', { type: 'range', min: 0, max: 1, step: .05, value: .5 });
    const now = () => { for (const k in f) s[k] = f[k].value; const c = image && cover(image, 392, 270, +fx.value, +fy.value); show.replaceChildren(look(s, c)); slidersOf.hidden = !image; };
    const slidersOf = h('div.grid', {}, field('Move left and right', fx), field('Move up and down', fy));
    for (const i of [...Object.values(f), fx, fy]) i.addEventListener('input', now);
    file.input.addEventListener('change', run(async () => { if (!file.input.files[0]) return; image = await readPicture(file.input.files[0]); now(); }));
    now();
    const b = box(old ? 'Slide' : 'New slide', [h('div.two', {}, show, h('div', {}, file, slidersOf)), h('br'), h('div.grid', {}, field('Title', f.title), field('Small text on top', f.small), field('Button', f.button), field('A touch opens', opens), field('Without a picture, show', item), field('Color', f.color), field('From (empty: now)', from), field('Until (empty: no end)', until), on)],
      [old && h('button.red', { onclick: run(async () => { if (!confirm('Delete this slide?')) return; list.splice(n, 1); await save(); b.close(); }) }, 'Delete'), h('button.main', { onclick: run(async () => {
        if (image) { s.picture = newName('pictures/slide-') + '.png'; await put(s.picture, await pngOf(cover(image, 980, 675, +fx.value, +fy.value))); }
        Object.assign(s, { go: opens.value, item: item.value, on: on.input.checked, from: dateOf(from), until: dateOf(until) });
        if (old) list[n] = s; else list.push(s);
        const waits = !!image; await save(); b.close(); toast(waits ? 'Saved. Press Publish, so that phones get the picture.' : 'Saved. Phones show it at once.');
      }) }, 'Save')]);
  };
  const move = (n, by) => run(async () => { const [s] = list.splice(n, 1); list.splice(n + by, 0, s); await save(); });
  return [head('Slides', h('button.main', { onclick: () => list.length < 8 ? edit(null) : toast('8 slides are the most', true) }, 'New slide')), h('p.soft', {}, 'The moving pictures in the lobby, on the right side. Up to 8.'),
    h('div.cards', {}, list.map((s, n) => h('div.card.tile2', {}, h('button.plain', { onclick: () => edit(s, n), 'aria-label': 'Change' }, look(s)), h('div.line', {}, state(s, r.now), h('span', {}, h('button.small', { disabled: !n, onclick: move(n, -1), 'aria-label': 'Earlier' }, '←'), ' ', h('button.small', { disabled: n === list.length - 1, onclick: move(n, 1), 'aria-label': 'Later' }, '→'), ' ', h('button.small', { onclick: () => edit(s, n) }, 'Change')))))),
    !list.length && h('div.card.soft', {}, 'No slides of your own yet. The game shows the 5 slides of the app.'), h('div.card', {}, app)];
};

// ------------------------------------------------------------------ loading picture and others
pages.pictures = async () => {
  const names = new Set((await api('files')).list.map(f => f.name));
  const one = ({ title, about, name, w, h: high, focus }) => {
    const show = h('div.shot', { style: `aspect-ratio:${w}/${high}` }, names.has(name) ? picture(name) : h('span.soft', {}, 'The picture of the app')), file = upload('image/*'), fx = h('input', { type: 'range', min: 0, max: 1, step: .05, value: .5 }), fy = h('input', { type: 'range', min: 0, max: 1, step: .05, value: .5 }), logo = check('My picture has its own logo', false), more = h('div', { hidden: true }, h('div.grid', {}, field('Left and right: what always stays', fx), field('Up and down', fy)), focus && logo);
    let image = null;
    const now = () => image && show.replaceChildren(cover(image, 960, Math.round(960 * high / w), +fx.value, +fy.value));
    fx.addEventListener('input', now); fy.addEventListener('input', now);
    file.input.addEventListener('change', run(async () => { if (!file.input.files[0]) return; image = await readPicture(file.input.files[0]); more.hidden = false; now(); }));
    return h('div.card', {}, h('h2', {}, title), h('p.soft', {}, about), show, file, more, h('div.foot', {}, focus && names.has(name) && h('button', { onclick: run(async () => { if (!confirm('Take the picture of the app again?')) return; await api('file_delete', { name }); if (names.has('pictures/loading.txt')) await api('file_delete', { name: 'pictures/loading.txt' }); go(); }, 'Done. Press Publish.') }, 'Back to the first'), h('button.main', { onclick: run(async () => {
      if (!image) throw new Error('Choose a picture first');
      await put(name, await pngOf(cover(image, w, high, +fx.value, +fy.value)));
      if (focus) await api('file_save', { name: 'pictures/loading.txt', text: `logo=${logo.input.checked ? 1 : 0}\nfocus_x=${fx.value}\nfocus_y=${fy.value}\n` });
      go();
    }, 'Saved. Press Publish to send it out.') }, 'Use this picture')));
  };
  return [head('Loading picture'), one({ title: 'Loading and title screen', about: 'Any photo works. Wide pictures are best, 1920 × 1080. The game draws the loading bar at the bottom.', name: 'pictures/loading.png', w: 1920, h: 1080, focus: true }),
    one({ title: 'QR code for top-ups', about: 'Players see it beside the code of their order.', name: 'pictures/payment.png', w: 700, h: 700 })];
};

// ------------------------------------------------------------------ lucky wheel and lucky boxes
function prizeRows(prizes, shop) {
  const place = h('div'), things = thingList(shop, [['coins', 'Coins'], ['diamonds', 'Diamonds']]);
  const show = () => {
    const all = prizes.reduce((a, p) => a + (+p.w || 0), 0) || 1, parts = [];
    place.replaceChildren(h('div.stripe', {}, prizes.map((p, i) => h('i', { style: `flex:${+p.w || 0.001};background:hsl(${(i * 47 + 340) % 360} 70% 58%)` }))), ...prizes.map((p, i) => {
      const k = select(p.k, things), n = num(p.n, { min: 1 }), w = num(p.w, { min: 1 }), part = h('b.part'); parts.push(part);
      const count = field('How many', n); count.hidden = !['coins', 'diamonds'].includes(p.k);
      k.addEventListener('change', () => { p.k = k.value; if (!p.n) p.n = 100; show(); }); n.addEventListener('input', () => { p.n = +n.value; }); w.addEventListener('input', () => { p.w = +w.value; percents(); });
      return h('div.prize', {}, h('span.key', { style: `background:hsl(${(i * 47 + 340) % 360} 70% 58%)` }), field('Prize', k), count, field('Chance', w), part, h('button.small', { onclick: () => { prizes.splice(i, 1); show(); }, 'aria-label': 'Take out' }, '×'));
    }), h('button', { onclick: () => { prizes.push({ k: 'coins', n: 100, w: 10 }); show(); } }, 'Add a prize'));
    const percents = () => { const sum = prizes.reduce((a, p) => a + (+p.w || 0), 0) || 1; parts.forEach((b, i) => { const v = (+prizes[i].w || 0) / sum * 100; b.textContent = (v < 10 ? v.toFixed(1) : v.toFixed(0)) + '%'; }); [...place.firstChild.children].forEach((c, i) => { c.style.flex = +prizes[i].w || 0.001; }); };
    percents(); return all;
  };
  show();
  return place;
}
const chanceNote = 'Players always see these chances in the game. A larger number comes more often. Who has a thing already gets coins back for it.';
pages.wheel = async () => {
  const [r, shop] = await Promise.all([api('chests'), api('shop')]), w = r.wheel, prizes = w.prizes.map(p => ({ ...p })), on = check('The wheel is on', w.on), free = check('One free turn every day', w.free), one = num(w.one, { min: 1 }), money = select(w.money, [['coins', 'Coins'], ['diamonds', 'Diamonds']]), from = date(w.from), until = date(w.until);
  return [head('Lucky wheel', state(w, r.now)), h('div.card', {}, h('div.row', {}, on, free), h('div.grid', {}, field('Price of a turn', one), field('Paid with', money), field('From (empty: now)', from), field('Until (empty: no end)', until))),
    h('div.card', {}, h('h2', {}, 'Prizes, 4 to 12'), h('p.soft', {}, chanceNote), prizeRows(prizes, shop)), h('div.foot', {}, h('button.main', { onclick: run(async () => { await api('wheel_save', { on: on.input.checked, free: free.input.checked, one: +one.value, money: money.value, from: dateOf(from), until: dateOf(until), prizes }); go(); }, 'Saved. Phones show it at once.') }, 'Save the wheel'))];
};
pages.boxes = async () => {
  const [r, shop] = await Promise.all([api('chests'), api('shop')]);
  const chest = c => { const s = document.createElementNS(NS, 'svg'); s.setAttribute('viewBox', '0 0 100 80'); s.setAttribute('class', 'chest'); s.style.setProperty('--c', c); for (const [d, k] of [['M8 38h84v36a4 4 0 01-4 4H12a4 4 0 01-4-4z', 'a'], ['M5 36l8-26h74l8 26z', 'b'], ['M22 10h8v68h-8zM70 10h8v68h-8zM4 34h92v7H4zM42 32h16v16H42z', 'g']]) { const p = document.createElementNS(NS, 'path'); p.setAttribute('d', d); p.setAttribute('class', k); s.append(p); } return s; };
  const edit = b => {
    const prizes = (b.prizes || [{ k: 'coins', n: 100, w: 60 }, { k: 'diamonds', n: 5, w: 30 }, { k: 'finish/sakura', n: 0, w: 10 }]).map(p => ({ ...p })), name = text(b.name, { maxlength: 24 }), color = colorField(b.color || '#a24ae0'), one = num(b.one || 300, { min: 1 }), money = select(b.money || 'coins', [['coins', 'Coins'], ['diamonds', 'Diamonds']]), on = check('On', b.on !== false), from = date(b.from), until = date(b.until);
    const d = box(b.id ? b.name : 'New box', [h('div.grid', {}, field('Name', name), field('Color', color), field('Price', one), field('Paid with', money), field('From (empty: now)', from), field('Until (empty: no end)', until), on), h('br'), h('h2', {}, 'What is inside'), h('p.soft', {}, chanceNote), prizeRows(prizes, shop)],
      [b.id && h('button.red', { onclick: run(async () => { if (!confirm('Delete this box?')) return; await api('box_delete', { id: b.id }); d.close(); go(); }) }, 'Delete'), h('button.main', { onclick: run(async () => { await api('box_save', { id: b.id || '', name: name.value, color: color.value, one: +one.value, money: money.value, on: on.input.checked, from: dateOf(from), until: dateOf(until), prizes }); d.close(); go(); }, 'Saved. Phones show it at once.') }, 'Save')]);
  };
  return [head('Lucky boxes', h('button.main', { onclick: () => edit({}) }, 'New box')), h('p.soft', {}, 'Up to 5 boxes. Each has its own color, price and prizes.'), h('div.cards', {}, r.boxes.map(b => h('button.card.tile2.pick', { onclick: () => edit(b) }, chest(b.color), h('b', {}, b.name), h('div.line', {}, h('span.gold', {}, `${number(b.one)} ${b.money}`), state(b, r.now)), h('small.soft', {}, b.prizes.length + ' prizes'))))];
};

// ------------------------------------------------------------------ skin maker
const hex = (r, g, b) => '#' + [r, g, b].map(v => Math.max(0, Math.min(255, Math.round(v))).toString(16).padStart(2, '0')).join('');
const rgbOf = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16));
const blend = (a, b, t) => { const x = rgbOf(a), y = rgbOf(b); return hex(...x.map((v, i) => v + (y[i] - v) * t)); };
function hsl(H, S, L) { const a = S * Math.min(L, 1 - L), f = n => { const k = (n + H / 30) % 12; return 255 * (L - a * Math.max(-1, Math.min(k - 3, 9 - k, 1))); }; return hex(f(0), f(8), f(4)); }
// The dark, the main, the light and a second color of a picture.
function colorsOf(image) {
  const d = cover(image, 48, 48).getContext('2d').getImageData(0, 0, 48, 48).data, points = [], bins = Array.from({ length: 12 }, () => [0, 0, 0, 0]);
  for (let i = 0; i < d.length; i += 4) {
    if (d[i + 3] < 128) continue;
    const [r, g, b] = [d[i], d[i + 1], d[i + 2]], most = Math.max(r, g, b), least = Math.min(r, g, b), c = most - least, light = r * .3 + g * .59 + b * .11;
    points.push([light, r, g, b]);
    if (c < 20) continue;
    const H = most === r ? ((g - b) / c + 6) % 6 : most === g ? (b - r) / c + 2 : (r - g) / c + 4, w = c * most, bin = bins[Math.floor(H * 2) % 12];
    bin[0] += w; bin[1] += r * w; bin[2] += g * w; bin[3] += b * w;
  }
  if (!points.length) return { dark: '#101828', main: '#8060c0', light: '#ffe8a0', accent: '#ffc040' };
  points.sort((a, b) => a[0] - b[0]);
  const mean = l => hex(...[1, 2, 3].map(k => l.reduce((s, p) => s + p[k], 0) / l.length)), n = points.length, best = [...bins].sort((a, b) => b[0] - a[0]), of = b => hex(b[1] / b[0], b[2] / b[0], b[3] / b[0]);
  const dark = mean(points.slice(0, Math.ceil(n * .15))), light = mean(points.slice(Math.floor(n * .92))), main = best[0][0] ? of(best[0]) : mean(points.slice(Math.floor(n * .4), Math.ceil(n * .6)));
  return { dark, main, light, accent: best[1][0] ? of(best[1]) : light };
}
const PATTERNS = { picture: 'My picture', paint: 'Paint', camo: 'Camo', tiger: 'Tiger', scales: 'Dragon scales', carbon: 'Carbon', metal: 'Metal', marble: 'Marble', galaxy: 'Galaxy', lava: 'Lava', circuit: 'Kbach lines', petals: 'Petals', ice: 'Ice' };
// About how the pattern looks. The game draws it finer, with light.
function pattern(g, w, h2, kind, c, image) {
  let n = 7; const dice = () => (n = (n * 16807) % 2147483647) / 2147483647, many = (count, work) => { for (let i = 0; i < count; i++) work(dice() * w, dice() * h2, dice()); };
  const base = g.createLinearGradient(0, 0, w, h2); base.addColorStop(0, blend(c.main, c.light, .25)); base.addColorStop(.6, c.main); base.addColorStop(1, c.dark); g.fillStyle = base; g.fillRect(0, 0, w, h2);
  const blob = (x, y, r, color) => { g.fillStyle = color; g.beginPath(); for (let a = 0; a < 8; a++) { const q = r * (.6 + dice() * .7); g.lineTo(x + Math.cos(a * .785) * q * 1.4, y + Math.sin(a * .785) * q); } g.closePath(); g.fill(); };
  const line = (color, width, points) => { g.strokeStyle = color; g.lineWidth = width; g.beginPath(); points.forEach(p => g.lineTo(...p)); g.stroke(); };
  if (kind === 'picture' && image) g.drawImage(cover(image, w, h2), 0, 0);
  if (kind === 'paint') { g.fillStyle = c.light; g.fillRect(0, h2 * .44, w, h2 * .05); }
  if (kind === 'camo') { many(26, (x, y, r) => blob(x, y, 14 + r * 24, c.dark)); many(20, (x, y, r) => blob(x, y, 10 + r * 16, c.light)); }
  if (kind === 'tiger') for (let x = -40; x < w + 40; x += 34) { g.fillStyle = c.dark; g.beginPath(); g.moveTo(x, 0); g.quadraticCurveTo(x + 40, h2 * .5, x + 6, h2); g.quadraticCurveTo(x + 58, h2 * .5, x + 18, 0); g.fill(); }
  if (kind === 'scales') for (let y = h2 + 12, r = 0; y > -14; y -= 11, r++) for (let x = r % 2 * 11 - 11; x < w + 12; x += 22) { const s = g.createLinearGradient(0, y - 12, 0, y + 12); s.addColorStop(0, c.dark); s.addColorStop(1, c.main); g.fillStyle = s; g.beginPath(); g.arc(x, y, 12, 0, 7); g.fill(); g.strokeStyle = c.light; g.lineWidth = 1.6; g.beginPath(); g.arc(x, y, 11, .3, 2.84); g.stroke(); }
  if (kind === 'carbon') for (let x = 0; x < w; x += 8) for (let y = 0; y < h2; y += 8) { g.fillStyle = (x + y) / 8 % 2 ? c.dark : c.main; g.fillRect(x, y, 8, 8); g.fillStyle = c.light + '33'; g.fillRect(x, y, (x + y) / 8 % 2 ? 8 : 2, (x + y) / 8 % 2 ? 2 : 8); }
  if (kind === 'metal') for (let x = 0; x < w; x += 2) { g.fillStyle = (dice() > .5 ? c.light : c.dark) + '22'; g.fillRect(0, x * h2 / w, w, 1.5); }
  if (kind === 'marble' || kind === 'lava') { g.fillStyle = kind === 'lava' ? c.dark : c.main; g.fillRect(0, 0, w, h2); many(26, (x, y, r) => { const p = [[x, y]]; for (let i = 0; i < 6; i++) p.push([x += 6 + dice() * 20, y += (dice() - .5) * 34]); if (kind === 'lava') line(c.main, 6, p); line(c.light, kind === 'lava' ? 2.2 : 1 + r, p); }); }
  if (kind === 'galaxy') { g.fillStyle = c.dark; g.fillRect(0, 0, w, h2); many(9, (x, y, r) => { const s = g.createRadialGradient(x, y, 0, x, y, 40 + r * 60); s.addColorStop(0, (r > .5 ? c.main : c.light) + 'aa'); s.addColorStop(1, c.main + '00'); g.fillStyle = s; g.fillRect(0, 0, w, h2); }); many(90, (x, y, r) => { g.fillStyle = '#fff'; g.fillRect(x, y, r * 2.4, r * 2.4); }); }
  if (kind === 'circuit') { g.fillStyle = c.dark; g.fillRect(0, 0, w, h2); many(34, (x, y) => { const X = Math.round(x / 14) * 14, Y = Math.round(y / 14) * 14; line(c.light, 2, [[X, Y], [X + 28, Y], [X + 42, Y + 14], [X + 70, Y + 14]]); g.fillStyle = c.light; g.beginPath(); g.arc(X, Y, 3.5, 0, 7); g.fill(); }); }
  if (kind === 'petals') many(70, (x, y, r) => { g.save(); g.translate(x, y); g.rotate(r * 6); g.fillStyle = r > .5 ? c.light : c.dark; g.beginPath(); g.ellipse(0, 0, 9, 4.5, 0, 0, 7); g.fill(); g.restore(); });
  if (kind === 'ice') many(40, (x, y, r) => { g.fillStyle = (r > .5 ? c.light : c.main) + 'bb'; g.beginPath(); g.moveTo(x, y); g.lineTo(x + 30 * dice(), y - 24); g.lineTo(x + 46, y + 20 * dice()); g.fill(); line(c.light, 1, [[x, y], [x + 40, y - 8]]); });
}
// A rifle of this page's own, cut out of the pattern.
const RIFLE = 'M14 62h70l12-10h120l8-12h26v-10h34v10h18v10h96v6h66v10h-66v5h-80l-6 10H250l6 34 14 38h-34l-14-36-8-36h-26l-14 44h-30l10-46h-40L70 108H14z';
function gun(kind, c, image) {
  const v = canvasOf(520, 190), g = v.getContext('2d'), glow = g.createRadialGradient(260, 90, 10, 260, 90, 260);
  glow.addColorStop(0, c.main + '88'); glow.addColorStop(1, c.dark + '00'); g.fillStyle = glow; g.fillRect(0, 0, 520, 190);
  const shape = new Path2D(RIFLE); g.save(); g.translate(20, 6); g.save(); g.clip(shape); pattern(g, 480, 170, kind, c, image);
  const light = g.createLinearGradient(0, 30, 0, 150); light.addColorStop(0, '#ffffff66'); light.addColorStop(.25, '#ffffff00'); light.addColorStop(1, '#00000088'); g.fillStyle = light; g.fillRect(0, 0, 480, 170); g.restore();
  g.strokeStyle = blend(c.dark, '#000000', .4); g.lineWidth = 2.5; g.stroke(shape); g.restore();
  return v;
}
const WORDS = [['Moon', 'Storm', 'Lotus', 'Naga', 'Royal', 'Shadow', 'Jade', 'Thunder', 'Phoenix', 'Mekong', 'Star', 'Frost', 'Ember', 'Angkor', 'Spirit'], ['Glory', 'Dream', 'Fang', 'Light', 'Silk', 'Crown', 'Soul', 'River', 'Song', 'Dance', 'Heart', 'Blade', 'Wing']];
const pickOf = l => l[Math.floor(Math.random() * l.length)];
const PRICES = { rare: 300, epic: 700, legendary: 1500, mythic: 3000 };
// Writes a skin and, if wanted, things that match it. Returns the names of all.
async function makeSkin({ name, quality, diamonds, drawOnly, kind, colors, size, metal, dragon, image, set }) {
  name = name.trim().slice(0, 24);
  if (!name) throw new Error('Give it a name first');
  const used = new Set((await api('entries')).list.map(e => e.fields.id)), shop = await api('shop'); shop.list.forEach(i => used.add(i.key.split('/')[1]));
  let id = name.toLowerCase().replace(/[^a-z0-9]/g, '').slice(0, 18) || 'skin'; const first = id;
  for (let i = 2; used.has(id); i++) id = first + i;
  const price = { price: String(PRICES[quality]), ...(diamonds > 0 && { diamonds: String(diamonds) }) }, c = colors, fields = { name, quality, ...price, pattern: kind, dark: c.dark, main: c.main, light: c.light, size: String(size), metal: String(metal), ...(dragon && { dragon: '1' }), ...(drawOnly && { draw_only: '1' }) };
  if (kind === 'picture') {
    if (!image) throw new Error('Choose a picture first');
    fields.picture = `skins/${id}.png`; await put(fields.picture, await pngOf(cover(image, 512, 512)));
  }
  const add = (k, entry, f) => api('entry_save', { file: '', kind: k, entry, fields: f });
  await add('finish', id, fields);
  const two = { main: c.main, accent: c.accent || c.light, ...price }, short = name.slice(0, 16), done = ['Skin'];
  if (set.clothes) { await add('clothes', id + 'm', { name: short + ' Lord', like: 'angkor', dress: id, ...two, power: 'Made with ' + short }); await add('clothes', id + 'w', { name: short + ' Lady', like: 'angel', dress: id, ...two, power: 'Made with ' + short }); done.push('clothes for man and woman'); }
  if (set.pack) { await add('pack', id, { name: short + ' Pack', like: 'dragon', ...two }); done.push('backpack'); }
  if (set.blade) { await add('blade', id, { name: short + ' Blade', ...two }); done.push('blade'); }
  if (set.hair) { await add('hair', id, { name: short + ' Hair', ...two }); done.push('hair'); }
  if (set.drop) { await add('drop', id, { name: short + ' Fall', ...two }); done.push('drop style'); }
  return done;
}
pages.maker = async () => {
  let image = null, accent = '#ffc040';
  const file = upload('image/*'), show = h('div.shot.dark'), name = text('', { maxlength: 24, placeholder: 'like Moon Lotus' }), kind = select('scales', Object.entries(PATTERNS)), quality = select('legendary', GRADES.map(g => [g.toLowerCase(), g])), gems = num(0, { max: 99999 }), size = h('input', { type: 'range', min: 1, max: 40, step: 1, value: 14 }), metal = h('input', { type: 'range', min: 0, max: 1, step: .05, value: .5 }), dragon = check('Dragon of light around the gun', false), only = check('Only from the Lucky Draw', false);
  const c = { dark: colorField('#2a0a30'), main: colorField('#c23a8a'), light: colorField('#ffd27a') }, set = Object.fromEntries([['clothes', 'Clothes'], ['pack', 'Backpack'], ['blade', 'Blade'], ['hair', 'Hair'], ['drop', 'Drop style']].map(([k, t]) => [k, check(t, false)]));
  const colors = () => ({ dark: c.dark.value, main: c.main.value, light: c.light.value, accent });
  const now = () => show.replaceChildren(gun(kind.value, colors(), image));
  const take = v => { for (const k of ['dark', 'main', 'light']) c[k].value = v[k]; accent = v.accent; };
  for (const i of [kind, ...Object.values(c)]) i.addEventListener('input', () => { if (kind.value === 'picture') { size.value = 2; if (!image) toast('Now choose your picture'); } else if (+size.value < 4) size.value = 14; now(); });
  file.input.addEventListener('change', run(async () => { if (!file.input.files[0]) return; image = await readPicture(file.input.files[0]); take(colorsOf(image)); kind.value = 'picture'; size.value = 2; if (!name.value) name.value = pickOf(WORDS[0]) + ' ' + pickOf(WORDS[1]); now(); }, 'Colors taken from your picture'));
  const random = () => { const H = Math.random() * 360, near = pickOf([30, 150, 180, 210, 330]); take({ dark: hsl(H, .7, .1 + Math.random() * .08), main: hsl(H, .75, .4 + Math.random() * .15), light: hsl((H + near) % 360, .9, .74), accent: hsl((H + near) % 360, .85, .6) }); kind.value = pickOf(Object.keys(PATTERNS).slice(1)); size.value = 8 + Math.floor(Math.random() * 18); metal.value = (.3 + Math.random() * .6).toFixed(2); name.value = pickOf(WORDS[0]) + ' ' + pickOf(WORDS[1]); now(); };
  now();
  return [head('Skin maker', h('button', { onclick: random }, '🎲 Surprise me')), h('p.soft', {}, 'Choose a picture, or play with colors and a pattern. The skin fits on all guns, clothes and turtles.'),
    h('div.two', {}, h('div.card', {}, show, h('p.soft', {}, 'About like this. In the game it is finer and has real light.'), file), h('div.card', {}, h('div.grid', {}, field('Name', name), field('Pattern', kind), field('Grade', quality), field('Price in diamonds (0: coins)', gems)), h('div.colors', {}, field('Dark', c.dark), field('Main', c.main), field('Light', c.light)), h('div.grid', {}, field('Small or fine pattern', size), field('Cloth or metal', metal)), dragon, only,
      h('h2', {}, 'Make a set: add things in the same colors'), h('div.chips', {}, Object.values(set)), h('div.foot', {}, h('button.main', { onclick: run(async () => { const done = await makeSkin({ name: name.value, quality: quality.value, diamonds: +gems.value, drawOnly: only.input.checked, kind: kind.value, colors: colors(), size: +size.value, metal: +metal.value, dragon: dragon.input.checked, image, set: Object.fromEntries(Object.entries(set).map(([k, v]) => [k, v.input.checked])) }); toast(done.join(', ') + ': ready. Press Publish.'); name.value = ''; }) }, 'Make it'))))];
};

// ------------------------------------------------------------------ zip: everything inside finds its place by itself
async function unzip(file) {
  const d = new DataView(await file.arrayBuffer()), bytes = new Uint8Array(d.buffer), out = []; let end = d.byteLength - 22;
  while (end >= 0 && d.getUint32(end, true) !== 0x06054b50) end--;
  if (end < 0) throw new Error('This is no zip file');
  const count = d.getUint16(end + 10, true); let at = d.getUint32(end + 16, true), sum = 0;
  if (count > 400) throw new Error('More than 400 files in the zip');
  for (let i = 0; i < count; i++) {
    if (at + 46 > d.byteLength || d.getUint32(at, true) !== 0x02014b50) throw new Error('The zip is damaged');
    const flags = d.getUint16(at + 8, true), way = d.getUint16(at + 10, true), size = d.getUint32(at + 20, true), whole = d.getUint32(at + 24, true), a = d.getUint16(at + 28, true), b = d.getUint16(at + 30, true), e = d.getUint16(at + 32, true), start = d.getUint32(at + 42, true), name = new TextDecoder().decode(bytes.subarray(at + 46, at + 46 + a));
    at += 46 + a + b + e;
    if (name.endsWith('/') || /(^|\/)(\.|__MACOSX)/.test(name)) continue;
    if (flags & 1) throw new Error('The zip has a password. Make one without it.');
    if (whole > 64 << 20 || (sum += whole) > 256 << 20) throw new Error('Too large: one file up to 64 MB, all together up to 256 MB');
    if (start + 30 > d.byteLength) throw new Error('The zip is damaged');
    const from = start + 30 + d.getUint16(start + 26, true) + d.getUint16(start + 28, true), packed = bytes.subarray(from, from + size);
    let data;
    if (way === 0) data = packed;
    else if (way === 8) {
      if (typeof DecompressionStream === 'undefined') throw new Error('This browser is too old for zips. Update Chrome.');
      const reader = new Blob([packed]).stream().pipeThrough(new DecompressionStream('deflate-raw')).getReader(), parts = []; let got = 0;
      for (;;) { const { done, value } = await reader.read(); if (done) break; got += value.length; if (got > whole) { reader.cancel(); throw new Error('The zip is damaged'); } parts.push(value); }
      data = new Uint8Array(await new Blob(parts).arrayBuffer());
    } else throw new Error(`${name} is packed in a way that is not known here`);
    out.push({ name, data });
  }
  return out;
}
// What a 3D model has inside, so that nothing goes out that cannot work.
function aboutModel(data) {
  const d = new DataView(data.buffer, data.byteOffset, data.byteLength);
  if (data.length < 20 || d.getUint32(0, true) !== 0x46546c67) return { bad: 'is no GLB model' };
  let j; try { j = JSON.parse(new TextDecoder().decode(data.subarray(20, 20 + d.getUint32(12, true)))); } catch { return { bad: 'is damaged' }; }
  const packed = (j.extensionsRequired || []).find(e => /draco|meshopt|basisu|webp/i.test(e)); if (packed) return { bad: `uses ${packed}. Export it without compression` };
  const bones = (j.skins || []).flatMap(s => s.joints.map(n => j.nodes[n]?.name || '')); let faces = 0;
  for (const m of j.meshes || []) for (const p of m.primitives) faces += (j.accessors[p.indices ?? p.attributes.POSITION]?.count || 0) / 3;
  if (!bones.length) return { bad: 'has no bones, so it cannot run or jump. Add a skeleton and clips first, for example in Blender or Mixamo' };
  if (!j.animations?.length && !bones.every(b => b.startsWith('totoyo.'))) return { bad: 'has bones but no movements (idle, walk, run)' };
  if (bones.length > 256) return { bad: 'has more than 256 bones' };
  return { faces: Math.round(faces), note: `${number(Math.round(faces))} triangles, ${bones.length} bones` + (faces > 50000 ? '. That is heavy for small phones' : '') };
}
const simple = n => n.split('/').at(-1).replace(/\.[^.]+$/, '');
const nameFrom = n => simple(n).replace(/[_\-.]+/g, ' ').trim().replace(/\b\w/g, x => x.toUpperCase()).slice(0, 24) || 'New';
const JOBS = { skin: 'Skin with this picture', colors: 'Skin in these colors', slide: 'Slide in the lobby', loading: 'Loading picture', sky: 'Sky of the lobby', payment: 'QR code for top-ups', no: 'Leave it out' };
async function sortOut(files) {
  const jobs = [], texts = {};
  for (const f of files) {
    const low = f.name.toLowerCase(), base = { file: f.name, data: f.data, name: nameFrom(f.name) };
    if (/\.(png|jpe?g|webp)$/.test(low)) {
      let image; try { image = await readPicture(new Blob([f.data])); } catch { jobs.push({ ...base, kind: 'bad', why: 'cannot be read' }); continue; }
      const wide = image.width / image.height, key = low.split('/').at(-1);
      jobs.push({ ...base, kind: 'picture', image, job: /load|background|bg/.test(key) ? 'loading' : /slide|banner|event/.test(low) ? 'slide' : /sky/.test(low) || wide > 3.4 ? 'sky' : /qr|pay/.test(key) ? 'payment' : 'skin' });
    } else if (low.endsWith('.glb')) { const a = aboutModel(f.data); jobs.push({ ...base, kind: a.bad ? 'bad' : 'model', why: a.bad, note: a.note, woman: /woman|female|girl|lady|queen/.test(low) }); }
    else if (/\.(txt|cfg|ini|json)$/.test(low)) {
      let t = new TextDecoder().decode(f.data).replace(/\r/g, '');
      if (low.endsWith('.json')) { try { const j = JSON.parse(t); t = (Array.isArray(j) ? j : j.items || [j]).map(e => `[${e.kind || 'finish'}]\n` + Object.entries(e).filter(([k]) => k !== 'kind').map(([k, v]) => `${k}=${v === true ? 1 : v}`).join('\n')).join('\n'); } catch { jobs.push({ ...base, kind: 'bad', why: 'is damaged' }); continue; } }
      if (/^\[\w+\]/m.test(t)) {
        const list = []; for (const l of t.split('\n')) { const m = l.trim().match(/^\[(\w+)\]$/), i = l.indexOf('='); if (m) list.push({ kind: m[1], fields: {} }); else if (i > 0 && l[0] !== '#' && list.length) list.at(-1).fields[l.slice(0, i).trim()] = l.slice(i + 1).trim(); }
        for (const e of list) jobs.push(THINGS[e.kind] && /^[a-z0-9]{1,24}$/.test(e.fields.id || '') && e.fields.name ? { ...base, kind: 'code', entry: e, name: e.fields.name } : { ...base, kind: 'bad', name: e.fields.name || base.name, why: 'needs a known kind, an id with small letters and numbers, and a name' });
      } else if (/^place=/m.test(t) && /^id=[a-z0-9]{1,24}$/m.test(t)) jobs.push({ ...base, kind: 'map', text: t, name: (t.match(/^name=(.+)$/m) || [, base.name])[1] });
      else texts[f.name] = 1;
    }
  }
  // A picture that some code names belongs to that code.
  for (const j of jobs.filter(x => x.kind === 'code')) for (const [key, folder] of [['picture', j.entry.kind === 'sky' ? 'sky' : 'skins'], ['model', 'characters']]) { const want = j.entry.fields[key]; if (!want) continue; const with2 = jobs.find(x => (key === 'model' ? x.kind === 'model' || x.kind === 'bad' : x.kind === 'picture') && simple(x.file).toLowerCase() === simple(want + (key === 'model' ? '.x' : '')).toLowerCase()); if (with2 && with2.kind !== 'bad') { with2.kind = 'part'; j.part = with2; j.partName = key === 'model' ? `characters/${want}.glb` : `${folder}/${j.entry.fields.id}.png`; if (key === 'picture') j.entry.fields.picture = j.partName; } }
  return jobs;
}
pages.zip = async () => {
  const file = upload('.zip,.glb,image/*,.txt,.json', { multiple: true }), place = h('div');
  const show = jobs => {
    const extra = check('Also make clothes, backpack, blade and hair for every skin', false), quality = select('legendary', GRADES.map(g => [g.toLowerCase(), g])), gems = num(0), rows = jobs.filter(j => j.kind !== 'part');
    const row = j => {
      if (j.kind === 'bad') return h('div.found.bad', {}, h('div.pic', {}, '!'), h('div', {}, h('b', {}, j.name), h('small.red-text', {}, `${j.file} ${j.why}.`)));
      const name = text(j.name, { maxlength: 24 }); name.addEventListener('input', () => { j.name = name.value; });
      const pic = j.kind === 'picture' ? cover(j.image, 96, 96) : sign({ model: 'players', map: 'maps', code: 'skins' }[j.kind]);
      let more = h('small.soft', {}, j.kind === 'code' ? THINGS[j.entry.kind].name + (j.part ? ', with ' + j.part.file.split('/').at(-1) : '') : j.kind === 'map' ? 'Map' : j.note);
      if (j.kind === 'picture') { more = select(j.job, Object.entries(JOBS)); more.addEventListener('change', () => { j.job = more.value; }); }
      if (j.kind === 'model') { const who = select(j.woman ? 'woman' : 'man', [['man', 'Clothes for the man'], ['woman', 'Clothes for the woman'], ['no', 'Leave it out']]); who.addEventListener('change', () => { j.woman = who.value === 'woman'; j.off = who.value === 'no'; }); more = [who, h('small.soft', {}, j.note)]; }
      return h('div.found', {}, h('div.pic', {}, pic), h('div', {}, j.kind === 'code' || j.kind === 'map' ? h('b', {}, j.name) : name, more));
    };
    const work = run(async e => {
      const b = e.currentTarget, good = rows.filter(j => j.kind !== 'bad'); let n = 0, slides = null, wrong = 0;
      for (const j of good) {
        b.textContent = `${++n} of ${good.length} …`;
        const price = { price: String(PRICES[quality.value]), ...(+gems.value > 0 && { diamonds: gems.value }) }, id = () => (simple(j.name).toLowerCase().replace(/[^a-z0-9]/g, '').slice(0, 14) || 'new') + (Date.now() % 46656).toString(36) + n;
        try {
          if (j.kind === 'code') { if (j.part) await put(j.partName, j.part.kind2 === 'glb' || j.partName.endsWith('.glb') ? new Blob([j.part.data]) : await pngOf(j.entry.kind === 'sky' ? cover(j.part.image, 2048, 512) : cover(j.part.image, 512, 512))); await api('entry_save', { file: '', kind: j.entry.kind, entry: j.entry.fields.id, fields: j.entry.fields }); }
          else if (j.kind === 'map') await api('file_save', { name: `maps/${j.text.match(/^id=([a-z0-9]+)$/m)[1]}.txt`, text: j.text });
          else if (j.kind === 'model') { if (j.off) continue; const i = id(); await put(`characters/${i}.glb`, new Blob([j.data])); await api('entry_save', { file: '', kind: 'clothes', entry: i, fields: { name: j.name, like: j.woman ? 'angel' : 'angkor', model: i, body: j.woman ? 'woman' : 'man', ...price } }); }
          else if (j.job === 'skin' || j.job === 'colors') await makeSkin({ name: j.name, quality: quality.value, diamonds: +gems.value, kind: j.job === 'skin' ? 'picture' : 'scales', colors: colorsOf(j.image), size: j.job === 'skin' ? 2 : 16, metal: .5, image: j.image, set: extra.input.checked ? { clothes: 1, pack: 1, blade: 1, hair: 1 } : {} });
          else if (j.job === 'loading') { await put('pictures/loading.png', await pngOf(cover(j.image, 1920, 1080))); await api('file_save', { name: 'pictures/loading.txt', text: 'logo=0\nfocus_x=0.5\nfocus_y=0.5\n' }); }
          else if (j.job === 'payment') await put('pictures/payment.png', await pngOf(cover(j.image, 700, 700)));
          else if (j.job === 'sky') { const i = id(), c = colorsOf(j.image); await put(`sky/${i}.png`, await pngOf(cover(j.image, 2048, 512, .5, 1))); await api('entry_save', { file: '', kind: 'sky', entry: i, fields: { name: j.name, picture: `sky/${i}.png`, main: c.main, accent: c.light, ...price } }); }
          else if (j.job === 'slide') { slides = slides || await api('slides'); const p = newName('pictures/slide-') + n + '.png'; await put(p, await pngOf(cover(j.image, 980, 675))); slides.list.push({ title: j.name, small: 'NEW', button: 'LOOK', go: 'wardrobe', picture: p, color: colorsOf(j.image).main, on: true }); if (slides.list.length > 8) { slides.list.pop(); throw new Error('There are 8 slides already'); } await api('slides_save', { list: slides.list, app: slides.app }); }
        } catch (x) { wrong++; toast(`${j.name}: ${x.message}`, true); }
      }
      place.replaceChildren(h('div.card', {}, h('h2', {}, wrong ? `Ready, but ${wrong} did not work` : 'Everything is in the game'), h('p.soft', {}, 'Press Publish now, and all players get it. Prices and dates are under Shop prices.'), h('div.foot', {}, h('a.button', { href: '#skins' }, 'Look at the skins'), h('button.main', { onclick: run(async () => publish(await api('pending'))) }, 'Publish'))));
    });
    place.replaceChildren(h('div.card', {}, h('h2', {}, `Found ${rows.length} thing${rows.length === 1 ? '' : 's'}`), h('p.soft', {}, 'Look at it, change names if you like, then add everything.'), rows.map(row), rows.some(j => j.kind === 'picture' || j.kind === 'model') && [h('br'), h('div.grid', {}, field('Grade', quality), field('Price in diamonds (0: coins)', gems)), extra], h('div.foot', {}, h('button.main', { disabled: !rows.some(j => j.kind !== 'bad'), onclick: work }, 'Add all to the game'))));
  };
  file.input.addEventListener('change', run(async () => {
    const files = []; for (const f of file.input.files) files.push(...(/\.zip$/i.test(f.name) ? await unzip(f) : [{ name: f.name, data: new Uint8Array(await f.arrayBuffer()) }]));
    if (!files.length) return; place.replaceChildren(h('div.card', {}, 'Looking inside …')); const jobs = await sortOut(files); if (!jobs.length) { place.replaceChildren(); throw new Error('Nothing for the game was inside. It needs pictures, GLB models or TXT code.'); } show(jobs);
  }));
  return [head('Upload a zip'), h('div.card', {}, h('p', {}, 'Put pictures, 3D models and skin code into one zip. Everything finds its place by itself.'), file, h('details', {}, h('summary', {}, 'What can be inside?'), h('ul', {}, [['PNG, JPG or WebP', 'becomes a skin for all guns and clothes. With loading, slide, sky or qr in its name it goes there.'], ['GLB model', 'becomes new clothes. It needs bones, and movements like idle, walk and run.'], ['TXT or JSON code', 'one [finish], [clothes], [hair], [blade], [pack], [drop] or [sky] after the other. CONTENT.md shows all words.'], ['TXT map', 'a map that was saved here or written by hand.']].map(([a, b]) => h('li', {}, h('b', {}, a), ' ', b))),
    h('p.soft', {}, 'Example of skin code:'), h('pre', {}, '[finish]\nid=ruby\nname=Ruby Scales\nquality=legendary\nprice=1500\npattern=scales\ndark=#3A0410\nmain=#B0142C\nlight=#FF8A90\nsize=20\nmetal=0.8'), h('p.soft', {}, 'Use only pictures and models that you made or that are free (CC0).'))), place];
};

api('me').then(frame).catch(login);
