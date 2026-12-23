// Dos contra dos: reglas de la baza a cuatro e inteligencia de los tres personajes.
// Se juega hacia la derecha: tú, el rival de la derecha, tu pareja (enfrente) y el rival de la izquierda.
const PAIR_SEATS = ['player', 'right', 'mate', 'left'];
const PAIR_MATE = { player: 'mate', mate: 'player', right: 'left', left: 'right' };
const sideOf = seat => seat === 'mate' ? 'player' : seat === 'right' || seat === 'left' ? 'cpu' : seat;
const nextPairSeat = seat => PAIR_SEATS[(PAIR_SEATS.indexOf(seat) + 1) % 4];

function beatsOnTable(card, best, trumpSuit) {
  return card.suit === best.suit ? POWER[card.rank] > POWER[best.rank] : card.suit === trumpSuit;
}

// La jugada que va ganando la baza.
function winningEntry(table, trumpSuit) {
  let best = table[0];
  for (let i = 1; i < table.length; i++) if (beatsOnTable(table[i].card, best.card, trumpSuit)) best = table[i];
  return best;
}

// Lo que cuesta soltar un triunfo grande en una baza que no lo vale. El as de triunfo gana siempre: se guarda para cazar
// un as o un tres, para rematar la partida o para el arrastre, salvo que echarlo sea claramente mejor.
const BIG_TRUMPS = { 1: 0.12, 3: 0.07, 12: 0.03 };
function bigTrumpCost(card, table, trumpSuit, ours, missing) {
  if (card.suit !== trumpSuit || !BIG_TRUMPS[card.rank]) return 0;
  const pot = table.reduce((sum, entry) => sum + POINTS[entry.card.rank], 0);
  if (pot + POINTS[card.rank] >= missing || (pot >= 10 && !ours)) return 0;
  return BIG_TRUMPS[card.rank];
}

// Arrastre por parejas. Si la baza va ganada por tu pareja, basta con asistir; si no tienes el palo, juegas lo que quieras.
// Si la van ganando los contrarios: asistir y montar; sin el palo, fallar; y si ya han fallado, pisar con triunfo mayor si se puede.
function legalPairCards(hand, table, seat, trumpSuit) {
  if (!table.length) return hand;
  const lead = table[0].card.suit;
  const best = winningEntry(table, trumpSuit);
  const ours = sideOf(best.who) === sideOf(seat);
  const same = hand.filter(card => card.suit === lead);
  if (same.length) {
    if (ours || best.card.suit !== lead) return same; // ya es nuestra, o está fallada y no se puede montar
    const higher = same.filter(card => POWER[card.rank] > POWER[best.card.rank]);
    return higher.length ? higher : same;
  }
  if (ours) return hand;
  const trumps = hand.filter(card => card.suit === trumpSuit);
  if (best.card.suit !== trumpSuit) return trumps.length ? trumps : hand;
  const over = trumps.filter(card => POWER[card.rank] > POWER[best.card.rank]);
  return over.length ? over : hand;
}

// Lo que se descubre de una mano en el arrastre: quien no asiste no tiene ese palo y quien no falla debiendo, no tiene triunfos.
function revealedVoids(card, table, seat, trumpSuit) {
  if (!table.length || card.suit === table[0].card.suit) return [];
  const best = winningEntry(table, trumpSuit);
  const mustTrump = sideOf(best.who) !== sideOf(seat) && best.card.suit !== trumpSuit;
  return mustTrump && card.suit !== trumpSuit ? [table[0].card.suit, trumpSuit] : [table[0].card.suit];
}

const PAIR_DEALS = 70;

// «view» solo lleva lo que ese jugador puede saber: su mano, lo jugado, lo cantado y cuántas cartas tiene cada uno.
// Imagina repartos posibles del resto, juega la mano hasta el final con cada carta y elige la que mejor acaba para su pareja.
function choosePairCard(view, deals = PAIR_DEALS) {
  const { seat, hand, table, trumpSuit, vueltas } = view;
  const side = sideOf(seat);
  const cards = view.stockCount ? hand : legalPairCards(hand, table, seat, trumpSuit);
  if (cards.length === 1) return cards[0];
  const others = PAIR_SEATS.filter(who => who !== seat);
  const placed = new Set([...hand, ...view.seen, ...table.map(entry => entry.card), ...(view.trump ? [view.trump] : []),
    ...others.flatMap(who => view.known[who])].map(card => card.id));
  const hidden = FULL_DECK.filter(card => !placed.has(card.id));
  const worth = suit => suit === trumpSuit ? 40 : 20;
  const exact = !view.stockCount && hand.length <= 3; // al final se puede calcular entero
  const missing = vueltas ? TARGET - view.scores[side] : Infinity; // de vueltas, lo que falta para irse
  const holding = table.length > 0 && sideOf(winningEntry(table, trumpSuit).who) === side;
  const leadsDrag = !table.length && !view.stockCount; // salir de triunfo en el arrastre sí es jugada normal
  if (!hidden.length) deals = 1; // ya se sabe dónde está todo
  const totals = cards.map(card => leadsDrag ? 0 : -deals * bigTrumpCost(card, table, trumpSuit, holding, missing));
  for (let deal = 0; deal < deals; deal++) {
    const { hands, stock } = imagineDeal();
    cards.forEach((card, i) => { totals[i] += exact ? solveFrom(hands, card) : playOut(hands, stock, card); });
  }
  let choice = 0;
  cards.forEach((card, i) => {
    const gain = totals[i] - totals[choice];
    if (gain > 1e-6 || (gain > -1e-6 && POWER[card.rank] < POWER[cards[choice].rank])) choice = i;
  });
  return cards[choice];

  function imagineDeal() {
    for (let attempt = 0; ; attempt++) {
      const hands = { [seat]: hand };
      for (const who of others) hands[who] = view.known[who].slice();
      const stock = [];
      let fits = true;
      // Primero se colocan los palos que menos manos pueden tener.
      const mix = shuffle(hidden.slice());
      const homes = suit => attempt > 20 ? others : others.filter(who => !view.voids[who].has(suit));
      mix.sort((a, b) => homes(a.suit).length - homes(b.suit).length);
      let stockRoom = view.stockCount - Number(Boolean(view.trump));
      for (const card of mix) {
        const open = homes(card.suit).filter(who => hands[who].length < view.counts[who]);
        const room = open.reduce((sum, who) => sum + view.counts[who] - hands[who].length, 0);
        let spot = Math.floor(Math.random() * (room + stockRoom));
        if (!(room + stockRoom)) { fits = attempt > 40; break; } // nunca se queda buscando sin fin
        const home = open.find(who => (spot -= view.counts[who] - hands[who].length) < 0);
        if (home) hands[home].push(card);
        else { stock.push(card); stockRoom--; }
      }
      if (!fits) continue;
      if (view.trump) stock.unshift(view.trump); // la muestra se roba la última
      return { hands, stock };
    }
  }

  function worthOf(scores, tricks = 0) {
    const margin = scores[side] - scores[side === 'cpu' ? 'player' : 'cpu'];
    if (vueltas) return Math.sign(margin) * (1 - tricks * 0.005) + Math.tanh(margin / 45) * 0.02;
    const decided = Math.max(scores.cpu, scores.player) >= TARGET;
    return Math.tanh(margin / 45) + (decided ? Math.sign(margin) * 0.6 : 0);
  }

  function songs(cards, sung) {
    const found = [];
    for (const king of cards) {
      if (king.rank !== 12 || sung.includes(king.suit)) continue;
      for (const jack of cards) if (jack.rank === 10 && jack.suit === king.suit) found.push(king.suit);
    }
    return found;
  }
  // El mejor cante que puede hacer la pareja que ha ganado la baza.
  function bestSong(hands, winner, sung) {
    const found = [...songs(hands[winner], sung), ...songs(hands[PAIR_MATE[winner]], sung)];
    return found.includes(trumpSuit) ? trumpSuit : found[0];
  }

  function playOut(dealt, dealtStock, firstCard) {
    const hands = {};
    for (const who of PAIR_SEATS) hands[who] = dealt[who].slice();
    const stock = dealtStock.slice();
    const scores = { ...view.scores };
    const sung = view.sung.slice();
    let trick = table.slice();
    let turn = seat;
    let planned = firstCard;
    for (let tricks = 1; ; tricks++) {
      while (trick.length < 4) {
        const card = planned || simplePairCard(hands[turn], trick, turn, stock.length, sung, scores);
        planned = null;
        hands[turn].splice(hands[turn].indexOf(card), 1);
        trick.push({ who: turn, card });
        turn = nextPairSeat(turn);
      }
      const winner = winningEntry(trick, trumpSuit).who;
      const team = sideOf(winner);
      for (const entry of trick) scores[team] += POINTS[entry.card.rank];
      if (vueltas && scores[team] >= TARGET) return worthOf(scores, tricks);
      if (stock.length > 1 && POWER[stock[0].rank] > POWER[7]) {
        for (const who of [winner, PAIR_MATE[winner]]) {
          const seven = hands[who].findIndex(card => card.suit === trumpSuit && card.rank === 7);
          if (seven >= 0) { [hands[who][seven], stock[0]] = [stock[0], hands[who][seven]]; break; }
        }
      }
      turn = winner;
      for (let i = 0; i < 4 && stock.length; i++, turn = nextPairSeat(turn)) hands[turn].push(stock.pop());
      if (!hands[winner].length) {
        scores[team] += 10;
        return worthOf(scores, tricks);
      }
      const song = bestSong(hands, winner, sung);
      if (song) {
        sung.push(song);
        scores[team] += worth(song);
        if (vueltas && scores[team] >= TARGET) return worthOf(scores, tricks);
      }
      trick = [];
      turn = winner;
    }
  }

  // Reglas sencillas para rellenar las jugadas imaginadas: cargar la baza de la pareja, matar lo gordo y guardar lo bueno.
  function simplePairCard(cards, trick, who, stockLeft, sung, scores) {
    const legal = trick.length && !stockLeft ? legalPairCards(cards, trick, who, trumpSuit) : cards;
    if (legal.length === 1) return legal[0];
    const pairs = songs(cards, sung);
    const best = trick.length ? winningEntry(trick, trumpSuit) : null;
    const ours = best && sideOf(best.who) === sideOf(who);
    const sure = trick.length === 3 ? 1 : trick.length === 2 ? 0.6 : 0.35; // cuánto se puede fiar de que no la maten después
    let pot = 0;
    for (const entry of trick) pot += POINTS[entry.card.rank];
    const gap = vueltas ? TARGET - scores[sideOf(who)] : Infinity;
    const theirGap = vueltas ? TARGET - scores[sideOf(who) === 'cpu' ? 'player' : 'cpu'] : Infinity;
    let choice = legal[0];
    let top = -Infinity;
    for (const card of legal) {
      const trump = card.suit === trumpSuit;
      const points = POINTS[card.rank];
      const breaks = (card.rank === 12 || card.rank === 10) && pairs.includes(card.suit);
      const keep = (trump ? 5 + POWER[card.rank] * 0.9 : POWER[card.rank] * 0.3) + (breaks ? worth(card.suit) * 0.6 : 0);
      const wins = best && beatsOnTable(card, best.card, trumpSuit);
      let value;
      if (!best) value = stockLeft ? -points * 1.2 - keep : trump ? POWER[card.rank] - 4 : points >= 10 ? 1 : -points;
      else if (ours && !wins) value = points * (sure * 2 - 1) - keep;
      else if (wins) value = (ours ? 0 : pot) + (trump ? 0 : points * (sure * 2 - 1)) + (pairs.length > Number(breaks) ? 12 : 1.5) - keep;
      else value = -points - pot * 0.2 - keep;
      // De vueltas: rematar si con esta baza se llega a 101 y no regalarla si con ella se van los otros.
      const safe = trump && card.rank === 1 ? 1 : best ? sure : 0;
      if ((!best || wins || ours) && pot + points >= gap) value += 60 * safe;
      if (best && !ours && !wins && pot + points >= theirGap) value -= 60;
      if (value > top) { choice = card; top = value; }
    }
    return choice;
  }

  function solveFrom(hands, card) {
    return step(hands, table, seat, view.scores, view.sung, card, -9, 9);
  }
  function step(hands, trick, who, scores, sung, card, low, high) {
    const nextHands = { ...hands, [who]: hands[who].filter(other => other !== card) };
    const played = [...trick, { who, card }];
    if (played.length < 4) return solve(nextHands, played, nextPairSeat(who), scores, sung, low, high);
    const winner = winningEntry(played, trumpSuit).who;
    const team = sideOf(winner);
    const total = { ...scores };
    for (const entry of played) total[team] += POINTS[entry.card.rank];
    if (vueltas && total[team] >= TARGET) return worthOf(total);
    if (!nextHands[winner].length) {
      total[team] += 10;
      return worthOf(total);
    }
    const song = bestSong(nextHands, winner, sung);
    if (song) {
      total[team] += worth(song);
      if (vueltas && total[team] >= TARGET) return worthOf(total);
    }
    return solve(nextHands, [], winner, total, song ? [...sung, song] : sung, low, high);
  }
  function solve(hands, trick, who, scores, sung, low, high) {
    const mine = sideOf(who) === side;
    let value = mine ? -9 : 9;
    for (const card of legalPairCards(hands[who], trick, who, trumpSuit)) {
      const next = step(hands, trick, who, scores, sung, card, low, high);
      if (mine) { value = Math.max(value, next); low = Math.max(low, value); }
      else { value = Math.min(value, next); high = Math.min(high, value); }
      if (low >= high) break;
    }
    return value;
  }
}
