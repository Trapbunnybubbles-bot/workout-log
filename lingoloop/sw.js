/* Keeps this folder separate from any app hosted one level up. It has no fetch handler, so everything loads from the network. */
self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', e => e.waitUntil(self.clients.claim()));
