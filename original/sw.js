// Caché para jugar sin conexión. Sube VERSION al publicar cambios.
const VERSION = 'guinote-v16';
const CORE = [
  './', 'index.html', 'style.css?v=16', 'rivals.js?v=16', 'audio.js?v=16', 'fx.js?v=16', 'parejas.js?v=16', 'game.js?v=16', 'app.js?v=16', 'manifest.webmanifest',
  'assets/icon-192.png', 'assets/icon-512.png', 'assets/rivals/julian.webp', 'assets/rivals/vera.webp', 'assets/rivals/dario.webp',
  ...['oros', 'copas', 'espadas', 'bastos'].flatMap(suit =>
    [1, 2, 3, 4, 5, 6, 7, 10, 11, 12].map(rank => `assets/cards/${suit}-${rank}.webp?v=3`))
];

self.addEventListener('install', event => {
  event.waitUntil(caches.open(VERSION).then(cache => cache.addAll(CORE)).then(() => self.skipWaiting()));
});

self.addEventListener('activate', event => {
  event.waitUntil(caches.keys()
    .then(keys => Promise.all(keys.filter(key => key !== VERSION).map(key => caches.delete(key))))
    .then(() => self.clients.claim()));
});

// Código (html, js, css): red primero, para recibir siempre la última versión; sin conexión, la caché.
// Cartas, retratos y voces: caché primero; las voces se guardan la primera vez que suenan.
self.addEventListener('fetch', event => {
  const { request } = event;
  const url = new URL(request.url);
  if (request.method !== 'GET' || url.origin !== location.origin || request.headers.has('range')) return;
  const store = response => {
    if (response.ok) {
      const copy = response.clone();
      caches.open(VERSION).then(cache => cache.put(request, copy));
    }
    return response;
  };
  const isAsset = url.pathname.includes('/assets/');
  event.respondWith(isAsset
    ? caches.match(request).then(hit => hit || fetch(request).then(store))
    : fetch(request).then(store).catch(() => caches.match(request, { ignoreSearch: request.mode === 'navigate' })));
});
