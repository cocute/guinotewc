const SUITS={oros:{name:'Oros',color:'#c18a16'},copas:{name:'Copas',color:'#a42d2d'},espadas:{name:'Espadas',color:'#406b7a'},bastos:{name:'Bastos',color:'#51773a'}};
const RANKS=[1,2,3,4,5,6,7,10,11,12];
const NAMES={1:'As',2:'Dos',3:'Tres',4:'Cuatro',5:'Cinco',6:'Seis',7:'Siete',10:'Sota',11:'Caballo',12:'Rey'};
const POINTS={1:11,3:10,12:4,10:3,11:2,2:0,4:0,5:0,6:0,7:0};
const POWER={1:10,3:9,12:8,10:7,11:6,7:5,6:4,5:3,4:2,2:1};
const SUIT_ORDER=['oros','copas','espadas','bastos'];
const FULL_DECK = SUIT_ORDER.flatMap(suit => RANKS.map(rank => ({ suit, rank, id: `${suit}-${rank}` })));
const CARD_BY_ID = Object.fromEntries(FULL_DECK.map(card => [card.id, card]));
// La partida se juega a 101. Los primeros 50 tantos son «malas»; desde 51, «buenas».
const TARGET = 101;
const BUENAS = 51;
const SAVE_KEY = 'guinote-partida-v2';
// Gesto del retrato para cada reacción del rival.
const GESTURES = {
  bigWin: 'cheer', cut: 'cut', last: 'cheer', endWin: 'champ', swap: 'sly', twenty: 'twenty', forty: 'forty',
  bigLose: 'ouch', trumped: 'angry', lastLost: 'lose', endLose: 'lose', zero: 'meh', youSing: 'skeptic',
  arrastre: 'think', vueltas: 'cheer', hurry: 'hurry', buenas: 'cool', playerBuenas: 'skeptic', streak: 'ouch',
  mateHello: 'hello', mateWin: 'cheer', mateLoad: 'win', mateOops: 'angry', mateLose: 'ouch', mateSing: 'cheer', mateVictory: 'champ', mateDefeat: 'lose'
};
// Emoticono que salta junto al retrato; algunos gestos cambian según el carácter de cada rival.
const EMOTES = {
  hello: { julian: '👋', vera: '😏', dario: '👋' }, think: '🤔', win: { julian: '😌', vera: '😉', dario: '😁' },
  cheer: { julian: '😆', vera: '💅', dario: '👏' }, cut: '💥', champ: '🏆', sly: '😏',
  twenty: { julian: '🎶', vera: '😘', dario: '🎵' }, forty: { julian: '🎉', vera: '🥂', dario: '💃' },
  ouch: { julian: '😱', vera: '😵', dario: '😩' }, angry: { julian: '😤', vera: '🙄', dario: '😠' },
  lose: { julian: '😮‍💨', vera: '😒', dario: '😅' }, meh: '😑', skeptic: '🧐', hurry: '⏰', cool: '😎'
};
const HURRY_AFTER = 17000;
let state={}, timers=[];
const $=s=>document.querySelector(s);
const els={cpuHand:$('#cpuHand'),playerHand:$('#playerHand'),cpuSlot:$('#cpuSlot'),playerSlot:$('#playerSlot'),deck:$('#deck'),deckCount:$('#deckCount'),trumpCard:$('#trumpCard'),cpuScore:$('#cpuScore'),playerScore:$('#playerScore'),trickCount:$('#trickCount'),message:$('#message'),canteActions:$('#canteActions'),phase:$('#phaseLabel'),cpuCards:$('#cpuCardsLabel'),playerCards:$('#playerCardsLabel'),result:$('#resultOverlay')};

function shuffle(a){for(let i=a.length-1;i>0;i--){const j=Math.floor(Math.random()*(i+1));[a[i],a[j]]=[a[j],a[i]]}return a}
function makeDeck(){return shuffle(FULL_DECK.slice())}
let rivalRotation = [];

// Asientos: en el 1 contra 1, tú y el rival. En el 2 contra 2, los cuatro de PAIR_SEATS; los tantos van por bandos (sideOf).
const seats = () => state.pairs ? PAIR_SEATS : ['player', 'cpu'];
const nextSeat = who => state.pairs ? nextPairSeat(who) : otherSide(who);
const teamOf = who => state.pairs ? [who, PAIR_MATE[who]] : [who];
const personOf = who => state.pairs ? state.cast[who] : state.rival;
const nameOf = who => who === 'player' ? 'tú' : personOf(who).name;
const sideName = side => side === 'player' ? 'vuestra pareja' : state.pairs ? `${nameOf('right')} y ${nameOf('left')}` : state.rival.name;
const anyRival = () => state.pairs ? (Math.random() < 0.5 ? 'right' : 'left') : 'cpu';
const handsEmpty = () => seats().every(who => !state[who].length);
const stockLive = () => Boolean(state.stock.length || state.trump);
const bySeat = make => Object.fromEntries(seats().map(who => [who, make(who)]));

function nextRival(previous) {
  if (!rivalRotation.length) {
    rivalRotation = shuffle(RIVALS.slice());
    if (rivalRotation[0] === previous) rivalRotation.push(rivalRotation.shift());
  }
  return rivalRotation.shift();
}

// Saca las frases como de un saco: no repite ninguna hasta haber dicho todas las de esa situación.
function pickLine(event, seat = anyRival()) {
  const { lastLines } = state;
  const rival = personOf(seat);
  const key = state.pairs ? `${seat}:${event}` : event;
  const count = rival.lines[event].length;
  let bag = lastLines[key];
  if (!Array.isArray(bag) || !bag.length) {
    const previous = Array.isArray(bag) ? bag.last : undefined;
    bag = shuffle([...Array(count).keys()]);
    if (count > 1 && bag[bag.length - 1] === previous) bag.unshift(bag.pop());
    lastLines[key] = bag;
  }
  const index = bag.pop();
  bag.last = index;
  return index;
}

// En las veinte se dice el palo («¡Veinte en oros!»); las cuarenta son siempre en triunfo. La frase lleva {palo} y hay una voz por palo.
function reactRival(event, speak = true, importance = 1, suit = '', seat = anyRival()) {
  const rival = personOf(seat);
  const choices = rival.lines[event];
  const index = pickLine(event, seat);
  const gesture = GESTURES[event] || event;
  const portrait = portraitOf(seat);
  const emote = state.pairs ? $(`#emote-${seat}`) : $('#rivalEmote');
  const line = $('#rivalLine');
  portrait.dataset.gesture = '';
  portrait.dataset.big = '';
  emote.dataset.show = '';
  line.dataset.pop = '';
  void portrait.offsetWidth; // reinicia las animaciones aunque se repita el gesto
  portrait.dataset.gesture = gesture;
  portrait.dataset.big = String(importance >= 2);
  const face = EMOTES[gesture];
  emote.textContent = (typeof face === 'object' ? face[rival.id] : face) || '';
  emote.dataset.show = String(Boolean(emote.textContent));
  line.dataset.pop = 'true';
  line.textContent = choices[index].replace('{palo}', suit);
  state.speaker = rival.name;
  if (state.pairs) {
    $('#pairSpeaker').textContent = `${rival.name}: `;
    $('#pairLine').textContent = line.textContent;
  }
  if (speak) {
    tableAudio.voice(rival, suit ? `${event}-${suit}` : event, index, importance);
    state.lastSpoke = state.trick;
  }
  return { rival, event, index };
}
const portraitOf = seat => state.pairs ? $(`#face-${seat}`) : $('#rivalPortrait');

function resetTimers() {
  timers.forEach(clearTimeout);
  timers = [];
}

function showRival(rival) {
  for (const id of ['scoreRival', 'slotRival', 'rivalName', 'finalRival']) $(`#${id}`).textContent = rival.name;
  $('#rivalRole').textContent = rival.role;
  $('#rivalInitial').textContent = rival.initial;
  $('#rivalPortrait').dataset.rival = rival.id;
  $('#rivalImage').src = `assets/rivals/${rival.id}.webp`;
}

// Coloca a cada personaje en su sitio y adapta los rótulos al modo de juego.
function showTable() {
  const { pairs, cast } = state;
  document.body.dataset.pairs = String(Boolean(pairs));
  showRival(state.rival);
  $('#scoreMe').textContent = $('#finalMe').textContent = pairs ? 'Nosotros' : 'Tú';
  if (!pairs) return;
  $('#scoreRival').textContent = $('#finalRival').textContent = 'Ellos';
  $('#slotRival').textContent = cast.mate.name;
  for (const seat of ['left', 'mate', 'right']) {
    $(`#name-${seat}`).textContent = cast[seat].name;
    portraitOf(seat).dataset.rival = cast[seat].id;
    $(`#photo-${seat}`).src = `assets/rivals/${cast[seat].id}.webp`;
    if (seat !== 'mate') $(`#slot-${seat}`).textContent = cast[seat].name;
  }
}

// Nueva partida completa: personajes nuevos y marcador a cero. En el 2 contra 2 va rotando quién es tu pareja.
function newGame(speak = false, pairs = state.pairs ?? savedMode() === 'parejas') {
  resetTimers();
  fx('stop');
  tableAudio.stopVoice();
  const picked = nextRival(state.pairs ? state.cast.mate : state.rival);
  const [right, left] = pairs ? shuffle(RIVALS.filter(one => one !== picked)) : [];
  const rival = pairs ? right : picked;
  state = {
    pairs, rival, cast: pairs ? { right, mate: picked, left } : { cpu: rival },
    lastLines: {}, greetingPending: !speak, lastSpoke: -9, buenasSaid: { player: false, cpu: false },
    scores: { player: 0, cpu: 0 }, hand: 1, vueltas: false, leader: 'player', matchOver: false
  };
  showTable();
  dealHand();
  state.greeting = pairs ? reactRival('mateHello', speak, 1, '', 'mate') : reactRival('hello', speak);
  render();
  setMessage('Tu turno', pairs ? `Vas con ${picked.name} · elige una carta` : 'Partida a 101 · elige una carta');
}
const MODE_KEY = 'guinote-modo';
function savedMode() { try { return localStorage.getItem(MODE_KEY); } catch { return null; } }

// Reparte una mano. Los tantos de la partida (state.scores) se conservan entre manos.
function dealHand() {
  const deck = makeDeck();
  const trump = deck.pop();
  Object.assign(state, bySeat(() => deck.splice(0, 6)), {
    trump, trumpSuit: trump.suit,
    stock: deck, table: [], seen: [], turn: state.leader, lastTrickWinner: null, lastTrickPoints: 0,
    canteRight: null, tricksWon: { player: 0, cpu: 0 }, handScores: { player: 0, cpu: 0 },
    announced: bySeat(() => new Set()), known: bySeat(() => []), voids: bySeat(() => new Set()), pendingCante: null,
    canteDeclined: false, swapSkipped: false, oops: false, trick: 1, busy: false, ended: false, betweenHands: false, arrastreAnnounced: false, keyboardPlay: false,
    pairNotified: new Set(), cpuLostRun: 0, crossedBuenas: null, turnSince: 0, hurried: false
  });
  els.result.hidden = true;
  hideCanteOptions();
}

// Nadie llegó a 101: se juega otra mano «de vueltas» con los puntos acumulados. Sale el otro jugador.
function startNextHand() {
  resetTimers();
  state.hand++;
  state.vueltas = true;
  state.leader = nextSeat(state.leader);
  dealHand();
  render();
  if (state.turn !== 'player') {
    setMessage(`De vueltas · sale ${nameOf(state.turn)}`, `Gana quien llegue antes a ${TARGET}`);
    later(cpuPlay, 1100);
  } else {
    setMessage('De vueltas · sales tú', `Gana quien llegue antes a ${TARGET}`);
  }
}

function addPoints(who, points) {
  if (!points) return;
  // Entrar en buenas da para un comentario del rival (una vez por partida y jugador).
  if (state.scores[who] < BUENAS && state.scores[who] + points >= BUENAS && state.buenasSaid && !state.buenasSaid[who]) {
    state.buenasSaid[who] = true;
    state.crossedBuenas = who;
  }
  state.scores[who] += points;
  state.handScores[who] += points;
  bumpScore(who, points);
}

function bumpScore(who, points) {
  const box = $(who === 'player' ? '.player-score' : '.opponent-score');
  if (!box) return;
  const chip = document.createElement('span');
  chip.className = 'score-chip';
  chip.textContent = `+${points}`;
  chip.addEventListener('animationend', () => chip.remove());
  box.appendChild(chip);
}

function later(fn,ms){const t=setTimeout(fn,ms);timers.push(t);return t}
function suitPip(suit,x,y,scale=1){const color=SUITS[suit].color,shapes={oros:`<circle r="8" fill="#d9a62e" stroke="#875d0a" stroke-width="1.3"/><circle r="4.6" fill="none" stroke="#fff0a8" stroke-width="1.2"/><path d="M-4 0h8M0-4v8" stroke="#9a6c10" stroke-width=".8"/>`,copas:`<path d="M-8-7h16v3c0 5-3.2 8-7 9v5h5v2H-6v-2h5V5c-3.8-1-7-4-7-9Z" fill="${color}" stroke="#711b1b" stroke-width="1"/><path d="M-6-4h12" stroke="#f0b08f" stroke-width="1.2"/>`,espadas:`<path d="M0-12 3 4 0 8-3 4Z" fill="#dce8e6" stroke="${color}" stroke-width="1.2"/><path d="M-7 5h14M-3 9h6M0 5v8" stroke="${color}" stroke-width="1.8" stroke-linecap="round"/>`,bastos:`<path d="M-3 11C-2 5-4 1-3-5c.6-4 2-7 4-7 3 1 4 4 3 7C3-1 1 2 2 6l2 5Z" fill="#9a6a2e" stroke="#4a5f2d" stroke-width="1.2"/><path d="M-3-3 3-1M-2 4 2 6" stroke="#6e963f" stroke-width="2"/>`};return `<g transform="translate(${x} ${y}) scale(${scale})">${shapes[suit]}</g>`}
function figureArt(c){const s=SUITS[c.suit],pip=suitPip(c.suit,41,73,.72);if(c.rank===12)return `<g stroke="${s.color}" stroke-width="1.3"><path d="M31 50 34 41l7 7 7-7 3 9" fill="#d9ad43"/><circle cx="41" cy="55" r="8" fill="#e7bd91"/><path d="M27 89q2-23 14-23t14 23Z" fill="${s.color}"/><path d="M31 88 41 68l10 20" fill="#f1ddad"/></g>${pip}`;if(c.rank===11)return `<g stroke="${s.color}" stroke-width="1.3"><path d="M25 85q5-14 13-18l-5-12 5-12q15 7 18 21l-8 4 7 17Z" fill="#e7d4ae"/><path d="M36 45q8 1 14 10l-7 4" fill="none"/><circle cx="45" cy="53" r="1.5" fill="#172421"/></g>${pip}`;return `<g stroke="${s.color}" stroke-width="1.3"><circle cx="41" cy="54" r="8" fill="#e7bd91"/><path d="M30 48q11-12 22 0l-4 3q-7-5-14 0Z" fill="${s.color}"/><path d="M27 89q2-24 14-24t14 24Z" fill="#eed9aa"/><path d="M28 82q13-9 26 0" fill="none"/></g>${pip}`}
function cardSVG(c){const s=SUITS[c.suit],n=c.rank,figure=n>=10;let center='';if(figure){center=`${figureArt(c)}<text x="41" y="99" text-anchor="middle" font-size="7" fill="${s.color}" font-family="Georgia" font-weight="bold" letter-spacing="1">${NAMES[n].toUpperCase()}</text>`}else{center=Array.from({length:Math.min(n,7)},(_,i)=>{const cols=n>4?2:1,x=cols===2?(i%2?57:25):41,y=34+Math.floor(i/cols)*22;return suitPip(c.suit,x,y,.72)}).join('')}const corner=suitPip(c.suit,11,27,.42);return `<svg viewBox="0 0 82 126" xmlns="http://www.w3.org/2000/svg"><rect x="2" y="2" width="78" height="122" rx="6" fill="#f8efd9" stroke="${s.color}" stroke-width="1.2"/><path d="M7 19h16M59 107h16" stroke="${s.color}" opacity=".45"/><text x="10" y="15" font-size="12" font-family="Georgia" font-weight="bold" fill="${s.color}">${n}</text>${corner}${center}<g transform="rotate(180 41 63)"><text x="10" y="15" font-size="12" font-family="Georgia" font-weight="bold" fill="${s.color}">${n}</text>${corner}</g></svg>`}
function cardEl(card, hidden = false, playable = false) {
  const element = document.createElement(playable ? 'button' : 'div');
  element.className = hidden ? 'card card-back' : 'card';
  if (hidden) {
    element.setAttribute('aria-hidden', 'true');
    return element;
  }
  if (playable) element.type = 'button';
  element.dataset.id = card.id;
  const label = `${NAMES[card.rank]} de ${SUITS[card.suit].name}`;
  element.setAttribute('aria-label', playable && card.suit === state.trumpSuit ? `${label}, triunfo` : label);
  const face = document.createElement('img');
  face.className = 'card-face';
  face.src = `assets/cards/${card.id}.webp?v=3`;
  face.alt = playable ? '' : label;
  face.draggable = false;
  face.decoding = 'async';
  face.addEventListener('error', () => { element.innerHTML = cardSVG(card); }, { once: true });
  element.appendChild(face);
  return element;
}
function compareCards(a,b){const group=c=>c.suit===state.trumpSuit?-1:SUIT_ORDER.indexOf(c.suit);return group(a)-group(b)||POINTS[b.rank]-POINTS[a.rank]||POWER[b.rank]-POWER[a.rank]}
function renderHand(who) {
  const isPlayer = who === 'player';
  const container = isPlayer ? els.playerHand : els.cpuHand;
  const hand = isPlayer ? state.player.slice().sort(compareCards) : state.cpu;
  const legal = isPlayer && state.turn === 'player' && !state.busy && !state.ended ? legalCards('player') : [];
  const pairs = isPlayer ? eligibleCantes('player') : [];
  container.replaceChildren(...hand.map(card => {
    const element = cardEl(card, !isPlayer, isPlayer);
    if (isPlayer) {
      element.disabled = !legal.includes(card);
      element.classList.toggle('disabled', element.disabled);
      element.classList.toggle('legal', !element.disabled);
      element.classList.toggle('trump-in-hand', card.suit === state.trumpSuit);
      if ((card.rank === 12 || card.rank === 10) && pairs.includes(card.suit)) {
        element.dataset.pair = cantePoints(card.suit);
        element.setAttribute('aria-label', `${NAMES[card.rank]} de ${SUITS[card.suit].name}, pareja para cantar ${cantePoints(card.suit)}`);
      }
      element.addEventListener('click', event => {
        tableAudio.unlock();
        if (state.greetingPending) {
          tableAudio.voice(state.greeting.rival, state.greeting.event, state.greeting.index, 1);
          state.greetingPending = false;
        }
        state.keyboardPlay = event.detail === 0;
        playCard('player', card.id);
      });
    }
    return element;
  }));
  (isPlayer ? els.playerCards : els.cpuCards).textContent = `${hand.length} carta${hand.length === 1 ? '' : 's'}`;
}

function renderScore(who) {
  const score = state.scores[who];
  const box = $(who === 'player' ? '.player-score' : '.opponent-score');
  (who === 'player' ? els.playerScore : els.cpuScore).textContent = score;
  const tally = $(who === 'player' ? '#playerTally' : '#cpuTally');
  tally.textContent = score >= TARGET ? '¡101!' : score >= BUENAS ? `buenas · faltan ${TARGET - score}` : `malas · faltan ${TARGET - score}`;
  box.dataset.tally = score >= BUENAS ? 'buenas' : 'malas';
  box.style?.setProperty('--progress', `${Math.min(100, score / TARGET * 100)}%`);
}

function render() {
  document.body.dataset.turn = sideOf(state.turn);
  document.body.dataset.seat = state.turn;
  document.body.dataset.busy = String(state.busy);
  if (state.pairs) for (const seat of ['left', 'mate', 'right']) $(`#cards-${seat}`).textContent = `${state[seat].length} carta${state[seat].length === 1 ? '' : 's'}`;
  else renderHand('cpu');
  renderHand('player');
  renderScore('player');
  renderScore('cpu');
  els.trickCount.textContent = `${Math.min(state.trick, state.pairs ? 10 : 20)} / ${state.pairs ? 10 : 20}`;
  $('#handLabel').textContent = state.vueltas ? (state.hand > 2 ? `Vueltas ${state.hand - 1}` : 'De vueltas') : 'Baza';
  const remaining = state.stock.length + Number(Boolean(state.trump));
  els.deckCount.textContent = remaining;
  els.deck.classList.toggle('empty', !remaining);
  $('#trumpSuit').textContent = SUITS[state.trumpSuit].name;
  els.trumpCard.replaceChildren(...(state.trump ? [cardEl(state.trump)] : []));
  document.body.dataset.phase = remaining ? 'libre' : 'arrastre';
  els.phase.textContent = remaining ? `A ${TARGET} · fase libre, cualquier palo` : state.pairs ? 'Arrastre · si la baza es vuestra, basta con asistir' : 'Arrastre · asiste, monta o falla si puedes';
  $('#lastTrick').textContent = state.lastTrickWinner
    ? `Última baza: ${nameOf(state.lastTrickWinner)} · ${state.lastTrickPoints} tantos`
    : '';
  renderTable();
  notifyPairs();
  if (state.keyboardPlay && !state.busy && state.turn === 'player' && document.activeElement === document.body) {
    els.playerHand.querySelector('.legal')?.focus({ preventScroll: true });
  }
  if (!state.busy && !state.ended && state.turn === 'player' && !state.pendingCante) saveGame();
}
// Avisa una vez por palo cuando tienes Rey y Sota sin cantar.
function notifyPairs() {
  if (!state.pairNotified || state.ended) return;
  const fresh = eligibleCantes('player').filter(suit => !state.pairNotified.has(suit));
  if (!fresh.length) return;
  fresh.forEach(suit => state.pairNotified.add(suit));
  if (state.pendingCante || (hasCanteRight('player') && !state.canteDeclined)) return; // ya se le está ofreciendo (o se le va a ofrecer) cantar
  const suit = fresh[0];
  toast(`Tienes ${canteName(suit)}: ${state.pairs ? 'ganad' : 'gana'} una baza sin jugar el Rey ni la Sota para cantarlas`);
}
function renderTable() {
  const best = state.pairs && state.table.length > 1 ? winningEntry(state.table, state.trumpSuit) : null;
  const slots = state.pairs ? { mate: els.cpuSlot, player: els.playerSlot, left: $('#leftSlot'), right: $('#rightSlot') }
    : { cpu: els.cpuSlot, player: els.playerSlot };
  for (const [who, slot] of Object.entries(slots)) {
    slot.querySelectorAll('.card').forEach(card => card.remove());
    const entry = state.table.find(one => one.who === who);
    slot.dataset.best = String(Boolean(best) && best === entry);
    if (entry) slot.appendChild(cardEl(entry.card));
  }
}
function setMessage(main,sub='',cls=''){els.message.className=`message ${cls}`;els.message.innerHTML=`<span>${main}</span><small>${sub}</small>`}
function legalCards(who) {
  const hand = state[who];
  if (!state.table.length || stockLive()) return hand;
  return state.pairs ? legalPairCards(hand, state.table, who, state.trumpSuit) : legalDragHand(hand, state.table[0].card);
}
function playCard(who, id) {
  if (state.busy || state.ended || state.turn !== who) return;
  const legal = legalCards(who);
  const card = legal.find(card => card.id === id);
  if (!card) return toast(state.pairs ? 'En arrastre debes asistir y, si la baza no es vuestra, montar o fallar.' : 'En arrastre debes asistir, montar o fallar si puedes.');
  if (state.pairs) notePairPlay(who, card, legal);
  state[who].splice(state[who].indexOf(card), 1);
  state.table.push({ who, card });
  if (who === 'player') state.turnSince = 0;
  tableAudio.effect('card');
  if (state.table.length === seats().length) {
    state.busy = true;
    setMessage('Baza en juego');
    later(resolveTrick, state.pairs ? 1100 : 800);
  } else {
    state.turn = nextSeat(who);
    if (state.turn !== 'player') {
      portraitOf(state.turn).dataset.gesture = 'think';
      // Duda cuando le sacas algo gordo o el triunfo.
      const tough = POINTS[card.rank] >= 10 || card.suit === state.trumpSuit;
      if (!state.pairs && state.trick > 1 && state.trick - state.lastSpoke > 2 && Math.random() < (tough ? 0.3 : 0.08)) reactRival('think');
      setMessage(`Turno de ${nameOf(state.turn)}`, 'Pensando…');
      later(cpuPlay, tough ? 950 : 650);
    } else {
      setMessage('Tu turno', state.pairs && sideOf(winningEntry(state.table, state.trumpSuit).who) === 'player' ? 'La baza va para vosotros' : 'Responde a la carta');
    }
  }
  render();
}
// Apunta lo que todos ven: palos que no tiene, cartas conocidas que ya ha soltado y si te comes sin necesidad la baza de tu pareja.
function notePairPlay(who, card, legal) {
  const { table, trumpSuit } = state;
  if (!stockLive()) revealedVoids(card, table, who, trumpSuit).forEach(suit => state.voids[who].add(suit));
  state.known[who] = state.known[who].filter(one => one !== card);
  if (who !== 'player' || table.length !== 3) return;
  const best = winningEntry(table, trumpSuit);
  state.oops = best.who === 'mate' && beatsOnTable(card, best.card, trumpSuit) && legal.some(one => !beatsOnTable(one, best.card, trumpSuit));
}
function beats(a,b,lead){if(a.suit===b.suit)return POWER[a.rank]>POWER[b.rank];if(a.suit===state.trumpSuit&&b.suit!==state.trumpSuit)return true;if(b.suit===state.trumpSuit)return false;return a.suit===lead}
const winnerOfTrick = () => winningEntry(state.table, state.trumpSuit).who;
function canteSuits(hand) {
  return SUIT_ORDER.filter(suit => hand.some(c => c.suit === suit && c.rank === 12)
    && hand.some(c => c.suit === suit && c.rank === 10));
}

// Con el mazo vivo, el rival no decide por costes fijos: imagina repartos posibles de las cartas que no ha visto
// (nunca mira la mano del jugador), juega el resto de la mano con cada carta y se queda con la que mejor acaba.
// Así sopesa si le compensa gastar un triunfo o dejar pasar un as, un tres o un rey para descartarse,
// guardar los triunfos altos o proteger un cante.
const IMAGINED_DEALS = 60;

function weighStockCard(cards, lead) {
  if (cards.length === 1) return cards[0];
  // Copias locales: esto se repite miles de veces por jugada.
  const { trumpSuit, vueltas } = state;
  const tantos = POINTS;
  const power = POWER;
  const target = TARGET;
  const wins = (card, first) => card.suit === first.suit ? power[card.rank] > power[first.rank] : card.suit === trumpSuit;
  const worth = suit => suit === trumpSuit ? 40 : 20;
  const pairs = (hand, sung) => {
    const found = [];
    for (const king of hand) {
      if (king.rank !== 12 || sung.has(king.suit)) continue;
      for (const jack of hand) if (jack.rank === 10 && jack.suit === king.suit) found.push(king.suit);
    }
    return found;
  };
  const ownIds = new Set(cards.map(card => card.id));
  const seen = new Set(state.seen.map(card => card.id));
  // Lo que el jugador ha cantado se sabe que lo tiene mientras no lo juegue.
  const shown = [...state.announced.player].flatMap(suit => [12, 10].map(rank => CARD_BY_ID[`${suit}-${rank}`]))
    .filter(card => !seen.has(card.id) && card.id !== lead?.id);
  const hidden = FULL_DECK.filter(card => !seen.has(card.id) && !ownIds.has(card.id) && card.id !== lead?.id
    && card.id !== state.trump?.id && !shown.includes(card));
  const opponentCards = state.player.length;
  const missing = vueltas ? target - state.scores.cpu : Infinity;
  const totals = cards.map(card => -IMAGINED_DEALS * bigTrumpCost(card, lead ? [{ card: lead }] : [], trumpSuit, false, missing));
  for (let deal = 0; deal < IMAGINED_DEALS; deal++) {
    const mix = shuffle(hidden.slice());
    const player = [...shown, ...mix.splice(0, opponentCards - shown.length)];
    const stock = state.trump ? [state.trump, ...mix] : mix;
    cards.forEach((card, i) => { totals[i] += imagineHand(card, lead, cards, player, stock); });
  }
  let choice = 0;
  cards.forEach((card, i) => { if (totals[i] > totals[choice]) choice = i; });
  return cards[choice];

  // Juega la mano hasta el final con unas reglas sencillas para los dos y devuelve cómo le ha ido al rival.
  function imagineHand(firstCard, firstLead, cpuCards, playerCards, stockCards) {
    const hands = { cpu: cpuCards.slice(), player: playerCards.slice() };
    const stock = stockCards.slice(); // la muestra es la primera: se roba la última
    const scores = { ...state.scores };
    const sung = { cpu: new Set(state.announced.cpu), player: new Set(state.announced.player) };
    let tricks = 0;
    let leader = firstLead ? 'player' : 'cpu';
    let opening = firstLead;
    let planned = firstCard;
    const play = (who, first) => {
      const card = who === 'cpu' && planned ? planned : imagineCard(hands[who], first, sung[who], stock.length,
        vueltas ? target - scores[who] : Infinity, vueltas ? target - scores[who === 'cpu' ? 'player' : 'cpu'] : Infinity);
      if (who === 'cpu') planned = null;
      hands[who].splice(hands[who].indexOf(card), 1);
      return card;
    };
    for (;;) {
      tricks++;
      const first = opening || play(leader);
      opening = null;
      const follower = leader === 'cpu' ? 'player' : 'cpu';
      const second = play(follower, first);
      if (wins(second, first)) leader = follower;
      scores[leader] += tantos[first.rank] + tantos[second.rank];
      if (vueltas && scores[leader] >= target) break;
      const hand = hands[leader];
      if (stock.length > 1 && power[stock[0].rank] > power[7]) {
        const seven = hand.findIndex(card => card.suit === trumpSuit && card.rank === 7);
        if (seven >= 0) [hand[seven], stock[0]] = [stock[0], hand[seven]];
      }
      if (stock.length > 1) { hand.push(stock.pop()); hands[leader === 'cpu' ? 'player' : 'cpu'].push(stock.pop()); }
      if (!hands.cpu.length || !hands.player.length) { scores[leader] += 10; break; }
      const song = pairs(hand, sung[leader]).sort((a, b) => worth(b) - worth(a))[0];
      if (song) {
        sung[leader].add(song);
        scores[leader] += worth(song);
        if (vueltas && scores[leader] >= target) break;
      }
    }
    const margin = scores.cpu - scores.player;
    // De vueltas solo importa llegar antes a 101, y mejor cuanto antes.
    if (vueltas) return Math.sign(margin) * (1 - tricks * 0.005);
    // En la ida cuentan los tantos de ventaja y, si alguien llega a 101, la partida entera.
    const decided = Math.max(scores.cpu, scores.player) >= target;
    return Math.tanh(margin / 45) + (decided ? Math.sign(margin) * 0.6 : 0);
  }

  function imagineCard(hand, first, sung, stockLeft, gap, theirGap) {
    const cantes = pairs(hand, sung);
    const legal = first && !stockLeft ? legalDragHand(hand, first) : hand;
    let best = legal[0];
    let bestValue = -Infinity;
    for (const card of legal) {
      const trump = card.suit === trumpSuit;
      const points = tantos[card.rank];
      const breaks = (card.rank === 12 || card.rank === 10) && cantes.includes(card.suit);
      const keep = (trump ? 5 + power[card.rank] * 0.9 : power[card.rank] * 0.3) + (breaks ? worth(card.suit) * 0.6 : 0);
      let value;
      if (first) {
        value = wins(card, first)
          ? tantos[first.rank] + (trump ? 0 : points) + (cantes.length > Number(breaks) ? 12 : 1.5) - keep
          : -points - tantos[first.rank] * 0.2 - keep;
      } else if (stockLeft) value = -points * 1.2 - keep;
      else value = trump ? power[card.rank] - 4 : (points >= 10 ? 1 : -points);
      // De vueltas: rematar si con esta baza se llega a 101 y no regalarla si con ella se va el otro.
      const pot = points + (first ? tantos[first.rank] : 0);
      const takes = first ? wins(card, first) : trump && card.rank === 1;
      if (takes && pot >= gap) value += 60;
      else if (first && !takes && pot >= theirGap) value -= 60;
      if (value > bestValue) { best = card; bestValue = value; }
    }
    return best;
  }
}
function legalDragHand(hand,lead){const same=hand.filter(c=>c.suit===lead.suit);if(same.length){const higher=same.filter(c=>POWER[c.rank]>POWER[lead.rank]);return higher.length?higher:same}const trumps=hand.filter(c=>c.suit===state.trumpSuit);return trumps.length?trumps:hand}
const otherSide = who => who === 'cpu' ? 'player' : 'cpu';
const suitBit = suit => 1 << SUIT_ORDER.indexOf(suit);
const cantePoints = suit => suit === state.trumpSuit ? 40 : 20;
const canteName = suit => suit === state.trumpSuit ? 'las 40' : `20 en ${SUITS[suit].name}`;

function chooseDragCard(cards, lead) {
  // With the stock exhausted, the unplayed cards outside the CPU hand identify its opponent's hand.
  const known = new Set([...state.seen, ...state.cpu, ...(lead ? [lead] : [])].map(card => card.id));
  const hands = { cpu: state.cpu, player: FULL_DECK.filter(card => !known.has(card.id)) };
  const sung = Object.fromEntries(['cpu', 'player'].map(who => [
    who, [...state.announced[who]].reduce((mask, suit) => mask | suitBit(suit), 0)
  ]));
  const memo = new Map();
  const remove = (hand, card) => hand.filter(other => other.id !== card.id);

  // De vueltas no importa la diferencia, sino quién llega antes a 101: se cuentan los tantos de verdad.
  // El valor es ±1000 (gana/pierde la partida), mejor cuanto antes se gane y cuanto más tarde se pierda.
  const race = state.vueltas;
  const outcome = (who, rest) => (who === 'cpu' ? 1 : -1) * (1000 + rest.cpu.length * 10);
  const add = (scores, who, points) => ({ ...scores, [who]: scores[who] + points });

  function trickValue(rest, leader, first, second, cantes, scores) {
    const winner = beats(second, first, first.suit) ? otherSide(leader) : leader;
    const sign = winner === 'cpu' ? 1 : -1;
    const points = POINTS[first.rank] + POINTS[second.rank];
    if (race) {
      const after = add(scores, winner, points + (rest.cpu.length ? 0 : 10));
      if (after[winner] >= TARGET) return outcome(winner, rest);
      if (!rest.cpu.length) {
        const best = after.cpu === after.player ? winner : after.cpu > after.player ? 'cpu' : 'player';
        return outcome(best, rest);
      }
      const options = canteSuits(rest[winner]).filter(suit => !(cantes[winner] & suitBit(suit)));
      let value = winner === 'cpu' ? -Infinity : Infinity;
      for (const suit of [null, ...options]) {
        const sung = suit ? { ...cantes, [winner]: cantes[winner] | suitBit(suit) } : cantes;
        const total = suit ? add(after, winner, cantePoints(suit)) : after;
        const next = total[winner] >= TARGET ? outcome(winner, rest) : solve(rest, winner, sung, total);
        value = winner === 'cpu' ? Math.max(value, next) : Math.min(value, next);
      }
      return value;
    }
    if (!rest.cpu.length) return sign * (points + 10);

    const options = canteSuits(rest[winner]).filter(suit => !(cantes[winner] & suitBit(suit)));
    if (!options.length) return sign * points + solve(rest, winner, cantes);
    if (winner === 'cpu') {
      const preferred = options.includes(state.trumpSuit) ? state.trumpSuit : options[0];
      return points + cantePoints(preferred)
        + solve(rest, winner, { ...cantes, cpu: cantes.cpu | suitBit(preferred) });
    }
    let reply = solve(rest, winner, cantes);
    for (const suit of options) {
      reply = Math.min(reply, solve(rest, winner, { ...cantes, player: cantes.player | suitBit(suit) })
        - cantePoints(suit));
    }
    return reply - points;
  }

  function leadValue(position, leader, first, cantes, scores) {
    const follower = otherSide(leader);
    const rest = { ...position, [leader]: remove(position[leader], first) };
    const outcomes = legalDragHand(position[follower], first).map(second =>
      trickValue({ ...rest, [follower]: remove(position[follower], second) }, leader, first, second, cantes, scores));
    return follower === 'cpu' ? Math.max(...outcomes) : Math.min(...outcomes);
  }

  function solve(position, leader, cantes, scores) {
    const key = [leader, cantes.cpu, cantes.player, race ? scores.cpu + ':' + scores.player : '',
      ...['cpu', 'player'].map(who => position[who].map(card => card.id).join(','))].join('|');
    if (memo.has(key)) return memo.get(key);
    const outcomes = position[leader].map(card => leadValue(position, leader, card, cantes, scores));
    const value = leader === 'cpu' ? Math.max(...outcomes) : Math.min(...outcomes);
    memo.set(key, value);
    return value;
  }

  let choice = cards[0];
  let best = -Infinity;
  for (const card of cards) {
    const value = lead
      ? trickValue({ ...hands, cpu: remove(hands.cpu, card) }, 'player', lead, card, sung, state.scores)
      : leadValue(hands, 'cpu', card, sung, state.scores);
    if (value > best || (value === best && POWER[card.rank] < POWER[choice.rank])) {
      choice = card;
      best = value;
    }
  }
  return choice;
}

// Lo que sabe un jugador en el 2 contra 2: nunca las manos de los demás.
function pairView(seat) {
  const { table, seen, trump, trumpSuit, known, voids, scores, vueltas } = state;
  return {
    seat, hand: state[seat], table, seen, trump, trumpSuit, known, voids, scores, vueltas,
    counts: bySeat(who => state[who].length), stockCount: state.stock.length + Number(Boolean(trump)),
    sung: PAIR_SEATS.flatMap(who => [...state.announced[who]])
  };
}

function cpuPlay() {
  if (state.ended || state.busy || state.turn === 'player') return;
  const who = state.turn;
  if (state.pairs) return playCard(who, choosePairCard(pairView(who)).id);
  const cards = legalCards('cpu');
  if (!cards.length) return;
  const lead = state.table[0]?.card;
  playCard('cpu', (stockLive() ? weighStockCard(cards, lead) : chooseDragCard(cards, lead)).id);
}

// Sonido y comentario del rival según lo que ha pasado de verdad en la baza.
function reactToTrick(winner, points, first, second, lastTrick, aboutToSing) {
  const rivalWins = winner === 'cpu';
  const [won, lost] = first.who === winner ? [first.card, second.card] : [second.card, first.card];
  const cut = winner !== first.who && won.suit === state.trumpSuit && lost.suit !== state.trumpSuit;
  const juicy = POINTS[lost.rank] >= 10; // se ha cazado un as o un tres

  if (cut) tableAudio.effect('cut');
  if (rivalWins && juicy) tableAudio.effect('sad', cut ? 0.26 : 0);
  else if (!rivalWins && points >= 10) tableAudio.effect('coins', cut ? 0.2 : 0);
  else if (!rivalWins && points) tableAudio.effect('win');
  else if (!points) tableAudio.effect('zero');

  state.cpuLostRun = rivalWins ? 0 : (state.cpuLostRun || 0) + 1;
  const crossed = state.crossedBuenas;
  state.crossedBuenas = null;
  if (lastTrick || aboutToSing) return; // hablará de las diez de últimas o de su cante
  let reaction;
  if (rivalWins) {
    if (cut && juicy) reaction = ['cut', 1, 2];
    else if (points >= 20) reaction = ['bigWin', 0.75, 2];
    else if (cut) reaction = ['cut', 0.3, 1];
    else if (!points) reaction = ['zero', 0.22, 1];
    else reaction = ['win', 0.22, 1];
  } else {
    const rivalLostBig = lost === first.card && juicy;
    if (cut && rivalLostBig) reaction = ['trumped', 1, 2];
    else if (juicy || points >= 20) reaction = ['bigLose', 0.8, 2];
    else if (cut) reaction = ['trumped', 0.35, 1];
    else if (!points) reaction = ['zero', 0.22, 1];
    else reaction = ['lose', 0.22, 1];
  }
  // Si no ha pasado nada gordo, comenta que alguien entra en buenas o la racha de bazas que lleva perdidas.
  if (reaction[2] < 2 && crossed) reaction = [crossed === 'cpu' ? 'buenas' : 'playerBuenas', 0.85, 2];
  else if (reaction[2] < 2 && (state.cpuLostRun === 3 || state.cpuLostRun === 6)) reaction = ['streak', 0.8, 2];
  const [event, chance, importance] = reaction;
  // Las reacciones menores no se encadenan: deja respirar un par de bazas.
  const resting = importance < 2 && (state.trick < 2 || state.trick - state.lastSpoke < 3);
  reactRival(event, !resting && Math.random() < chance, importance);
}

// En el 2 contra 2 comenta uno solo: tu pareja o el rival al que le toca de cerca.
function reactToPairTrick(winner, points, entries, lastTrick, aboutToSing) {
  const ours = sideOf(winner) === 'player';
  const taken = entries.filter(entry => sideOf(entry.who) !== sideOf(winner) && POINTS[entry.card.rank] >= 10);
  const cut = entries[0].card.suit !== state.trumpSuit && entries.find(entry => entry.who === winner).card.suit === state.trumpSuit;
  const loaded = winner === 'mate' && entries.some(entry => entry.who === 'player' && POINTS[entry.card.rank] >= 10);
  const { oops, crossedBuenas: crossed } = state;
  state.oops = false;
  state.crossedBuenas = null;
  if (cut) tableAudio.effect('cut');
  if (!points) tableAudio.effect('zero');
  else if (ours) tableAudio.effect(points >= 10 ? 'coins' : 'win', cut ? 0.2 : 0);
  else if (taken.length) tableAudio.effect('sad', cut ? 0.26 : 0);
  if (lastTrick || aboutToSing) return;

  const coin = Math.random() < 0.5;
  const rival = ours ? anyRival() : winner;
  let reaction;
  if (oops) reaction = ['mateOops', 0.85, 2, 'mate'];
  else if (loaded) reaction = ['mateLoad', 0.85, 2, 'mate'];
  else if (ours && (taken.length || points >= 20)) reaction = coin || !taken.length ? ['mateWin', 0.85, 2, 'mate'] : ['bigLose', 0.85, 2, taken[0].who];
  else if (!ours && (taken.length || points >= 20)) reaction = coin ? ['mateLose', 0.85, 2, 'mate'] : [cut ? 'cut' : 'bigWin', 0.85, 2, winner];
  else if (crossed) reaction = [crossed === 'cpu' ? 'buenas' : 'playerBuenas', 0.85, 2, rival];
  else reaction = [points ? (ours ? 'lose' : 'win') : 'zero', 0.22, 1, rival];
  const [event, chance, importance, seat] = reaction;
  const resting = importance < 2 && (state.trick < 2 || state.trick - state.lastSpoke < 3);
  reactRival(event, !resting && Math.random() < chance, importance, '', seat);
}

function resolveTrick() {
  const winner = winnerOfTrick();
  const side = sideOf(winner);
  const entries = state.table;
  const points = entries.reduce((sum, entry) => sum + POINTS[entry.card.rank], 0);
  addPoints(side, points);
  state.tricksWon[side]++;
  state.seen.push(...entries.map(entry => entry.card));
  state.lastTrickWinner = winner;
  state.lastTrickPoints = points;
  state.turn = winner;
  const lastTrick = handsEmpty();
  const aboutToSing = !lastTrick && teamOf(winner).some(who => who !== 'player' && (eligibleCantes(who).length > 0 || canSwapAfterTrick(who)));
  if (state.pairs) reactToPairTrick(winner, points, entries, lastTrick, aboutToSing);
  else reactToTrick(winner, points, entries[0], entries[1], lastTrick, aboutToSing);
  setMessage(winner === 'player' ? 'Baza para ti' : `Baza para ${nameOf(winner)}`,
    (points ? `+${points} tantos` : 'Sin tantos') + (winner === 'mate' ? ' para vosotros' : ''));
  render();
  if (reachedTarget(side)) return later(() => finishMatch(side, 'out'), 1100);
  later(() => {
    state.table = [];
    state.canteRight = winner;
    checkSwap(winner);
  }, state.pairs ? 1050 : 850);
}

// De vueltas, quien llega a 101 se va y gana en ese momento.
function reachedTarget(who) {
  return state.vueltas && state.scores[who] >= TARGET;
}

function eligibleCantes(who) {
  return canteSuits(state[who]).filter(suit => !state.announced[who].has(suit))
    .sort((a, b) => cantePoints(b) - cantePoints(a));
}

// Cambiar el siete: quien gana una baza con el mazo vivo puede cambiar el 7 de triunfo por la muestra.
function holdsTrumpSeven(who) { return state[who].some(card => card.suit === state.trumpSuit && card.rank === 7); }
function canSwapAfterTrick(who) {
  return Boolean(state.trump) && state.stock.length > 0 && POWER[state.trump.rank] > POWER[7] && holdsTrumpSeven(who);
}
function canSwapSeven(who) {
  return hasCanteRight(who) && canSwapAfterTrick(who);
}
function swapSeven(who) {
  if (!canSwapSeven(who)) return false;
  const seven = state[who].find(card => card.suit === state.trumpSuit && card.rank === 7);
  const taken = state.trump;
  state[who].splice(state[who].indexOf(seven), 1, taken);
  state.trump = seven;
  tableAudio.effect('swap');
  if (state.pairs) state.known[who].push(taken);
  if (who !== 'player') reactRival('swap', true, 2, '', who);
  setMessage(who === 'player' ? 'Cambias el siete' : `${nameOf(who)} cambia el siete`,
    `${who === 'player' ? 'Te llevas' : 'Se lleva'} ${NAMES[taken.rank].toLowerCase()} de triunfo`, 'cante');
  render();
  return true;
}
function playerSwap() {
  if (!state.pendingCante?.swap) return;
  const { winner, stage } = state.pendingCante;
  state.pendingCante = null;
  hideCanteOptions();
  swapSeven('player');
  later(() => stage === 'swap' ? drawCards(winner) : checkCante(winner), 900);
}

// Tras ganar la baza y antes de robar: cambiar el siete (robar puede llevarse la última carta del mazo).
// En el 2 contra 2 vale también si la baza la ha ganado tu pareja.
function checkSwap(winner) {
  if (state.ended) return;
  const who = teamOf(winner).find(canSwapSeven);
  if (!who) return drawCards(winner);
  if (who !== 'player') {
    swapSeven(who);
    return later(() => drawCards(winner), 1500);
  }
  state.pendingCante = { winner, possible: [], swap: true, stage: 'swap' };
  setMessage('Puedes cambiar el siete', winner === 'player' ? 'Has ganado la baza' : 'La baza es vuestra');
  render();
  showCanteOptions([], true);
  if (state.keyboardPlay) els.canteActions.querySelector('button').focus();
}

function hideCanteOptions(){els.canteActions.hidden=true;els.canteActions.innerHTML=''}
function showCanteOptions(possible, swap) {
  els.canteActions.innerHTML = '';
  const add = (text, onClick, className = '') => {
    const button = document.createElement('button');
    button.type = 'button';
    button.className = className;
    button.textContent = text;
    button.addEventListener('click', onClick);
    els.canteActions.appendChild(button);
  };
  if (swap) add(`Cambiar el 7 por ${NAMES[state.trump.rank].toLowerCase()}`, playerSwap, 'swap-seven');
  possible.forEach(suit => add(`Cantar ${canteName(suit)}`, () => singCante(suit)));
  add('Seguir', declineCante, 'skip-cante');
  els.canteActions.hidden = false;
}
function hasCanteRight(who) {
  const side = sideOf(who);
  return state.tricksWon[side] > 0 && sideOf(state.lastTrickWinner) === side && sideOf(state.canteRight) === side && state.table.length === 0;
}
// Ya robadas las cartas, quien ganó la baza puede cantar antes de salir, también si la pareja se la ha dado el robo.
// Si acaba de robar el siete de triunfo y aún hay mazo, también puede cambiarlo.
// En el 2 contra 2 puede cantar cualquiera de la pareja que ganó, uno solo por baza: primero quien tenga el cante mayor.
function checkCante(winner) {
  if (state.ended) return;
  const options = teamOf(winner).filter(who => who !== 'player' || !state.canteDeclined).map(who => ({
    who, possible: hasCanteRight(who) ? eligibleCantes(who) : [], swap: canSwapSeven(who) && !state.swapSkipped
  })).filter(({ possible, swap }) => possible.length || swap);
  if (!options.length) return nextTrick(winner);
  const value = ({ possible, swap }) => swap ? 100 : cantePoints(possible[0]);
  const { who, possible, swap } = options.sort((a, b) => value(b) - value(a))[0];
  if (who !== 'player') {
    if (swap && swapSeven(who)) return later(() => checkCante(winner), 1500);
    return announceCante(who, possible[0]);
  }
  state.pendingCante = { winner, possible, swap, stage: 'cante' };
  setMessage(possible.length ? '¡Puedes cantar!' : 'Puedes cambiar el siete', winner === 'player' ? 'Ganaste la última baza' : 'La última baza es vuestra');
  render();
  showCanteOptions(possible, swap);
  if (state.keyboardPlay) els.canteActions.querySelector('button').focus();
}
function announceCante(who, suit) {
  if (!hasCanteRight(who) || !eligibleCantes(who).includes(suit)) return;
  const points = cantePoints(suit);
  const event = points === 40 ? 'forty' : 'twenty';
  state.canteRight = null;
  state.announced[who].add(suit);
  if (state.pairs) state.known[who] = [...new Set([...state.known[who], ...[12, 10].map(rank => CARD_BY_ID[`${suit}-${rank}`])])];
  addPoints(sideOf(who), points);
  state.pendingCante = null;
  hideCanteOptions();
  tableAudio.effect(event);
  // Tú también cantas de viva voz; los demás contestan cuando acabas.
  if (who === 'player') {
    state.selfLine = 1 - (state.selfLine ?? 1);
    tableAudio.voice(SELF, event === 'twenty' ? `twenty-${suit}` : event, state.selfLine, 3);
  }
  if (who !== 'player') reactRival(event, true, 3, event === 'twenty' ? suit : '', who);
  else if (state.pairs && Math.random() < 0.7) reactRival('mateSing', true, 2, '', 'mate');
  else reactRival('youSing', Math.random() < 0.85, 2);
  setMessage(who === 'player' ? `¡Cantas ${canteName(suit)}!` : `¡${nameOf(who)} canta ${canteName(suit)}!`,
    `Rey y Sota de ${suit === state.trumpSuit ? 'triunfo' : SUITS[suit].name}`, 'cante');
  render();
  if (reachedTarget(sideOf(who))) return later(() => finishMatch(sideOf(who), 'out'), 1600);
  const winner = state.lastTrickWinner;
  later(() => nextTrick(winner), who === 'player' ? 1900 : points === 40 ? 2300 : 1750);
}
function singCante(suit){if(!state.pendingCante||!state.pendingCante.possible.includes(suit))return;announceCante('player',suit)}
function declineCante() {
  if (!state.pendingCante) return;
  const { winner, stage } = state.pendingCante;
  state.pendingCante = null;
  hideCanteOptions();
  if (stage === 'swap') {
    state.swapSkipped = true;
    return drawCards(winner);
  }
  state.canteDeclined = true;
  checkCante(winner);
}
function drawCards(winner) {
  state.pendingCante = null;
  if (stockLive()) {
    for (let i = 0, who = winner; i < seats().length; i++, who = nextSeat(who)) drawOne(who);
    tableAudio.effect('draw');
    setMessage('Robando cartas', winner === 'player' ? 'Robas primero' : `Roba primero ${nameOf(winner)}`);
    if (!state.stock.length && !state.trump && !state.arrastreAnnounced) {
      state.arrastreAnnounced = true;
      tableAudio.effect('arrastre', 0.35);
      reactRival('arrastre', true, 2);
      toast(state.pairs ? '¡Arrastre! Hay que asistir, y montar si la baza no es vuestra' : '¡Arrastre! Ahora hay que asistir y montar');
    }
  }
  if (handsEmpty()) {
    const rivalWins = sideOf(winner) === 'cpu';
    state.canteRight = null;
    // Las diez de últimas.
    addPoints(sideOf(winner), 10);
    state.lastTrickPoints += 10;
    if (rivalWins) reactRival('last', true, 2, '', winner);
    else if (state.pairs) reactRival('mateWin', true, 2, '', 'mate');
    else reactRival('lastLost', true, 2);
    setMessage(winner === 'player' ? '¡Diez de últimas para ti!' : `Diez de últimas para ${nameOf(winner)}`, '+10 tantos');
    render();
    return later(endHand, 1300);
  }
  render();
  checkCante(winner);
}
function nextTrick(winner) {
  state.canteRight = null;
  state.pendingCante = null;
  state.swapSkipped = false;
  state.canteDeclined = false;
  hideCanteOptions();
  state.trick++;
  render();
  later(() => {
    state.busy = false;
    state.turn = winner;
    if (winner !== 'player') {
      setMessage(`Turno de ${nameOf(winner)}`, 'Pensando…');
      cpuPlay();
    } else {
      setMessage('Tu turno', 'Abre la siguiente baza');
      render();
    }
  }, 550);
}
function drawOne(who) {
  let card = state.stock.pop();
  if (!card && state.trump) {
    card = state.trump;
    state.trump = null;
    if (state.pairs) state.known[who].push(card); // la muestra la han visto todos
  }
  if (card) state[who].push(card);
}

// Fin de una mano: si alguien llega a 101 gana quien más tenga; si no, se juega de vueltas.
function endHand() {
  state.ended = true;
  const { player, cpu } = state.scores;
  if (Math.max(player, cpu) >= TARGET) {
    const winner = player === cpu ? sideOf(state.lastTrickWinner) : player > cpu ? 'player' : 'cpu';
    return finishMatch(winner, player === cpu ? 'tie' : 'hand');
  }
  state.betweenHands = true;
  saveGame();
  fx('stop');
  $('#resultIcon').textContent = '🔄';
  $('#resultTitle').textContent = '¡De vueltas!';
  $('#finalPlayer').textContent = player;
  $('#finalCpu').textContent = cpu;
  reactRival('vueltas', true, 2);
  tableAudio.effect('vueltas');
  $('#resultText').textContent = `Nadie llega a ${TARGET}. Se juega otra mano conservando los tantos: `
    + `el primero que llegue a ${TARGET} se va y gana. ${state.speaker}: «${$('#rivalLine').textContent}»`;
  $('#resultRecord').textContent = '';
  $('#againBtn').textContent = 'Jugar de vueltas';
  $('#modeBtn').hidden = true;
  els.result.hidden = false;
  $('#againBtn').focus();
}

function finishMatch(winner, reason) {
  resetTimers();
  state.ended = true;
  state.matchOver = true;
  state.busy = true;
  clearSave();
  hideCanteOptions();
  const win = winner === 'player';
  const { player, cpu } = state.scores;
  $('#resultIcon').textContent = win ? '🏆' : '🪶';
  $('#resultTitle').textContent = win ? (state.pairs ? '¡Habéis ganado!' : '¡Partida para ti!') : `Partida para ${sideName('cpu')}`;
  $('#finalPlayer').textContent = player;
  $('#finalCpu').textContent = cpu;
  if (state.pairs && (win || Math.random() < 0.5)) reactRival(win ? 'mateVictory' : 'mateDefeat', true, 2, '', 'mate');
  else reactRival(win ? 'endLose' : 'endWin', true, 2);
  tableAudio.effect(win ? 'fanfare' : 'sad');
  const stats = ranking.record(win, player, cpu);
  fx(win ? 'victory' : 'defeat');
  const rivals = sideName('cpu');
  const why = state.pairs ? {
    out: win ? `Llegáis a ${TARGET} de vueltas y os vais.` : `${rivals} llegan a ${TARGET} de vueltas y se van.`,
    tie: 'Empate por encima de 101: decide la última baza.',
    hand: state.vueltas ? 'Se cierra la partida de vueltas.' : `${win ? 'Ganáis' : 'Ganan'} en buenas, sin necesidad de vueltas.`
  }[reason] : {
    out: win ? `Llegas a ${TARGET} de vueltas y te vas.` : `${rivals} llega a ${TARGET} de vueltas y se va.`,
    tie: 'Empate por encima de 101: decide la última baza.',
    hand: state.vueltas ? 'Se cierra la partida de vueltas.' : win ? 'Ganas en buenas, sin necesidad de vueltas.' : `${rivals} gana en buenas, sin necesidad de vueltas.`
  }[reason];
  $('#resultText').textContent = `${why} ${state.speaker}: «${$('#rivalLine').textContent}»`;
  $('#resultRecord').textContent = stats ? ranking.summary(stats) : '';
  $('#againBtn').textContent = 'Nueva partida';
  $('#modeBtn').hidden = false;
  els.result.hidden = false;
  $('#againBtn').focus();
}

// Guardado: en el móvil el navegador puede recargar la pestaña al cambiar de app.
function saveGame() {
  try {
    const ids = cards => cards.map(card => card.id);
    const s = state;
    localStorage.setItem(SAVE_KEY, JSON.stringify({
      rival: s.rival.id, scores: s.scores, hand: s.hand, vueltas: s.vueltas, leader: s.leader,
      pairs: s.pairs, cast: Object.fromEntries(Object.entries(s.cast).map(([seat, one]) => [seat, one.id])),
      betweenHands: s.betweenHands, handScores: s.handScores, hands: bySeat(who => ids(s[who])),
      known: bySeat(who => ids(s.known[who])), voids: bySeat(who => [...s.voids[who]]),
      stock: ids(s.stock), trump: s.trump?.id ?? null, trumpSuit: s.trumpSuit, seen: ids(s.seen),
      table: s.table.map(entry => ({ who: entry.who, id: entry.card.id })), lastTrickWinner: s.lastTrickWinner,
      lastTrickPoints: s.lastTrickPoints, tricksWon: s.tricksWon, trick: s.trick, arrastreAnnounced: s.arrastreAnnounced,
      announced: bySeat(who => [...s.announced[who]])
    }));
  } catch {}
}
function clearSave() { try { localStorage.removeItem(SAVE_KEY); } catch {} }
function loadGame() {
  let saved;
  try { saved = JSON.parse(localStorage.getItem(SAVE_KEY)); } catch { return false; }
  const rival = saved && RIVALS.find(r => r.id === saved.rival);
  if (!rival) return false;
  const cards = ids => ids.map(id => CARD_BY_ID[id]);
  const pairs = Boolean(saved.pairs);
  const cast = pairs ? Object.fromEntries(Object.entries(saved.cast).map(([seat, id]) => [seat, RIVALS.find(r => r.id === id)])) : { cpu: rival };
  state = {
    pairs, cast, rival, lastLines: {}, greetingPending: false, lastSpoke: -9, matchOver: false,
    buenasSaid: { player: saved.scores.player >= BUENAS, cpu: saved.scores.cpu >= BUENAS },
    scores: saved.scores, hand: saved.hand, vueltas: saved.vueltas, leader: saved.leader
  };
  showTable();
  if (pairs) reactRival('mateHello', false, 1, '', 'mate'); else reactRival('hello', false);
  if (saved.betweenHands) {
    state.hand--;
    state.leader = seats().at(seats().indexOf(state.leader) - 1);
    startNextHand();
    toast('Partida recuperada');
    return true;
  }
  // Las partidas guardadas antes del 2 contra 2 llevan las manos sueltas.
  Object.assign(state, bySeat(who => cards(saved.hands ? saved.hands[who] : saved[who])), {
    known: bySeat(who => cards(saved.known?.[who] ?? [])), voids: bySeat(who => new Set(saved.voids?.[who])),
    canteDeclined: false, swapSkipped: false, oops: false, stock: cards(saved.stock),
    trump: saved.trump ? CARD_BY_ID[saved.trump] : null, trumpSuit: saved.trumpSuit, seen: cards(saved.seen),
    table: saved.table.map(entry => ({ who: entry.who, card: CARD_BY_ID[entry.id] })),
    turn: 'player', lastTrickWinner: saved.lastTrickWinner, lastTrickPoints: saved.lastTrickPoints,
    canteRight: null, tricksWon: saved.tricksWon, handScores: saved.handScores,
    announced: bySeat(who => new Set(saved.announced[who])),
    pendingCante: null, trick: saved.trick, busy: false, ended: false, betweenHands: false,
    arrastreAnnounced: saved.arrastreAnnounced, pairNotified: new Set(), cpuLostRun: 0, crossedBuenas: null,
    turnSince: 0, hurried: false
  });
  els.result.hidden = true;
  hideCanteOptions();
  render();
  setMessage('Partida recuperada', state.table.length ? 'Responde a la carta' : 'Tu turno');
  return true;
}

function toast(text) {
  document.querySelector('.toast')?.remove();
  const t = document.createElement('div');
  t.className = 'toast';
  t.setAttribute('role', 'status');
  t.textContent = text;
  t.style && t.style.setProperty('--life', `${Math.max(2.6, text.length / 18)}s`);
  t.addEventListener('animationend', () => t.remove()); // se va sola al terminar la animación
  document.body.appendChild(t);
}
// Ranking: partidas ganadas y perdidas, guardadas en este dispositivo.
// Cada modo lleva el suyo; en el 2 contra 2 se apunta con qué pareja jugabas.
const RANK_KEY = 'guinote-ranking';
const ranking = {
  pairs: false,
  key: pairs => pairs ? `${RANK_KEY}-parejas` : RANK_KEY,
  load(pairs = state.pairs) {
    let data;
    try { data = JSON.parse(localStorage.getItem(this.key(pairs))); } catch {}
    return Object.assign({ wins: 0, losses: 0, streak: 0, best: 0, rivals: {}, history: [] }, data || {});
  },
  record(win, you, them, abandoned = false) {
    const data = this.load();
    const rival = (state.pairs ? state.cast.mate : state.rival).id;
    const row = data.rivals[rival] || (data.rivals[rival] = { w: 0, l: 0 });
    if (win) { data.wins++; row.w++; data.streak = Math.max(0, data.streak) + 1; }
    else { data.losses++; row.l++; data.streak = Math.min(0, data.streak) - 1; }
    data.best = Math.max(data.best, data.streak);
    data.history.unshift({ t: Date.now(), rival, win, you, them, ...(abandoned && { abandoned: true }) });
    data.history.length = Math.min(data.history.length, 15);
    try { localStorage.setItem(this.key(state.pairs), JSON.stringify(data)); } catch { return null; }
    return data;
  },
  summary(data) {
    const streak = data.streak > 1 ? ` · racha de ${data.streak} victorias` : data.streak < -1 ? ` · ${-data.streak} derrotas seguidas` : '';
    const n = (count, word) => `${count} ${word}${count === 1 ? "" : "s"}`;
    return `Tu ranking: ${n(data.wins, "ganada")} · ${n(data.losses, "perdida")}${streak}`;
  },
  show(pairs = Boolean(state.pairs)) {
    this.pairs = pairs;
    $('#rankSolo').setAttribute('aria-pressed', String(!pairs));
    $('#rankPairs').setAttribute('aria-pressed', String(pairs));
    $('#rankWith').textContent = pairs ? 'Con cada pareja' : 'Contra cada rival';
    const data = this.load(pairs);
    const played = data.wins + data.losses;
    const pct = played ? Math.round(data.wins / played * 100) : 0;
    const stat = (value, label, tone = '') => {
      const box = document.createElement('div');
      box.className = 'rank-stat ' + tone;
      box.innerHTML = `<b>${value}</b><span>${label}</span>`;
      return box;
    };
    $('#rankStats').replaceChildren(
      stat(data.wins, 'Ganadas', 'good'), stat(data.losses, 'Perdidas', 'bad'), stat(pct + '%', 'Victorias'),
      stat(data.best, 'Mejor racha'));
    const rows = RIVALS.map(rival => ({ rival, ...(data.rivals[rival.id] || { w: 0, l: 0 }) }))
      .sort((a, b) => (b.w - b.l) - (a.w - a.l) || b.w - a.w);
    $('#rankRivals').replaceChildren(...rows.map(({ rival, w, l }) => {
      const li = document.createElement('li');
      const verdict = !w && !l ? 'Sin jugar' : pairs ? (w > l ? 'Os entendéis de maravilla' : w < l ? 'Os falta rodaje' : 'Igualados') : w > l ? 'Le tienes tomada la medida' : w < l ? 'Te tiene comido el terreno' : 'Igualados';
      li.innerHTML = `<img src="assets/rivals/${rival.id}.webp" alt=""><span><strong>${rival.name}</strong><small>${verdict}</small></span>`
        + `<em class="good">${w}</em><em class="bad">${l}</em>`;
      return li;
    }));
    const when = t => new Date(t).toLocaleDateString('es-ES', { day: 'numeric', month: 'short' });
    const name = id => RIVALS.find(r => r.id === id)?.name ?? id;
    $('#rankHistory').replaceChildren(...(data.history.length ? data.history.map(game => {
      const li = document.createElement('li');
      li.className = game.win ? 'good' : 'bad';
      li.innerHTML = `<b>${game.win ? 'Ganada' : game.abandoned ? 'Abandonada' : 'Perdida'}</b>`
        + `<span>${pairs ? 'con' : 'vs'} ${name(game.rival)}</span><span>${game.you}–${game.them}</span><small>${when(game.t)}</small>`;
      return li;
    }) : [Object.assign(document.createElement('li'), { className: 'empty', textContent: 'Aún no has terminado ninguna partida.' })]));
    if (!$('#rankingDialog').open) $('#rankingDialog').showModal();
  }
};
$('#rankingBtn').onclick = () => ranking.show();
$('#rankSolo').onclick = () => ranking.show(false);
$('#rankPairs').onclick = () => ranking.show(true);
$('#closeRanking').onclick = $('#closeRanking2').onclick = () => $('#rankingDialog').close();
$('#resetRanking').onclick = () => {
  if (!confirm(`¿Borrar todas las partidas de ${ranking.pairs ? '2 contra 2' : '1 contra 1'}?`)) return;
  try { localStorage.removeItem(ranking.key(ranking.pairs)); } catch {}
  ranking.show(ranking.pairs);
};
// Efectos visuales del final (fx.js no se carga en las pruebas).
function fx(name) { if (typeof matchFx !== 'undefined') matchFx[name](); }

function renderVoiceButton() {
  const on = tableAudio.voicesOn();
  const label = on ? 'Silenciar voces' : 'Activar voces';
  $('#voiceBtn').dataset.off = String(!on);
  $('#voiceBtn').setAttribute('aria-label', label);
  $('#voiceBtn').title = label;
}
$('#voiceBtn').onclick = () => { tableAudio.toggleVoices(); renderVoiceButton(); toast(tableAudio.voicesOn() ? 'Voces activadas' : 'Voces apagadas: los rivales siguen hablando por escrito'); };
function checkIdle() {
  if (state.turn !== 'player' || state.busy || state.ended || state.pendingCante || state.hurried) return;
  if (document.visibilityState === 'hidden' || document.querySelector('dialog[open]') || !els.result.hidden) {
    state.turnSince = 0;
    return;
  }
  if (!state.turnSince) state.turnSince = Date.now();
  else if (Date.now() - state.turnSince > HURRY_AFTER) {
    state.hurried = true;
    reactRival('hurry', true, 1, '', state.pairs && Math.random() < 0.4 ? 'mate' : anyRival());
  }
}
if (typeof setInterval === 'function') setInterval(checkIdle, 2000);

function renderSoundButton() {
  const muted = tableAudio.isMuted();
  const label = muted ? 'Activar sonido' : 'Silenciar sonido';
  $('#soundBtn').dataset.muted = String(muted);
  $('#soundBtn').setAttribute('aria-label', label);
  $('#soundBtn').title = label;
}
$('#soundBtn').onclick = () => { tableAudio.toggle(); renderSoundButton(); };
$('#aboutBtn').onclick = () => $('#aboutDialog').showModal();
$('#closeAbout').onclick = $('#okAbout').onclick = () => $('#aboutDialog').close();
$('#rulesBtn').onclick = () => $('#rulesDialog').showModal();
$('#closeRules').onclick = $('#playBtn').onclick = () => $('#rulesDialog').close();
// Al empezar se elige modo. Si hay una partida a medias, avisa de que contará como perdida.
const matchStarted = () => !state.matchOver && (state.hand > 1 || state.scores.player + state.scores.cpu > 0 || state.trick > 1);
function chooseMode() {
  $('#modeWarning').hidden = !matchStarted();
  $('#modeDialog').showModal?.();
}
function startMode(pairs) {
  $('#modeDialog').close?.();
  if (matchStarted()) ranking.record(false, state.scores.player, state.scores.cpu, true);
  try { localStorage.setItem(MODE_KEY, pairs ? 'parejas' : 'solo'); } catch {}
  clearSave();
  tableAudio.unlock();
  newGame(true, pairs);
}
$('#newGameBtn').onclick = $('#modeBtn').onclick = chooseMode;
$('#modeSolo').onclick = () => startMode(false);
$('#modePairs').onclick = () => startMode(true);
$('#closeMode').onclick = () => $('#modeDialog').close();
$('#againBtn').onclick = () => {
  tableAudio.unlock();
  fx('stop');
  if (state.matchOver) newGame(true); else startNextHand();
};
renderSoundButton();
renderVoiceButton();
if (!loadGame()) {
  newGame();
  chooseMode();
}
