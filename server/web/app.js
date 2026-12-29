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
async function api(action, body, raw) {
  const r = await fetch('/admin/api/' + action, { method: 'POST', headers: { 'x-totoyo': '1' }, body: raw || JSON.stringify(body || {}) });
  const j = await r.json().catch(() => ({ error: 'The server gave a strange answer' }));
  if (r.status === 401 && action !== 'login') { login(); throw new Error('Please log in again'); }
  if (!r.ok) throw new Error(j.error || 'Error ' + r.status);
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
    h('tbody', {}, rows.length ? rows.map((r, n) => h('tr' + (click ? '.click' : ''), { onclick: click && (() => click(n)) }, r.map((c, i) => h('td' + (heads[i][0] === '#' ? '.num' : ''), {}, c)))) : h('tr', {}, h('td.soft', { colspan: heads.length }, 'Nothing here yet')))));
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

// ------------------------------------------------------------------ frame
const PAGES = { dashboard: 'Dashboard', players: 'Players', orders: 'Top-up orders', packs: 'Diamond packs', shop: 'Shop prices', lucky: 'Lucky draw', events: 'Events', seasons: 'Seasons', skins: 'Skins & items', maps: 'Maps', files: 'Files & update', settings: 'Settings', log: 'Admins & log' };
let timer = 0;
function login() {
  clearInterval(timer);
  const name = text('', { autocomplete: 'username', required: true }), pass = h('input', { type: 'password', autocomplete: 'current-password', required: true });
  $('#app').replaceChildren(h('form.login', { onsubmit: run(async e => { e.preventDefault(); await api('login', { name: name.value, pass: pass.value }); frame(); }) },
    h('div.brand', {}, 'ToToYo ', h('b', {}, 'Admin')), field('Name', name), field('Password', pass), h('button.main', {}, 'Log in')));
  name.focus();
}
function frame() {
  $('#app').replaceChildren(h('div.shell', {}, h('nav', {}, h('div.brand', {}, 'ToToYo ', h('b', {}, 'Admin')), Object.entries(PAGES).map(([k, t]) => h('a', { href: '#' + k, id: 'nav-' + k }, t)), h('a', { href: '#', onclick: run(async e => { e.preventDefault(); await api('logout'); login(); }) }, 'Log out')), h('main', { id: 'main' })));
  go();
}
async function go() {
  clearInterval(timer);
  document.querySelectorAll('.shade').forEach(s => s.remove());
  const page = PAGES[location.hash.slice(1)] ? location.hash.slice(1) : 'dashboard';
  document.querySelectorAll('nav a').forEach(a => a.classList.toggle('on', a.id === 'nav-' + page));
  const main = $('#main');
  if (!main) return;
  try { const inside = await pages[page](); main.replaceChildren(...[inside].flat(9).filter(Boolean)); } catch (x) { main.replaceChildren(h('div.card', {}, x.message)); }
}
const head = (title, ...more) => h('div.head', {}, h('h1', {}, title), h('div.row', { style: 'flex:0 1 auto' }, more));
addEventListener('hashchange', go);

const pages = {};
// ------------------------------------------------------------------ dashboard
pages.dashboard = async () => {
  const place = h('div');
  const say = text('', { placeholder: 'Message to everybody who is online', maxlength: 90 });
  const show = async () => {
    const s = await api('stats'), y = s.system;
    const orders = $('#nav-orders'); orders.replaceChildren('Top-up orders', s.waiting ? h('span.badge', {}, s.waiting) : '');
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
  return [head('Dashboard'), place, h('div.card', {}, h('h2', {}, 'Message to all'), h('div.row', {}, say, h('button', { onclick: run(async () => { await api('say', { text: say.value }); say.value = ''; }, 'Sent') }, 'Send')))];
};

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
    h('div.card', {}, h('h2', {}, 'How to pay'), field('This text stands in the game below the code of the order', pay), h('p.soft', {}, 'For a QR code: upload it under Files as pictures/payment.png and publish. The game shows it beside this text.'), on, h('button.main', { onclick: run(() => api('cfg_save', { payText: pay.value, topup: on.input.checked }), 'Saved') }, 'Save'))];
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
  finish: { name: 'Skin for guns, clothes, cars …', fields: ['name', 'quality', 'price', 'diamonds', 'pattern', 'dark', 'main', 'light', 'size', 'metal', 'dragon', 'body', 'draw_only'] },
  clothes: { name: 'Clothes', fields: ['name', 'like', 'dress', 'main', 'accent', 'price', 'diamonds', 'power', 'line1', 'line2', 'line3', 'model', 'body'] },
  pack: { name: 'Backpack', fields: ['name', 'like', 'main', 'accent', 'price', 'diamonds'] },
  blade: { name: 'Blade', fields: ['name', 'main', 'accent', 'price', 'diamonds'] }, hair: { name: 'Hair color', fields: ['name', 'main', 'accent', 'price', 'diamonds'] }, drop: { name: 'Drop style', fields: ['name', 'main', 'accent', 'price', 'diamonds'] },
  sky: { name: 'Sky of the lobby', fields: ['name', 'picture', 'main', 'accent', 'price', 'diamonds'] },
};
const LABELS = { name: 'Name', quality: 'Grade', price: 'Price in coins (0: free)', diamonds: 'Price in diamonds (0: coins)', pattern: 'Pattern', dark: 'Dark color', main: 'Main color', light: 'Light color', accent: 'Second color', size: 'Size of the pattern', metal: 'Metal, 0 to 1', dragon: 'Dragon of light', body: 'Body', draw_only: 'Only in the Lucky Draw', like: 'Shape of', dress: 'Covered with skin', power: 'Power', line1: 'Story, line 1', line2: 'Line 2', line3: 'Line 3', model: 'Own 3D model (characters/NAME.glb)', picture: 'Picture (sky/NAME.png)' };
const SHAPES = { clothes: [['angkor', 'Man: Sun Warrior'], ['mage', 'Man: Fire Warlord'], ...['crimson', 'azure', 'jade', 'ink', 'sakura', 'gold', 'captain', 'snow', 'lotus', 'phoenix'].map(i => [i, 'Man: ' + i]), ['angel', 'Woman: Snow Angel'], ['firemage', 'Woman: Fire Mage']], pack: ['dragon', 'ranger', 'frost', 'volt', 'amethyst', 'bunny', 'panda', 'cat'] };
pages.skins = async () => {
  const [r, shop] = await Promise.all([api('entries'), api('shop')]), list = r.list.filter(e => THINGS[e.kind]);
  const edit = (e, fresh) => {
    const t = THINGS[e.kind], v = e.fields, id = text(v.id, { maxlength: 24, disabled: !fresh, placeholder: 'small letters and numbers' }), inputs = {};
    const make = k => {
      if (['dark', 'main', 'light', 'accent'].includes(k)) return h('input', { type: 'color', value: /^#[0-9a-f]{6}$/i.test(v[k] || '') ? v[k] : { dark: '#101828', main: '#8060c0', light: '#ffe8a0', accent: '#ffc040' }[k] });
      if (k === 'quality') return select(v[k] || 'epic', GRADES.map(g => [g.toLowerCase(), g]));
      if (k === 'pattern') return select(v[k] || 'scales', ['paint', 'camo', 'tiger', 'scales', 'carbon', 'metal', 'marble', 'galaxy', 'lava', 'circuit', 'petals', 'ice']);
      if (k === 'like') return select(v[k], SHAPES[e.kind]);
      if (k === 'dress') return select(v[k] || '', [['', 'nothing'], ...shop.list.filter(i => i.key.startsWith('finish/')).map(i => [i.key.slice(7), i.name])]);
      if (k === 'body') return e.kind === 'clothes' ? select(v[k] || '', [['', 'as the shape'], 'man', 'woman']) : select(v[k] || '', [['', 'normal'], ['1', 'QBZ Moon Lotus'], ['2', 'AK-47 Golden Naga']]);
      if (['dragon', 'draw_only'].includes(k)) return select(v[k] || '', [['', 'no'], ['1', 'yes']]);
      if (['price', 'diamonds', 'size', 'metal'].includes(k)) return num(v[k] ?? { price: 500, size: 12, metal: 0.5 }[k] ?? 0, { step: k === 'metal' ? '0.05' : '1' });
      return text(v[k], { maxlength: k === 'name' ? 24 : 32 });
    };
    for (const k of t.fields) inputs[k] = make(k);
    const b = box(fresh ? 'New: ' + t.name : v.name, h('div.grid', {}, field('ID, never change it later', id), t.fields.map(k => field(LABELS[k], inputs[k]))), [!fresh && h('button.red', { onclick: run(async () => { if (!confirm('Delete it? Players who have it do not see it any more.')) return; await api('entry_delete', { file: e.file, kind: e.kind, entry: v.id }); b.close(); go(); }) }, 'Delete'), h('button.main', { onclick: run(async () => { const fields = {}; for (const k of t.fields) if (inputs[k].value !== '' && !(k === 'diamonds' && +inputs[k].value === 0)) fields[k] = inputs[k].value; await api('entry_save', { file: e.file || '', kind: e.kind, entry: id.value, fields }); b.close(); go(); }, 'Saved. Publish it under Files & update.') }, 'Save')]);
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
    }, 'Saved. Publish it under Files & update.');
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

api('me').then(frame).catch(login);
