import { convertGif, convertStill } from './convert.js';

const $ = (s, el = document) => el.querySelector(s);
const $$ = (s, el = document) => [...el.querySelectorAll(s)];
let state = {};
let fit = 'cover';

// ------------------------------------------------------------------ previews
const stripes = (a, b) => [0, 1, 2, 3, 4].map(i => `<rect x="${i * 24}" y="0" width="12" height="120" fill="${b}"/>`).join('') + '';
const svg = body => `<svg viewBox="0 0 120 120"><clipPath id="c"><circle cx="60" cy="60" r="60"/></clipPath><g clip-path="url(#c)">${body}</g></svg>`;
const flag = (x, y) => `<ellipse cx="${x}" cy="${y}" rx="5" ry="2.2" fill="#0f190f"/><line x1="${x}" y1="${y}" x2="${x}" y2="${y - 22}" stroke="#fff" stroke-width="1.5"/><path d="M${x} ${y - 22}l12 4-12 4z" fill="#e1282d"/>`;
const rink = `<rect width="120" height="120" fill="#e8f3ff"/><rect x="59" width="2" height="120" fill="#cd232d"/><rect x="33" width="3" height="120" fill="#1e4baf"/><rect x="84" width="3" height="120" fill="#1e4baf"/><circle cx="60" cy="60" r="18" fill="none" stroke="#1e4baf" stroke-width="1.5"/><circle cx="60" cy="60" r="58" fill="none" stroke="#161e3a" stroke-width="6"/>`;

const FACES = [
  { id: 'golf_green', name: 'The Green', sub: 'Golf · analogue',
    art: svg(`<rect width="120" height="120" fill="#4aa44a"/>${stripes('#4aa44a', '#3e943f')}<circle cx="60" cy="60" r="56" fill="none" stroke="#1c4a24" stroke-width="9"/><circle cx="18" cy="74" r="4.5" fill="#fff"/><circle cx="60" cy="60" r="6" fill="#28682c"/><circle cx="60" cy="60" r="4.5" fill="#0c140c"/><line x1="60" y1="60" x2="39" y2="34" stroke="#f5f5f0" stroke-width="2" stroke-linecap="round"/><path d="M39 34 L45.5 42 L52 30 Z" fill="#e1282d"/>`) },
  { id: 'golf_tee', name: 'Tee Time', sub: 'Golf · digital',
    art: svg(`<defs><linearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#3c82d7"/><stop offset="1" stop-color="#afd7fa"/></linearGradient></defs><rect width="120" height="80" fill="url(#sky)"/><rect y="78" width="120" height="42" fill="#50a850"/><circle cx="90" cy="28" r="7" fill="#ffe16e"/><text x="60" y="54" text-anchor="middle" font-size="24" font-weight="700" fill="#fff" font-family="sans-serif">10:42</text>${flag(95, 100)}<circle cx="42" cy="98" r="3" fill="#fff"/>`) },
  { id: 'hockey_rink', name: 'Centre Ice', sub: 'Hockey · analogue',
    art: svg(`${rink}<line x1="60" y1="60" x2="82" y2="48" stroke="#784e28" stroke-width="3" stroke-linecap="round"/><line x1="60" y1="60" x2="28" y2="78" stroke="#1e1e22" stroke-width="2.5" stroke-linecap="round"/><circle cx="60" cy="60" r="3" fill="#cd232d"/><circle cx="40" cy="22" r="5" fill="#121214"/>`) },
  { id: 'hockey_board', name: 'Scoreboard', sub: 'Hockey · digital',
    art: svg(`<rect width="120" height="120" fill="#000"/><circle cx="60" cy="60" r="56" fill="none" stroke="#2d0a08" stroke-width="5"/><path d="M60 4 A56 56 0 1 1 8 78" fill="none" stroke="#ff4628" stroke-width="5"/><text x="60" y="34" text-anchor="middle" font-size="9" fill="#ffaf28" font-family="sans-serif">PERIOD 2</text><text x="60" y="72" text-anchor="middle" font-size="28" fill="#ff4628" font-family="monospace" font-weight="700">10:42</text>`) },
];
const ANIMS = [
  { id: 'puck', name: 'Puck', sub: 'Bounces round the rink',
    art: svg(`${rink}<circle cx="40" cy="46" r="3" fill="#b5bccb"/><circle cx="50" cy="52" r="4" fill="#8d96a8"/><circle cx="62" cy="58" r="6" fill="#121214"/>`) },
];
const STATUS_NAMES = { available: 'Available', busy: 'Busy', dnd: 'Do not disturb', away: 'Away' };
const PRESETS = ['In a meeting', 'On a call', 'Back in 10 min', 'At lunch', 'Focus time', 'Working from home'];
const CHIPS = ['golf', 'hole in one', 'golf fail', 'hockey goal', 'goal celebration', 'hockey save', 'happy friday', 'facepalm'];

// ------------------------------------------------------------------ helpers
function toast(msg, err = false) {
  const t = $('#toast');
  t.textContent = msg;
  t.className = 'toast show' + (err ? ' err' : '');
  clearTimeout(toast.t);
  toast.t = setTimeout(() => (t.className = 'toast'), 2600);
}

async function api(path, params) {
  const opt = params ? { method: 'POST', body: new URLSearchParams(params) } : {};
  const r = await fetch(path, opt);
  const j = await r.json().catch(() => ({}));
  if (!r.ok || j.ok === false) throw new Error(j.error || `HTTP ${r.status}`);
  return j;
}

const kb = n => n > 1048576 ? (n / 1048576).toFixed(1) + ' MB' : Math.round(n / 1024) + ' KB';
const prettyName = n => n.replace(/\.gif$/, '').replace(/[-_]/g, ' ');
const slug = s => (s || 'gif').toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '').slice(0, 24) || 'gif';

// ------------------------------------------------------------------ state
async function refresh() {
  try {
    state = await api('/api/state');
    $('#conn').className = 'dot ok';
  } catch {
    $('#conn').className = 'dot bad';
    $('#now').textContent = 'Can’t reach the display';
    return;
  }
  render();
}

function nowText() {
  const s = state;
  if (s.mode === 'clock') return 'Showing: ' + (FACES.find(f => f.id === s.face)?.name || s.face);
  if (s.mode === 'anim') return 'Showing: ' + (ANIMS.find(a => a.id === s.anim)?.name || s.anim) + ' animation';
  if (s.mode === 'gif') return 'Showing: ' + (s.gif ? prettyName(s.gif) : 'GIF shuffle');
  if (s.mode === 'status') return 'Status: ' + STATUS_NAMES[s.status] + (s.statusMsg ? ` — ${s.statusMsg}` : '');
  return '';
}

function render() {
  $('#now').textContent = (state.hotspot && !state.online ? 'Offline mode · ' : '') + nowText();
  $$('#faces .card').forEach(c => c.classList.toggle('on', state.mode === 'clock' && state.face === c.dataset.id));
  $$('#anims .card').forEach(c => c.classList.toggle('on', state.mode === 'anim' && state.anim === c.dataset.id));
  $$('#statusBtns button').forEach(b => b.classList.toggle('on', state.mode === 'status' && state.status === b.dataset.s));
  $('#shuffleBtn').classList.toggle('on', state.mode === 'gif' && !state.gif);
  $('#shuffleSec').value = String(state.shuffleSec);
  $('#giphyNoKey').hidden = !!state.giphyKey;
  $('#giphyForm').hidden = !state.giphyKey;
  $('#chips').hidden = !state.giphyKey;
  if (document.activeElement?.closest('#tab-settings') == null) {
    $('#tz').value = state.tz;
    if ($('#tz').value !== state.tz) {  // custom TZ string set elsewhere
      const o = new Option('Custom: ' + state.tz, state.tz); $('#tz').add(o); $('#tz').value = state.tz;
    }
    $('#h24').checked = state.h24;
    $('#rotation').value = String(state.rotation);
    $('#giphyKey').value = state.giphyKey;
    $('#rating').value = state.rating;
    $('#autoUpdate').checked = state.autoUpdate;
  }
  const u = state.update || {};
  $('#updVer').textContent = 'Installed version ' + state.version;
  $('#updStatus').textContent = !u.configured ? 'Updates aren’t set up in this build.'
    : !state.online ? 'Offline — updates need the home Wi-Fi.' : (u.status || '');
  $('#updNotes').textContent = u.available && u.notes ? 'What’s new: ' + u.notes : '';
  $('#updInstall').hidden = !(u.available && state.online && !u.busy);
  $('#updInstall').textContent = u.latest ? `Install ${u.latest}` : 'Install update';
  $('#updCheck').disabled = !u.configured || !state.online || u.busy;
  $('#info').innerHTML = `
    <dt>Connection</dt><dd>${state.online ? 'Home Wi-Fi' : 'Offline hotspot “RoundDisplay”'}</dd>
    <dt>Address</dt><dd>${state.online ? 'http://rounddisplay.local<br>' : ''}http://${state.ip}</dd>
    <dt>Wi-Fi signal</dt><dd>${state.rssi} dBm</dd>
    <dt>Free memory</dt><dd>${kb(state.heap)}</dd>
    <dt>Storage</dt><dd>${kb(state.fsUsed)} of ${kb(state.fsTotal)}</dd>
    <dt>Firmware</dt><dd>${state.version}</dd>`;
  markGifList();
}

// ------------------------------------------------------------------ tabs
function showTab(name) {
  $$('.tab').forEach(t => (t.hidden = t.id !== 'tab-' + name));
  $$('nav button').forEach(b => b.classList.toggle('on', b.dataset.tab === name));
  if (name === 'gifs') loadGifs();
  window.scrollTo(0, 0);
}
$$('nav button').forEach(b => b.onclick = () => showTab(b.dataset.tab));
document.addEventListener('click', e => {
  const g = e.target.closest('[data-goto]');
  if (g) { e.preventDefault(); showTab(g.dataset.goto); }
});

// ------------------------------------------------------------------ clocks + anims
function cards(el, items, mode) {
  el.innerHTML = items.map(i => `<button class="card" data-id="${i.id}">${i.art}<b>${i.name}</b><small>${i.sub}</small></button>`).join('');
  $$('.card', el).forEach(c => c.onclick = async () => {
    try { await api('/api/mode', { mode, id: c.dataset.id }); toast('On the display'); refresh(); }
    catch (e) { toast(e.message, true); }
  });
}
cards($('#faces'), FACES, 'clock');
cards($('#anims'), ANIMS, 'anim');

// ------------------------------------------------------------------ status
$$('#statusBtns button').forEach(b => b.onclick = async () => {
  try {
    await api('/api/status', { s: b.dataset.s, msg: $('#statusMsg').value });
    toast(STATUS_NAMES[b.dataset.s]);
    refresh();
  } catch (e) { toast(e.message, true); }
});
$('#presets').innerHTML = PRESETS.map(p => `<button>${p}</button>`).join('');
$$('#presets button').forEach(b => b.onclick = () => { $('#statusMsg').value = b.textContent; });
$('#statusClear').onclick = async () => {
  try { await api('/api/status', { s: 'clear' }); toast('Status cleared'); refresh(); }
  catch (e) { toast(e.message, true); }
};

// ------------------------------------------------------------------ settings
$('#saveSettings').onclick = async () => {
  try {
    await api('/api/settings', {
      tz: $('#tz').value, h24: $('#h24').checked ? '1' : '0', rotation: $('#rotation').value,
      giphyKey: $('#giphyKey').value.trim(), rating: $('#rating').value,
      autoUpdate: $('#autoUpdate').checked ? '1' : '0',
    });
    toast('Saved');
    document.activeElement?.blur();
    refresh();
  } catch (e) { toast(e.message, true); }
};
$('#autoUpdate').onchange = async e => {
  try { await api('/api/settings', { autoUpdate: e.target.checked ? '1' : '0' }); toast('Saved'); } catch (err) { toast(err.message, true); }
};
$('#updCheck').onclick = async () => {
  try { await api('/api/update-check', {}); toast('Checking for updates…'); setTimeout(refresh, 6000); }
  catch (e) { toast(e.message, true); }
};
$('#updInstall').onclick = async () => {
  if (!confirm('Install the update now? The display restarts when it’s done (about a minute).')) return;
  try { await api('/api/update-install', {}); toast('Updating — the display shows progress'); }
  catch (e) { toast(e.message, true); }
};
$('#wifiReset').onclick = async () => {
  if (!confirm('Forget the Wi-Fi network? The display will restart and create the "RoundDisplay-Setup" hotspot.')) return;
  try { await api('/api/wifi/reset', {}); toast('Restarting into Wi-Fi setup…'); } catch (e) { toast(e.message, true); }
};

// ------------------------------------------------------------------ GIF library
let gifs = [];
async function loadGifs() {
  try {
    const j = await api('/api/gifs');
    gifs = j.gifs.sort((a, b) => a.name.localeCompare(b.name));
    const pct = j.fsTotal ? (100 * j.fsUsed / j.fsTotal) : 0;
    $('#storeBar').style.width = pct.toFixed(0) + '%';
    $('#storeTxt').textContent = `${kb(j.fsUsed)} / ${kb(j.fsTotal)}`;
    const ul = $('#gifList');
    if (!gifs.length) { ul.innerHTML = '<li class="empty">No GIFs yet — upload one or search GIPHY below.</li>'; return; }
    ul.innerHTML = gifs.map(g => `
      <li data-name="${g.name}">
        <img class="thumb" alt="" data-src="/g/${encodeURIComponent(g.name)}">
        <div class="name">${prettyName(g.name)}<small>${kb(g.size)} · tap to preview</small></div>
        <button class="btn play">Show</button>
        <button class="btn danger del" aria-label="Delete">✕</button>
      </li>`).join('');
    $$('#gifList li').forEach(li => {
      const n = li.dataset.name;
      $('.name', li).onclick = () => { const im = $('.thumb', li); im.src = im.dataset.src; };
      $('.play', li).onclick = async () => {
        try { await api('/api/mode', { mode: 'gif', id: n }); toast('On the display'); refresh(); } catch (e) { toast(e.message, true); }
      };
      $('.del', li).onclick = async () => {
        if (!confirm(`Delete "${prettyName(n)}"?`)) return;
        try { await api('/api/gif-delete', { name: n }); toast('Deleted'); setTimeout(() => { loadGifs(); refresh(); }, 400); } catch (e) { toast(e.message, true); }
      };
    });
    markGifList();
  } catch (e) { toast('Could not load GIFs: ' + e.message, true); }
}
function markGifList() {
  $$('#gifList li[data-name]').forEach(li => li.classList.toggle('on', state.mode === 'gif' && state.gif === li.dataset.name));
}

$('#shuffleBtn').onclick = async () => {
  try { await api('/api/mode', { mode: 'gif', id: '' }); toast('Shuffling all GIFs'); refresh(); } catch (e) { toast(e.message, true); }
};
$('#shuffleSec').onchange = async e => {
  try { await api('/api/settings', { shuffleSec: e.target.value }); toast('Saved'); } catch (err) { toast(err.message, true); }
};
$$('#fitSeg button').forEach(b => b.onclick = () => {
  fit = b.dataset.fit;
  $$('#fitSeg button').forEach(x => x.classList.toggle('on', x === b));
});

// ------------------------------------------------------------------ convert + upload
function job(text) {
  $('#job').hidden = !text;
  $('#jobTxt').textContent = text || '';
}
const nextFrame = () => new Promise(r => setTimeout(r, 30));

function upload(bytes, name) {
  return new Promise((resolve, reject) => {
    const fd = new FormData();
    fd.append('file', new Blob([bytes], { type: 'image/gif' }), name + '.gif');
    const xhr = new XMLHttpRequest();
    xhr.open('POST', `/api/gifs?play=1&name=${encodeURIComponent(name)}`);
    xhr.upload.onprogress = e => e.lengthComputable && job(`Sending to display… ${Math.round(100 * e.loaded / e.total)}%`);
    xhr.onload = () => {
      let j = {};
      try { j = JSON.parse(xhr.responseText); } catch {}
      xhr.status === 200 && j.ok ? resolve(j) : reject(new Error(j.error || `Upload failed (${xhr.status})`));
    };
    xhr.onerror = () => reject(new Error('Upload failed — is the display still on Wi-Fi?'));
    xhr.send(fd);
  });
}

async function addGifBytes(buf, name, isGif = true, file = null) {
  try {
    job('Preparing…');
    await nextFrame();
    let out;
    if (isGif) {
      out = convertGif(buf, { fit, maxBytes: Math.min(state.maxGif || 400 * 1024, 250 * 1024), onProgress: job });
    } else {
      const bmp = await createImageBitmap(file);
      const c = document.createElement('canvas');
      c.width = bmp.width; c.height = bmp.height;
      const ctx = c.getContext('2d');
      ctx.drawImage(bmp, 0, 0);
      out = convertStill(ctx.getImageData(0, 0, c.width, c.height).data, c.width, c.height, fit);
    }
    await nextFrame();
    const free = state.fsTotal - state.fsUsed;
    if (out.length + 20000 > free) throw new Error(`Not enough space (${kb(out.length)} needed). Delete some GIFs first.`);
    const r = await upload(out, slug(name));
    toast(`Added “${prettyName(r.name)}” (${kb(r.size)})`);
    await refresh();
    await loadGifs();
  } catch (e) {
    toast(e.message, true);
  } finally {
    job('');
  }
}

$('#fileIn').onchange = async e => {
  const f = e.target.files[0];
  e.target.value = '';
  if (!f) return;
  const isGif = f.type === 'image/gif' || /\.gif$/i.test(f.name);
  await addGifBytes(isGif ? await f.arrayBuffer() : null, f.name.replace(/\.[^.]+$/, ''), isGif, f);
};

// ------------------------------------------------------------------ GIPHY
$('#chips').innerHTML = CHIPS.map(c => `<button type="button">${c}</button>`).join('');
$$('#chips button').forEach(b => b.onclick = () => { $('#giphyQ').value = b.textContent; giphySearch(b.textContent); });
$('#giphyForm').onsubmit = e => { e.preventDefault(); giphySearch($('#giphyQ').value.trim()); $('#giphyQ').blur(); };

async function giphySearch(q) {
  if (!q || !state.giphyKey) return;
  if (!state.online) { toast('GIPHY needs the home Wi-Fi — upload from your phone instead', true); return; }
  const res = $('#giphyResults');
  res.innerHTML = '<div class="empty" style="grid-column:1/-1">Searching…</div>';
  try {
    const u = new URL('https://api.giphy.com/v1/gifs/search');
    u.search = new URLSearchParams({ api_key: state.giphyKey, q, limit: '24', rating: state.rating || 'pg-13', lang: 'en' });
    const r = await fetch(u);
    if (r.status === 401 || r.status === 403) throw new Error('GIPHY rejected the API key — check it in Settings');
    if (r.status === 429) throw new Error('GIPHY search limit reached — try again in a while');
    const j = await r.json();
    $('#giphyAttr').hidden = false;
    if (!j.data?.length) { res.innerHTML = '<div class="empty" style="grid-column:1/-1">No results</div>'; return; }
    res.innerHTML = j.data.map((g, i) =>
      `<button data-i="${i}"><img loading="lazy" alt="${(g.title || '').replace(/"/g, '')}" src="${g.images.fixed_width_small?.url || g.images.preview_gif?.url}"></button>`).join('');
    $$('button', res).forEach(b => b.onclick = async () => {
      const g = j.data[+b.dataset.i];
      const src = g.images.fixed_height?.url || g.images.downsized?.url;
      try {
        job('Downloading from GIPHY…');
        const buf = await (await fetch(src)).arrayBuffer();
        await addGifBytes(buf, g.title ? g.title.replace(/\s*GIF.*$/i, '') : g.id);
      } catch (e) { job(''); toast('Download failed: ' + e.message, true); }
    });
  } catch (e) {
    res.innerHTML = '';
    toast(e.message, true);
  }
}

// ------------------------------------------------------------------ start
const initialTab = { anim: 'anims', gif: 'gifs', status: 'status' };
refresh().then(async () => {
  showTab(initialTab[state.mode] || 'clocks');
  // Offline there's no internet time: give the display the phone's clock
  if (state.version && (!state.online || !state.timeValid)) {
    try { await api('/api/time', { t: Math.floor(Date.now() / 1000) }); } catch {}
  }
});
setInterval(() => { if (!document.hidden) refresh(); }, 5000);
