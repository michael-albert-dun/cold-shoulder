"use strict";

// Cold Shoulder: the page. Rules, the exact solver and the computer opponents live in engine.js (ColdShoulder);
// BOARD_SIZES, PROFILES and the colour tables live in config.js.

const CS = ColdShoulder;

const elements = {
  settingsButton: document.querySelector("#settings-button"),
  infoButton: document.querySelector("#info-button"),
  settingsPanel: document.querySelector("#settings-panel"),
  infoPanel: document.querySelector("#info-panel"),
  sizeOptions: document.querySelector("#size-options"),
  poolControls: document.querySelector("#pool-controls"),
  poolSelect: document.querySelector("#pool-select"),
  poolCustom: document.querySelector("#pool-custom"),
  poolNote: document.querySelector("#pool-note"),
  randomControls: document.querySelector("#random-controls"),
  colourCount: document.querySelector("#colour-count"),
  showNumbers: document.querySelector("#show-numbers"),
  showHints: document.querySelector("#show-hints"),
  showPrompts: document.querySelector("#show-prompts"),
  board: document.querySelector("#board"),
  pool: document.querySelector("#pool"),
  dealtSwatch: document.querySelector("#dealt-swatch"),
  turnText: document.querySelector("#turn-text"),
  upcoming: document.querySelector("#upcoming"),
  choiceRow: document.querySelector("#choice-row"),
  aheadSet: document.querySelector("#ahead-set"),
  result: document.querySelector("#result"),
  newButton: document.querySelector("#new-button"),
  tally: document.querySelector("#tally"),
};

const state = {
  settings: null,
  setup: null,
  game: null,
  colours: [],
  solver: null,
  token: 0, // bumped by every new game so that late timers from an abandoned game do nothing
  gameNumber: 0,
  youSide: 0, // which side (0 = moves first) the person at the screen plays when the opponent is a computer
  mover: 0,
  dealt: 0,
  queue: [], // the visible digits, the current mover's first; settings.ahead of them follow it
  row: [], // choice of three: the colours showing, 0 for a slot the pool could not refill
  selected: null, // choice of three: the index in the row of the tile picked up
  legal: [],
  lastCell: -1,
  thinking: false,
  over: false,
  outcome: null, // { loser: side | null, reason }
  refusal: "",
  tally: { key: "", sides: [0, 0], you: 0, opp: 0, ties: 0 },
};

const solvers = new Map();

// ---- settings --------------------------------------------------------------------------------------------

// A pool is written as the copies of each colour, e.g. "3,3,3,3,2,2". Returns null when it makes no sense.
function parsePool(text) {
  const parts = String(text).split(/[^0-9]+/).filter(Boolean).map(Number);
  if (parts.length < 2 || parts.length > MAX_COLOURS || parts.some((n) => n < 1 || n > 16)) {
    return null;
  }
  return parts.sort((a, b) => b - a);
}

function sanitize(raw) {
  const s = Object.assign({}, DEFAULT_SETTINGS, raw);
  if (!BOARD_SIZES.includes(s.size)) s.size = DEFAULT_SIZE;
  if (s.mode !== "random") s.mode = "pool";
  const counts = parsePool(s.pool);
  s.pool = counts ? counts.join(",") : DEFAULT_POOL[s.size];
  s.colours = Math.min(MAX_COLOURS, Math.max(3, Math.round(Number(s.colours)) || DEFAULT_SETTINGS.colours));
  if (!["clever", "random", "human"].includes(s.opponent)) s.opponent = "clever";
  if (!["me", "opp", "alternate"].includes(s.first)) s.first = "me";
  if (!["one", "three"].includes(s.deal)) s.deal = "one";
  s.ahead = [0, 1, 2].includes(Number(s.ahead)) ? Number(s.ahead) : 0;
  s.numbers = !!s.numbers;
  s.hints = !!s.hints;
  s.prompts = !!s.prompts;
  return s;
}

function settingsFromUrl() {
  const p = new URLSearchParams(window.location.search);
  const o = {};
  if (p.has("size")) o.size = Number(p.get("size"));
  if (p.has("pool")) o.pool = p.get("pool");
  if (p.has("mode")) o.mode = p.get("mode");
  if (p.has("colours")) o.colours = Number(p.get("colours"));
  if (p.has("opponent")) o.opponent = p.get("opponent");
  if (p.has("first")) o.first = p.get("first");
  if (p.has("deal")) o.deal = p.get("deal");
  if (p.has("ahead")) o.ahead = Number(p.get("ahead"));
  if (p.has("numbers")) o.numbers = p.get("numbers") === "1";
  if (p.has("hints")) o.hints = p.get("hints") !== "0";
  if (p.has("prompts")) o.prompts = p.get("prompts") === "1";
  return o;
}

function loadSettings() {
  let stored = {};
  try {
    stored = JSON.parse(window.localStorage.getItem(STORAGE_KEY)) || {};
  } catch (error) {
    stored = {};
  }
  return sanitize(Object.assign({}, stored, settingsFromUrl()));
}

function saveSettings() {
  try {
    window.localStorage.setItem(STORAGE_KEY, JSON.stringify(state.settings));
  } catch (error) {
    // Storage is only a convenience.
  }
}

function currentCounts() {
  return state.settings.mode === "pool" ? parsePool(state.settings.pool) : null;
}

// ---- colours ---------------------------------------------------------------------------------------------

function luminance(hex) {
  const v = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16) / 255).map((c) => (c <= 0.03928 ? c / 12.92 : ((c + 0.055) / 1.055) ** 2.4));
  return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2];
}

// Colour k of the pool takes the k-th entry of TILE_COLOURS.
function assignColours(counts) {
  const result = [null];
  counts.forEach((count, i) => {
    const c = TILE_COLOURS[i];
    result.push({ name: c.name, fill: c.fill, ink: luminance(c.fill) > 0.27 ? "#1d262d" : "#ffffff", number: i + 1 });
  });
  return result;
}

// ---- game flow -------------------------------------------------------------------------------------------

function isHuman(side) {
  return state.settings.opponent === "human" || side === state.youSide;
}

function sideName(side, capital) {
  if (state.settings.opponent === "human") return `Player ${side + 1}`;
  if (side === state.youSide) return capital ? "You" : "you";
  return capital ? "The opponent" : "the opponent";
}

function tileName(k) {
  const name = state.colours[k].name;
  return `${/^[aeiou]/.test(name) ? "an" : "a"} ${name} tile`;
}

function solverFor(setup) {
  const id = JSON.stringify(setup);
  if (!solvers.has(id)) {
    if (solvers.size >= 4) {
      solvers.delete(solvers.keys().next().value);
    }
    solvers.set(id, CS.createSolver(setup));
  }
  return solvers.get(id);
}

function tallyKey() {
  const s = state.settings;
  return [s.size, s.mode, s.mode === "pool" ? s.pool : s.colours, s.opponent, s.deal, s.deal === "one" ? s.ahead : ""].join("|");
}

function startGame() {
  state.token += 1;
  const s = state.settings;
  const counts = currentCounts();
  state.setup = counts ? CS.makeSetup(s.size, counts) : CS.makeSetup(s.size, null, s.colours);
  state.game = CS.newState(state.setup);
  state.colours = assignColours(counts || new Array(s.colours).fill(1));
  state.solver = s.opponent === "clever" && s.deal === "one" ? solverFor(state.setup) : null;
  if (s.first === "me") state.youSide = 0;
  else if (s.first === "opp") state.youSide = 1;
  else state.youSide = state.gameNumber % 2;
  state.gameNumber += 1;
  state.mover = 0;
  state.dealt = 0;
  state.queue = [];
  state.row = s.deal === "three" ? [0, 0, 0] : [];
  state.selected = null;
  state.legal = [];
  state.lastCell = -1;
  state.thinking = false;
  state.over = false;
  state.outcome = null;
  state.refusal = "";
  if (state.tally.key !== tallyKey()) {
    state.tally = { key: tallyKey(), sides: [0, 0], you: 0, opp: 0, ties: 0 };
  }
  buildBoard();
  if (isChoice()) fillRow();
  else fillQueue();
  render();
  dealNext();
}

function isChoice() {
  return state.settings.deal === "three";
}

function fillRow() {
  for (let i = 0; i < state.row.length; i += 1) {
    if (state.row[i]) continue;
    const bag = CS.copyState(state.game);
    if (bag.setup.counts) {
      for (const k of state.row) if (k) bag.rem[k] -= 1;
    }
    state.row[i] = CS.drawColour(bag, Math.random);
  }
}

// Draw until the current digit and the ones to be seen after it are all showing, or the pool has no more.
function fillQueue() {
  while (state.queue.length <= state.settings.ahead) {
    const bag = CS.copyState(state.game); // what is neither on the board nor already showing
    if (bag.setup.counts) {
      for (const k of state.queue) bag.rem[k] -= 1;
    }
    const k = CS.drawColour(bag, Math.random);
    if (!k) return;
    state.queue.push(k);
  }
}

function dealNext() {
  if (state.over) return;
  if (CS.isOver(state.game)) {
    finish(null, CS.emptyCount(state.game.board) === 0 ? "full" : "pool");
    return;
  }
  if (isChoice()) {
    state.selected = null;
    state.dealt = 0;
    state.legal = [];
    state.refusal = "";
    if (CS.choiceMoves(state.game, state.row).length === 0) {
      finish(state.mover, "stuck");
      return;
    }
    startTurn();
    return;
  }
  state.dealt = state.queue[0];
  state.legal = CS.legalCells(state.game, state.dealt);
  state.refusal = "";
  if (state.legal.length === 0) {
    finish(state.mover, "stuck");
    return;
  }
  startTurn();
}

function startTurn() {
  state.thinking = !isHuman(state.mover);
  render();
  if (state.thinking) {
    const token = state.token;
    window.setTimeout(() => {
      if (token === state.token) computerMove();
    }, AI_THINK_MS);
  }
}

// Pick up the tile in slot i: it is then the one that a click on the board places.
function selectSlot(i) {
  state.selected = i;
  state.dealt = i === null ? 0 : state.row[i];
  state.legal = state.dealt ? CS.legalCells(state.game, state.dealt) : [];
  state.refusal = "";
  render();
}

function onStoneClick(i) {
  if (state.over || state.thinking || !isHuman(state.mover) || !state.row[i]) return;
  selectSlot(state.selected === i ? null : i);
}

function computerChoice() {
  let move;
  if (state.settings.opponent === "clever") {
    move = CS.chooseChoice(state.game, state.row, { exactLimit: CHOICE_EXACT_EMPTIES, playouts: CHOICE_PLAYOUTS });
  } else {
    const moves = CS.choiceMoves(state.game, state.row);
    move = moves[Math.floor(Math.random() * moves.length)];
  }
  selectSlot(state.row.indexOf(move.colour));
  const token = state.token;
  window.setTimeout(() => {
    if (token === state.token) applyMove(move.cell);
  }, AI_SHOW_CHOICE_MS);
}

function computerMove() {
  if (isChoice()) {
    computerChoice();
    return;
  }
  const k = state.dealt;
  let move;
  if (state.settings.opponent === "clever") {
    move = state.solver.chooseMove(state.game, k, { exactLimit: EXACT_EMPTIES, playouts: SAMPLE_PLAYOUTS, upcoming: state.queue.slice(1) });
  } else {
    move = CS.chooseRandom(state.game, k, Math.random);
  }
  applyMove(move.cell);
}

function applyMove(cell) {
  CS.place(state.game, cell, state.dealt);
  state.lastCell = cell;
  if (isChoice()) {
    state.row[state.selected] = 0;
    state.selected = null;
    fillRow();
  } else {
    state.queue.shift();
    fillQueue();
  }
  state.mover ^= 1;
  state.dealt = 0;
  state.legal = [];
  state.thinking = false;
  render();
  const token = state.token;
  window.setTimeout(() => {
    if (token === state.token) dealNext();
  }, 260);
}

function finish(loser, reason) {
  state.over = true;
  state.thinking = false;
  state.outcome = { loser, reason, colour: state.dealt };
  if (loser === null) {
    state.tally.ties += 1;
  } else {
    const winner = loser ^ 1;
    if (state.settings.opponent === "human") state.tally.sides[winner] += 1;
    else if (winner === state.youSide) state.tally.you += 1;
    else state.tally.opp += 1;
  }
  render();
}

function onTileClick(cell) {
  if (state.over || state.thinking || !isHuman(state.mover)) return;
  if (state.dealt === 0) return;
  if (state.game.board[cell] !== 0) return;
  if (!state.legal.includes(cell)) {
    const tile = elements.board.children[cell];
    tile.classList.remove("is-refused");
    void tile.offsetWidth;
    tile.classList.add("is-refused");
    state.refusal = `That cell touches another ${state.colours[state.dealt].name}.`;
    renderTurn();
    return;
  }
  applyMove(cell);
}

// ---- rendering -------------------------------------------------------------------------------------------

function buildBoard() {
  const n = state.setup.n;
  elements.board.textContent = "";
  elements.board.style.setProperty("--n", n);
  elements.board.dataset.n = n;
  for (let i = 0; i < n * n; i += 1) {
    const tile = document.createElement("button");
    tile.type = "button";
    tile.className = "tile";
    tile.addEventListener("click", () => onTileClick(i));
    elements.board.appendChild(tile);
  }
}

function swatchStyle(node, k) {
  const c = state.colours[k];
  node.style.background = c.fill;
  node.style.color = c.ink;
}

function renderBoard() {
  const n = state.setup.n;
  const hints = state.settings.hints;
  const myTurn = !state.over && !state.thinking && isHuman(state.mover) && state.dealt !== 0;
  for (let i = 0; i < n * n; i += 1) {
    const tile = elements.board.children[i];
    const v = state.game.board[i];
    const row = Math.floor(i / n) + 1;
    const col = (i % n) + 1;
    tile.classList.toggle("is-filled", v !== 0);
    tile.classList.toggle("is-last", i === state.lastCell);
    tile.classList.toggle("is-legal", myTurn && hints && state.legal.includes(i));
    tile.classList.toggle("is-playable", myTurn && v === 0);
    tile.classList.toggle("is-blocked", state.over && state.outcome.reason === "stuck" && v === 0);
    if (v !== 0) {
      const c = state.colours[v];
      tile.style.setProperty("--fill", c.fill);
      tile.style.setProperty("--ink-on-fill", c.ink);
      tile.textContent = state.settings.numbers ? String(c.number) : "";
      tile.setAttribute("aria-label", `Row ${row}, column ${col}: ${c.name}`);
    } else {
      tile.style.removeProperty("--fill");
      tile.style.removeProperty("--ink-on-fill");
      tile.textContent = "";
      tile.setAttribute("aria-label", `Row ${row}, column ${col}: empty`);
    }
    if (state.dealt) {
      tile.style.setProperty("--dealt", state.colours[state.dealt].fill);
    }
  }
}

function renderPool() {
  // Nine colours need a second row, so reserve it up front.
  elements.pool.style.setProperty("--pool-rows", state.colours.length - 1 > 6 ? 2 : 1);
  const finite = !!state.setup.counts;
  const dead = state.settings.hints && !state.over ? CS.deadColours(state.game) : [];
  elements.pool.textContent = "";
  for (let k = 1; k < state.colours.length; k += 1) {
    const c = state.colours[k];
    const chip = document.createElement("span");
    chip.className = "chip";
    const left = finite ? state.game.rem[k] : null;
    if (finite && left === 0) chip.classList.add("is-empty");
    if (state.dealt === k && !state.over) chip.classList.add("is-dealt");
    if (dead.includes(k) && (!finite || left > 0)) chip.classList.add("is-dead");
    const dot = document.createElement("span");
    dot.className = "dot";
    swatchStyle(dot, k);
    dot.textContent = state.settings.numbers ? String(c.number) : "";
    chip.appendChild(dot);
    const label = document.createElement("span");
    label.textContent = finite ? `\u00d7${left}` : "";
    if (finite) chip.appendChild(label);
    chip.title = finite ? `${c.name}: ${left} left` : c.name;
    chip.setAttribute("aria-label", chip.title);
    elements.pool.appendChild(chip);
  }
}

// Small swatches for the digits that follow the current one, in the order they will be played.
function renderUpcoming() {
  const box = elements.upcoming;
  box.textContent = "";
  box.hidden = isChoice() || state.settings.ahead === 0;
  if (box.hidden || state.over) return;
  const names = [];
  for (const k of state.queue.slice(1)) {
    const swatch = document.createElement("span");
    swatch.className = "next-swatch";
    swatchStyle(swatch, k);
    swatch.textContent = state.settings.numbers ? String(state.colours[k].number) : "";
    names.push(state.colours[k].name);
    box.appendChild(swatch);
  }
  box.title = names.length ? `Then: ${names.join(", ")}` : "";
  box.setAttribute("aria-label", box.title);
}

// The three tiles to choose from. An empty slot is one the pool could not refill.
function renderChoiceRow() {
  const box = elements.choiceRow;
  box.hidden = !isChoice();
  elements.dealtSwatch.hidden = isChoice();
  if (box.hidden) return;
  const active = !state.over && !state.thinking && isHuman(state.mover);
  box.textContent = "";
  state.row.forEach((k, i) => {
    const stone = document.createElement("button");
    stone.type = "button";
    stone.className = "stone";
    stone.disabled = !active || !k;
    stone.setAttribute("aria-pressed", String(state.selected === i));
    if (k) {
      swatchStyle(stone, k);
      stone.textContent = state.settings.numbers ? String(state.colours[k].number) : "";
      stone.setAttribute("aria-label", state.colours[k].name);
    } else {
      stone.classList.add("is-empty");
      stone.setAttribute("aria-label", "No tile");
    }
    stone.addEventListener("click", (e) => {
      const focused = document.activeElement === e.currentTarget;
      onStoneClick(i);
      if (focused) box.children[i].focus(); // the row is rebuilt: keep the keyboard's place
    });
    box.appendChild(stone);
  });
}

function renderChoiceText() {
  const text = elements.turnText;
  text.classList.toggle("visually-hidden", !state.settings.prompts);
  const who = sideName(state.mover, true);
  const human2 = state.settings.opponent === "human";
  if (state.over) {
    text.textContent = state.outcome.reason === "stuck" ? `${sideName(state.outcome.loser, true)} cannot move` : "Game over";
    return;
  }
  const name = state.dealt ? state.colours[state.dealt].name : "";
  if (state.thinking) text.textContent = `${who} is choosing\u2026`;
  else if (name) text.textContent = human2 ? `${who}, place the ${name}` : `Your move: place the ${name}`;
  else text.textContent = human2 ? `${who}, choose a tile` : "Your move: choose a tile";
  if (state.refusal) {
    const small = document.createElement("small");
    small.textContent = state.refusal;
    text.appendChild(small);
  }
}

function renderTurn() {
  renderChoiceRow();
  renderUpcoming();
  if (isChoice()) {
    renderChoiceText();
    return;
  }
  const swatch = elements.dealtSwatch;
  const text = elements.turnText;
  // Switched off, the prompts are only hidden from view: screen readers still announce them.
  text.classList.toggle("visually-hidden", !state.settings.prompts);
  if (state.dealt) {
    swatchStyle(swatch, state.dealt);
    swatch.textContent = state.settings.numbers ? String(state.colours[state.dealt].number) : "";
    swatch.style.visibility = "visible";
  } else if (state.over && state.outcome.reason === "stuck") {
    swatchStyle(swatch, state.outcome.colour);
    swatch.textContent = state.settings.numbers ? String(state.colours[state.outcome.colour].number) : "";
    swatch.style.visibility = "visible";
  } else {
    swatch.style.visibility = "hidden";
  }
  if (state.over) {
    text.innerHTML = "";
    text.textContent = state.outcome.reason === "stuck" ? `${sideName(state.outcome.loser, true)} drew ${tileName(state.outcome.colour)}` : "Game over";
    return;
  }
  const name = state.dealt ? state.colours[state.dealt].name : "";
  const who = sideName(state.mover, true);
  if (state.thinking) {
    text.textContent = `${who} drew ${tileName(state.dealt)}`;
    const small = document.createElement("small");
    small.textContent = "thinking\u2026";
    text.appendChild(small);
  } else if (state.dealt) {
    const mine = state.settings.opponent === "human" ? `${who}, place the ${name}` : `Your move: place the ${name}`;
    text.textContent = mine;
    const small = document.createElement("small");
    small.textContent = state.refusal || `Not next to another ${name}, corners included.`;
    text.appendChild(small);
  } else {
    text.textContent = "";
  }
}

function renderResult() {
  const box = elements.result;
  box.textContent = "";
  elements.newButton.classList.toggle("is-attention", state.over);
  if (!state.over) return;
  const o = state.outcome;
  const headline = document.createElement("strong");
  const detail = document.createElement("span");
  const human2 = state.settings.opponent === "human";
  if (o.loser === null) {
    headline.textContent = "A tie";
    detail.textContent = o.reason === "full" ? "The board is full." : "The pool ran out with cells still empty.";
  } else {
    const winner = o.loser ^ 1;
    if (human2) {
      headline.textContent = `${sideName(winner, true)} wins`;
    } else {
      headline.textContent = winner === state.youSide ? "You win" : "You lose";
      headline.className = winner === state.youSide ? "win" : "lose";
    }
    detail.textContent = isChoice()
      ? `${sideName(o.loser, true)} had no tile that could be placed.`
      : `${sideName(o.loser, true)} drew ${tileName(o.colour)} and it has nowhere to go.`;
  }
  box.append(headline, detail);
}

function renderTally() {
  const t = state.tally;
  const human2 = state.settings.opponent === "human";
  const total = t.sides[0] + t.sides[1] + t.you + t.opp + t.ties;
  if (total === 0) {
    elements.tally.textContent = "";
    return;
  }
  elements.tally.textContent = human2
    ? `Player 1: ${t.sides[0]} \u00b7 Ties: ${t.ties} \u00b7 Player 2: ${t.sides[1]}`
    : `You: ${t.you} \u00b7 Ties: ${t.ties} \u00b7 Opponent: ${t.opp}`;
}

function render() {
  renderBoard();
  renderPool();
  renderTurn();
  renderResult();
  renderTally();
}

// ---- settings panel --------------------------------------------------------------------------------------

function formatPool(text) {
  return text.split(",").join(" \u00b7 ");
}

function renderSettings() {
  const s = state.settings;
  elements.sizeOptions.textContent = "";
  for (const size of BOARD_SIZES) {
    const label = document.createElement("label");
    const input = document.createElement("input");
    input.type = "radio";
    input.name = "size";
    input.value = String(size);
    input.checked = s.size === size;
    label.append(input, ` ${size}\u00d7${size}`);
    elements.sizeOptions.appendChild(label);
  }
  document.querySelectorAll('input[name="mode"]').forEach((i) => { i.checked = i.value === s.mode; });
  document.querySelectorAll('input[name="opponent"]').forEach((i) => { i.checked = i.value === s.opponent; });
  document.querySelectorAll('input[name="ahead"]').forEach((i) => { i.checked = Number(i.value) === s.ahead; });
  document.querySelectorAll('input[name="first"]').forEach((i) => {
    i.checked = i.value === s.first;
    i.disabled = s.opponent === "human";
  });
  elements.poolControls.hidden = s.mode !== "pool";
  elements.randomControls.hidden = s.mode !== "random";
  elements.poolSelect.textContent = "";
  const presets = PROFILES[s.size];
  for (const p of presets) {
    const o = document.createElement("option");
    o.value = p;
    o.textContent = formatPool(p);
    elements.poolSelect.appendChild(o);
  }
  const custom = document.createElement("option");
  custom.value = "custom";
  custom.textContent = "Custom\u2026";
  elements.poolSelect.appendChild(custom);
  const isPreset = presets.includes(s.pool);
  elements.poolSelect.value = isPreset ? s.pool : "custom";
  elements.poolCustom.hidden = isPreset;
  if (!isPreset && document.activeElement !== elements.poolCustom) elements.poolCustom.value = s.pool;
  elements.colourCount.textContent = "";
  for (const k of RANDOM_COLOUR_CHOICES) {
    const o = document.createElement("option");
    o.value = String(k);
    o.textContent = String(k);
    elements.colourCount.appendChild(o);
  }
  elements.colourCount.value = String(s.colours);
  elements.showNumbers.checked = s.numbers;
  elements.showHints.checked = s.hints;
  elements.showPrompts.checked = s.prompts;
  document.querySelectorAll('input[name="deal"]').forEach((i) => {
    i.checked = i.value === s.deal;
  });
  elements.aheadSet.hidden = s.deal === "three";
  renderPoolNote(parsePool(isPreset ? s.pool : elements.poolCustom.value));
}

function renderPoolNote(counts) {
  const note = elements.poolNote;
  note.classList.remove("is-warning");
  if (!counts) {
    note.textContent = `Enter the copies of each colour, between 2 and ${MAX_COLOURS} colours, e.g. 3,3,3,3,2,2.`;
    note.classList.add("is-warning");
    return;
  }
  const cells = state.settings.size ** 2;
  const total = counts.reduce((a, b) => a + b, 0);
  const fill = CS.canFill(state.settings.size, counts);
  let text = `${total} digits in ${counts.length} colours for ${cells} cells. `;
  if (total < cells) text += "The pool is smaller than the board: a tie if it runs out.";
  else if (fill) text += "The board can be filled.";
  else {
    text += "The board cannot be filled: someone always gets stuck.";
    note.classList.add("is-warning");
  }
  note.textContent = text;
}

function changeSettings(patch) {
  state.settings = sanitize(Object.assign({}, state.settings, patch));
  saveSettings();
  renderSettings();
  startGame();
}

function togglePanel(panel, button, other, otherButton) {
  const open = panel.hidden;
  panel.hidden = !open;
  button.setAttribute("aria-expanded", String(open));
  if (open) {
    other.hidden = true;
    otherButton.setAttribute("aria-expanded", "false");
  }
}

function closePanels() {
  elements.settingsPanel.hidden = true;
  elements.infoPanel.hidden = true;
  elements.settingsButton.setAttribute("aria-expanded", "false");
  elements.infoButton.setAttribute("aria-expanded", "false");
}

// A click outside an open panel closes it and does nothing else, so that dismissing a panel can never place a tile.
// (Capture phase: this runs before the clicked element's own handler.)
function onOutsideClick(e) {
  if (elements.settingsPanel.hidden && elements.infoPanel.hidden) return;
  const own = [elements.settingsPanel, elements.infoPanel, elements.settingsButton, elements.infoButton];
  if (own.some((node) => node.contains(e.target))) return;
  closePanels();
  e.stopPropagation();
  e.preventDefault();
}

function buildExamples() {
  const sample = TILE_COLOURS[0];
  for (const [id, target, mark] of [["#example-valid", 8, "\u2713"], ["#example-invalid", 4, "\u2715"]]) {
    const grid = document.querySelector(id);
    for (let i = 0; i < 9; i += 1) {
      const tile = document.createElement("span");
      tile.className = "mini-tile";
      if (i === 0) tile.style.background = sample.fill;
      if (i === target) {
        tile.classList.add("is-target");
        tile.textContent = mark;
      }
      grid.appendChild(tile);
    }
  }
}

function wireSettings() {
  elements.settingsButton.addEventListener("click", () => togglePanel(elements.settingsPanel, elements.settingsButton, elements.infoPanel, elements.infoButton));
  elements.infoButton.addEventListener("click", () => togglePanel(elements.infoPanel, elements.infoButton, elements.settingsPanel, elements.settingsButton));
  elements.sizeOptions.addEventListener("change", (e) => {
    const size = Number(e.target.value);
    changeSettings({ size, pool: DEFAULT_POOL[size] });
  });
  document.querySelectorAll('input[name="mode"]').forEach((i) => i.addEventListener("change", () => changeSettings({ mode: i.value })));
  document.querySelectorAll('input[name="deal"]').forEach((i) => i.addEventListener("change", () => changeSettings({ deal: i.value })));
  document.querySelectorAll('input[name="ahead"]').forEach((i) => i.addEventListener("change", () => changeSettings({ ahead: Number(i.value) })));
  document.querySelectorAll('input[name="opponent"]').forEach((i) => i.addEventListener("change", () => changeSettings({ opponent: i.value })));
  document.querySelectorAll('input[name="first"]').forEach((i) => i.addEventListener("change", () => changeSettings({ first: i.value })));
  elements.poolSelect.addEventListener("change", () => {
    if (elements.poolSelect.value === "custom") {
      elements.poolCustom.hidden = false;
      elements.poolCustom.value = state.settings.pool;
      elements.poolCustom.focus();
      return;
    }
    changeSettings({ pool: elements.poolSelect.value });
  });
  elements.poolCustom.addEventListener("input", () => renderPoolNote(parsePool(elements.poolCustom.value)));
  elements.poolCustom.addEventListener("change", () => {
    const counts = parsePool(elements.poolCustom.value);
    if (counts) changeSettings({ pool: counts.join(",") });
  });
  elements.colourCount.addEventListener("change", () => changeSettings({ colours: Number(elements.colourCount.value) }));
  elements.showNumbers.addEventListener("change", () => {
    state.settings.numbers = elements.showNumbers.checked;
    saveSettings();
    render();
  });
  elements.showPrompts.addEventListener("change", () => {
    state.settings.prompts = elements.showPrompts.checked;
    saveSettings();
    render();
  });
  elements.showHints.addEventListener("change", () => {
    state.settings.hints = elements.showHints.checked;
    saveSettings();
    render();
  });
  elements.newButton.addEventListener("click", startGame);
  document.addEventListener("keydown", (e) => {
    if (e.target && ["INPUT", "SELECT", "TEXTAREA"].includes(e.target.tagName)) return;
    if (e.key === "n" || e.key === "N") startGame();
    else if (e.key === "i" || e.key === "I") elements.infoButton.click();
    else if (e.key === "Escape") {
      closePanels();
    }
  });
  document.addEventListener("click", onOutsideClick, true);
}

state.settings = loadSettings();
buildExamples();
wireSettings();
renderSettings();
startGame();
