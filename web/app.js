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
  { id: 'golf_ball', name: 'Golf Ball', sub: 'Golf · analogue',
    art: svg(`<defs><pattern id="dimp" width="12" height="10.4" patternUnits="userSpaceOnUse"><circle cx="3" cy="3" r="2.2" fill="#c9cbc8"/><circle cx="9" cy="8.2" r="2.2" fill="#c9cbc8"/></pattern></defs><rect width="120" height="120" fill="#f4f4f0"/><rect width="120" height="120" fill="url(#dimp)"/><g transform="rotate(305 60 60)"><line x1="60" y1="60" x2="60" y2="34" stroke="#1f2a44" stroke-width="2.5" stroke-linecap="round"/><ellipse cx="65" cy="31" rx="7" ry="4.5" fill="#1f2a44"/></g><g transform="rotate(60 60 60)"><line x1="60" y1="60" x2="60" y2="22" stroke="#1f2a44" stroke-width="2" stroke-linecap="round"/><polygon points="60,17 69,15 70,21 60,23" fill="#b8bcc4" stroke="#1f2a44" stroke-width="0.6"/></g><g transform="rotate(200 60 60)"><line x1="60" y1="68" x2="60" y2="20" stroke="#d9a74a" stroke-width="1.4"/><circle cx="60" cy="17" r="3.2" fill="#fff" stroke="#888780" stroke-width="0.6"/></g><circle cx="60" cy="60" r="3" fill="#d9a74a"/>`) },
  { id: 'golf_leaders', name: 'Leaderboard', sub: 'Golf · digital',
    art: svg(`<rect width="120" height="120" fill="#005830"/><rect x="21" y="24" width="78" height="69" rx="4" fill="#fafaf4"/><rect x="21" y="24" width="78" height="13" rx="4" fill="#004628"/><text x="60" y="34" text-anchor="middle" font-size="8" fill="#fff" font-family="sans-serif">LEADERS</text><g font-family="sans-serif" font-size="8" fill="#004628"><text x="27" y="51">HOUR</text><text x="27" y="68">MIN</text><text x="27" y="85">SEC</text></g><g font-family="sans-serif" font-size="11" font-weight="700" text-anchor="end"><text x="93" y="52" fill="#004628">10</text><text x="93" y="69" fill="#004628">42</text><text x="93" y="86" fill="#c81e28">37</text></g>`) },
  { id: 'hockey_rink', name: 'Centre Ice', sub: 'Hockey · analogue',
    art: svg(`${rink}<g transform="rotate(305 60 60)"><line x1="60" y1="62" x2="60" y2="36" stroke="#7a4e28" stroke-width="3.5" stroke-linecap="round"/><path d="M60 37 Q61 30 69 31" fill="none" stroke="#1e1e22" stroke-width="3.5" stroke-linecap="round"/></g><g transform="rotate(60 60 60)"><line x1="60" y1="62" x2="60" y2="22" stroke="#1e1e22" stroke-width="3" stroke-linecap="round"/><path d="M60 23 Q61 16 70 17" fill="none" stroke="#1e1e22" stroke-width="3.5" stroke-linecap="round"/></g><g transform="rotate(200 60 60)"><g stroke="#8d96a8" stroke-width="1" stroke-linecap="round"><line x1="47" y1="17" x2="53" y2="18"/><line x1="46" y1="20" x2="53" y2="20"/></g><circle cx="60" cy="19" r="4.5" fill="#121214"/></g><circle cx="60" cy="60" r="3" fill="#cd232d"/>`) },
  { id: 'hockey_board', name: 'Scoreboard', sub: 'Hockey · digital',
    art: svg(`<rect width="120" height="120" fill="#000"/><circle cx="60" cy="60" r="56" fill="none" stroke="#2d0a08" stroke-width="5"/><path d="M60 4 A56 56 0 1 1 8 78" fill="none" stroke="#ff4628" stroke-width="5"/><text x="60" y="34" text-anchor="middle" font-size="9" fill="#ffaf28" font-family="sans-serif">PERIOD 2</text><text x="60" y="72" text-anchor="middle" font-size="28" fill="#ff4628" font-family="monospace" font-weight="700">10:42</text>`) },
  { id: 'hockey_faceoff', name: 'Faceoff', sub: 'Hockey · pucks as hands',
    art: svg(`<rect width="120" height="120" fill="#e8f3ff"/><circle cx="60" cy="60" r="51" fill="none" stroke="#cd232d" stroke-width="2.5"/><circle cx="60" cy="60" r="5" fill="#cd232d"/><circle cx="60" cy="60" r="58" fill="none" stroke="#161e3a" stroke-width="6"/><circle cx="44" cy="40" r="6" fill="#121214"/><text x="44" y="43" text-anchor="middle" font-size="7" fill="#fff" font-family="sans-serif">H</text><circle cx="22" cy="72" r="7" fill="#121214"/><text x="22" y="75" text-anchor="middle" font-size="7" fill="#fff" font-family="sans-serif">M</text>`) },
  { id: 'hockey_net', name: 'Goal Net', sub: 'Hockey · digital',
    art: svg(`<defs><pattern id="mesh" width="6" height="6" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><path d="M0 0H6M0 0V6" stroke="#46526a" stroke-width="1"/></pattern></defs><rect width="120" height="120" fill="#0e1422"/><rect x="22" y="31" width="76" height="53" fill="url(#mesh)"/><path d="M22 84V31H98V84" fill="none" stroke="#dc232d" stroke-width="3.5"/><rect y="84" width="120" height="36" fill="#e1ecf8"/><text x="60" y="66" text-anchor="middle" font-size="22" font-weight="700" fill="#fff" stroke="#000" stroke-width="1" font-family="sans-serif">10:42</text>`) },
  { id: 'minimal', name: 'Minimal', sub: 'Clean · for work',
    art: svg(`<rect width="120" height="120" fill="#000"/><g stroke="#fff" stroke-width="2">${[0,1,2,3,4,5,6,7,8,9,10,11].map(i => { const a = i * Math.PI / 6; return `<line x1="${60 + 50 * Math.sin(a)}" y1="${60 - 50 * Math.cos(a)}" x2="${60 + 57 * Math.sin(a)}" y2="${60 - 57 * Math.cos(a)}"/>`; }).join('')}</g><path d="M30 26 A48 48 0 0 1 60 12" fill="none" stroke="#ff7828" stroke-width="3" opacity=".5"/><g transform="rotate(305 60 60)"><rect x="56.5" y="32" width="7" height="31" rx="3.5" fill="#000" stroke="#fff" stroke-width="1.6"/></g><g transform="rotate(60 60 60)"><rect x="57.5" y="16" width="5" height="47" rx="2.5" fill="#000" stroke="#fff" stroke-width="1.6"/></g><line x1="60" y1="70" x2="60" y2="12" stroke="#ff7828" stroke-width="1.3"/><circle cx="60" cy="60" r="3" fill="#ff7828"/>`) },
  { id: 'morph', name: 'Morph', sub: 'Hour on the edge · melting minutes',
    art: svg(`<rect width="120" height="120" fill="#0b1020"/><circle cx="60" cy="60" r="55" fill="none" stroke="#1f2a44" stroke-width="5"/><path d="M99 21 A55 55 0 0 1 115 60" fill="none" stroke="#ff7828" stroke-width="6" stroke-linecap="round"/><text x="60" y="66" text-anchor="middle" font-size="30" font-weight="700" fill="#fff" font-family="sans-serif">42</text><line x1="60" y1="93" x2="66" y2="84" stroke="#ff7828" stroke-width="1.6" stroke-linecap="round"/><circle cx="60" cy="93" r="1.8" fill="#ff7828"/>`) },
];
const ANIMS = [
  { id: 'puck', name: 'Puck', sub: 'Bounces round the rink',
    art: svg(`${rink}<circle cx="40" cy="46" r="3" fill="#b5bccb"/><circle cx="50" cy="52" r="4" fill="#8d96a8"/><circle cx="62" cy="58" r="6" fill="#121214"/>`) },
  { id: 'drive', name: 'Drive', sub: 'Tee shot down the fairway',
    art: svg(`<rect width="120" height="70" fill="#7ab8ec"/><rect y="62" width="120" height="58" fill="#4ea04e"/><g fill="#285f37"><ellipse cx="15" cy="70" rx="14" ry="8"/><ellipse cx="45" cy="70" rx="14" ry="7"/><ellipse cx="75" cy="70" rx="14" ry="9"/><ellipse cx="105" cy="70" rx="14" ry="7"/></g><path d="M20 100 Q55 0 92 76" fill="none" stroke="#fff" stroke-dasharray="2 3"/><circle cx="92" cy="76" r="2" fill="#fff"/><line x1="95" y1="77" x2="95" y2="66" stroke="#fff"/><path d="M95 66l6 2-6 2z" fill="#e1282d"/>`) },
  { id: 'icefresh', name: 'Fresh Ice', sub: 'Resurfacing the rink',
    art: svg(`<rect width="120" height="120" fill="#c6d2e0"/><rect width="120" height="62" fill="#ecf6ff"/><rect x="0" y="62" width="58" height="20" fill="#ecf6ff"/><rect x="59" width="2" height="120" fill="#cd232d"/><rect x="33" width="3" height="120" fill="#1e4baf"/><rect x="84" width="3" height="120" fill="#1e4baf"/><rect x="50" y="64" width="26" height="14" rx="3" fill="#f5f5f5"/><rect x="50" y="72" width="26" height="3" fill="#1e4baf"/><rect x="56" y="58" width="9" height="7" rx="1" fill="#1e2846"/><circle cx="56" cy="80" r="2.5"/><circle cx="70" cy="80" r="2.5"/><circle cx="60" cy="60" r="58" fill="none" stroke="#161e3a" stroke-width="6"/>`) },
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
  if (s.cycle && s.cycleStep >= 0 && s.mode !== 'status') {
    const st = parseCycle(s.cycleSeq)[s.cycleStep];
    if (st) return `Cycle ${s.cycleStep + 1}/${parseCycle(s.cycleSeq).length}: ${stepLabel(st)} · ${fmtLeft(s.cycleLeft)} left`;
  }
  if (s.mode === 'clock') return 'Showing: ' + (FACES.find(f => f.id === s.face)?.name || s.face);
  if (s.mode === 'anim') return 'Showing: ' + (ANIMS.find(a => a.id === s.anim)?.name || s.anim) + ' animation';
  if (s.mode === 'gif') return 'Showing: ' + (s.gif ? prettyName(s.gif.replace(/^c\//, '')) : 'GIF shuffle');
  if (s.mode === 'status') return 'Status: ' + STATUS_NAMES[s.status] + (s.statusMsg ? ` — ${s.statusMsg}` : '');
  return '';
}

const STATUS_COLOURS = { available: '#28be5a', busy: '#dc2d2d', dnd: '#dc2d2d', away: '#f5aa1e' };
const STATUS_EMOJI = { available: '🟢', busy: '🔴', dnd: '⛔', away: '🟡' };
function gifLabel(id) { return id ? prettyName(id.replace(/^c\//, '')) : 'Shuffle all'; }
function gifArtUrl(id) {
  if (!id) return '';
  if (id.startsWith('c/')) return lib().configured ? `${libBase()}/gif/${encodeURIComponent(id.slice(2))}?key=${lib().key}` : '';
  return '/g/' + encodeURIComponent(id);
}
function renderHome() {
  const s = state, face = FACES.find(f => f.id === s.face), anim = ANIMS.find(a => a.id === s.anim);
  $('#hClock').textContent = face ? face.name : '';
  $('#hAnim').textContent = anim ? anim.name : '';
  $('#hGif').textContent = gifLabel(s.gif);
  $('#hStatus').textContent = STATUS_NAMES[s.status] + (s.statusMsg ? ' · ' + s.statusMsg : '');
  $('#hStatusDot').textContent = STATUS_EMOJI[s.status] || '🟢';
  $$('#homeTiles button').forEach(b => b.classList.toggle('on', b.dataset.go === s.mode));
  $('#homeNow').textContent = nowText().replace(/^(Showing|Status): /, '');
  const art = $('#homeArt');
  let html = '';
  if (s.mode === 'clock' && face) html = face.art;
  else if (s.mode === 'anim' && anim) html = anim.art;
  else if (s.mode === 'gif') {
    const u = gifArtUrl(s.gif);
    html = u ? `<img alt="" src="${u}">` : svg(`<rect width="120" height="120" fill="#111827"/><text x="60" y="68" text-anchor="middle" font-size="26" fill="#fff" font-family="sans-serif">🔀</text>`);
  } else if (s.mode === 'status') {
    const msg = (s.statusMsg || '').replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
    html = `<div class="st" style="border-color:${STATUS_COLOURS[s.status]};background:#000">${STATUS_NAMES[s.status]}${msg ? `<span style="font-weight:400;font-size:11px;color:#bfc8d4">${msg}</span>` : ''}</div>`;
  }
  if (art.dataset.key !== s.mode + s.face + s.anim + s.gif + s.status + s.statusMsg) {
    art.innerHTML = html;
    art.dataset.key = s.mode + s.face + s.anim + s.gif + s.status + s.statusMsg;
  }
}

$$('#homeTiles button').forEach(b => b.onclick = async () => {
  const go = b.dataset.go;
  try {
    if (go === 'status') await api('/api/status', { s: state.status || 'available', msg: state.statusMsg || '' });
    else await api('/api/mode', { mode: go, keep: '1' });
    toast('On the display');
    refresh();
  } catch (e) { toast(e.message, true); }
});

$('#tourBtn').onclick = async () => {
  try { await api('/api/tour', {}); toast('Watch the display — about 30 seconds'); } catch (e) { toast(e.message, true); }
};
$('#giftPrep').onclick = async () => {
  if (!confirm('Prepare as a gift? The display forgets this Wi-Fi and restarts into setup. Unplug it once it shows the setup screen, and it’s ready to wrap.')) return;
  try { await api('/api/gift-prep', {}); toast('Done — unplug it when the setup screen appears'); } catch (e) { toast(e.message, true); }
};

function render() {
  renderHome();
  const gl = $('#guideLink');
  gl.hidden = !(lib().url || '').startsWith('https://');
  if (!gl.hidden) gl.href = lib().url.replace(/\/+$/, '') + '/guide';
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
    $('#libUrl').value = lib().url || '';
  }
  $('#libInfo').textContent = lib().configured ? (lib().status || '') : 'Not set up yet — paste your Worker address (see README).';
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
  renderCycle();
  renderSched();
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
$('#saveLib').onclick = async () => {
  const u = $('#libUrl').value.trim();
  if (u && !/^https:\/\/[^\s]+$/.test(u)) { toast('The address must start with https://', true); return; }
  try { await api('/api/settings', { libUrl: u }); toast('Saved'); document.activeElement?.blur(); refresh(); }
  catch (e) { toast(e.message, true); }
};
$('#wifiReset').onclick = async () => {
  if (!confirm('Forget the Wi-Fi network? The display will restart and create the "RoundDisplay-Setup" hotspot.')) return;
  try { await api('/api/wifi/reset', {}); toast('Restarting into Wi-Fi setup…'); } catch (e) { toast(e.message, true); }
};

// ------------------------------------------------------------------ online library (Cloudflare)
const lib = () => state.library || {};
const libReady = () => !!(lib().configured && state.online);
const libBase = () => `${lib().url.replace(/\/+$/, '')}/v1/lib/${lib().id}`;
async function libFetch(path = '', opt = {}) {
  const h = { ...(opt.headers || {}), 'X-Lib-Key': lib().key };
  if (lib().token) h['X-Create-Token'] = lib().token;
  const r = await fetch(libBase() + path, { ...opt, headers: h });
  const j = await r.json().catch(() => ({}));
  if (!r.ok) throw new Error(j.error || `Library error ${r.status}`);
  return j;
}
let libItems = [];

// ------------------------------------------------------------------ GIF library
let gifs = [], cachedNames = [];
async function loadGifs() {
  try {
    const j = await api('/api/gifs');
    gifs = j.gifs.sort((a, b) => a.name.localeCompare(b.name));
    cachedNames = j.cached || [];
    loadLibrary();
    const pct = j.fsTotal ? (100 * j.fsUsed / j.fsTotal) : 0;
    $('#storeBar').style.width = pct.toFixed(0) + '%';
    $('#storeTxt').textContent = `${kb(j.fsUsed)} / ${kb(j.fsTotal)}`;
    const ul = $('#gifList');
    if (!gifs.length) {
      ul.innerHTML = libReady() ? '<li class="empty">None — new GIFs go to your online library.</li>'
        : '<li class="empty">No GIFs yet — upload one or search GIPHY below.</li>';
      return;
    }
    ul.innerHTML = gifs.map(g => `
      <li data-name="${g.name}">
        <img class="thumb" alt="" data-src="/g/${encodeURIComponent(g.name)}">
        <div class="name">${prettyName(g.name)}<small>${kb(g.size)} · tap to preview</small></div>
        ${libReady() ? '<button class="btn up" aria-label="Move to online library" title="Move to online library">☁︎</button>' : ''}
        <button class="btn play">Show</button>
        <button class="btn danger del" aria-label="Delete">✕</button>
      </li>`).join('');
    $$('#gifList li').forEach(li => {
      const n = li.dataset.name;
      const up = $('.up', li);
      if (up) up.onclick = async () => {
        try {
          job('Moving to your online library…');
          const blob = await (await fetch('/g/' + encodeURIComponent(n), { cache: 'no-store' })).blob();
          let base = n.replace(/\.gif$/, ''), nm = n;
          const names = new Set(libItems.map(i => i.name));
          for (let i = 2; names.has(nm); i++) nm = `${base}-${i}.gif`;
          await libFetch(`/gif/${nm}`, { method: 'PUT', body: blob });
          await api('/api/gif-delete', { name: n });
          await api('/api/library-refresh', {});
          toast('Moved — space freed on the display');
          setTimeout(() => { loadGifs(); refresh(); }, 500);
        } catch (e) { toast('Move failed: ' + e.message, true); }
        finally { job(''); }
      };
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
  $$('#libList li[data-name]').forEach(li => li.classList.toggle('on', state.mode === 'gif' && state.gif === 'c/' + li.dataset.name));
}

async function loadLibrary() {
  const sec = $('#libSection');
  sec.hidden = !lib().configured;
  $('#localHead').textContent = lib().configured ? 'Saved on this display only' : 'Saved on this display';
  $('#addWhere').textContent = libReady() ? 'New GIFs are saved to your online library, so there’s no storage limit.'
    : lib().configured ? 'Offline: new GIFs are saved on the display itself.' : '';
  if (!lib().configured) return;
  const ul = $('#libList');
  if (!state.online) {
    $('#libStatus').textContent = `Offline — playing ${lib().cached} GIFs saved on the display.`;
    ul.innerHTML = '';
    return;
  }
  try {
    libItems = (await libFetch()).items.sort((a, b) => b.added - a.added);
  } catch (e) {
    $('#libStatus').textContent = 'Can’t reach the library: ' + e.message;
    ul.innerHTML = '';
    return;
  }
  const total = libItems.reduce((s, i) => s + i.size, 0);
  const devStatus = lib().status || '';
  $('#libStatus').textContent = devStatus.startsWith('No room')
    ? `${libItems.length} GIFs online, but there's no room left on the display. Tap ☁︎ on a GIF saved on the display to move it online.`
    : `${libItems.length} GIFs (${kb(total)}) · ${cachedNames.length} on the display right now, swapped as they play`;
  if (!libItems.length) { ul.innerHTML = '<li class="empty">Empty — add a GIF below.</li>'; return; }
  ul.innerHTML = libItems.map(g => `
    <li data-name="${g.name}">
      <img class="thumb" alt="" data-src="${libBase()}/gif/${encodeURIComponent(g.name)}?key=${lib().key}">
      <div class="name">${prettyName(g.name)}<small>${kb(g.size)}${cachedNames.includes(g.name) ? ' · on display' : ''} · tap to preview</small></div>
      <button class="btn play">Show</button>
      <button class="btn danger del" aria-label="Delete">✕</button>
    </li>`).join('');
  $$('#libList li').forEach(li => {
    const n = li.dataset.name;
    $('.name', li).onclick = () => { const im = $('.thumb', li); im.src = im.dataset.src; };
    $('.play', li).onclick = async () => {
      try { await api('/api/mode', { mode: 'gif', id: 'c/' + n }); toast(cachedNames.includes(n) ? 'On the display' : 'Downloading to the display…'); refresh(); }
      catch (e) { toast(e.message, true); }
    };
    $('.del', li).onclick = async () => {
      if (!confirm(`Delete "${prettyName(n)}" from your library?`)) return;
      try { await libFetch(`/gif/${n}`, { method: 'DELETE' }); await api('/api/library-refresh', {}); toast('Deleted'); loadGifs(); }
      catch (e) { toast(e.message, true); }
    };
  });
  markGifList();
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
    let savedOnline = false;
    if (libReady()) {
      // Online library: no storage limit on the display
      let base = slug(name), n = base + '.gif';
      const names = new Set(libItems.map(i => i.name));
      for (let i = 2; names.has(n); i++) n = `${base}-${i}.gif`;
      job('Saving to your online library…');
      try {
        const r = await libFetch(`/gif/${n}`, { method: 'PUT', body: new Blob([out], { type: 'image/gif' }) });
        await api('/api/library-refresh', {});
        await api('/api/mode', { mode: 'gif', id: 'c/' + r.name });
        toast(`Added “${prettyName(r.name)}” — downloading to the display`);
        savedOnline = true;
      } catch (e) {
        toast('Online library unavailable (' + e.message + ') — saving on the display instead', true);
        await new Promise(r => setTimeout(r, 1500));
      }
    }
    if (!savedOnline) {
      const free = state.fsTotal - state.fsUsed;
      if (out.length + 20000 > free) throw new Error(`Not enough space (${kb(out.length)} needed). Delete some GIFs first.`);
      const r = await upload(out, slug(name));
      toast(`Added “${prettyName(r.name)}” (${kb(r.size)})`);
    }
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


// ------------------------------------------------------------------ cycle
const KINDS = { g: 'GIFs', c: 'Clock', a: 'Animation', s: 'Status' };
const MINUTES = [1, 2, 3, 5, 10, 15, 20, 30, 45, 60, 90, 120, 180, 240];
function parseCycle(seq) {
  return (seq || '').split(',').filter(Boolean).map(t => {
    const [head, ...rest] = t.split(':');
    return { k: head[0], min: +head.slice(1), id: rest.join(':') };
  });
}
const fmtLeft = sec => sec >= 3600 ? `${Math.floor(sec / 3600)} h ${Math.round(sec % 3600 / 60)} min`
  : sec >= 60 ? `${Math.round(sec / 60)} min` : `${sec} s`;
function stepLabel(st) {
  if (st.k === 'c') return 'Clock · ' + (FACES.find(f => f.id === st.id)?.name || 'chosen face');
  if (st.k === 'a') return 'Animation · ' + (ANIMS.find(a => a.id === st.id)?.name || 'chosen');
  if (st.k === 'g') return 'GIFs · ' + (st.id ? prettyName(st.id.replace(/^c\//, '')) : 'shuffle');
  return 'Status';
}
function itemOptions(k, cur) {
  let opts = [];
  if (k === 'c') opts = [['', 'Chosen face'], ...FACES.map(f => [f.id, f.name])];
  else if (k === 'a') opts = [['', 'Chosen'], ...ANIMS.map(a => [a.id, a.name])];
  else if (k === 'g') opts = [['', 'Shuffle all'], ...gifs.map(g => [g.name, prettyName(g.name)]),
    ...libItems.map(i => ['c/' + i.name, '☁︎ ' + prettyName(i.name)])];
  else opts = [['', 'Current status']];
  if (cur && !opts.some(o => o[0] === cur)) opts.push([cur, prettyName(cur.replace(/^c\//, ''))]);
  return opts.map(([v, t]) => `<option value="${v}"${v === cur ? ' selected' : ''}>${t.replace(/</g, '&lt;')}</option>`).join('');
}
function stepRow(st) {
  const li = document.createElement('li');
  const mins = MINUTES.includes(st.min) ? MINUTES : [...MINUTES, st.min].sort((a, b) => a - b);
  li.innerHTML = `
    <select class="k">${Object.entries(KINDS).map(([k, t]) => `<option value="${k}"${k === st.k ? ' selected' : ''}>${t}</option>`).join('')}</select>
    <select class="it">${itemOptions(st.k, st.id)}</select>
    <select class="mn">${mins.map(m => `<option value="${m}"${m === st.min ? ' selected' : ''}>${m} min</option>`).join('')}</select>
    <button class="btn danger" aria-label="Remove step">✕</button>`;
  $('.k', li).onchange = () => { $('.it', li).innerHTML = itemOptions($('.k', li).value, ''); cycDirty = true; };
  $('.it', li).onchange = $('.mn', li).onchange = () => { cycDirty = true; };
  $('button', li).onclick = () => { li.remove(); cycDirty = true; };
  return li;
}
let cycDirty = false, cycBuiltFor = null, cycGifsLoaded = false;
function buildCycle(seq) {
  const ol = $('#cycSteps');
  ol.innerHTML = '';
  parseCycle(seq).forEach(st => ol.append(stepRow(st)));
  cycBuiltFor = seq;
  cycDirty = false;
}
function readCycle() {
  return $$('#cycSteps li').map(li => {
    const k = $('.k', li).value, id = $('.it', li).value, m = $('.mn', li).value;
    return k + m + (id && k !== 's' ? ':' + id : '');
  }).join(',');
}
function renderCycle() {
  if (!state.version) return;
  if (!cycDirty && cycBuiltFor !== state.cycleSeq) buildCycle(state.cycleSeq);
  if (document.activeElement?.id !== 'cycOn') $('#cycOn').checked = !!state.cycle;
  $$('#cycSteps li').forEach((li, i) => li.classList.toggle('now', !cycDirty && state.cycle && i === state.cycleStep));
  const busy = state.mode === 'status' && state.status !== 'available';
  $('#cycNow').textContent = !state.cycle ? 'Off — the display shows one thing until you change it.'
    : busy ? `Paused while your status is ${STATUS_NAMES[state.status]}.`
    : state.cycleStep >= 0 ? `Now: step ${state.cycleStep + 1}, ${fmtLeft(state.cycleLeft)} left.` : 'Starting…';
  if (!cycGifsLoaded) {  // fill the GIF choices once
    cycGifsLoaded = true;
    loadGifs().then(() => { if (!cycDirty) buildCycle(state.cycleSeq); });
  }
}
$('#cycAdd').onclick = () => {
  if ($$('#cycSteps li').length >= 8) { toast('Up to 8 steps', true); return; }
  $('#cycSteps').append(stepRow({ k: 'c', min: 15, id: '' }));
  cycDirty = true;
};
$('#cycSave').onclick = async () => {
  const seq = readCycle();
  if (!seq) { toast('Add at least one step', true); return; }
  try {
    await api('/api/cycle', { seq, on: '1' });
    cycDirty = false; cycBuiltFor = null;
    toast('Cycle on');
    refresh();
  } catch (e) { toast(e.message, true); }
};
$('#cycOn').onchange = async e => {
  try {
    const p = { on: e.target.checked ? '1' : '0' };
    if (e.target.checked && cycDirty) p.seq = readCycle();
    await api('/api/cycle', p);
    cycDirty = false; cycBuiltFor = null;
    toast(e.target.checked ? 'Cycle on' : 'Cycle off');
    refresh();
  } catch (err) { toast(err.message, true); e.target.checked = !e.target.checked; }
};

// ------------------------------------------------------------------ status schedule
const DAY_NAMES = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'];
const hm = m => { m %= 1440; const h = Math.floor(m / 60), mm = String(m % 60).padStart(2, '0');
  return state.h24 ? `${String(h).padStart(2, '0')}:${mm}` : `${h % 12 || 12}:${mm}${h < 12 ? 'am' : 'pm'}`; };
const todayNum = (d = new Date()) => d.getFullYear() * 10000 + (d.getMonth() + 1) * 100 + d.getDate();
function daysText(e) {
  if (e.o) {
    const t = todayNum(), tm = todayNum(new Date(Date.now() + 86400000));
    if (e.o === t) return 'Today';
    if (e.o === tm) return 'Tomorrow';
    return `${e.o % 100}/${Math.floor(e.o / 100) % 100}`;
  }
  if (e.d === 127) return 'Every day';
  if (e.d === 62) return 'Mon–Fri';
  if (e.d === 65) return 'Weekends';
  return [1, 2, 3, 4, 5, 6, 0].filter(i => e.d >> i & 1).map(i => DAY_NAMES[i]).join(', ');
}
const sched = () => Array.isArray(state.sched) ? state.sched : [];
async function saveSched(list, msg) {
  await api('/api/schedule', { json: JSON.stringify(list) });
  toast(msg);
  refresh();
}
function renderSched() {
  const list = sched(), ul = $('#schedList');
  const key = JSON.stringify(list) + state.schedActive + state.h24;
  if (ul.dataset.key === key) return;
  ul.dataset.key = key;
  if (!list.length) { ul.innerHTML = '<li class="empty">Nothing scheduled.</li>'; return; }
  const esc = t => t.replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
  ul.innerHTML = list.map((e, i) => `
    <li${i === state.schedActive ? ' class="on"' : ''}>
      <span class="sdot" style="background:${STATUS_COLOURS[e.st]}"></span>
      <div class="name">${daysText(e)} · ${hm(e.s)}–${hm(e.e)}${i === state.schedActive ? '<span class="badge">now</span>' : ''}
        <small>${STATUS_NAMES[e.st]}${e.m ? ' · ' + esc(e.m) : ''}</small></div>
      <button class="btn danger" data-i="${i}" aria-label="Delete">✕</button>
    </li>`).join('');
  $$('button', ul).forEach(b => b.onclick = async () => {
    const l = sched().filter((_, i) => i !== +b.dataset.i);
    try { await saveSched(l, 'Removed'); } catch (e) { toast(e.message, true); }
  });
}
$$('#schDays button').forEach(b => b.onclick = () => {
  if (b.dataset.d === 'today') {
    const on = !b.classList.contains('on');
    $$('#schDays button').forEach(x => x.classList.remove('on'));
    b.classList.toggle('on', on);
  } else {
    $('#schDays .once').classList.remove('on');
    b.classList.toggle('on');
  }
});
const toMin = v => { const [h, m] = v.split(':').map(Number); return h * 60 + m; };
$('#schAdd').onclick = async () => {
  const s = toMin($('#schFrom').value || '0:0'), e0 = toMin($('#schTo').value || '0:0');
  const once = $('#schDays .once').classList.contains('on');
  const d = $$('#schDays button.on').filter(b => b.dataset.d !== 'today').reduce((a, b) => a | 1 << +b.dataset.d, 0);
  if (s === e0) { toast('Start and end are the same', true); return; }
  if (!once && !d) { toast('Pick the days, or Just today', true); return; }
  const entry = { s, e: e0 === 0 ? 1440 : e0, st: $('#schSt').value, m: $('#schMsg').value.trim() };
  if (once) {
    if (entry.e < s) { toast('“Just today” has to end by midnight', true); return; }
    entry.o = todayNum();
  } else entry.d = d;
  if (sched().length >= 12) { toast('Up to 12 entries — delete one first', true); return; }
  try { await saveSched([...sched(), entry], 'Added to the schedule'); $('#schMsg').value = ''; }
  catch (err) { toast(err.message, true); }
};
$$('#quickFor button').forEach(b => b.onclick = async () => {
  const now = new Date(), s = now.getHours() * 60 + now.getMinutes();
  const e = b.dataset.min === 'rest' ? 1440 : Math.min(1440, s + +b.dataset.min);
  if (e <= s + 1) { toast('It’s nearly midnight already', true); return; }
  const picked = $('#statusBtns button.on')?.dataset.s;
  const st = picked && picked !== 'available' ? picked : 'busy';
  const list = sched();
  const entry = { o: todayNum(), s, e, st, m: $('#statusMsg').value.trim() };
  try { await saveSched([...list, entry], `${STATUS_NAMES[st]} until ${hm(e)}`); }
  catch (err) { toast(err.message, true); }
});

// ------------------------------------------------------------------ start
refresh().then(async () => {
  showTab('home');
  // Offline there's no internet time: give the display the phone's clock
  if (state.version && (!state.online || !state.timeValid)) {
    try { await api('/api/time', { t: Math.floor(Date.now() / 1000) }); } catch {}
  }
});
setInterval(() => { if (!document.hidden) refresh(); }, 5000);
