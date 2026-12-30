// Tree search (UCT with chance) against the current "clever" player, which averages random playouts after each move.
// Rules, deals, the flat player and the exact endgame all come from ../hand3/hand3.cpp, so both players share them.
//
//   mcts sim    [--pools "4,4,4,4,4,4"] [--preview 0] [--games 1000] [--workers 6] [--budget 100000] [--flat N]
//               [--c 1.0] [--exact 8] [--search tree] [--out FILE]
//   mcts report (same options)      table from the saved games; safe while sim runs
//
// --budget is the tree search's iterations per move; --flat the flat player's playouts per move (default: the same).
// --search flat replaces the tree search by the flat player with --budget playouts, to see what effort is worth;
// the score is then that player's. --search endgame makes it move at random until the exact solver takes over.
// Both solve exactly once --exact or fewer cells are empty. --preview 0 is pick from three; 1, 2, 3 play the front of
// a queue of that length (1 = draw one). Each deal is played twice, with the seats swapped.
#define main hand3_main
#include "../hand3/hand3.cpp"
#undef main

struct Edge {
  uint8_t k, c;
  int n = 0;
  double w = 0;  // total result for the player moving
  int kids = -1;  // the positions reached, one per draw: head of a list
};
struct Node {
  u64 draw;  // which draw led here
  int next;  // next position from the same edge
  int first = -1, count = 0, visits = 0;
};

struct Tree {
  vector<Node> nodes;
  vector<Edge> edges;

  static u64 drawKey(const Setup& S, const Pos& p) {
    u64 h = p.rowSize;
    for (int i = 0; i < (S.preview ? p.rowSize : S.K); i++) h = h * 16 + (S.preview ? p.queue[i] : p.hand[i]);
    return h;
  }

  void expand(const Setup& S, const Pos& p, int at) {
    nodes[at].first = int(edges.size());
    for (int k = 0; k < S.K; k++) {
      if (!playable(S, p, k)) continue;
      for (uint16_t m = legal(p, k); m; m &= m - 1) {
        Edge e;
        e.k = k, e.c = __builtin_ctz(m);
        edges.push_back(e);
      }
    }
    nodes[at].count = int(edges.size()) - nodes[at].first;
  }

  // One iteration below node `at` (position p, mover to play). Returns the result for the mover.
  int visit(const Setup& S, Pos p, int at, Rng& rng, double c) {
    if (nodes[at].first < 0) expand(S, p, at);
    nodes[at].visits++;
    int first = nodes[at].first, count = nodes[at].count;
    if (!count) return -1;
    int best = -1, untried = 0;
    for (int i = first; i < first + count; i++)
      if (!edges[i].n && rng.below(++untried) == 0) best = i;
    if (best < 0) {
      double top = -1e300, lg = std::log(double(nodes[at].visits));
      for (int i = first; i < first + count; i++) {
        double u = edges[i].w / edges[i].n + c * std::sqrt(lg / edges[i].n);
        if (u > top) top = u, best = i;
      }
    }
    place(S, p, edges[best].k, edges[best].c);
    refill(S, p, rng);
    int r = 0;
    if (p.empty && p.rowSize) {
      u64 d = drawKey(S, p);
      int child = edges[best].kids;
      while (child >= 0 && nodes[child].draw != d) child = nodes[child].next;
      if (child < 0) {  // a new position: record it and judge it by one random game
        Node node;
        node.draw = d, node.next = edges[best].kids;
        edges[best].kids = int(nodes.size());
        nodes.push_back(node);
        r = playout(S, p, rng);
      } else {
        r = -visit(S, p, child, rng, c);
      }
    }
    edges[best].n++;
    edges[best].w += r;
    return r;
  }

  void choose(const Setup& S, const Pos& p, Rng& rng, int budget, double c, int& colour, int& cell) {
    nodes.clear();
    edges.clear();
    Node root;
    root.draw = 0, root.next = -1;
    nodes.push_back(root);
    expand(S, p, 0);
    int count = nodes[0].count;
    if (count > 1)
      for (int i = 0; i < budget; i++) visit(S, p, 0, rng, c);
    int best = 0;
    for (int i = 1; i < count; i++)  // most visited, then best mean
      if (edges[i].n > edges[best].n || (edges[i].n == edges[best].n && edges[i].w > edges[best].w)) best = i;
    colour = edges[best].k;
    cell = edges[best].c;
  }
};

struct Args {
  string mode, pools = "4,4,4,4,4,4", out, search = "tree";
  int preview = 0, games = 1000, workers = 6, budget = 100000, flat = 0, exact = 8;
  double c = 1.0;
};
struct Result {
  int r;  // for the first player
  double ms[2];  // mean thinking time per searched move: tree, flat
};

static Result playGame(const Setup& S, Solver& solver, Tree& tree, const Args& a, const string& pool, int seat, int i) {
  Rng deal(hashText(pool + " " + std::to_string(i)));  // the same deals as hand3
  Rng think(hashText(jobId(pool, seat, i)) + 91);
  Pos p = startPos(S);
  refill(S, p, deal);
  double total[2] = {0, 0};
  int moves[2] = {0, 0};
  Result res = {0, {0, 0}};
  for (int mover = 0;; mover ^= 1) {
    if (!p.empty || !p.rowSize) break;
    int k = 0, c = 0, any = 0;
    for (int j = 0; j < S.K; j++) any += playable(S, p, j);
    if (!any) {
      res.r = mover == 0 ? -1 : 1;
      break;
    }
    int who = mover == seat ? 0 : 1;  // 0: tree search
    bool searched = __builtin_popcount(p.empty) > a.exact;
    auto t0 = std::chrono::steady_clock::now();
    if (who == 0 && searched && a.search == "tree") tree.choose(S, p, think, a.budget, a.c, k, c);
    else if (who == 0 && searched && a.search == "endgame") randomMove(S, p, think, k, c);
    else cleverMove(S, solver, p, think, who == 0 ? a.budget : a.flat, a.exact, k, c);
    if (searched) total[who] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), moves[who]++;
    place(S, p, k, c);
    refill(S, p, deal);
  }
  for (int w = 0; w < 2; w++) res.ms[w] = moves[w] ? total[w] / moves[w] : 0;
  return res;
}

// Saved lines: pool seat game result tree-ms flat-ms .
static std::map<string, Result> loadResults(const string& file) {
  std::map<string, Result> done;
  std::ifstream in(file);
  string line;
  while (std::getline(in, line)) {
    std::istringstream f(line);
    string pool, end;
    int seat, i;
    Result r;
    if (f >> pool >> seat >> i >> r.r >> r.ms[0] >> r.ms[1] >> end && end == ".") done[jobId(pool, seat, i)] = r;
  }
  return done;
}

// The tree search's score (wins less losses), averaged over the two seats of each deal played both ways.
static string summary(const std::map<string, Result>& done, const Args& a, const string& pool) {
  int n = 0, wtl[2][3] = {{0}};
  double sum = 0, sq = 0, ms[2] = {0, 0};
  for (int i = 0; i < a.games; i++) {
    auto x = done.find(jobId(pool, 0, i)), y = done.find(jobId(pool, 1, i));
    if (x == done.end() || y == done.end()) continue;
    int mine[2] = {x->second.r, -y->second.r};
    for (int s = 0; s < 2; s++) wtl[s][1 - mine[s]]++;
    double pair = (mine[0] + mine[1]) / 2.0;
    n++, sum += pair, sq += pair * pair;
    for (int w = 0; w < 2; w++) ms[w] += (x->second.ms[w] + y->second.ms[w]) / 2;
  }
  if (!n) return "  no deals finished yet";
  double mean = sum / n, se = n > 1 ? std::sqrt(std::max(0.0, sq / n - mean * mean) / (n - 1)) : 0;
  char buf[400];
  snprintf(buf, sizeof buf,
           "  A score %+.3f +- %.3f over %d deals | A win/tie/loss %%: first %.0f/%.0f/%.0f, second %.0f/%.0f/%.0f | ms per move: A %.0f, B %.0f",
           mean, se, n, 100.0 * wtl[0][0] / n, 100.0 * wtl[0][1] / n, 100.0 * wtl[0][2] / n, 100.0 * wtl[1][0] / n,
           100.0 * wtl[1][1] / n, 100.0 * wtl[1][2] / n, ms[0] / n, ms[1] / n);
  return buf;
}

int main(int argc, char** argv) {
  Args a;
  if (argc > 1) a.mode = argv[1];
  for (int i = 2; i < argc; i += 2) {
    string name = argv[i];
    if (i + 1 >= argc) return fprintf(stderr, "missing value for %s\n", name.c_str()), 1;
    string v = argv[i + 1];
    if (name == "--pools") a.pools = v;
    else if (name == "--preview") a.preview = stoi(v);
    else if (name == "--games") a.games = stoi(v);
    else if (name == "--workers") a.workers = stoi(v);
    else if (name == "--budget") a.budget = stoi(v);
    else if (name == "--flat") a.flat = stoi(v);
    else if (name == "--exact") a.exact = stoi(v);
    else if (name == "--c") a.c = std::stod(v);
    else if (name == "--out") a.out = v;
    else if (name == "--search") a.search = v;
    else return fprintf(stderr, "unknown option %s\n", name.c_str()), 1;
  }
  if (!a.flat) a.flat = a.budget;
  if (a.search != "tree" && a.search != "flat" && a.search != "endgame") return fprintf(stderr, "--search is tree, flat or endgame\n"), 1;
  if (a.mode != "sim" && a.mode != "report") return fprintf(stderr, "usage: mcts sim|report [options]\n"), 1;
  if (a.out.empty()) {
    char buf[200];
    snprintf(buf, sizeof buf, "results/q%d-b%d-f%d-c%g-e%d.txt", a.preview, a.budget, a.flat, a.c, a.exact);
    a.out = buf;
    if (a.search == "flat") a.out = "results/flat-q" + std::to_string(a.preview) + "-b" + std::to_string(a.budget) + "-f" + std::to_string(a.flat) + "-e" + std::to_string(a.exact) + ".txt";
    if (a.search == "endgame") a.out = "results/endgame-q" + std::to_string(a.preview) + "-f" + std::to_string(a.flat) + "-e" + std::to_string(a.exact) + ".txt";
  }
  vector<string> pools = split(a.pools, ';');
  std::map<string, Result> done = loadResults(a.out);
  auto table = [&]() {
    for (const string& pool : pools) printf("pool %s, preview %d\n%s\n", pool.c_str(), a.preview, summary(done, a, pool).c_str());
    fflush(stdout);
  };
  if (a.mode == "report") return table(), 0;
  struct Job {
    string pool;
    int seat, i;
  };
  vector<Job> jobs;
  for (int i = 0; i < a.games; i++)
    for (const string& pool : pools)
      for (int seat = 0; seat < 2; seat++)
        if (!done.count(jobId(pool, seat, i))) jobs.push_back({pool, seat, i});
  size_t total = jobs.size(), finished = 0;
  printf("%zu games already saved, %zu to play on %d workers; saving to %s\n", done.size(), total, a.workers, a.out.c_str());
  fflush(stdout);
  FILE* out = fopen(a.out.c_str(), "a+");
  if (!out) return perror(a.out.c_str()), 1;
  if (fseek(out, -1, SEEK_END) == 0 && fgetc(out) != '\n') fputc('\n', out);
  fseek(out, 0, SEEK_END);
  std::atomic<size_t> next(0);
  std::mutex lock;
  auto worker = [&]() {
    Tree tree;
    std::map<string, std::pair<Setup*, Solver*>> players;
    for (size_t j; (j = next++) < total;) {
      const Job& job = jobs[j];
      auto& pl = players[job.pool];
      if (!pl.first) {
        pl.first = new Setup(4, job.pool, false, a.preview);
        pl.second = new Solver(*pl.first, true, true, 2000000);
      }
      Result r = playGame(*pl.first, *pl.second, tree, a, job.pool, job.seat, job.i);
      std::lock_guard<std::mutex> g(lock);
      fprintf(out, "%s %d %d %d %.1f %.1f .\n", job.pool.c_str(), job.seat, job.i, r.r, r.ms[0], r.ms[1]);
      fflush(out);
      done[jobId(job.pool, job.seat, job.i)] = r;
      finished++;
    }
  };
  auto t0 = std::chrono::steady_clock::now();
  vector<std::thread> threads;
  for (int w = 0; w < a.workers; w++) threads.emplace_back(worker);
  double nextReport = 60;
  for (bool more = true; more;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::lock_guard<std::mutex> g(lock);
    more = finished < total;
    if (secs < nextReport && more) continue;
    nextReport = secs < 600 ? 600 : nextReport + 600;
    printf("%zu/%zu games in %.1f min", finished, total, secs / 60);
    if (finished && more) printf(", about %.0f min left", secs / 60 / finished * (total - finished));
    printf("\n");
    for (const string& pool : pools) printf("%s\n", summary(done, a, pool).c_str());
    fflush(stdout);
  }
  for (auto& th : threads) th.join();
  fclose(out);
  table();
  return 0;
}
