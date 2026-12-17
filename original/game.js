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
  arrastre: 'think', vueltas: 'cheer', hurry: 'hurry', buenas: 'cool', playerBuenas: 'skeptic', streak: 'ouch'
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

function shuffle(a){for(let i=a.length-1;i;i--){const j=Math.floor(Math.random()*(i+1));[a[i],a[j]]=[a[j],a[i]]}return a}
function makeDeck(){return shuffle(FULL_DECK.slice())}
let rivalRotation = [];

function nextRival(previous) {
  if (!rivalRotation.length) {
    rivalRotation = shuffle(RIVALS.slice());
    if (rivalRotation[0] === previous) rivalRotation.push(rivalRotation.shift());
  }
  return rivalRotation.shift();
}

// Saca las frases como de un saco: no repite ninguna hasta haber dicho todas las de esa situación.
function pickLine(event) {
  const { rival, lastLines } = state;
  const count = rival.lines[event].length;
  let bag = lastLines[event];
  if (!Array.isArray(bag) || !bag.length) {
    const previous = Array.isArray(bag) ? bag.last : undefined;
    bag = shuffle([...Array(count).keys()]);
    if (count > 1 && bag[bag.length - 1] === previous) bag.unshift(bag.pop());
    lastLines[event] = bag;
  }
  const index = bag.pop();
  bag.last = index;
  return index;
}

function reactRival(event, speak = true, importance = 1) {
  const { rival } = state;
  const choices = rival.lines[event];
  const index = pickLine(event);
  const gesture = GESTURES[event] || event;
  const portrait = $('#rivalPortrait');
  const emote = $('#rivalEmote');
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
  line.textContent = choices[index];
  if (speak) {
    tableAudio.voice(rival, event, index, importance);
    state.lastSpoke = state.trick;
  }
}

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

// Nueva partida completa: rival nuevo y marcador a cero.
function newGame(speak = false) {
  resetTimers();
  fx('stop');
  tableAudio.stopVoice();
  const rival = nextRival(state.rival);
  state = {
    rival, lastLines: {}, greetingPending: !speak, lastSpoke: -9, buenasSaid: { player: false, cpu: false },
    scores: { player: 0, cpu: 0 }, hand: 1, vueltas: false, leader: 'player', matchOver: false
  };
  showRival(rival);
  dealHand();
  reactRival('hello', speak);
  render();
  setMessage('Tu turno', 'Partida a 101 · elige una carta');
}

// Reparte una mano. Los tantos de la partida (state.scores) se conservan entre manos.
function dealHand() {
  const deck = makeDeck();
  const trump = deck.pop();
  Object.assign(state, {
    player: deck.splice(0, 6), cpu: deck.splice(0, 6), trump, trumpSuit: trump.suit,
    stock: deck, table: [], seen: [], turn: state.leader, lastTrickWinner: null, lastTrickPoints: 0,
    canteRight: null, tricksWon: { player: 0, cpu: 0 }, handScores: { player: 0, cpu: 0 },
    announced: { player: new Set(), cpu: new Set() }, pendingCante: null,
    trick: 1, busy: false, ended: false, betweenHands: false, arrastreAnnounced: false, keyboardPlay: false,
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
  state.leader = otherSide(state.leader);
  dealHand();
  render();
  if (state.turn === 'cpu') {
    setMessage(`De vueltas · sale ${state.rival.name}`, `Gana quien llegue antes a ${TARGET}`);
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
          tableAudio.voice(state.rival, 'hello', state.lastLines.hello ?? 0, 1);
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
  document.body.dataset.turn = state.turn;
  document.body.dataset.busy = String(state.busy);
  renderHand('cpu');
  renderHand('player');
  renderScore('player');
  renderScore('cpu');
  els.trickCount.textContent = `${Math.min(state.trick, 20)} / 20`;
  $('#handLabel').textContent = state.vueltas ? (state.hand > 2 ? `Vueltas ${state.hand - 1}` : 'De vueltas') : 'Baza';
  const remaining = state.stock.length + Number(Boolean(state.trump));
  els.deckCount.textContent = remaining;
  els.deck.classList.toggle('empty', !remaining);
  $('#trumpSuit').textContent = SUITS[state.trumpSuit].name;
  els.trumpCard.replaceChildren(...(state.trump ? [cardEl(state.trump)] : []));
  document.body.dataset.phase = remaining ? 'libre' : 'arrastre';
  els.phase.textContent = remaining ? `A ${TARGET} · fase libre, cualquier palo` : 'Arrastre · asiste, monta o falla si puedes';
  $('#lastTrick').textContent = state.lastTrickWinner
    ? `Última baza: ${state.lastTrickWinner === 'player' ? 'tú' : state.rival.name} · ${state.lastTrickPoints} tantos`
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
  if (state.pendingCante) return; // ya se le está ofreciendo cantar
  const suit = fresh[0];
  const points = cantePoints(suit);
  toast(`Tienes las ${points} en ${points === 40 ? 'triunfo' : SUITS[suit].name}: gana una baza sin jugar el Rey ni la Sota para cantarlas`);
}
function renderTable(){[els.cpuSlot,els.playerSlot].forEach((el,i)=>{el.querySelectorAll('.card').forEach(c=>c.remove());const who=i?'player':'cpu',p=state.table.find(x=>x.who===who);if(p)el.appendChild(cardEl(p.card))})}
function setMessage(main,sub='',cls=''){els.message.className=`message ${cls}`;els.message.innerHTML=`<span>${main}</span><small>${sub}</small>`}
function legalCards(who) {
  const hand = state[who];
  return state.table.length && !state.stock.length && !state.trump
    ? legalDragHand(hand, state.table[0].card)
    : hand;
}
function playCard(who, id) {
  if (state.busy || state.ended || state.turn !== who) return;
  const card = legalCards(who).find(card => card.id === id);
  if (!card) return toast('En arrastre debes asistir, montar o fallar si puedes.');
  state[who].splice(state[who].indexOf(card), 1);
  state.table.push({ who, card });
  if (who === 'player') state.turnSince = 0;
  tableAudio.effect('card');
  if (state.table.length === 2) {
    state.busy = true;
    setMessage('Baza en juego');
    later(resolveTrick, 800);
  } else {
    state.turn = otherSide(who);
    if (state.turn === 'cpu') {
      $('#rivalPortrait').dataset.gesture = 'think';
      // Duda cuando le sacas algo gordo o el triunfo.
      const tough = POINTS[card.rank] >= 10 || card.suit === state.trumpSuit;
      if (state.trick > 1 && state.trick - state.lastSpoke > 2 && Math.random() < (tough ? 0.3 : 0.08)) reactRival('think');
      setMessage(`Turno de ${state.rival.name}`, 'Pensando…');
      later(cpuPlay, tough ? 950 : 650);
    } else {
      setMessage('Tu turno', 'Responde a la carta');
    }
  }
  render();
}
function beats(a,b,lead){if(a.suit===b.suit)return POWER[a.rank]>POWER[b.rank];if(a.suit===state.trumpSuit&&b.suit!==state.trumpSuit)return true;if(b.suit===state.trumpSuit)return false;return a.suit===lead}
function winnerOfTrick(){const [a,b]=state.table;return beats(b.card,a.card,a.card.suit)?b.who:a.who}
function canteSuits(hand) {
  return SUIT_ORDER.filter(suit => hand.some(c => c.suit === suit && c.rank === 12)
    && hand.some(c => c.suit === suit && c.rank === 10));
}

// Probabilidad de que el contrario tenga alguna carta que gane a esta si la sacamos (con el mazo vivo puede no asistir).
function beatChance(card, unseen, handSize) {
  const beaters = unseen.filter(other => beats(other, card, card.suit)).length;
  let none = 1;
  for (let i = 0; i < handSize; i++) none *= Math.max(0, unseen.length - beaters - i) / (unseen.length - i);
  return 1 - none;
}

function chooseStockCard(cards, lead) {
  const cantes = canteSuits(cards).filter(suit => !state.announced.cpu.has(suit));
  const late = state.stock.length <= 8;
  const unseen = FULL_DECK.filter(card => !state.seen.includes(card) && !cards.includes(card)
    && card.id !== lead?.id && card.id !== state.trump?.id);
  // De vueltas gana quien llega antes a 101: se juega a sumar, no a guardar.
  const race = state.vueltas;
  const need = TARGET - state.scores.cpu;
  const threat = TARGET - state.scores.player;
  const opponentCards = state.player.length;
  const value = card => {
    const trump = card.suit === state.trumpSuit;
    const points = POINTS[card.rank];
    const breaksCante = cantes.includes(card.suit) && (card.rank === 12 || card.rank === 10);
    const canteCost = breaksCante ? (trump ? 26 : 15) : 0;
    const trumpCost = (trump ? (late ? 4 : 7) + POWER[card.rank] * 0.65 : 0) * (race ? 0.5 : 1);
    const strengthCost = POWER[card.rank] * 0.32;
    // Cante que seguiría en la mano tras jugar esta carta: se canta nada más ganar la baza.
    const keptCante = Math.max(0, ...cantes.filter(suit => suit !== card.suit || !breaksCante).map(cantePoints));
    if (lead) {
      const given = POINTS[lead.rank] + points;
      if (!beats(card, lead, lead.suit)) {
        // Si perder esta baza le da los 101 al contrario, cualquier carta que no gane es la peor.
        if (race && given >= threat) return -1000 - points;
        return -points * (race ? 1.5 : 1) - trumpCost - canteCost - strengthCost;
      }
      const capture = POINTS[lead.rank];
      if (race && given + keptCante >= need) return 1000 - strengthCost - trumpCost; // la baza que gana la partida
      const raceBonus = race ? 0.8 * given + (threat <= 30 ? 6 : 0) : 0;
      return capture + (keptCante ? 12 : 1.6) + raceBonus - trumpCost - canteCost - strengthCost;
    }

    if (race) {
      // Salir: cuenta lo que se embolsa si nadie la supera y lo que regala si se la ganan.
      const safe = 1 - beatChance(card, unseen, opponentCards);
      const bank = points + 1.5 + keptCante;
      if (safe > 0.97 && bank >= need) return 1000 - strengthCost;
      const risk = (points + 4) * (threat <= 25 ? 2 : 1);
      return safe * bank * 1.2 - (1 - safe) * risk - trumpCost - canteCost - strengthCost * 0.5
        + (keptCante && safe > 0.6 ? 6 : 0);
    }

    const higherUnseen = unseen.some(other => other.suit === card.suit && POWER[other.rank] > POWER[card.rank]);
    const holdsHigher = cards.some(other => other.suit === card.suit && POWER[other.rank] > POWER[card.rank]);
    const controlsSuit = !higherUnseen && !holdsHigher;
    const shortSuit = !trump && cards.filter(other => other.suit === card.suit).length === 1;
    return (controlsSuit ? (trump ? 2 : 5) : 0) + (shortSuit ? 1.2 : 0)
      - points * (controlsSuit ? 0.4 : 1.2) - trumpCost - canteCost - strengthCost;
  };
  return cards.reduce((best, card) => value(card) > value(best) ? card : best);
}
function legalDragHand(hand,lead){const same=hand.filter(c=>c.suit===lead.suit);if(same.length){const higher=same.filter(c=>POWER[c.rank]>POWER[lead.rank]);return higher.length?higher:same}const trumps=hand.filter(c=>c.suit===state.trumpSuit);return trumps.length?trumps:hand}
const otherSide = who => who === 'cpu' ? 'player' : 'cpu';
const suitBit = suit => 1 << SUIT_ORDER.indexOf(suit);
const cantePoints = suit => suit === state.trumpSuit ? 40 : 20;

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

function cpuPlay() {
  if (state.ended || state.busy || state.turn !== 'cpu') return;
  const cards = legalCards('cpu');
  if (!cards.length) return;
  const lead = state.table[0]?.card;
  const pick = state.stock.length || state.trump ? chooseStockCard(cards, lead) : chooseDragCard(cards, lead);
  playCard('cpu', pick.id);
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

function resolveTrick() {
  const winner = winnerOfTrick();
  const [first, second] = state.table;
  const points = POINTS[first.card.rank] + POINTS[second.card.rank];
  addPoints(winner, points);
  state.tricksWon[winner]++;
  state.seen.push(first.card, second.card);
  state.lastTrickWinner = winner;
  state.lastTrickPoints = points;
  state.turn = winner;
  const lastTrick = !state.player.length && !state.cpu.length;
  const rivalWins = winner === 'cpu';
  const aboutToSing = rivalWins && !lastTrick && (eligibleCantes('cpu').length > 0 || canSwapAfterTrick('cpu'));
  reactToTrick(winner, points, first, second, lastTrick, aboutToSing);
  setMessage(rivalWins ? `Baza para ${state.rival.name}` : 'Baza para ti', points ? `+${points} tantos` : 'Sin tantos');
  render();
  if (reachedTarget(winner)) return later(() => finishMatch(winner, 'out'), 1100);
  later(() => {
    state.table = [];
    state.canteRight = winner;
    checkCante(winner);
  }, 850);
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
  if (who === 'cpu') reactRival('swap', true, 2);
  setMessage(who === 'player' ? 'Cambias el siete' : `${state.rival.name} cambia el siete`,
    `${who === 'player' ? 'Te llevas' : 'Se lleva'} ${NAMES[taken.rank].toLowerCase()} de triunfo`, 'cante');
  render();
  return true;
}
function playerSwap() {
  if (!state.pendingCante?.swap) return;
  state.pendingCante = null;
  hideCanteOptions();
  swapSeven('player');
  later(() => checkCante('player'), 900);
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
  possible.forEach(suit => {
    const points = cantePoints(suit);
    add(`Cantar ${points}${points === 20 ? ` en ${SUITS[suit].name}` : ''}`, () => singCante(suit));
  });
  add('Seguir', declineCante, 'skip-cante');
  els.canteActions.hidden = false;
}
function hasCanteRight(who){return state.tricksWon[who]>0&&state.lastTrickWinner===who&&state.canteRight===who&&state.table.length===0}
function checkCante(who) {
  if (state.ended) return;
  const possible = hasCanteRight(who) ? eligibleCantes(who) : [];
  const swap = canSwapSeven(who);
  if (!possible.length && !swap) return drawAndContinue(who);
  if (who === 'cpu') {
    if (swap && swapSeven('cpu')) return later(() => checkCante('cpu'), 1500);
    return announceCante('cpu', possible[0]);
  }
  state.pendingCante = { winner: who, possible, swap };
  setMessage(possible.length ? '¡Puedes cantar!' : 'Puedes cambiar el siete', 'Has ganado la baza');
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
  addPoints(who, points);
  state.pendingCante = null;
  hideCanteOptions();
  tableAudio.effect(event);
  if (who === 'cpu') reactRival(event, true, 3);
  else reactRival('youSing', Math.random() < 0.85, 2);
  setMessage(who === 'player' ? `¡Cantas las ${points}!` : `¡${state.rival.name} canta las ${points}!`,
    suit === state.trumpSuit ? 'Rey y Sota de triunfo' : `Rey y Sota de ${SUITS[suit].name}`, 'cante');
  render();
  if (reachedTarget(who)) return later(() => finishMatch(who, 'out'), 1600);
  later(() => drawAndContinue(who), who === 'cpu' ? 1750 : 1300);
}
function singCante(suit){if(!state.pendingCante||!state.pendingCante.possible.includes(suit))return;announceCante('player',suit)}
function declineCante(){if(!state.pendingCante)return;const winner=state.pendingCante.winner;state.pendingCante=null;state.canteRight=null;hideCanteOptions();drawAndContinue(winner)}
function drawAndContinue(winner) {
  state.canteRight = null;
  state.pendingCante = null;
  if (state.stock.length || state.trump) {
    drawOne(winner);
    drawOne(otherSide(winner));
    tableAudio.effect('draw');
    setMessage('Robando cartas', winner === 'player' ? 'Robas primero' : `Roba primero ${state.rival.name}`);
    if (!state.stock.length && !state.trump && !state.arrastreAnnounced) {
      state.arrastreAnnounced = true;
      tableAudio.effect('arrastre', 0.35);
      reactRival('arrastre', true, 2);
      toast('¡Arrastre! Ahora hay que asistir y montar');
    }
  }
  if (!state.player.length && !state.cpu.length) {
    // Las diez de últimas.
    addPoints(winner, 10);
    state.lastTrickPoints += 10;
    reactRival(winner === 'cpu' ? 'last' : 'lastLost', true, 2);
    setMessage(winner === 'cpu' ? `Diez de últimas para ${state.rival.name}` : '¡Diez de últimas para ti!', '+10 tantos');
    render();
    return later(endHand, 1300);
  }
  state.trick++;
  render();
  later(() => {
    state.busy = false;
    state.turn = winner;
    if (winner === 'cpu') {
      setMessage(`Turno de ${state.rival.name}`, 'Pensando…');
      cpuPlay();
    } else {
      setMessage('Tu turno', 'Abre la siguiente baza');
      render();
    }
  }, 550);
}
function drawOne(who){let c;if(state.stock.length)c=state.stock.pop();else if(state.trump){c=state.trump;state.trump=null}if(c)state[who].push(c)}

// Fin de una mano: si alguien llega a 101 gana quien más tenga; si no, se juega de vueltas.
function endHand() {
  state.ended = true;
  const { player, cpu } = state.scores;
  if (Math.max(player, cpu) >= TARGET) {
    const winner = player === cpu ? state.lastTrickWinner : player > cpu ? 'player' : 'cpu';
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
    + `el primero que llegue a ${TARGET} se va y gana. ${state.rival.name}: «${$('#rivalLine').textContent}»`;
  $('#resultRecord').textContent = '';
  $('#againBtn').textContent = 'Jugar de vueltas';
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
  $('#resultTitle').textContent = win ? '¡Partida para ti!' : `Partida para ${state.rival.name}`;
  $('#finalPlayer').textContent = player;
  $('#finalCpu').textContent = cpu;
  reactRival(win ? 'endLose' : 'endWin', true, 2);
  tableAudio.effect(win ? 'fanfare' : 'sad');
  const stats = ranking.record(win, player, cpu);
  fx(win ? 'victory' : 'defeat');
  const why = {
    out: win ? `Llegas a ${TARGET} de vueltas y te vas.` : `${state.rival.name} llega a ${TARGET} de vueltas y se va.`,
    tie: 'Empate por encima de 101: decide la última baza.',
    hand: state.vueltas ? 'Se cierra la partida de vueltas.' : win ? 'Ganas en buenas, sin necesidad de vueltas.' : `${state.rival.name} gana en buenas, sin necesidad de vueltas.`
  }[reason];
  $('#resultText').textContent = `${why} ${state.rival.name}: «${$('#rivalLine').textContent}»`;
  $('#resultRecord').textContent = stats ? ranking.summary(stats) : '';
  $('#againBtn').textContent = 'Nueva partida';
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
      betweenHands: s.betweenHands, handScores: s.handScores, player: ids(s.player), cpu: ids(s.cpu),
      stock: ids(s.stock), trump: s.trump?.id ?? null, trumpSuit: s.trumpSuit, seen: ids(s.seen),
      table: s.table.map(entry => ({ who: entry.who, id: entry.card.id })), lastTrickWinner: s.lastTrickWinner,
      lastTrickPoints: s.lastTrickPoints, tricksWon: s.tricksWon, trick: s.trick, arrastreAnnounced: s.arrastreAnnounced,
      announced: { player: [...s.announced.player], cpu: [...s.announced.cpu] }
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
  state = {
    rival, lastLines: {}, greetingPending: false, lastSpoke: -9, matchOver: false,
    buenasSaid: { player: saved.scores.player >= BUENAS, cpu: saved.scores.cpu >= BUENAS },
    scores: saved.scores, hand: saved.hand, vueltas: saved.vueltas, leader: saved.leader
  };
  showRival(rival);
  reactRival('hello', false);
  if (saved.betweenHands) {
    state.hand--;
    state.leader = otherSide(state.leader);
    startNextHand();
    toast('Partida recuperada');
    return true;
  }
  Object.assign(state, {
    player: cards(saved.player), cpu: cards(saved.cpu), stock: cards(saved.stock),
    trump: saved.trump ? CARD_BY_ID[saved.trump] : null, trumpSuit: saved.trumpSuit, seen: cards(saved.seen),
    table: saved.table.map(entry => ({ who: entry.who, card: CARD_BY_ID[entry.id] })),
    turn: 'player', lastTrickWinner: saved.lastTrickWinner, lastTrickPoints: saved.lastTrickPoints,
    canteRight: null, tricksWon: saved.tricksWon, handScores: saved.handScores,
    announced: { player: new Set(saved.announced.player), cpu: new Set(saved.announced.cpu) },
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
const RANK_KEY = 'guinote-ranking';
const ranking = {
  load() {
    let data;
    try { data = JSON.parse(localStorage.getItem(RANK_KEY)); } catch {}
    return Object.assign({ wins: 0, losses: 0, streak: 0, best: 0, rivals: {}, history: [] }, data || {});
  },
  record(win, you, them, abandoned = false) {
    const data = this.load();
    const rival = state.rival.id;
    const row = data.rivals[rival] || (data.rivals[rival] = { w: 0, l: 0 });
    if (win) { data.wins++; row.w++; data.streak = Math.max(0, data.streak) + 1; }
    else { data.losses++; row.l++; data.streak = Math.min(0, data.streak) - 1; }
    data.best = Math.max(data.best, data.streak);
    data.history.unshift({ t: Date.now(), rival, win, you, them, ...(abandoned && { abandoned: true }) });
    data.history.length = Math.min(data.history.length, 15);
    try { localStorage.setItem(RANK_KEY, JSON.stringify(data)); } catch { return null; }
    return data;
  },
  summary(data) {
    const streak = data.streak > 1 ? ` · racha de ${data.streak} victorias` : data.streak < -1 ? ` · ${-data.streak} derrotas seguidas` : '';
    const n = (count, word) => `${count} ${word}${count === 1 ? "" : "s"}`;
    return `Tu ranking: ${n(data.wins, "ganada")} · ${n(data.losses, "perdida")}${streak}`;
  },
  show() {
    const data = this.load();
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
      const verdict = !w && !l ? 'Sin jugar' : w > l ? 'Le tienes tomada la medida' : w < l ? 'Te tiene comido el terreno' : 'Igualados';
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
        + `<span>vs ${name(game.rival)}</span><span>${game.you}–${game.them}</span><small>${when(game.t)}</small>`;
      return li;
    }) : [Object.assign(document.createElement('li'), { className: 'empty', textContent: 'Aún no has terminado ninguna partida.' })]));
    $('#rankingDialog').showModal();
  }
};
$('#rankingBtn').onclick = () => ranking.show();
$('#closeRanking').onclick = $('#closeRanking2').onclick = () => $('#rankingDialog').close();
$('#resetRanking').onclick = () => {
  if (!confirm('¿Borrar todas las partidas ganadas y perdidas?')) return;
  try { localStorage.removeItem(RANK_KEY); } catch {}
  ranking.show();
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
    reactRival('hurry', true, 1);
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
$('#rulesBtn').onclick = () => $('#rulesDialog').showModal();
$('#closeRules').onclick = $('#playBtn').onclick = () => $('#rulesDialog').close();
function startSpeakingGame() { tableAudio.unlock(); newGame(true); }
$('#newGameBtn').onclick = () => {
  if (state.ended && state.matchOver) return startSpeakingGame();
  const started = state.hand > 1 || state.scores.player + state.scores.cpu > 0 || state.trick > 1;
  if (!started) return startSpeakingGame();
  if (!confirm('¿Abandonar esta partida? Contará como perdida en el ranking.')) return;
  ranking.record(false, state.scores.player, state.scores.cpu, true);
  clearSave();
  startSpeakingGame();
};
$('#againBtn').onclick = () => {
  tableAudio.unlock();
  fx('stop');
  if (state.matchOver) startSpeakingGame(); else startNextHand();
};
renderSoundButton();
renderVoiceButton();
if (!loadGame()) newGame();
