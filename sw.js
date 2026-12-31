/* Network first so updates arrive; the saved copy opens the app with no signal. Change V when files change. */
const V = 'workout-log-2', FILES = ['./', 'index.html', 'manifest.webmanifest', 'icon-180.png', 'icon-512.png'];
self.addEventListener('install', e => e.waitUntil(caches.open(V).then(c => c.addAll(FILES)).then(() => self.skipWaiting())));
self.addEventListener('activate', e => e.waitUntil(caches.keys().then(k => Promise.all(k.filter(n => n.startsWith('workout-log-') && n !== V).map(n => caches.delete(n)))).then(() => self.clients.claim())));
self.addEventListener('fetch', e => {
  if (e.request.method !== 'GET') return;
  e.respondWith((async () => {
    const c = await caches.open(V), slow = new AbortController(), t = setTimeout(() => slow.abort(), 3000);
    try {
      const r = await fetch(e.request, { signal: slow.signal });
      if (r.ok || r.type === 'opaque') c.put(e.request, r.clone());
      return r;
    } catch {
      return (await c.match(e.request, { ignoreSearch: true })) || (e.request.mode === 'navigate' ? c.match('./') : Response.error());
    } finally { clearTimeout(t); }
  })());
});
