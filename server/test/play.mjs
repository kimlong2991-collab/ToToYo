// Plays with a running server like phones and an admin do. Node 22 or newer:
//   node test/play.mjs http://127.0.0.1:7788 KEY      (the key comes from: totoyo-server login)
import { createHash } from 'node:crypto';
const [base, loginKey] = process.argv.slice(2);
let bad = 0;
const check = (what, ok) => { if (!ok) { bad++; console.log('FAILED: ' + what); } };
const sleep = ms => new Promise(r => setTimeout(r, ms));
// Gives the server time to answer. A busy computer, like the ones of GitHub, gets more of it.
const patience = process.env.CI ? 5 : 1, settle = ms => sleep(ms * patience);

class Phone {
  constructor() {
    this.got = []; this.waiting = []; this.last = {};
    this.frames = [];
    this.ws = new WebSocket(base.replace('http', 'ws') + '/ws');
    this.ws.binaryType = 'arraybuffer';
    this.open = new Promise((ok, no) => { this.ws.onopen = ok; this.ws.onerror = no; });
    this.closed = new Promise(ok => { this.ws.onclose = ok; });
    this.ws.onmessage = e => {
      if (typeof e.data !== 'string') { this.frames.push(new Uint8Array(e.data)); return; }
      const m = JSON.parse(e.data); this.last[m.t] = m; this.got.push(m);
      this.waiting = this.waiting.filter(w => !w(m));
    };
  }
  send(t, more = {}) { this.ws.send(JSON.stringify({ t, ...more })); }
  // The next message of one of these kinds.
  next(...kinds) {
    const from = new Error().stack; // where this was asked
    return new Promise((ok, no) => {
      const timer = setTimeout(() => no(new Error('no ' + kinds + ' ' + from)), 6000 * patience);
      this.waiting.push(m => kinds.includes(m.t) && (clearTimeout(timer), ok(m), true));
    });
  }
  ask(t, more, ...kinds) { const p = this.next(...kinds); this.send(t, more); return p; }
}
const phone = async () => { const p = new Phone(); await p.open; return p; };
let cookie = '';
const admin = async (action, body = {}) => {
  const r = await fetch(base + '/admin/api/' + action, { method: 'POST', headers: { 'x-totoyo': '1', cookie }, body: JSON.stringify(body) });
  if (r.headers.get('set-cookie')) cookie = r.headers.get('set-cookie').split(';')[0];
  return { code: r.status, ...(await r.json().catch(() => ({}))) };
};
const tag = Math.random().toString(36).slice(2, 7);
const A = 'Anna' + tag, B = 'Boran' + tag;

const a = await phone();
await settle(100);
check('settings come first', a.got[0]?.t === 'hi' && a.got[1]?.t === 'cfg' && a.last.cfg.packs.length > 3 && a.last.cfg.season.number >= 1);
check('money needs a login', (await a.ask('buy', { key: 'finish/gold' }, 'no')).why.includes('log in'));
for (const [name, ok] of [['ab', false], ['admin', false], ['1abc', false], ['a b c', false], ['x'.repeat(17), false], [A, true]]) {
  check('name ' + name, (await a.ask('check', { name }, 'check')).ok === ok);
}
check('weak password', (await a.ask('register', { name: A, pass: '12345678' }, 'no')).why.includes('easy'));
const hello = await a.ask('register', { name: A, pass: 'my-long-pass' }, 'in', 'no');
check('register', hello.t === 'in' && hello.token.length === 64);
await settle(100);
check('start money', a.last.me.coins === 1000 && a.last.me.diamonds === 100);
check('name is used now', !(await a.ask('check', { name: A.toUpperCase() }, 'check')).ok);
const b = await phone();
check('same name in other letters', (await b.ask('register', { name: A.toUpperCase(), pass: 'my-long-pass' }, 'in', 'no')).why.includes('used'));
await b.ask('register', { name: B, pass: 'other-long-pass' }, 'in');
await settle(100);
const [ida, idb] = [a.last.me.id, b.last.me.id];
check('numbers', ida >= 1e7 && ida !== idb);

// Friends and party.
{ const lost = await phone(); await sleep(50); const n = await lost.ask('friends', {}, 'no'); check('a phone that is not logged in is told so', n.for === 'session' && n.why === 'Please log in first.'); lost.ws.close(); }
check('nobody', (await a.ask('add', { who: 'nobody_here' }, 'no')).why.includes('no such'));
check('myself', (await a.ask('add', { who: A }, 'no')).why.includes('you'));
await a.ask('add', { who: String(idb) }, 'say'); await settle(50);
check('request arrives', b.last.friends.asks[0]?.id === ida);
await b.ask('accept', { id: ida }, 'friends');
await settle(50);
check('friends', a.last.friends.list[0].name === B && a.last.friends.list[0].on === 1 && a.last.friends.max === 300);
b.send('start'); await settle(50);
check('friend is in a match', a.last.friend.who.on === 2);
b.send('lobby');
await Promise.all([b.next('invited'), a.ask('invite', { id: idb }, 'say')]);
await b.ask('join', { id: ida }, 'party');
await settle(50);
check('party', a.last.party.list.length === 2 && a.last.party.leader === ida);
b.send('look', { look: 'body=1\nwarrior=1\nwear=outfit/angkor\nskin=gun/2:jungle\nskin=gun/3:jungle\nhold=3\n' }); await settle(120);
check('friends see the weapon in the hands', a.last.party.list.find(p => p.id === idb).look === 'body=1\nwarrior=1\nwear=outfit/angkor\nskin=gun/3:jungle\nhold=3\n');
b.send('look', { look: 'body=1\nwarrior=1\nwear=outfit/angkor\nwear=ride/turtle\ncharm=none\n' }); await settle(120);
check('friends see the clothes', a.last.party.list.find(p => p.id === idb).look === 'body=1\nwarrior=1\nwear=outfit/angkor\n' && !JSON.stringify(a.last.friends).includes('wear='));
check('no second use of an invitation', (await b.ask('join', { id: ida }, 'no')).t === 'no');
await a.ask('leave', {}, 'party'); await settle(60);
check('party ends', b.last.party.list.length === 0);

// Shop: only at the real price.
check('cheating price', (await a.ask('buy', { key: 'hair/silver', p: 1, d: 0 }, 'no')).why.includes('price'));
check('buy', (await a.ask('buy', { key: 'hair/silver', p: 300, d: 0 }, 'bought', 'no')).t === 'bought' && a.last.me.coins === 700);
check('twice', (await a.ask('buy', { key: 'hair/silver', p: 300, d: 0 }, 'no')).why.includes('already'));
check('only in the draw', (await a.ask('buy', { key: 'finish/redlight', p: 4000, d: 0 }, 'no')).why.includes('not for sale'));
check('too expensive', (await a.ask('buy', { key: 'outfit/sunking', p: 6000, d: 600 }, 'no')).why.includes('enough'));
// Draws.
const w = await a.ask('draw', { count: 1, gems: false, free: true }, 'wins', 'no');
check('free draw', w.t === 'wins' && w.list.length === 1 && a.last.me.coins >= 700);
check('free only once', (await a.ask('draw', { count: 1, free: true }, 'no')).why.includes('free'));
check('odd number', (await a.ask('draw', { count: 7 }, 'no')).t === 'no');
check('diamond draw', (await a.ask('draw', { count: 1, gems: true }, 'wins', 'no')).t === 'wins' && a.last.me.diamonds === 60);
// Gift.
check('gift', (await a.ask('gift', {}, 'gift', 'no')).diamonds === 5 && (await a.ask('gift', {}, 'gift', 'no')).t === 'no');
// Matches: nothing impossible.
const match = { rank: 1, teams: 32, kills: 20, won: true, bots: 1 };
check('no match without a start', (await a.ask('match', match, 'result', 'no')).t === 'no');
a.send('start');
check('too good', (await a.ask('match', match, 'result', 'no')).t === 'no');
a.send('start');
const before = a.last.me.coins;
const r = await a.ask('match', { rank: 32, teams: 32, kills: 0, won: false, bots: 1 }, 'result', 'no');
check('a lost match', r.t === 'result' && r.coins === 20 && r.titles[0] === 0 && a.last.me.coins === before + 20);

// A match of two, with bots of the first one.
{
  const find = { v: 1, team: 1, map: 'lighthouse', sum: 'abc', wears: 'angkor' };
  check('old app', (await a.ask('find', { ...find, v: 0 }, 'no')).why.includes('update'));
  const ra = await a.ask('find', find, 'room', 'no');
  check('room', ra.t === 'room' && ra.slot === ra.host && ra.who.length === 1 && ra.time < 0);
  const heard = a.next('room');
  const rb = await b.ask('find', find, 'room', 'no');
  check('same room', rb.id === ra.id && rb.seed === ra.seed && rb.who.length === 2 && rb.slot !== ra.slot && (await heard).who.length === 2);
  const event = (p, kind) => p.frames.filter(f => f[0] === 2 && f[1] === kind);
  const until = async f => { for (let i = 0; i < 60 * patience && !f(); i++) await sleep(50); return f(); };
  const state = (slot, x) => { const r = new Uint8Array(21); r[0] = slot; r[1] = 3; new DataView(r.buffer).setInt16(6, x * 32, true); return r; };
  const states = (...l) => { const m = new Uint8Array(2 + l.length * 21); m[0] = 1; m[1] = l.length; l.forEach((r, i) => m.set(r, 2 + i * 21)); return m; };
  a.ws.send(new Uint8Array([2, 10])); b.ws.send(new Uint8Array([2, 10]));
  check('both are ready, so it begins', await until(() => event(a, 20).length && event(b, 20).length));
  const bots = [...Array(32).keys()].filter(i => i !== ra.slot && i !== rb.slot);
  a.ws.send(states(state(ra.slot, 5), ...bots.map(i => state(i, i))));
  b.ws.send(states(state(rb.slot, 9)));
  check('places arrive', await until(() => b.frames.some(f => f[0] === 1 && f[5] >= 20) && a.frames.some(f => f[0] === 1 && f[5] === 1 && f[6] === rb.slot)));
  a.ws.send(new Uint8Array([2, 3, ra.slot, rb.slot, 160, 0, 0, 1, 0, 0, 0, 0, 0, 0]));
  check('hit arrives', await until(() => event(b, 3).length === 1));
  // Messages, voices and dances.
  const bytes = (head, text) => new Uint8Array([...head, ...new TextEncoder().encode(text)]);
  a.ws.send(bytes([2, 12, 1], 'hello all')); a.ws.send(bytes([2, 12, 0], 'my team only')); a.ws.send(bytes([2, 11, ra.slot, 3], ''));
  const sound = new Uint8Array(486); sound[0] = 3; sound[1] = 1; sound[2] = 5; a.ws.send(sound);
  check('message, voice and dance arrive', await until(() => event(b, 12).length === 1 && event(b, 11).length === 1 && b.frames.some(f => f[0] === 3)));
  const said = event(b, 12)[0], voice = b.frames.find(f => f[0] === 3);
  check('who said it', said[2] === 1 && said[3] === ra.slot && new TextDecoder().decode(said.slice(4)) === 'hello all' && voice[2] === ra.slot && voice[3] === 5 && voice.length === 487);
  const over = b.next('result');
  b.ws.send(new Uint8Array([2, 4, rb.slot, ra.slot, 1, 0]));
  const lost = await over;
  check('second one gets its points', lost.place < 5 && lost.win === 0);
  check('knockout arrives', await until(() => event(a, 4).some(f => f[2] === rb.slot && f[3] === ra.slot)));
  const won = a.next('result');
  for (const i of bots) a.ws.send(new Uint8Array([2, 4, i, ra.slot, 1, 0]));
  const r = await won;
  check('the winner', r.win === 20 && r.kills === 50 && event(a, 19)[0][2] === ra.slot);
  check('no second report', (await a.ask('match', { rank: 1, teams: 32, kills: 31, won: true, bots: 0 }, 'no', 'result')).t === 'no');
  a.send('lobby'); b.send('lobby'); await settle(200);
  // The party plays in one team, and only its leader starts.
  await b.ask('invite', { id: ida }, 'say'); await a.ask('join', { id: idb }, 'party'); await settle(50);
  check('only the leader', (await a.ask('find', { ...find, team: 2 }, 'no')).why.includes('leader'));
  check('too small', (await b.ask('find', find, 'no')).why.includes('Duo'));
  const both = a.next('room');
  const t = await b.ask('find', { ...find, team: 2 }, 'room');
  check('one team', (await both).id === t.id && a.last.room.slot >> 1 === b.last.room.slot >> 1);
  // Knocked down, helped, out, and paid together.
  const sa = a.last.room.slot, sb = b.last.room.slot, host = a.last.room.host === sa ? a : b, rest = [...Array(32).keys()].filter(i => i !== sa && i !== sb);
  a.frames = []; b.frames = []; a.ws.send(new Uint8Array([2, 10])); b.ws.send(new Uint8Array([2, 10]));
  await until(() => event(a, 20).length && event(b, 20).length);
  // Phones tell all the time where everybody is. Without that the server gives the bots to another phone.
  const tell = () => { a.ws.send(states(state(sa, 5), ...(host === a ? rest.map(i => state(i, i)) : []))); b.ws.send(states(state(sb, 6), ...(host === b ? rest.map(i => state(i, i)) : []))); };
  tell(); const telling = setInterval(tell, 200); await settle(150);
  const foe = rest.find(i => i >> 1 !== sa >> 1);
  host.ws.send(new Uint8Array([2, 3, foe, sa, 40, 0, 0, 1, 0, 0, 0, 0, 0, 0])); await settle(60); a.ws.send(new Uint8Array([2, 14, sa, foe, 1, 0]));
  check('knocked down, not out', await until(() => event(b, 14).length === 1) && event(b, 14)[0][2] === sa && !event(b, 4).length);
  const began = performance.now(); b.ws.send(new Uint8Array([2, 15, sa, sb, 1]));
  check('help begins', await until(() => event(a, 15).some(f => f[4] === 1)));
  for (let i = 0; i < 120 * patience && !event(a, 16).length; i++) await sleep(50);
  check('stands again after five seconds', event(a, 16).length === 1 && performance.now() - began > 4700);
  const heardSoFar = a.got.length; a.ws.send(new Uint8Array([2, 4, sa, foe, 1, 0])); await settle(300);
  check('no points while the friend fights', !a.got.slice(heardSoFar).some(m => m.t === 'result'));
  const last = [a.next('last'), b.next('last')]; for (const i of rest) host.ws.send(new Uint8Array([2, 4, i, 255, 0, 0]));
  const [la] = await Promise.all(last); clearInterval(telling); const pay = a.last.result;
  check('friend wins, so both win', pay.rank === 1 && pay.win === 20 && b.last.result.rank === 1 && pay.team.length === 2 && pay.team.every(p => p.a >= p.b && [ida, idb].includes(p.id)));
  check('last match', la.rank === 1 && la.list.length === 1 && la.list[0].id === idb && la.list[0].mate);
  // Blocked: no friend, no request, no message.
  a.frames = []; await a.ask('block', { id: idb }, 'say'); await settle(50); b.ws.send(bytes([2, 12, 0], 'hello')); await settle(200);
  check('blocked', !event(a, 12).length && !a.last.friends.list.length && !b.last.friends.list.length && a.last.friends.blocked[0].id === idb);
  check('no request from there', (await b.ask('add', { who: String(ida) }, 'no', 'say')).t === 'no' && (await a.ask('add', { who: String(idb) }, 'no', 'say')).why.includes('Unblock'));
  await a.ask('unblock', { id: idb }, 'say'); b.ws.send(bytes([2, 12, 0], 'hello')); check('heard again', await until(() => event(a, 12).length === 1));
  await a.ask('add', { who: String(idb) }, 'say'); await b.ask('accept', { id: ida }, 'friends');
  a.send('lobby'); b.send('lobby'); await settle(200);
  await a.ask('leave', {}, 'party');
  const c = await phone();
  await c.ask('register', { name: 'Chan' + tag, pass: 'third-long-pass' }, 'in');
  const list = (await c.ask('suggest', {}, 'suggest')).list;
  check('suggestions', list.some(p => p.id === ida) && list.some(p => p.id === idb) && !(await a.ask('suggest', {}, 'suggest')).list.some(p => p.id === idb || p.id === ida));
  c.ws.close();
}

// The admin.
check('admin needs the sign', (await fetch(base + '/admin/api/stats', { method: 'POST', body: '{}' })).status === 403);
check('admin needs a login', (await admin('stats')).code === 401);
check('wrong key', (await admin('login_link', { key: 'x' })).code === 400);
check('login', (await admin('login_link', { key: loginKey })).code === 200);
const stats = await admin('stats');
check('numbers of the server', stats.online === 2 && stats.users >= 2 && stats.system.memory > 0);
const gems = a.last.me.diamonds;
await Promise.all([a.next('me'), admin('user_money', { id: ida, diamonds: 900, coins: 0, why: 'test' })]);
check('diamonds from the admin', a.last.me.diamonds === gems + 900);
await Promise.all([a.next('cfg'), admin('item_save', { keys: ['outfit/sunking'], diamonds: 300 })]);
check('new price', a.last.cfg.shop.find(i => i.k === 'outfit/sunking').d === 300);
// A lucky draw above can give this outfit by chance. Take it away, so it can be bought.
await Promise.all([a.next('me'), admin('user_item', { id: ida, key: 'outfit/sunking', take: true })]);
await Promise.all([a.next('cfg'), admin('event_save', { title: 'Half price', kind: 'sale', value: 50 })]);
check('sale', a.last.cfg.shop.find(i => i.k === 'outfit/sunking').d === 150 && a.last.cfg.events[0].title === 'Half price');
check('buy in the sale', (await a.ask('buy', { key: 'outfit/sunking', p: 6000, d: 150 }, 'bought', 'no')).t === 'bought');
const events = await admin('events');
await Promise.all([a.next('cfg'), admin('event_save', { id: events.list[0].id, until: Date.now() - 1000 })]);
check('the sale is over', a.last.cfg.events.length === 0);
await Promise.all([a.next('cfg'), admin('item_save', { keys: ['outfit/voidmage'], on: false })]);
check('switched off', !a.last.cfg.shop.find(i => i.k === 'outfit/voidmage').on && (await a.ask('buy', { key: 'outfit/voidmage', p: 6000, d: 600 }, 'no')).t === 'no');
await admin('item_save', { keys: ['outfit/voidmage', 'outfit/sunking'], reset: true });
await admin('event_save', { title: 'Hello', kind: 'gift', coins: 50, diamonds: 7 });
await settle(100);
const gift = a.last.cfg.events[0];
check('event gift', (await a.ask('claim', { event: gift.id }, 'gift', 'no')).diamonds === 7 && (await a.ask('claim', { event: gift.id }, 'gift', 'no')).t === 'no');
await admin('event_delete', { id: gift.id });
check('bad chances', (await admin('cfg_save', { lucky0: { chances: [1, 2, 3, 4], one: 1, ten: 1, sure: 1 } })).code === 400);
// Top-up.
const pack = a.last.cfg.packs[0];
const order = await a.ask('order', { pack: pack.id }, 'order', 'no');
check('order', /^[A-Z2-9]{8}$/.test(order.code) && a.last.orders.list[0].state === 'waiting');
const had = a.last.me.diamonds;
await Promise.all([a.next('say'), admin('order_close', { id: order.code, paid: true })]);
check('paid', a.last.me.diamonds === had + pack.diamonds + pack.bonus && (await admin('order_close', { id: order.code, paid: true })).code === 400);
// The wheel and the boxes: price, free turn, chances, and only what is inside comes out.
const chests = await admin('chests'), wheel = chests.wheel;
await admin('user_money', { id: ida, coins: 100000, diamonds: 1000, why: 'test' });
await settle(100);
await admin('wheel_save', { ...wheel, one: 200, money: 'coins', free: true, on: true, prizes: [{ k: 'coins', n: 7, w: 1 }, { k: 'diamonds', n: 3, w: 1 }, { k: 'coins', n: 9, w: 1 }, { k: 'hair/flame', n: 0, w: 97 }] });
await settle(100);
check('phones know the wheel', a.last.cfg.wheel.on && a.last.cfg.wheel.prizes.length === 4 && a.last.cfg.wheel.prizes[3].w === 97);
const turn = await a.ask('spin', { free: true, price: 0 }, 'wins', 'no');
check('free turn', turn.t === 'wins' && turn.list[0].k === a.last.cfg.wheel.prizes[turn.slot].k);
check('free turn only once', (await a.ask('spin', { free: true, price: 0 }, 'wins', 'no')).why.includes('used'));
check('wheel at an old price', (await a.ask('spin', { price: 1 }, 'wins', 'no')).why.includes('price'));
const slots = [0, 0, 0, 0];
for (let i = 0; i < 30; i++) { const w2 = await a.ask('spin', { price: 200 }, 'wins', 'no'); if (w2.t !== 'wins') { check('spin ' + w2.why, w2.why.includes('slow') || w2.why.includes('fast')); break; } slots[w2.slot]++; await sleep(20); }
check('the likely prize comes most', slots[3] >= 20);
check('wheel needs 4 prizes', (await admin('wheel_save', { ...wheel, prizes: wheel.prizes.slice(0, 3) })).code === 400);
check('wheel needs real things', (await admin('wheel_save', { ...wheel, prizes: [...wheel.prizes.slice(0, 4), { k: 'finish/nothing', n: 0, w: 5 }] })).code === 400);
await admin('wheel_save', { ...wheel, on: false }); await settle(50);
check('closed wheel', (await a.ask('spin', { price: 200 }, 'wins', 'no')).t === 'no');
await admin('wheel_save', wheel);
const chest = { name: 'Test ' + tag, color: '#112233', one: 5, money: 'diamonds', on: true, prizes: [{ k: 'coins', n: 11, w: 1 }, { k: 'coins', n: 12, w: 1 }] };
check('box saved', (await admin('box_save', chest)).code === 200);
await settle(100);
const mine = a.last.cfg.boxes.find(b => b.name === chest.name), gemsBefore = a.last.me.diamonds, coinsBefore = a.last.me.coins;
const opened = await a.ask('box', { id: mine.id, price: 5 }, 'wins', 'no');
await settle(50);
check('box opened', opened.t === 'wins' && [11, 12].includes(opened.list[0].c) && a.last.me.diamonds === gemsBefore - 5 && a.last.me.coins === coinsBefore + opened.list[0].c);
check('unknown box', (await a.ask('box', { id: 'nope', price: 5 }, 'wins', 'no')).t === 'no');
check('box color is a color', (await admin('box_save', { ...mine, color: 'red;}' })).code === 200 && (await admin('chests')).boxes.find(b => b.id === mine.id).color === '#e8a030');
// The look of a box: only what is known and what is there.
const dressed = await admin('box_save', { ...mine, color: '#112233', style: { box: 'naga', open: 'dragon', layers: ['coins', 'bombs', 'rings'], time: 99, evil: 1 } }), dress = (await admin('chests')).boxes.find(b => b.id === mine.id).style;
check('look of a box', dressed.code === 200 && dress.box === 'naga' && dress.open === 'dragon' && dress.layers.join() === 'rings,coins' && dress.time === 8 && !('evil' in dress));
check('box without its picture', (await admin('box_save', { ...mine, style: { picture: 'pictures/none.png' } })).code === 400);
check('slide without its effect', (await admin('slides_save', { list: [{ title: 'x', effect: 'none' }], app: true })).code === 400);
check('box deleted', (await admin('box_delete', { id: mine.id })).code === 200);
// Slides.
const slidesBefore = await admin('slides');
check('slide without its picture', (await admin('slides_save', { list: [{ title: 'x', picture: 'pictures/none.png' }], app: true })).code === 400);
check('slide', (await admin('slides_save', { list: [{ title: 'Test', go: 'wheel', color: '#123456', on: true }], app: false })).code === 200);
await settle(100);
check('phones know the slide', a.last.cfg.slides.length === 1 && a.last.cfg.slides[0].go === 'wheel' && a.last.cfg.appSlides === false);
await admin('slides_save', { list: slidesBefore.list, app: true });
// Ads at the start.
const ad = { title: 'New skin', item: 'outfit/voidmage', go: 'wheel', color: '#123456', on: true, motion: 'flip', every: 'once', wind: 9, layers: ['snow', 'bombs'], id: '../x', evil: 1 }, saveAds = (list, app = true) => admin('ads_save', { list, app });
check('ad with nothing in it', (await saveAds([{ title: 'x' }])).code === 400);
check('ad without its picture', (await saveAds([{ ...ad, figure: 'pictures/none.png' }])).code === 400);
check('ad without its effect', (await saveAds([{ ...ad, effect: 'none' }])).code === 400);
check('ads', (await saveAds([ad, { ...ad, id: 'one', from: 1, until: 2 }, { ...ad, id: 'one', wind: -1, motion: 'x', every: 'x', color: 'red;}' }, ad, ad, ad, ad], false)).code === 200);
await settle(100);
const ads = a.last.cfg.ads;
check('phones know the ads that run now', ads.length === 4 && a.last.cfg.appAds === false && ads[0].wind === 1 && ads[0].layers.join() === 'snow' && ads[0].motion === 'flip' && ads[0].every === 'once' && !('evil' in ads[0]));
check('every ad has its own simple name', new Set(ads.map(x => x.id)).size === 4 && ads.every(x => /^[a-z0-9]{1,20}$/i.test(x.id)) && ads[1].wind === 0 && ads[1].motion === 'rise' && ads[1].every === 'day' && ads[1].color === '#e8a030');
const adsAgain = (await admin('ads')).list; await saveAds(adsAgain);
check('an ad keeps its name', (await admin('ads')).list.map(x => x.id).join() === adsAgain.map(x => x.id).join());
await saveAds([]);
// Content.
check('odd file names', (await admin('file_save', { name: '../x.txt', text: 'x' })).code === 400);
check('new skin', (await admin('entry_save', { kind: 'finish', entry: 'testskin' + tag, fields: { name: 'Test', quality: 'epic', pattern: 'camo', price: '10' } })).code === 200);
const pub = await admin('publish', { title: 'Test', news: ['One'] });
check('publish', pub.revision > 100000);
const list = await (await fetch(base + '/content/content-1.txt')).text();
const [, sum, size] = list.match(/file=(\w+) (\d+) catalog-admin\.txt/);
const whole = await (await fetch(`${base}/content/files/${sum}.bin`)).text();
const rest = await fetch(`${base}/content/files/${sum}.bin`, { headers: { range: 'bytes=5-' } });
check('download', whole.length === +size && rest.status === 206 && (await rest.text()) === whole.slice(5));
await admin('entry_delete', { file: 'catalog-admin.txt', kind: 'finish', entry: 'testskin' + tag });
// A new version of the app: a small file that is signed like an APK.
const le = (n, bytes) => { const b = Buffer.alloc(bytes); b.writeUIntLE(n, 0, Math.min(bytes, 6)); return b; }, long = b => Buffer.concat([le(b.length, 4), b]);
const apkOf = (key, inside) => {
  const value = long(long(long(Buffer.concat([long(long(Buffer.from('digest'))), long(long(Buffer.from(key))), long(Buffer.alloc(0))])))), pairs = Buffer.concat([le(value.length + 4, 8), le(0x7109871a, 4), value]), size = le(pairs.length + 24, 8);
  const all = Buffer.concat([Buffer.from('PK\x03\x04'), Buffer.from(inside), size, pairs, size, Buffer.from('APK Sig Block 42')]);
  return Buffer.concat([all, Buffer.from('PK\x05\x06'), Buffer.alloc(12), le(all.length, 4), Buffer.alloc(2)]);
};
const sendApk = (code, data, more = '') => fetch(`${base}/admin/api/app_upload?package=com.totoyo.test${tag}&code=${code}&name=9.9.${code}${more}`, { method: 'POST', headers: { 'x-totoyo': '1', cookie }, body: data }).then(r => r.status);
const app = 'com.totoyo.test' + tag, phoneSees = () => fetch(`${base}/app/${app}.txt`);
check('app needs an admin', (await fetch(`${base}/admin/api/app_upload?package=${app}&code=1`, { method: 'POST', headers: { 'x-totoyo': '1' }, body: 'x' })).status === 401);
check('app without a signature', (await sendApk(5, Buffer.from('PK\x03\x04 nothing'))) === 400);
const apk = apkOf('key one', 'version five ' + tag);
check('app upload', (await sendApk(5, apk)) === 200 && (await phoneSees()).status === 404);
check('app goes out', (await admin('app_save', { package: app, on: true, must: false, news: ['Faster', 'New island'] })).code === 200);
const about = await (await phoneSees()).text(), appSum = about.match(/^sum=(\w{64})$/m)[1];
check('app facts', about.includes('code=5\n') && about.includes(`size=${apk.length}\n`) && about.includes('oldest=0\n') && about.includes('news=New island\n'));
const appFile = await fetch(`${base}/app/${appSum}.apk`), appRest = await fetch(`${base}/app/${appSum}.apk`, { headers: { range: 'bytes=9-' } });
check('app download', Buffer.from(await appFile.arrayBuffer()).equals(apk) && appRest.status === 206 && Buffer.from(await appRest.arrayBuffer()).equals(apk.subarray(9)));
check('app with another key', (await sendApk(6, apkOf('key two', 'x'))) === 400 && (await sendApk(4, apkOf('key one', 'x'))) === 400 && (await (await phoneSees()).text()) === about);
check('app list is closed', (await fetch(`${base}/app/apps.json`)).status === 404 && (await fetch(`${base}/app/..%2Fapps.json`)).status === 404);
await admin('app_delete', { package: app });
check('app is gone', (await phoneSees()).status === 404 && (await fetch(`${base}/app/${appSum}.apk`)).status === 404);
// Effects that are code.
const code = text => admin('effect_check', { text }), PAINT = 'size=128\n--- paint\nvec4 paint(vec2 p, float t, float k) { return vec4(cMain * noise(p * 4.0 + t), k); }\n';
check('effect is weighed', (await code(PAINT)).paint > 0);
for (const evil of ['while (true) { }', 'for (int i = 0; i < 9; i++) { i = 0; }', 'discard;', 'for (int a = 0; a < 64; a++) { for (int b = 0; b < 64; b++) { p += sin(p); } }']) check('effect is refused: ' + evil, (await code(`--- paint\nvec4 paint(vec2 p, float t, float k) { ${evil} return vec4(1.0); }`)).code === 400);
check('effect by a side door', (await admin('file_save', { name: 'effects/evil.txt', text: '--- paint\nvec4 paint(vec2 p, float t, float k) { while (true) { } }' })).code === 400);
check('effect is kept', (await admin('effect_save', { id: 'fx' + tag, text: PAINT })).code === 200 && (await admin('effects')).list.some(e => e.id === 'fx' + tag));
const wheelOld = (await admin('chests')).wheel, styled = { ...wheelOld, style: { shape: 'petals', motion: 'bounce', seconds: 99, rim: '#123456', hub: 'red', back: 'fx' + tag, box: '<b>' } };
check('wheel with a look', (await admin('wheel_save', styled)).code === 200); await settle(100);
const lookNow = a.last.cfg.wheel.style;
check('look on the phone', lookNow.shape === 'petals' && lookNow.seconds === 12 && lookNow.back === 'fx' + tag && !lookNow.hub && !lookNow.box);
check('effect in use stays', (await admin('effect_delete', { id: 'fx' + tag })).code === 400 && (await admin('wheel_save', { ...wheelOld, style: { back: 'nothere' } })).code === 400);
await admin('wheel_save', { ...wheelOld, style: {} }); check('effect is gone', (await admin('effect_delete', { id: 'fx' + tag })).code === 200);
// Anti-cheat: skins that are not owned, a changed app, a clock that runs too fast.
const points = async id => (await admin('guard')).list.find(p => p.id === id);
// The draws above give random things, so take some that this player did not win.
const have = new Set(a.last.me.owned), missing = (shelf, names) => names.find(n => !have.has(`${shelf}/${n}`));
const [cloth, paint, charm] = [missing('outfit', ['gold', 'sunking', 'voidmage']), missing('finish', ['galaxy', 'lava', 'dragon']), missing('charm', ['moon', 'lotus'])];
if (process.env.SHOW) console.log('owned:', [...have].join(' '));
a.send('look', { look: `body=0\nwear=outfit/${cloth}\nwear=outfit/snow\nskin=rifle:${paint}\nskin=pistol:jungle\ncharm=${charm}\ncharm=star\n` }); a.send('wears', { wears: cloth }); await settle(150);
const suspect = await points(ida); check('skin that is not owned', suspect?.list.some(x => x.kind === 'skin'));
const question = a.got.find(m => m.t === 'hi').nonce, sha = t => createHash('sha256').update(t).digest('hex'), proof = (key, bits) => sha(`${question}|${key}|${bits}|ToToYo guard 1`);
a.send('app', { key: 'ab', bits: 0, proof: 'nonsense' }); await settle(100); check('app with a wrong answer', (await points(ida)).list.some(x => x.kind === 'app'));
check('rules', (await admin('guard_save', { auto: 'ban', app: 'block', days: 3, keys: ['AB:'.repeat(31) + 'AB'] })).code === 200 && (await admin('guard_save', { auto: 'x', app: 'block', days: 3 })).code === 400);
const door = await phone(); const shut = await door.ask('login', { name: B, pass: 'other-long-pass' }, 'in', 'no', 'out'); check('old app stays outside', shut.t === 'no' && shut.why.includes('too old')); door.ws.close();
const real = await phone(); await settle(50); const q2 = real.got.find(m => m.t === 'hi').nonce, key2 = 'ab'.repeat(32); real.send('app', { key: key2, bits: 0, proof: sha(`${q2}|${key2}|0|ToToYo guard 1`) });
const tool = await phone(); await settle(50); const q3 = tool.got.find(m => m.t === 'hi').nonce; tool.send('app', { key: key2, bits: 4, proof: sha(`${q3}|${key2}|4|ToToYo guard 1`) });
const apple = await phone(); await settle(50); const q4 = apple.got.find(m => m.t === 'hi').nonce; apple.send('app', { key: 'ios', bits: 0, proof: sha(`${q4}|ios|0|ToToYo guard 1`) });
await admin('guard_save', { auto: 'ban', app: 'block', ios: false, days: 3, keys: ['AB:'.repeat(31) + 'AB'] }); check('closed for iPhones', (await admin('guard')).rules.ios === false && (await apple.ask('login', { name: B, pass: 'other-long-pass' }, 'in', 'no')).why?.includes('closed for iPhones'));
await admin('guard_save', { auto: 'ban', app: 'block', ios: true, days: 3, keys: ['AB:'.repeat(31) + 'AB'] });
const fruit = await apple.ask('register', { name: 'Ios' + tag, pass: 'other-long-pass' }, 'in', 'no'); await settle(100); check('iPhones come in', fruit.t === 'in' && !(await points(apple.last.me?.id))); apple.ws.close();
check('app with a cheat tool', (await tool.ask('login', { name: B, pass: 'other-long-pass' }, 'in', 'no')).t === 'no'); tool.ws.close();
await admin('guard_save', { auto: 'kick', app: 'note', days: 7, keys: [] });
await admin('guard_clear', { id: ida }); check('points are gone', !(await points(ida))); real.ws.close();
// Ban, new login, second phone.
const c = await phone();
const [gone, back] = await Promise.all([a.closed, c.ask('resume', { token: hello.token }, 'in', 'out')]);
check('second phone', back.t === 'in' && a.last.out.why.includes('another phone'));
await Promise.all([c.closed, admin('user_ban', { id: ida, on: true, why: 'test' })]);
const d = await phone();
check('banned', (await d.ask('login', { name: A, pass: 'my-long-pass' }, 'in', 'out', 'no')).why.includes('banned'));
await admin('user_ban', { id: ida, on: false });
await admin('user_ban', { id: ida, on: true, why: 'days', days: 2 });
check('ban for days', (await d.ask('login', { name: A, pass: 'my-long-pass' }, 'in', 'out', 'no')).why.includes('2 days'));
await admin('user_ban', { id: ida, on: false });
check('wrong password', (await d.ask('login', { name: A, pass: 'nope nope' }, 'in', 'no')).t === 'no');
const again = await d.ask('login', { name: String(ida), pass: 'my-long-pass' }, 'in', 'out', 'no');
check('login by number', again.t === 'in');
check('free again, without stolen skins', again.t === 'in' && ![`:${paint}`, `outfit/${cloth}`, `charm=${charm}`].some(x => again.look.includes(x)) && /outfit\/snow/.test(again.look) && /jungle/.test(again.look));
check('change password', (await d.ask('password', { pass: 'my-long-pass', next: 'new-long-pass' }, 'token', 'no')).t === 'token');
const e = await phone();
check('old key is dead', (await e.ask('resume', { token: hello.token }, 'in', 'out')).t === 'out');
// Ping.
const t0 = performance.now();
for (let i = 0; i < 20; i++) { await d.ask('ping', { n: i, ms: 5 }, 'pong'); await sleep(100); }
console.log('average answer time', ((performance.now() - t0 - 2000) / 20).toFixed(2), 'ms');
check('delete needs the password', (await d.ask('delete', { pass: 'x' }, 'no')).t === 'no');
await Promise.all([d.closed, d.send('delete', { pass: 'new-long-pass' })]);
await settle(50);
check('friend list is clean', b.last.friends.list.length === 0);
// A flood is stopped.
const f = await phone();
for (let i = 0; i < 200; i++) f.send('ping', { n: i });
await f.closed;
b.ws.close(); e.ws.close();
console.log(bad ? bad + ' FAILED' : 'all passed');
process.exit(bad ? 1 : 0);
