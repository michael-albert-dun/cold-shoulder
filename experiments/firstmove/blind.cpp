// Which first move is best when the players cannot see the whole sequence? The first move is forced to a corner, an
// edge or an interior cell, then the strong player of ../hand3 (random games, exact endgame) plays both sides. Each
// deal is played with all three openings, so they can be compared deal by deal.
//
// Groups: "draw-one", and "look-one-ahead" split by whether the first two pieces share a colour.
//
//   blind run [--deals 20000] [--workers 6] [--playouts 20000] [--out FILE]     resumable
//   blind report (same options)                                                  safe while run is going
#define main hand3_main
#include "../hand3/hand3.cpp"
#undef main

static const char* GROUP[3] = {"draw-one", "ahead-same", "ahead-differ"};
static const char* LABEL[3] = {"draw one", "look one ahead, first two colours the same",
                               "look one ahead, first two colours different"};
static const char* OPENING[3] = {"corner", "edge", "interior"};
static const int CELL[3] = {0, 1, 5};
static const char* POOL = "4,4,4,4,4,4";

struct Args {
  string mode, out = "results/blind.txt";
  int deals = 20000, workers = 6, playouts = 20000, exact = 8;
};

static string id(int g, int i, int o) { return std::to_string(g) + " " + std::to_string(i) + " " + std::to_string(o); }

// Saved lines: group deal opening result(for the first player) .
static std::map<string, int> loadGames(const string& file) {
  std::map<string, int> done;
  std::ifstream in(file);
  string line;
  while (std::getline(in, line)) {
    std::istringstream f(line);
    string end;
    int g, i, o, r;
    if (f >> g >> i >> o >> r >> end && end == ".") done[id(g, i, o)] = r;
  }
  return done;
}

// One line: each group's mean score for corner/edge/interior, over completed deals.
static void brief(const std::map<string, int>& done, const Args& a) {
  printf("  score corner/edge/interior:");
  for (int g = 0; g < 3; g++) {
    long n = 0, sum[3] = {0};
    for (int i = 0; i < a.deals; i++) {
      auto x = done.find(id(g, i, 0)), y = done.find(id(g, i, 1)), z = done.find(id(g, i, 2));
      if (x == done.end() || y == done.end() || z == done.end()) continue;
      n++, sum[0] += x->second, sum[1] += y->second, sum[2] += z->second;
    }
    if (n) printf("  %s %+.3f/%+.3f/%+.3f (%ld)", GROUP[g], double(sum[0]) / n, double(sum[1]) / n, double(sum[2]) / n, n);
  }
  printf("\n");
  fflush(stdout);
}

static int playGame(const Setup& S, Solver& solver, const Args& a, int g, int i, int o) {
  // The same draws and the same thinking seed for all three openings of a deal.
  Rng deal(0);
  Pos p;
  for (int attempt = 0;; attempt++) {
    deal = Rng(hashText(string(GROUP[g]) + " " + std::to_string(i) + " " + std::to_string(attempt)));
    p = startPos(S);
    refill(S, p, deal);
    if (g == 0 || (p.queue[0] == p.queue[1]) == (g == 1)) break;
  }
  Rng think(hashText(string(GROUP[g]) + " think " + std::to_string(i)));
  place(S, p, p.queue[0], CELL[o]);
  refill(S, p, deal);
  for (int mover = 1;; mover ^= 1) {
    if (!p.empty || !p.rowSize) return 0;
    int k = 0, c = 0;
    if (!cleverMove(S, solver, p, think, a.playouts, a.exact, k, c)) return mover == 0 ? -1 : 1;
    place(S, p, k, c);
    refill(S, p, deal);
  }
}

static void table(const std::map<string, int>& done, const Args& a) {
  for (int g = 0; g < 3; g++) {
    long n = 0, wtl[3][3] = {{0}};
    double sum[3] = {0}, sq[3] = {0}, dsum[3] = {0}, dsq[3] = {0};
    for (int i = 0; i < a.deals; i++) {
      int r[3], have = 0;
      for (int o = 0; o < 3; o++) {
        auto it = done.find(id(g, i, o));
        if (it != done.end()) r[o] = it->second, have++;
      }
      if (have < 3) continue;
      n++;
      for (int o = 0; o < 3; o++) {
        wtl[o][1 - r[o]]++;
        sum[o] += r[o], sq[o] += r[o] * r[o];
        double d = r[o] - r[(o + 1) % 3];
        dsum[o] += d, dsq[o] += d * d;
      }
    }
    if (n < 2) continue;
    auto se = [&](double s, double q) { return std::sqrt(std::max(0.0, q / n - (s / n) * (s / n)) / (n - 1)); };
    printf("%s (%ld deals)\n", LABEL[g], n);
    for (int o = 0; o < 3; o++)
      printf("  %-9s first player win %5.1f%% tie %5.1f%% loss %5.1f%%   score %+.3f +- %.3f\n", OPENING[o],
             100.0 * wtl[o][0] / n, 100.0 * wtl[o][1] / n, 100.0 * wtl[o][2] / n, sum[o] / n, se(sum[o], sq[o]));
    for (int o = 0; o < 3; o++)
      printf("  %s minus %-9s %+.3f +- %.3f\n", OPENING[o], OPENING[(o + 1) % 3], dsum[o] / n, se(dsum[o], dsq[o]));
  }
  fflush(stdout);
}

int main(int argc, char** argv) {
  Args a;
  if (argc > 1) a.mode = argv[1];
  for (int i = 2; i < argc; i += 2) {
    string name = argv[i];
    if (i + 1 >= argc) return fprintf(stderr, "missing value for %s\n", name.c_str()), 1;
    string v = argv[i + 1];
    if (name == "--deals") a.deals = stoi(v);
    else if (name == "--workers") a.workers = stoi(v);
    else if (name == "--playouts") a.playouts = stoi(v);
    else if (name == "--exact") a.exact = stoi(v);
    else if (name == "--out") a.out = v;
    else return fprintf(stderr, "unknown option %s\n", name.c_str()), 1;
  }
  if ((a.mode != "run" && a.mode != "report") || a.workers < 1 || a.deals < 1)
    return fprintf(stderr, "usage: blind run|report [options]\n"), 1;
  std::map<string, int> done = loadGames(a.out);
  if (a.mode == "report") return table(done, a), 0;
  struct Job {
    int g, i, o;
  };
  vector<Job> jobs;
  for (int i = 0; i < a.deals; i++)  // ordered by deal, so the groups stay balanced if the run is stopped
    for (int g = 0; g < 3; g++)
      for (int o = 0; o < 3; o++)
        if (!done.count(id(g, i, o))) jobs.push_back({g, i, o});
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
    Setup one(4, POOL, false, 1), two(4, POOL, false, 2);
    Solver solveOne(one, true, true, 1000000), solveTwo(two, true, true, 1000000);
    for (size_t j; (j = next++) < total;) {
      const Job& job = jobs[j];
      int r = playGame(job.g ? two : one, job.g ? solveTwo : solveOne, a, job.g, job.i, job.o);
      std::lock_guard<std::mutex> g(lock);
      fprintf(out, "%d %d %d %d .\n", job.g, job.i, job.o, r);
      fflush(out);
      done[id(job.g, job.i, job.o)] = r;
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
    brief(done, a);
  }
  for (auto& th : threads) th.join();
  fclose(out);
  printf("\n");
  table(done, a);
  return 0;
}
