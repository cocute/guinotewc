// Animaciones del final de partida: lluvia de oros y confeti al ganar, chaparrón gris al perder.
const matchFx = (() => {
  let canvas = null;
  let frame = 0;
  const reduced = () => window.matchMedia?.('(prefers-reduced-motion: reduce)').matches;

  function stop() {
    cancelAnimationFrame(frame);
    frame = 0;
    canvas?.remove();
    canvas = null;
    delete document.body.dataset.outcome;
  }

  // Dibuja partículas sobre el fondo del cartel final hasta que se acaban o se cierra.
  function run(particles, spawn, duration, paint) {
    const overlay = document.querySelector('#resultOverlay');
    canvas = document.createElement('canvas');
    canvas.className = 'fx-canvas';
    canvas.setAttribute('aria-hidden', 'true');
    overlay.prepend(canvas);
    const ratio = Math.min(2, window.devicePixelRatio || 1);
    const ctx = canvas.getContext('2d');
    let width = 0;
    let height = 0;
    const resize = () => {
      width = canvas.clientWidth;
      height = canvas.clientHeight;
      canvas.width = width * ratio;
      canvas.height = height * ratio;
      ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
    };
    resize();
    const own = canvas;
    let start = 0;
    let last = 0;
    const step = time => {
      if (canvas !== own) return;
      if (!start) start = last = time;
      const dt = Math.min(0.05, (time - last) / 1000);
      const age = (time - start) / 1000;
      last = time;
      if (canvas.clientWidth !== width || canvas.clientHeight !== height) resize();
      if (age < duration) spawn(particles, age, dt, width, height);
      ctx.clearRect(0, 0, width, height);
      for (let i = particles.length - 1; i >= 0; i--) {
        const p = particles[i];
        p.life += dt;
        if (p.y > height + 40 || p.life > p.max) { particles.splice(i, 1); continue; }
        paint(ctx, p, dt);
      }
      if (age < duration || particles.length) frame = requestAnimationFrame(step);
      else { canvas.remove(); canvas = null; }
    };
    frame = requestAnimationFrame(step);
  }

  const GOLD = ['#f0c77a', '#ffe08a', '#d9a441', '#fff3c4'];
  const CONFETTI = ['#e0523f', '#3f8f63', '#f0c77a', '#4a7bd0', '#fcf1da', '#c0397a'];

  function victory() {
    stop();
    document.body.dataset.outcome = 'win';
    if (reduced()) return;
    let cannons = 0;
    run([], (list, age, dt, width, height) => {
      // Dos cañonazos de confeti desde abajo y después lluvia de monedas de oros.
      if (cannons < 2 && age > cannons * 0.45) {
        const left = cannons % 2 === 0;
        for (let i = 0; i < 70; i++) {
          const angle = (left ? -60 : -120) * Math.PI / 180 + (Math.random() - 0.5) * 0.7;
          const speed = 520 + Math.random() * 480;
          list.push({
            kind: Math.random() < 0.25 ? 'coin' : 'paper', life: 0, max: 5,
            x: left ? -10 : width + 10, y: height * 0.85,
            vx: Math.cos(angle) * speed, vy: Math.sin(angle) * speed,
            size: 6 + Math.random() * 7, spin: Math.random() * 6, vs: (Math.random() - 0.5) * 14,
            color: CONFETTI[i % CONFETTI.length]
          });
        }
        cannons++;
      }
      if (age > 0.6 && Math.random() < dt * 18) {
        list.push({
          kind: 'coin', life: 0, max: 7, x: Math.random() * width, y: -20,
          vx: (Math.random() - 0.5) * 40, vy: 80 + Math.random() * 90,
          size: 9 + Math.random() * 8, spin: Math.random() * 6, vs: 3 + Math.random() * 5,
          color: GOLD[Math.floor(Math.random() * GOLD.length)]
        });
      }
    }, 3.4, (ctx, p, dt) => {
      p.vy += 620 * dt;
      p.vx *= 1 - 1.6 * dt;
      p.vy = Math.min(p.vy, p.kind === 'coin' ? 260 : 190);
      p.x += p.vx * dt + Math.sin(p.life * 5 + p.spin) * (p.kind === 'paper' ? 0.8 : 0);
      p.y += p.vy * dt;
      p.spin += p.vs * dt;
      const turn = Math.cos(p.spin);
      ctx.save();
      ctx.translate(p.x, p.y);
      ctx.globalAlpha = Math.min(1, (p.max - p.life) * 2);
      if (p.kind === 'coin') {
        // Moneda de oros que gira: elipse con brillo.
        ctx.scale(Math.max(0.15, Math.abs(turn)), 1);
        ctx.fillStyle = p.color;
        ctx.beginPath();
        ctx.arc(0, 0, p.size, 0, Math.PI * 2);
        ctx.fill();
        ctx.strokeStyle = '#a8741f';
        ctx.lineWidth = 1.5;
        ctx.stroke();
        ctx.beginPath();
        ctx.arc(0, 0, p.size * 0.55, 0, Math.PI * 2);
        ctx.stroke();
      } else {
        ctx.rotate(p.spin);
        ctx.scale(1, turn);
        ctx.fillStyle = p.color;
        ctx.fillRect(-p.size / 2, -p.size / 4, p.size, p.size / 2);
      }
      ctx.restore();
    });
  }

  function defeat() {
    stop();
    document.body.dataset.outcome = 'lose';
    if (reduced()) return;
    run([], (list, age, dt, width) => {
      // Chaparrón que arrecia y luego amaina.
      const rate = 90 * Math.sin(Math.min(1, age / 3.2) * Math.PI) + 12;
      for (let n = rate * dt; n > 0; n--) {
        if (n < 1 && Math.random() > n) break;
        list.push({
          life: 0, max: 4, x: Math.random() * (width + 80) - 40, y: -30,
          vx: -60, vy: 520 + Math.random() * 260, size: 12 + Math.random() * 14,
          alpha: 0.25 + Math.random() * 0.35
        });
      }
    }, 3.4, (ctx, p, dt) => {
      p.x += p.vx * dt;
      p.y += p.vy * dt;
      ctx.strokeStyle = `rgba(176, 196, 214, ${p.alpha})`;
      ctx.lineWidth = 1.4;
      ctx.beginPath();
      ctx.moveTo(p.x, p.y);
      ctx.lineTo(p.x + p.vx * 0.025, p.y + p.size);
      ctx.stroke();
    });
  }

  return { victory, defeat, stop };
})();
