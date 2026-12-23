const tableAudio = (() => {
  let muted = false;
  let context;
  let output;
  let noise;
  let speaking = null;
  let priority = 0;
  let queued = null;
  let hushUntil = 0; // tras el toc toc de las cuarenta nadie habla hasta que acaba
  const hushTimers = new Set();
  let voicesOff = false;
  try {
    muted = localStorage.getItem('guinote-muted') === '1';
    voicesOff = localStorage.getItem('guinote-voices') === '0';
  } catch {}

  // El retrato «habla» (body[data-talking]) mientras suena la voz; sin voz, lo que se tardaría en leer la frase.
  let mouthTimer = 0;
  function talking(on, seconds = 0) {
    clearTimeout(mouthTimer);
    if (on) document.body.dataset.talking = 'true';
    else delete document.body.dataset.talking;
    if (on && seconds) mouthTimer = setTimeout(() => talking(false), seconds * 1000);
  }

  function stopVoice() {
    hushTimers.forEach(clearTimeout);
    hushTimers.clear();
    hushUntil = 0;
    queued = null;
    if (speaking) speaking.pause();
    speaking = null;
    priority = 0;
    talking(false);
  }

  function unlock() {
    if (muted) return;
    const AudioEngine = window.AudioContext || window.webkitAudioContext;
    if (!AudioEngine) return;
    try {
      if (!context) {
        context = new AudioEngine();
        output = context.createGain();
        output.connect(context.destination);
      }
      if (context.state === 'suspended') context.resume().catch(() => {});
    } catch {}
  }

  function tone(frequency, start, duration, volume, type = 'sine', slideTo) {
    const source = context.createOscillator();
    const gain = context.createGain();
    source.type = type;
    source.frequency.setValueAtTime(frequency, start);
    if (slideTo) source.frequency.exponentialRampToValueAtTime(slideTo, start + duration);
    gain.gain.setValueAtTime(0.001, start);
    gain.gain.exponentialRampToValueAtTime(volume, start + 0.012);
    gain.gain.exponentialRampToValueAtTime(0.001, start + duration);
    source.connect(gain).connect(output);
    source.start(start);
    source.stop(start + duration);
  }

  function paper(start, duration, volume, frequency, type = 'bandpass') {
    if (!noise) {
      noise = context.createBuffer(1, Math.ceil(context.sampleRate * 0.3), context.sampleRate);
      const samples = noise.getChannelData(0);
      for (let i = 0; i < samples.length; i++) samples[i] = Math.random() * 2 - 1;
    }
    const source = context.createBufferSource();
    const filter = context.createBiquadFilter();
    const gain = context.createGain();
    source.buffer = noise;
    filter.type = type;
    filter.frequency.value = frequency;
    gain.gain.setValueAtTime(volume, start);
    gain.gain.exponentialRampToValueAtTime(0.001, start + duration);
    source.connect(filter).connect(gain).connect(output);
    source.start(start);
    source.stop(start + duration);
  }

  const HAPTICS = { cut: [30, 40, 60], forty: [40, 60, 40, 60, 90], twenty: [40, 60, 60], fanfare: [60, 80, 120], sad: [120] };
  function vibrate(event) {
    if (muted || !HAPTICS[event] || !navigator.vibrate) return;
    try { navigator.vibrate(HAPTICS[event]); } catch {}
  }

  function effect(event, delay = 0) {
    vibrate(event);
    if (muted || context?.state !== 'running') return;
    if (event === 'forty') hushUntil = Date.now() + 700;
    const now = context.currentTime + delay;
    const notes = (list, step = 0.085, length = 0.18, volume = 0.065, type) =>
      list.forEach((frequency, index) => tone(frequency, now + step * index, length, volume, type));
    switch (event) {
      case 'card':
        paper(now, 0.09, 0.19, 1700);
        tone(130, now, 0.065, 0.075);
        break;
      case 'draw':
        paper(now, 0.10, 0.12, 1250);
        paper(now + 0.11, 0.09, 0.10, 1850);
        break;
      case 'win':
        notes([392, 523]);
        break;
      case 'coins':
        // Tantos gordos para ti: monedas sobre la mesa.
        [0, 0.07, 0.15, 0.26].forEach((delay, i) => {
          tone(1760 + i * 140, now + delay, 0.12, 0.05, 'triangle');
          tone(2637 + i * 90, now + delay + 0.01, 0.08, 0.025, 'sine');
        });
        break;
      case 'cut':
        // Golpe seco de triunfo sobre la mesa.
        paper(now, 0.16, 0.5, 300, 'lowpass');
        tone(95, now, 0.2, 0.16, 'sine', 50);
        paper(now + 0.015, 0.06, 0.25, 2400);
        break;
      case 'sad':
        // Trombón triste: wah, wah, wah, waaah.
        [[311, 294], [294, 277], [277, 262], [262, 220]].forEach(([from, to], i) =>
          tone(from, now + i * 0.32, i === 3 ? 0.75 : 0.28, 0.05, 'sawtooth', to));
        break;
      case 'zero':
        tone(220, now, 0.14, 0.04, 'triangle', 180);
        tone(165, now + 0.13, 0.2, 0.04, 'triangle', 140);
        break;
      case 'swap':
        paper(now, 0.08, 0.14, 2000);
        paper(now + 0.09, 0.08, 0.14, 1500);
        tone(660, now + 0.17, 0.12, 0.045, 'triangle');
        tone(990, now + 0.24, 0.16, 0.045, 'triangle');
        break;
      case 'twenty':
        notes([440, 554, 659]);
        break;
      case 'forty':
        // Toc, toc con los nudillos por debajo de la mesa, y luego la musiquilla.
        [0, 0.24].forEach(delay => {
          tone(165, now + delay, 0.14, 0.4, 'sine', 80);
          // El altavoz de un móvil no da graves: el golpe de madera va en los medios.
          tone(430, now + delay, 0.08, 0.32, 'triangle', 230);
          tone(860, now + delay, 0.035, 0.1, 'triangle', 520);
          paper(now + delay, 0.05, 0.6, 1100, 'lowpass');
        });
        [392, 494, 587, 784].forEach((frequency, i) => tone(frequency, now + 0.62 + i * 0.09, 0.22, 0.05, 'triangle'));
        break;
      case 'arrastre':
        notes([392, 370, 349, 330], 0.11, 0.2, 0.045, 'triangle');
        break;
      case 'vueltas':
        notes([262, 330, 392, 330, 392, 523], 0.09, 0.16, 0.055, 'triangle');
        break;
      case 'fanfare':
        notes([523, 523, 523, 659, 784], 0.1, 0.22, 0.06, 'triangle');
        tone(1047, now + 0.55, 0.6, 0.06, 'triangle');
        break;
      case 'end':
        notes([330, 392, 523]);
        break;
    }
  }

  function play(rival, event, index, importance) {
    const clip = document.querySelector('#rivalVoice');
    const url = `assets/voices/${rival.id}-${event}-${index}.m4a`;
    if (speaking) speaking.pause();
    clip.src = url;
    clip.volume = 0.92;
    speaking = clip;
    document.body.dataset.speaker = rival.id; // solo se mueve el retrato de quien habla
    priority = importance;
    const done = () => {
      if (speaking !== clip || clip.getAttribute('src') !== url) return;
      talking(false);
      speaking = null;
      priority = 0;
      const next = queued;
      queued = null;
      if (next && !muted && !voicesOff) play(...next);
    };
    clip.onplaying = () => { if (speaking === clip) talking(rival.id !== 'tu'); };
    clip.onended = done;
    clip.onerror = done;
    clip.play().catch(done);
  }

  // Más importante interrumpe; igual o menos importante espera turno si importa (>= 2) o se descarta.
  function voice(rival, event, index, importance = 1) {
    const wait = hushUntil - Date.now();
    if (wait > 0) {
      // Durante el toc toc se calla quien esté hablando; después van, por orden, los que tenían algo que decir.
      if (speaking) { speaking.pause(); speaking = null; priority = 0; talking(false); }
      const timer = setTimeout(() => {
        hushTimers.delete(timer);
        hushUntil = 0;
        voice(rival, event, index, importance);
      }, wait);
      hushTimers.add(timer);
      return;
    }
    if (muted || voicesOff) {
      if (rival.id === 'tu') return; // tu voz no tiene retrato que mover
      document.body.dataset.speaker = rival.id;
      const text = rival.lines?.[event.split('-')[0]]?.[index] || '';
      return talking(true, Math.min(4, Math.max(1.2, text.length * 0.055)));
    }
    if (!speaking || importance > priority) return play(rival, event, index, importance);
    if (importance >= 2) queued = [rival, event, index, importance];
  }

  return {
    unlock, effect, voice, stopVoice,
    isMuted: () => muted,
    voicesOn: () => !voicesOff,
    // Las voces de los rivales se apagan aparte de los efectos de sonido.
    toggleVoices() {
      voicesOff = !voicesOff;
      try { localStorage.setItem('guinote-voices', voicesOff ? '0' : '1'); } catch {}
      if (voicesOff) stopVoice();
    },
    toggle() {
      muted = !muted;
      try { localStorage.setItem('guinote-muted', muted ? '1' : '0'); } catch {}
      if (output) output.gain.value = muted ? 0 : 1;
      if (muted) stopVoice(); else unlock();
    }
  };
})();
