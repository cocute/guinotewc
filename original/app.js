// Instalar como app y pantalla completa.
(() => {
  if (location.hostname === 'appassets.androidplatform.net') return;
  const button = document.querySelector('#appBtn');
  const installed = () => ['fullscreen', 'standalone', 'minimal-ui'].some(mode => matchMedia(`(display-mode: ${mode})`).matches)
    || navigator.standalone === true;
  const ios = /iphone|ipad|ipod/i.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
  const touch = matchMedia('(pointer: coarse)').matches;
  const canFullscreen = document.fullscreenEnabled && document.documentElement.requestFullscreen;
  let prompt = null;
  let mode = null;

  function setMode(next) {
    mode = next;
    button.hidden = !mode;
    button.dataset.mode = mode || '';
    const label = mode === 'fullscreen'
      ? (document.fullscreenElement ? 'Salir de pantalla completa' : 'Pantalla completa')
      : 'Instalar como app';
    button.setAttribute('aria-label', label);
    button.title = label;
  }

  // Qué ofrece el botón: instalar (Android/escritorio), instrucciones (iPhone) o pantalla completa.
  function refresh() {
    if (installed()) return setMode(null);
    if (prompt) return setMode('install');
    if (ios) return setMode('ios');
    setMode(touch && canFullscreen ? 'fullscreen' : null);
  }

  addEventListener('beforeinstallprompt', event => {
    event.preventDefault();
    prompt = event;
    refresh();
    let seen = 0;
    try { seen = Number(localStorage.getItem('guinote-install-hint')) || 0; } catch {}
    if (Date.now() - seen > 7 * 864e5) {
      try { localStorage.setItem('guinote-install-hint', String(Date.now())); } catch {}
      setTimeout(() => typeof toast === 'function' && toast('Puedes instalar Guiñote como app con el botón ⤓ de arriba'), 2500);
    }
  });
  addEventListener('appinstalled', () => {
    prompt = null;
    refresh();
    if (typeof toast === 'function') toast('¡Instalado! Ábrelo desde su icono para jugar a pantalla completa');
  });
  document.addEventListener('fullscreenchange', refresh);

  button.addEventListener('click', async () => {
    if (mode === 'install' && prompt) {
      prompt.prompt();
      await prompt.userChoice.catch(() => {});
      prompt = null;
      refresh();
    } else if (mode === 'ios') {
      document.querySelector('#installDialog').showModal();
    } else if (mode === 'fullscreen') {
      if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
      else document.documentElement.requestFullscreen({ navigationUI: 'hide' }).catch(() => {});
    }
  });
  const close = () => document.querySelector('#installDialog').close();
  document.querySelector('#closeInstall').onclick = close;
  document.querySelector('#okInstall').onclick = close;

  refresh();
})();
