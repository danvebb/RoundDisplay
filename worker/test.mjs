// Quick test of the Worker with an in-memory KV. Run: node test.mjs
import worker from './src/index.js';
const store = new Map();
const env = { GIFS: {
  async get(k, type) { if (!store.has(k)) return null; const v = store.get(k); return type === 'json' ? JSON.parse(v) : v; },
  async put(k, v) { store.set(k, typeof v === 'string' ? v : v.slice(0)); },
  async delete(k) { store.delete(k); },
} };
const base = 'https://lib.example/v1/lib/0123456789abcdef0123456789abcdef';
const key = 'k'.repeat(32);
const call = (path, opt = {}) => worker.fetch(new Request(base + path, opt), env);
const gif = new Uint8Array(1000); gif.set([71, 73, 70, 56, 57, 97]);
let ok = 0, fail = 0;
const t = (name, cond) => { cond ? ok++ : fail++; console.log((cond ? 'PASS ' : 'FAIL ') + name); };

t('list empty', (await (await call('', { headers: { 'X-Lib-Key': key } })).json()).items.length === 0);
t('no key -> 401', (await call('')).status === 401);
t('upload', (await call('/gif/hole-in-one.gif', { method: 'PUT', body: gif, headers: { 'X-Lib-Key': key } })).status === 200);
t('list has 1', (await (await call('', { headers: { 'X-Lib-Key': key } })).json()).items.length === 1);
t('wrong key -> 403', (await call('', { headers: { 'X-Lib-Key': 'x'.repeat(32) } })).status === 403);
const dl = await call('/gif/hole-in-one.gif?key=' + key);
t('download via ?key', dl.status === 200 && (await dl.arrayBuffer()).byteLength === 1000);
t('not a gif -> 400', (await call('/gif/x.gif', { method: 'PUT', body: new Uint8Array(10), headers: { 'X-Lib-Key': key } })).status === 400);
t('too big -> 413', (await call('/gif/big.gif', { method: 'PUT', body: (() => { const b = new Uint8Array(500 * 1024); b.set([71, 73, 70, 56]); return b; })(), headers: { 'X-Lib-Key': key } })).status === 413);
t('bad name -> 404', (await call('/gif/../x.gif', { method: 'PUT', body: gif, headers: { 'X-Lib-Key': key } })).status === 404);
t('cors preflight', (await call('/gif/a.gif', { method: 'OPTIONS' })).headers.get('Access-Control-Allow-Headers').includes('X-Lib-Key'));
t('delete', (await call('/gif/hole-in-one.gif', { method: 'DELETE', headers: { 'X-Lib-Key': key } })).status === 200);
t('list empty again', (await (await call('', { headers: { 'X-Lib-Key': key } })).json()).items.length === 0);
// create token
env.CREATE_TOKEN = 'secret-token';
const base2 = 'https://lib.example/v1/lib/ffffffffffffffffffffffffffffffff';
const put2 = (h) => worker.fetch(new Request(base2 + '/gif/a.gif', { method: 'PUT', body: gif, headers: { 'X-Lib-Key': key, ...h } }), env);
t('new library without token -> 403', (await put2({})).status === 403);
t('new library with token', (await put2({ 'X-Create-Token': 'secret-token' })).status === 200);
t('existing library needs no token', (await put2({})).status === 200);
console.log(`${ok} passed, ${fail} failed`);
process.exit(fail ? 1 : 0);
