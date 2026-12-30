// Checks the Telegram login of the dashboard against a pretended Telegram. Node 22 or newer, curl:
//   node test/login.mjs target/release/totoyo-server
import http from 'node:http';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { spawn, spawnSync } from 'node:child_process';
const program = path.resolve(process.argv[2]), data = fs.mkdtempSync(path.join(os.tmpdir(), 'totoyo-login-')), token = '123456789:AAHtest_test-test_test-test_test12345', base = 'http://127.0.0.1:7799';
let bad = 0; const check = (name, ok) => { console.log((ok ? 'ok     ' : 'FAILED ') + name); if (!ok) bad++; }, sleep = ms => new Promise(r => setTimeout(r, ms)), patience = process.env.CI ? 3 : 1;
let updates = [], sent = [], hook = '', polls = 0, id = 100, broken = false;
const fake = http.createServer((q, r) => { let b = ''; q.on('data', d => { b += d; }); q.on('end', async () => {
  const m = JSON.parse(b || '{}'), what = q.url.split('/').at(-1), out = x => r.end(JSON.stringify({ ok: true, result: x }));
  if (!q.url.startsWith(`/bot${token}/`) || broken) { r.statusCode = 401; return r.end('{"ok":false,"description":"Unauthorized"}'); }
  if (what === 'getMe') return out({ id: 1, is_bot: true, username: 'gate_bot' });
  if (what === 'getWebhookInfo') return out({ url: hook });
  if (what === 'sendMessage') { sent.push(m); return out({}); }
  polls++; for (let i = 0; i < 20; i++) { const l = updates.filter(u => u.update_id >= m.offset); if (l.length) return out(l); await sleep(50); }
  out([]);
}); });
await new Promise(r => fake.listen(7798, '127.0.0.1', r));
const env = { ...process.env, TOTOYO_DATA: data, TOTOYO_LISTEN: '127.0.0.1:7799', TOTOYO_TELEGRAM: 'http://127.0.0.1:7798' };
const run = (input, ...a) => new Promise(done => { const p = spawn(program, a, { env }); let out = ''; p.stdout.on('data', d => { out += d; }); p.stderr.on('data', d => { out += d; }); p.on('close', code => done({ code, out: out.trim() })); p.stdin.on('error', () => {}); /* some commands end without reading */ p.stdin.end(input); });
let server; const up = async () => { server = spawn(program, ['run'], { env, stdio: 'ignore' }); for (let i = 0; i < 50; i++) { if (await fetch(base + '/health').then(r => r.ok, () => false)) return; await sleep(100); } }, down = () => new Promise(r => { server.on('close', r); server.kill(); });
const ask = async (action, body = {}, cookie = '', ip = '1.1.1.1') => { const r = await fetch(`${base}/admin/api/${action}`, { method: 'POST', headers: { 'x-totoyo': '1', cookie, 'x-forwarded-for': ip, 'user-agent': 'Mozilla/5.0 (Linux; Android 14) Chrome/140' }, body: JSON.stringify(body) }); return { code: r.status, set: r.headers.get('set-cookie') || '', ...(await r.json()) }; };
const says = (text, from) => updates.push({ update_id: ++id, message: { text, chat: { id: from.id, type: 'private' }, from: { is_bot: false, ...from } } });
const me = { id: 7001, username: 'KIMHENG22' }, other = { id: 7002, username: 'Kimheng222' }, codeOf = m => m.text.match(/code: (\d{6})/)[1], until = async f => { for (let i = 0; i < 80 * patience && !f(); i++) await sleep(50); return f(); };

hook = 'https://x'; check('a bot of another program is refused', (await run(token, 'telegram', 'Kimheng22')).code === 1); hook = '';
check('wrong token', (await run(token + 'x', 'telegram', 'Kimheng22')).out.includes('Unauthorized') && (await run('hello', 'telegram', 'Kimheng22')).code === 1);
await up();
check('without a bot', (await ask('login_start')).error?.includes('not set up'));
check('no password login', (await ask('login', { name: 'boss', pass: 'x' })).code === 401);
const made = await run(token + '\n', 'telegram', '@Kimheng22');
check('bot is set up', made.code === 0 && made.out === 'gate_bot' && (fs.statSync(path.join(data, 'telegram.json')).mode & 0o777) === 0o600);
let w = await ask('login_start');
check('start', w.code === 200 && w.bot === 'gate_bot' && w.word.length === 32 && !JSON.stringify(w).toLowerCase().includes('kimheng'));
const page = await (await fetch(base + '/admin/app.js')).text(); check('the page does not name the admin', !/kimheng/i.test(page) && !/kimheng/i.test(await (await fetch(base + '/admin')).text()));
says('/start ' + w.word, other); await sleep(700 * patience);
check('a stranger gets nothing', sent.length === 0 && (await ask('login_look', { key: w.key })).sent === false && (await ask('login_code', { key: w.key, code: '000000' })).code === 400);
says('/start ' + w.word, me); await until(() => sent.length); await sleep(100 * patience);
check('the admin gets a code', sent.length === 1 && sent[0].chat_id === 7001 && /1\.1\.1\.1/.test(sent[0].text) && (await ask('login_look', { key: w.key })).sent === true);
const thief = await ask('login_start', {}, '', '6.6.6.6');
check('the code is only for this browser', (await ask('login_code', { key: thief.key, code: codeOf(sent[0]) }, '', '6.6.6.6')).code === 400);
let l = await ask('login_code', { key: w.key, code: codeOf(sent[0]), keep: true });
check('30 days', l.code === 200 && l.set.includes('Max-Age=2592000') && l.set.includes('HttpOnly') && l.set.includes('SameSite=Strict'));
const long = l.set.split(';')[0]; check('inside', (await ask('me', {}, long)).code === 200 && (await ask('me')).code === 401 && (await ask('me', {}, 'totoyo=')).code === 401);
check('a code works once', (await ask('login_code', { key: w.key, code: codeOf(sent[0]) })).code === 400);
// The number of the account counts now, not its name.
says('/start ' + thief.word, { id: 9999, username: 'Kimheng22' }); await sleep(600 * patience); check('same name, other account', sent.length === 1);
w = await ask('login_start'); says('/start ' + w.word, { id: 7001, username: 'NewName' }); await until(() => sent.length === 2); await sleep(100 * patience);
for (let i = 0; i < 5; i++) await ask('login_code', { key: w.key, code: String((+codeOf(sent[1]) + 1 + i) % 1e6).padStart(6, '0') });
check('five wrong codes', (await ask('login_code', { key: w.key, code: codeOf(sent[1]) })).code === 400);
w = await ask('login_start'); says('/start ' + w.word, me); await until(() => sent.length === 3); await sleep(100 * patience);
l = await ask('login_code', { key: w.key, code: codeOf(sent[2]), keep: false }); const short = l.set.split(';')[0];
check('without remember', l.code === 200 && !l.set.includes('Max-Age'));
await sleep(1500 * patience); const before = polls; 
await down(); await up();
check('still inside after a restart', (await ask('me', {}, long)).code === 200 && (await ask('me', {}, short)).code === 200);
const list = (await ask('logins', {}, long)).list; check('list of browsers', list.length === 2 && list.filter(x => x.here).length === 1 && !JSON.stringify(list).includes(long.slice(7)));
const days = (list.find(x => x.here).until - Date.now()) / 864e5; check('until', days > 29.9 && days <= 30);
await ask('logins_end', { id: 'others' }, long); check('log out the others', (await ask('me', {}, short)).code === 401 && (await ask('me', {}, long)).code === 200);
// The link from the VPS.
const key = (await run('', 'login')).out; check('link', key.length === 64 && (await ask('login_link', { key: 'a'.repeat(64) }, '', '2.2.2.2')).code === 400);
const viaLink = await ask('login_link', { key }, '', '2.2.2.2'); check('link works once', viaLink.code === 200 && (await ask('login_link', { key }, '', '2.2.2.2')).code === 400);
await ask('logout', {}, long); check('log out', (await ask('me', {}, long)).code === 401 && (await ask('me', {}, viaLink.set.split(';')[0])).code === 200);
broken = true; w = await ask('login_start', {}, '', '3.3.3.3'); await sleep(800 * patience); const p = await ask('login_look', { key: w.key }, '', '3.3.3.3'); check('says when Telegram is away', p.problem.includes('Telegram') && !JSON.stringify(p).includes(token)); broken = false;
let last; for (let i = 0; i < 14; i++) last = await ask('login_start', {}, '', '4.4.4.4'); check('limit', last.error.includes('Too many'));
// Another account becomes the admin.
await down(); await run(token, 'telegram', 'SomebodyElse'); await up(); await sleep(200 * patience); check('a new admin ends the old logins', (await ask('me', {}, viaLink.set.split(';')[0])).code === 401);
await down(); fake.close(); fake.closeAllConnections(); fs.rmSync(data, { recursive: true }); console.log(bad ? bad + ' FAILED' : 'all passed'); process.exit(bad ? 1 : 0);
