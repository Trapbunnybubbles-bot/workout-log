'use strict';
const $ = id => document.getElementById(id);
const esc = s => String(s).replace(/[&<>"']/g, c => '&#' + c.charCodeAt(0) + ';');
const pick = a => a[Math.random() * a.length | 0];
const today = () => new Date().toLocaleDateString('en-CA');

/* ---------- saved state (stays on this phone) ---------- */
const KEY = 'lingoloop-v1';
let S = {lang: 'es', rate: 1, sound: true, autoNext: false, key: '', day: '', n: 0, L: {}};
try { S = {...S, ...JSON.parse(localStorage.getItem(KEY) || '{}')}; } catch {}
const save = () => { try { localStorage.setItem(KEY, JSON.stringify(S)); } catch {} };
if (!LANGS[S.lang]) S.lang = 'es';
const mine = () => S.L[S.lang] ||= {seen: {}, saved: [], dead: {}, off: Object.fromEntries(LANGS[S.lang].channels.map(c => [c.name, 1])), chans: [], extra: {}, checked: {}};

/* ---------- videos ---------- */
const channels = () => [...LANGS[S.lang].native, ...mine().chans, ...LANGS[S.lang].channels];
function library() {
  const m = mine(), all = new Map();
  for (const c of LANGS[S.lang].native) if (!m.off[c.name]) for (const id of c.ids.split(' ')) all.set(id, {id, title: '', ch: c.name});
  for (const [ch, txt] of Object.entries(LANGS[S.lang].seed))
    if (!m.off[ch]) for (const line of txt.split('\n')) {
      const i = line.indexOf('|'); all.set(line.slice(0, i), {id: line.slice(0, i), title: line.slice(i + 1), ch});
    }
  for (const [ch, list] of Object.entries(m.extra))
    if (!m.off[ch]) for (const v of list) if (!all.has(v[0])) all.set(v[0], {id: v[0], title: v[1] || '', ch});
  return [...all.values()].filter(v => !m.dead[v.id]);
}
let feed = [], at = 0;
function nextItem() {
  const recent = feed.slice(-12).map(x => x.id), last = feed.at(-1)?.ch, m = mine();
  let pool = library().filter(v => !recent.includes(v.id));
  if (!pool.length) pool = library();
  if (!pool.length) return {type: 'empty'};
  let fresh = pool.filter(v => !m.seen[v.id]);
  if (fresh.length < 80 && started) discover();
  if (!fresh.length) { const old = pool.sort((a, b) => m.seen[a.id] - m.seen[b.id]); fresh = old.slice(0, Math.ceil(old.length / 3)); }
  // choose a channel first, so a big channel doesn't drown out a small one
  let chs = [...new Set(fresh.map(v => v.ch))];
  if (chs.length > 1) chs = chs.filter(c => c !== last);
  const ch = pick(chs);
  return {type: 'video', ...pick(fresh.filter(v => v.ch === ch))};
}
const fill = () => { while (feed.length < at + 3) feed.push(nextItem()); };

const emptyHTML = '<div class="empty"><h2>No videos</h2><p>Turn a channel back on under More.</p></div>';

/* ---------- drawing ---------- */
function thumb(img, id) {
  img.onerror = () => { img.onerror = img.onload = null; img.src = `https://i.ytimg.com/vi/${id}/hqdefault.jpg`; };
  img.onload = () => { if (img.naturalWidth <= 120) img.onerror?.(); };
  img.src = `https://i.ytimg.com/vi/${id}/oar2.jpg`;
}
function drawSide(el, it) {
  el.innerHTML = '';
  if (!it) return;
  if (it.type === 'video') { const i = new Image(); i.className = 'thumb'; i.alt = ''; thumb(i, it.id); el.append(i); }
  else el.innerHTML = emptyHTML;
}
const cur = () => feed[at];
function drawCurrent() {
  const it = cur(), v = it.type === 'video';
  $('fcur').innerHTML = v ? '' : emptyHTML;
  $('title').textContent = v ? it.title.replace(/\s*#\S+/g, '') : '';
  $('chan').textContent = v ? it.ch : '';
  $('bSave').classList.toggle('on', v && mine().saved.some(s => s[0] === it.id));
}
function drawBar() {
  document.documentElement.dataset.lang = S.lang;
  $('langs').innerHTML = Object.entries(LANGS).map(([k, l]) => `<button data-k="${k}" aria-pressed="${k === S.lang}">${l.name}</button>`).join('');
  $('count').textContent = `${S.day === today() ? S.n : 0} watched today`;
  $('bSound').classList.toggle('on', S.sound); $('waves').style.display = S.sound ? '' : 'none';
  $('bSpeed').firstElementChild.textContent = S.rate + '×'; $('bSpeed').classList.toggle('on', S.rate !== 1);
}
function size() {
  const r = $('stage').getBoundingClientRect(), h = Math.min(r.height - 4, (r.width - 16) * 16 / 9);
  $('track').style.setProperty('--h', h + 'px'); $('track').style.setProperty('--w', h * 9 / 16 + 'px');
}
let tt;
function toast(t, ms = 2600) { (document.querySelector('dialog[open]') || document.body).append($('toast')); $('toast').textContent = t; $('toast').classList.add('on'); clearTimeout(tt); tt = setTimeout(() => $('toast').classList.remove('on'), ms); }

/* ---------- YouTube player: one player, reused for every video ---------- */
let P, ready = false, started = false, fails = 0, w1, w2, begun = false;
function show() {
  fill(); drawSide($('fprev'), feed[at - 1]); drawSide($('fnext'), feed[at + 1]); drawCurrent();
  const it = cur(); clearTimeout(w1); clearTimeout(w2); $('shield').style.pointerEvents = '';
  begun = false; $('cover').classList.remove('off');
  if (it.type !== 'video') { $('cover').removeAttribute('src'); if (ready) P.pauseVideo(); return; }
  thumb($('cover'), it.id);
  if (ready && started) play(it);
}
function play(it) {
  P.loadVideoById(it.id); S.sound ? P.unMute() : P.mute();
  const stuck = () => cur() === it && !begun;
  // iPhones can block sound until a tap: retry muted, then hand the tap to YouTube's own button
  w1 = setTimeout(() => { if (stuck()) { P.mute(); P.playVideo(); } }, 3000);
  w2 = setTimeout(() => { if (stuck()) { $('cover').classList.add('off'); $('shield').style.pointerEvents = 'none'; toast('Tap the video to play it'); } }, 6500);
}
function onState(e) {
  const it = cur();
  if (!it || it.type !== 'video') { if (e.data === 1) P.pauseVideo(); return; }
  if (e.data === 1) {
    const d = P.getVideoData?.() || {};
    if (d.video_id && d.video_id !== it.id) return;
    const first = !begun; begun = true; fails = 0;
    clearTimeout(w1); clearTimeout(w2);
    $('cover').classList.add('off'); $('shield').style.pointerEvents = '';
    if (P.getPlaybackRate() !== S.rate) P.setPlaybackRate(S.rate);
    if (d.title && !it.title) { it.title = d.title; if (!it.ch || it.ch === 'Added by you' || it.ch === 'Discover') it.ch = d.author || it.ch; drawCurrent(); }
    if (first) {
      mine().seen[it.id] = Date.now();
      if (S.day !== today()) { S.day = today(); S.n = 0; } S.n++; save(); drawBar();
      if (S.sound && P.isMuted()) toast('Tap Sound to turn the sound on');
      setTimeout(scoutNext, 2500);
    }
  }
  if (e.data === 0 && begun) { if (S.autoNext) go(1); else { P.seekTo(0, true); P.playVideo(); } }
}
function onError(e) {
  const it = cur(); if (!it || it.type !== 'video') return;
  clearTimeout(w1); clearTimeout(w2);
  if (e.data === 153) return toast('YouTube only plays when the app is opened from its web address, not as a file.', 9000);
  if ([2, 100, 101, 150].includes(e.data)) { mine().dead[it.id] = 1; save(); }
  if (++fails > 4) return toast('Several videos failed in a row. Check your connection, then swipe to retry.', 6000);
  toast('That one is unavailable, skipping'); setTimeout(() => { if (cur() === it) go(1); }, 700);
}
window.onYouTubeIframeAPIReady = build;
function build() {
  ready = false; P?.destroy?.(); $('pbox').innerHTML = '<div id="player"></div>';
  P = new YT.Player('player', {width: '100%', height: '100%',
    playerVars: {playsinline: 1, rel: 0, fs: 0, controls: 1, hl: LANGS[S.lang].hl, cc_load_policy: 1, cc_lang_pref: LANGS[S.lang].cc, origin: location.origin},
    events: {onReady: () => { ready = true; if (started) show(); }, onStateChange: onState, onError}});
}

/* ---------- finding new Shorts ---------- */
// YouTube keeps an automatic playlist of each channel's Shorts: "UUSH" + the channel ID without "UC".
// A small muted helper player reads the list of IDs, at most once a day per channel.
let scout, busy = false;
function scoutNext() {
  if (busy || !window.YT?.Player) return;
  const m = mine(), lang = S.lang;
  const c = channels().find(c => c.id && !m.off[c.name] && m.checked[c.id] !== today());
  if (!c) return discover();
  busy = true; m.checked[c.id] = today(); save();
  let over = false;
  const done = ids => {
    if (over) return; over = true; clearTimeout(t);
    if (ids?.length) { const L = S.L[lang], old = new Map((L.extra[c.name] || []).map(v => [v[0], v])); for (const i of ids) old.set(i, old.get(i) || [i, '']); L.extra[c.name] = [...old.values()].slice(-1500); save(); }
    busy = false; setTimeout(scoutNext, 1500);
  };
  const t = setTimeout(() => done(), 12000);
  const run = () => scout.cuePlaylist({listType: 'playlist', list: 'UUSH' + c.id.slice(2)});
  const st = e => { if (e.data === 5) setTimeout(() => done(scout.getPlaylist?.()), 300); };
  scout?.destroy?.(); $('scout').innerHTML = '<div id="scoutp"></div>';
  scout = new YT.Player('scoutp', {width: 240, height: 240, playerVars: {playsinline: 1, origin: location.origin}, events: {onReady: () => { scout.mute(); run(); }, onStateChange: st, onError: () => done()}});
}
// Optional: with a free YouTube Data API key, search all of YouTube whenever unwatched videos run low.
// YouTube allows about 100 searches a day, so each language stops at 45.
const api = async (path, q) => {
  const r = await fetch(`https://www.googleapis.com/youtube/v3/${path}?${new URLSearchParams({...q, key: S.key})}`);
  const j = await r.json(); if (!r.ok) throw Error(j.error?.message || 'YouTube refused the request'); return j;
};
let searching = false;
async function discover(force) {
  const m = mine(), l = LANGS[S.lang], q = m.search?.day === today() ? m.search : m.search = {day: today(), n: 0};
  if (!S.key || searching || q.n >= 45 || q.bad && !force) return 0;
  searching = true; q.n++; q.bad = 0; save();
  try {
    const j = await api('search', {part: 'snippet', type: 'video', videoDuration: 'short', videoEmbeddable: 'true', safeSearch: 'moderate', maxResults: 50,
      relevanceLanguage: l.hl, regionCode: l.region, order: pick(['relevance', 'viewCount', 'date']), q: `${pick(l.topics)} #shorts`});
    const box = document.createElement('textarea'), have = m.extra.Discover || [], ids = new Set(have.map(v => v[0]));
    const add = j.items.filter(i => i.id.videoId && !ids.has(i.id.videoId)).map(i => { box.innerHTML = i.snippet.title; return [i.id.videoId, box.value]; });
    m.extra.Discover = [...add, ...have].slice(0, 1500); return add.length;
  } catch (e) { q.bad = 1; if (force) toast(e.message.replace(/<[^>]+>/g, ''), 6000); return 0; }
  finally { searching = false; save(); }
}

/* ---------- swiping ---------- */
let moving = false, drag = null;
const setY = (y, ms = 0) => { $('track').style.transition = ms ? `transform ${ms}ms cubic-bezier(.2,.8,.3,1)` : 'none'; $('track').style.transform = y ? `translateY(${y}px)` : ''; };
function go(d) {
  if (moving || at + d < 0) { setY(0, 180); return; }
  moving = true; clearTimeout(w1); clearTimeout(w2);
  setY(-d * $('stage').clientHeight, 230);
  if (ready && cur().type === 'video') P.pauseVideo();
  setTimeout(() => { at += d; setY(0); moving = false; show(); }, 240);
}
const stage = $('stage');
stage.addEventListener('pointerdown', e => { if (!moving) drag = {y: e.clientY, t: e.timeStamp, id: e.pointerId, on: false}; });
stage.addEventListener('pointermove', e => {
  if (!drag || e.pointerId !== drag.id) return;
  const dy = e.clientY - drag.y;
  if (!drag.on && Math.abs(dy) > 8) { drag.on = true; try { stage.setPointerCapture(e.pointerId); } catch {} }
  if (drag.on) setY(at === 0 && dy > 0 ? dy / 4 : dy);
});
const up = e => {
  if (!drag || e.pointerId !== drag.id) return;
  const d = drag, dy = e.clientY - d.y, v = dy / Math.max(1, e.timeStamp - d.t); drag = null;
  if (!d.on) { if (e.type === 'pointerup' && e.target.id === 'shield') tap(); return; }
  if (e.type === 'pointercancel') return setY(0, 180);
  Math.abs(dy) > stage.clientHeight * .18 || Math.abs(v) > .45 && Math.abs(dy) > 24 ? go(dy < 0 ? 1 : -1) : setY(0, 180);
};
stage.addEventListener('pointerup', up); stage.addEventListener('pointercancel', up);
stage.addEventListener('touchmove', e => e.preventDefault(), {passive: false});
let wheelAt = 0;
stage.addEventListener('wheel', e => { if (Math.abs(e.deltaY) > 20 && Date.now() - wheelAt > 600) { wheelAt = Date.now(); go(e.deltaY > 0 ? 1 : -1); } }, {passive: true});
addEventListener('keydown', e => {
  if (document.querySelector('dialog[open]') || /INPUT/.test(e.target.tagName) || !started) return;
  if (e.key === 'ArrowDown') go(1); if (e.key === 'ArrowUp') go(-1);
});
function tap() { if (!ready || cur().type !== 'video') return; P.getPlayerState() === 1 ? P.pauseVideo() : P.playVideo(); }
/* ---------- buttons ---------- */
$('go').onclick = () => {
  if (location.protocol === 'file:') return toast('This needs to be opened from a web address. Put the folder on a free host first.', 7000);
  started = true; $('start').remove();
  if (!window.YT) toast('Loading YouTube…'); show();
};
$('langs').onclick = e => {
  const k = e.target.dataset.k; if (!k || k === S.lang || moving) return;
  S.lang = k; feed = []; at = 0; save(); drawBar();
  if (window.YT?.Player) build();
  if (started) show();
};
$('bSound').onclick = () => {
  if (!ready) return;
  const on = P.isMuted() || !S.sound; S.sound = on; save(); drawBar();
  if (!on) return P.mute();
  P.unMute(); P.setVolume(100); const it = cur();
  if (it.type === 'video') { P.playVideo(); setTimeout(() => {
    if (cur() === it && P.getPlayerState() === 2) { $('shield').style.pointerEvents = 'none'; toast('Tap the video once to allow sound'); }
  }, 900); }
};
$('bSpeed').onclick = () => { const r = [1, .75, .5]; S.rate = r[(r.indexOf(S.rate) + 1) % 3]; save(); drawBar(); if (ready) P.setPlaybackRate(S.rate); };
$('bSave').onclick = () => {
  const it = cur(), m = mine(); if (it?.type !== 'video') return;
  const i = m.saved.findIndex(s => s[0] === it.id);
  i < 0 ? m.saved.unshift([it.id, it.title, it.ch]) : m.saved.splice(i, 1); save(); drawCurrent(); toast(i < 0 ? 'Saved. Find it under More.' : 'Removed');
};
function open(d, draw) { if (ready) P.pauseVideo(); draw(); $(d).showModal(); $(d).scrollTop = 0; }
for (const d of ['dMore']) {
  $(d).addEventListener('click', e => { if (e.target === $(d) || e.target.closest('[data-x]')) $(d).close(); });
  $(d).addEventListener('close', () => { document.body.append($('toast')); if (ready && started && cur()?.type === 'video') P.playVideo(); });
}
const top_ = t => `<div class="top"><h2>${t}</h2><button data-x>Done</button></div>`;
function more() {
  const m = mine(), les = LANGS[S.lang].channels.map(c => c.name);
  const chs = [...new Set([...channels().map(c => c.name), ...Object.keys(m.extra)])].sort((a, b) => les.includes(a) - les.includes(b));
  const box = (c, i) => `<label class="row"><span>${esc(c)}</span><input type="checkbox" data-c="${i}" ${m.off[c] ? '' : 'checked'}></label>`;
  $('dMore').firstElementChild.innerHTML = top_('More') + `
    <label class="row"><span>Go to the next video by itself</span><input type="checkbox" id="oa" ${S.autoNext ? 'checked' : ''}></label>
    <h3>${LANGS[S.lang].name}: native speakers</h3>${chs.map((c, i) => les.includes(c) ? '' : box(c, i)).join('')}
    <h3>Lessons for learners</h3>${chs.map((c, i) => les.includes(c) ? box(c, i) : '').join('')}
    <h3>Add videos</h3><p>Paste a Shorts link, or a channel ID starting with UC.${S.key ? ' You can also type an @handle.' : ''}</p><input id="nl" placeholder="youtube.com/shorts/…" autocapitalize="off" autocomplete="off"><button class="cta" id="nb">Add</button>
    <h3>Search all of YouTube</h3><p>Optional. With a free YouTube Data API key, the app keeps finding new videos as you run low. The key stays on this phone.</p><input id="kk" type="password" placeholder="API key" autocomplete="off" value="${esc(S.key)}"><button class="cta" id="kb">Save and search now</button>
    <h3>Saved</h3>${m.saved.length ? '' : '<p>Nothing saved yet.</p>'}${m.saved.map((s, i) => `<div class="row"><span>${esc(s[1] || 'Short')}<small>${esc(s[2])}</small></span><button data-p="${i}">Play</button></div>`).join('')}`;
  $('oa').onchange = e => { S.autoNext = e.target.checked; save(); };
  $('dMore').querySelectorAll('[data-c]').forEach(b => b.onchange = () => { const c = chs[b.dataset.c]; b.checked ? delete m.off[c] : m.off[c] = 1; save(); feed.length = at + 1; fill(); drawSide($('fnext'), feed[at + 1]); });
  $('dMore').querySelectorAll('[data-p]').forEach(b => b.onclick = () => { const s = m.saved[b.dataset.p]; feed.splice(at + 1, 0, {type: 'video', id: s[0], title: s[1], ch: s[2]}); $('dMore').close(); drawSide($('fnext'), feed[at + 1]); go(1); });
  $('kb').onclick = async () => { S.key = $('kk').value.trim(); save(); if (!S.key) return toast('Key removed'); toast('Searching…'); const n = await discover(true); if (n) { more(); toast(`Added ${n} videos`); } };
  $('nb').onclick = add;
}
async function add() {
  const m = mine(), t = $('nl').value.trim();
  const v = t.match(/(?:shorts\/|v=|youtu\.be\/)([\w-]{11})/), c = t.match(/UC[\w-]{22}/), h = t.match(/@[\w.-]+/);
  if (v) { (m.extra['Added by you'] ||= []).unshift([v[1], '']); feed.splice(at + 1, 0, {type: 'video', id: v[1], title: '', ch: 'Added by you'}); drawSide($('fnext'), feed[at + 1]); save(); more(); return toast('Added. It plays next.'); }
  let id = c?.[0], name = id && `Channel ${id.slice(0, 8)}…`;
  if (S.key && (id || h)) try {
    const j = await api('channels', id ? {part: 'snippet', id} : {part: 'snippet', forHandle: h[0]});
    if (!j.items?.length) return toast('No channel found'); id = j.items[0].id; name = j.items[0].snippet.title;
  } catch (e) { return toast(e.message, 5000); }
  if (!id) return toast(h ? 'An @handle needs an API key. Paste the channel ID instead.' : 'That doesn’t look like a Shorts link or channel ID', 5000);
  if (channels().some(x => x.id === id)) return toast('Already in your list');
  m.chans.push({id, name}); save(); more(); scoutNext(); toast('Channel added. Its Shorts will join your feed.');
}
$('bMore').onclick = () => open('dMore', more);

/* ---------- go ---------- */
new ResizeObserver(size).observe(stage);
drawBar(); size(); fill(); drawCurrent();
document.addEventListener('visibilitychange', () => { if (document.hidden && ready) P.pauseVideo(); });
const s = document.createElement('script'); s.src = 'https://www.youtube.com/iframe_api';
s.onerror = () => toast('Could not reach YouTube. Check your connection.', 6000); document.head.append(s);
navigator.serviceWorker?.register('sw.js').catch(() => {});
