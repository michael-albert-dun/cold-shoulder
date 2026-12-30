"use strict";
// Simulated games of the choose-from-three variant, resumable, with a shared job pool over worker threads.
//
//   node experiments/hand3/sim.js                 run (or resume) until each cell has --games games
//   node experiments/hand3/sim.js --report        print the table from what has been saved
//
// --ramp plays the opening ramp (row of 1, then 2, then 3), saved to a separate file ending -ramp.jsonl.
// Options: --size 4  --games 1000  --pools "3,3,3,3,2,2;random:6"  --workers N  --playouts 24000  --exact 6
// One line per finished game is appended to results/sim-<size>x<size>-p<playouts>-e<exact>.jsonl; stop with
// Ctrl-C at any time and run the same command again. Raising --games later adds more games to the same file.
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const { Worker, isMainThread, parentPort, workerData } = require("node:worker_threads");
const E = require("./engine3.js");

const MATCHUPS = [["clever", "clever"], ["clever", "random"], ["random", "clever"], ["random", "random"]];
const PROGRESS_MS = 10 * 60 * 1000;

function options() {
  const o = { size: 4, games: 1000, pools: "3,3,3,3,2,2;random:6", workers: os.availableParallelism(), playouts: 24000, exact: 6, ramp: false, report: false };
  const args = process.argv.slice(2);
  for (let i = 0; i < args.length; i += 1) {
    const name = args[i].replace(/^--/, "");
    if (name === "report" || name === "ramp") o[name] = true;
    else if (name === "pools") o.pools = args[++i];
    else if (name in o) o[name] = Number(args[++i]);
    else throw new Error(`unknown option ${args[i]}`);
  }
  return o;
}

function playGame(setup, kinds, clever, rand) {
  const pos = E.newPosition(setup, rand);
  let mover = 0;
  let turns = 0;
  let choices = 0; // turns on which more than one colour could be played
  for (;;) {
    if (E.isFull(pos.board) || E.rowEmpty(pos.hand)) return { r: 0, turns, choices };
    const all = E.moves(setup, pos);
    if (!all.length) return { r: mover === 0 ? -1 : 1, turns, choices };
    if (new Set(all.map((m) => m.colour)).size > 1) choices += 1;
    const m = kinds[mover] === "clever" ? clever(pos, rand) : E.chooseRandom(setup, pos, rand);
    E.apply(setup, pos, m, rand);
    mover ^= 1;
    turns += 1;
  }
}

function report(records, o) {
  for (const pool of o.pools.split(";")) {
    console.log(`pool ${pool}, ${o.size}x${o.size}${o.ramp ? ", opening ramp" : ""}`);
    for (const [a, b] of MATCHUPS) {
      const g = records.filter((x) => x.pool === pool && x.a === a && x.b === b);
      if (!g.length) continue;
      const n = g.length;
      const share = (r) => `${((100 * g.filter((x) => x.r === r).length) / n).toFixed(1)}%`;
      const mean = g.reduce((s, x) => s + x.r, 0) / n;
      const se = Math.sqrt(Math.max(0, g.reduce((s, x) => s + x.r * x.r, 0) / n - mean * mean) / n);
      const turns = g.reduce((s, x) => s + x.turns, 0);
      const choice = turns ? (100 * g.reduce((s, x) => s + x.choices, 0)) / turns : 0;
      console.log(`  ${a.padEnd(7)} (1st) vs ${b.padEnd(7)} first player win ${share(1)} tie ${share(0)} loss ${share(-1)}   score ${mean.toFixed(3)} ± ${se.toFixed(3)}   choice of colour ${choice.toFixed(0)}% of turns   (${n} games)`);
    }
  }
}

function main() {
  const o = options();
  const file = path.join(__dirname, "results", `sim-${o.size}x${o.size}-p${o.playouts}-e${o.exact}${o.ramp ? "-ramp" : ""}.jsonl`);
  fs.mkdirSync(path.dirname(file), { recursive: true });
  const text = fs.existsSync(file) ? fs.readFileSync(file, "utf8") : "";
  const records = [];
  for (const line of text.split("\n")) {
    try {
      records.push(JSON.parse(line));
    } catch {
      // A blank line, or one cut short by an interrupted run: that game is simply played again.
    }
  }
  if (o.report) return report(records, o);
  if (text && !text.endsWith("\n")) fs.appendFileSync(file, "\n");

  const done = new Set(records.map((x) => x.id));
  const jobs = [];
  // Ordered by game number, so that a partial run is balanced across pools and matchups.
  for (let i = 0; i < o.games; i += 1) {
    for (const pool of o.pools.split(";")) {
      for (const [a, b] of MATCHUPS) {
        const id = `${pool}|${a}|${b}|${i}`;
        if (!done.has(id)) jobs.push({ id, pool, a, b });
      }
    }
  }
  const total = jobs.length;
  console.log(`${records.length} games already saved, ${total} to play on ${o.workers} workers; saving to ${file}`);
  let next = 0;
  let finished = 0;
  const t0 = Date.now();
  const progress = () => {
    const mins = (Date.now() - t0) / 60000;
    const eta = finished ? `, about ${((mins / finished) * (total - finished)).toFixed(0)} min left` : "";
    // Current value: the first player's win/tie/loss when both play clever.
    const now = o.pools.split(";").map((pool) => {
      const g = records.filter((x) => x.pool === pool && x.a === "clever" && x.b === "clever");
      const pct = (r) => (g.length ? Math.round((100 * g.filter((x) => x.r === r).length) / g.length) : "-");
      return `${pool}: ${pct(1)}/${pct(0)}/${pct(-1)}`;
    });
    console.log(`${finished}/${total} games in ${mins.toFixed(0)} min${eta}; clever v clever W/T/L ${now.join(", ")}`);
  };
  const timer = setInterval(progress, PROGRESS_MS);
  const early = setTimeout(progress, 60 * 1000);
  let live = Math.min(o.workers, total);
  const stop = () => {
    clearInterval(timer);
    clearTimeout(early);
    progress();
    report(records, o);
  };
  if (!live) return stop();
  for (let w = live; w > 0; w -= 1) {
    const worker = new Worker(__filename, { workerData: o });
    const give = () => worker.postMessage(next < total ? jobs[next++] : null);
    worker.on("message", (rec) => {
      fs.appendFileSync(file, `${JSON.stringify(rec)}\n`);
      records.push(rec);
      finished += 1;
      give();
    });
    worker.on("exit", () => {
      live -= 1;
      if (!live) stop();
    });
    give();
  }
}

function work() {
  const o = workerData;
  const players = new Map();
  parentPort.on("message", (job) => {
    if (!job) return parentPort.close();
    const setup = E.makeSetup(o.size, job.pool, o.ramp);
    if (!players.has(job.pool)) players.set(job.pool, E.createClever(setup, { exactEmpties: o.exact, playouts: o.playouts }));
    const result = playGame(setup, [job.a, job.b], players.get(job.pool), E.seeded(job.id));
    parentPort.postMessage({ ...job, ...result });
  });
}

if (isMainThread) main();
else work();
