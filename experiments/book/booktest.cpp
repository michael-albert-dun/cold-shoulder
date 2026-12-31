// Does the opening book help in blind draw one? One player takes its first two moves from the book and then plays
// like its opponent; the opponent is the strong player of ../hand3 (random games, exact endgame) throughout. Each deal
// is played with the book player first and second. Both books (best score, best P(win)) are tried on the same deals.
//
//   booktest run [--deals 20000] [--workers 6] [--playouts 100000] [--samples FILE] [--out FILE]    resumable
//   booktest report (same options)                                                  safe while run is going
#define main hand3_main
#include "../hand3/hand3.cpp"
#undef main
#define main book_main
#include "book.cpp"
#undef main

static const char* BOOK[2] = {"best score", "best P(win)"};

struct Args {
  string mode, samples = "results/samples.txt", out = "results/booktest.txt";
  int deals = 20000, workers = 6, playouts = 100000, exact = 8;
};

// For each canonical state, the canonical board that the book move leads to.
typedef std::map<string, string> Moves;

static void readBooks(const string& file, Moves books[2]) {
  std::set<std::pair<string, int>> done;
  std::map<string, Tally> totals = load(file, done);
  for (const State& st : allStates()) {
    auto it = totals.find(st.key);
    if (it == totals.end()) {
      fprintf(stderr, "no samples for state %s in %s\n", st.key.c_str(), file.c_str());
      exit(1);
    }
    for (int how = 0; how < 2; how++) {
      string child = st.key.substr(0, 16);
      child[st.moves[choose(it->second, how).best]] = st.key[17];
      books[how][st.key] = canon(child, 0);
    }
  }
}

static string id3(int b, int seat, int i) { return std::to_string(b) + " " + std::to_string(seat) + " " + std::to_string(i); }

// Saved lines: book seat deal result(for the book player) .
static std::map<string, int> loadGames(const string& file) {
  std::map<string, int> done;
  std::ifstream in(file);
  string line;
  while (std::getline(in, line)) {
    std::istringstream f(line);
    string end;
    int b, s, i, r;
    if (f >> b >> s >> i >> r >> end && end == ".") done[id3(b, s, i)] = r;
  }
  return done;
}

static int playGame(const Setup& S, Solver& solver, const Args& a, const Moves& book, int seat, int i) {
  Rng deal(hashText("book deal " + std::to_string(i)));
  Rng think(hashText("book think " + std::to_string(i) + " " + std::to_string(seat)));  // the same for both books
  Pos p = startPos(S);
  refill(S, p, deal);
  string board(16, '.');
  for (int ply = 0;; ply++) {
    if (!p.empty || !p.rowSize) return 0;
    int k = p.queue[0], c = -1;
    bool mine = ply % 2 == seat;
    if (mine && ply < 4) {
      const string& want = book.at(canon(board, char('A' + k)));
      int ties = 0;
      for (uint16_t m = legal(p, k); m; m &= m - 1) {
        int cell = __builtin_ctz(m);
        string child = board;
        child[cell] = 'A' + k;
        if (canon(child, 0) == want && think.below(++ties) == 0) c = cell;
      }
      if (c < 0) {
        fprintf(stderr, "book move not found\n");
        exit(1);
      }
    } else if (!cleverMove(S, solver, p, think, a.playouts, a.exact, k, c)) {
      return mine ? -1 : 1;
    }
    place(S, p, k, c);
    board[c] = 'A' + k;
    refill(S, p, deal);
  }
}

static void table(const std::map<string, int>& done, const Args& a) {
  for (int b = 0; b < 2; b++) {
    long n = 0, wtl[2][3] = {{0}};
    double sum = 0, sq = 0;
    for (int i = 0; i < a.deals; i++) {
      auto x = done.find(id3(b, 0, i)), y = done.find(id3(b, 1, i));
      if (x == done.end() || y == done.end()) continue;
      wtl[0][1 - x->second]++, wtl[1][1 - y->second]++;
      double pair = (x->second + y->second) / 2.0;
      n++, sum += pair, sq += pair * pair;
    }
    if (n < 2) continue;
    double mean = sum / n, se = std::sqrt(std::max(0.0, sq / n - mean * mean) / (n - 1));
    printf("book by %s (%ld deals): book player's score %+.4f +- %.4f\n", BOOK[b], n, mean, se);
    for (int s = 0; s < 2; s++)
      printf("  moving %-6s win %5.1f%% tie %5.1f%% loss %5.1f%%\n", s ? "second" : "first", 100.0 * wtl[s][0] / n,
             100.0 * wtl[s][1] / n, 100.0 * wtl[s][2] / n);
  }
  long n = 0;
  double sum = 0, sq = 0;
  for (int i = 0; i < a.deals; i++) {
    int r[4], have = 0;
    for (int j = 0; j < 4; j++) {
      auto it = done.find(id3(j / 2, j % 2, i));
      if (it != done.end()) r[j] = it->second, have++;
    }
    if (have < 4) continue;
    double d = (r[0] + r[1] - r[2] - r[3]) / 2.0;
    n++, sum += d, sq += d * d;
  }
  if (n > 1)
    printf("score book minus P(win) book, same deals: %+.4f +- %.4f\n", sum / n,
           std::sqrt(std::max(0.0, sq / n - (sum / n) * (sum / n)) / (n - 1)));
  fflush(stdout);
}

int main(int argc, char** argv) {
  Args a;
  if (argc > 1) a.mode = argv[1];
  for (int i = 2; i < argc; i += 2) {
    string name = argv[i];
    if (i + 1 >= argc) return fprintf(stderr, "missing value for %s\n", name.c_str()), 1;
    string v = argv[i + 1];
    if (name == "--deals") a.deals = std::stoi(v);
    else if (name == "--workers") a.workers = std::stoi(v);
    else if (name == "--playouts") a.playouts = std::stoi(v);
    else if (name == "--exact") a.exact = std::stoi(v);
    else if (name == "--samples") a.samples = v;
    else if (name == "--out") a.out = v;
    else return fprintf(stderr, "unknown option %s\n", name.c_str()), 1;
  }
  if ((a.mode != "run" && a.mode != "report") || a.workers < 1 || a.deals < 1)
    return fprintf(stderr, "usage: booktest run|report [options]\n"), 1;
  std::map<string, int> done = loadGames(a.out);
  if (a.mode == "report") return table(done, a), 0;
  geometry();
  Moves books[2];
  readBooks(a.samples, books);
  struct Job {
    int b, seat, i;
  };
  vector<Job> jobs;
  for (int i = 0; i < a.deals; i++)  // ordered by deal, so a stopped run is balanced
    for (int b = 0; b < 2; b++)
      for (int seat = 0; seat < 2; seat++)
        if (!done.count(id3(b, seat, i))) jobs.push_back({b, seat, i});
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
    Setup S(4, "4,4,4,4,4,4", false, 1);
    Solver solver(S, true, true, 1000000);
    for (size_t j; (j = next++) < total;) {
      const Job& job = jobs[j];
      int r = playGame(S, solver, a, books[job.b], job.seat, job.i);
      std::lock_guard<std::mutex> g(lock);
      fprintf(out, "%d %d %d %d .\n", job.b, job.seat, job.i, r);
      fflush(out);
      done[id3(job.b, job.seat, job.i)] = r;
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
    printf("%zu/%zu games in %.0f min", finished, total, secs / 60);
    if (finished && more) printf(", about %.0f min left", secs / 60 / finished * (total - finished));
    // running book scores over completed deals
    for (int b = 0; b < 2; b++) {
      long n = 0, sum = 0;
      for (int i = 0; i < a.deals; i++) {
        auto x = done.find(id3(b, 0, i)), y = done.find(id3(b, 1, i));
        if (x != done.end() && y != done.end()) n++, sum += x->second + y->second;
      }
      if (n) printf("; %s %+.4f", BOOK[b], sum / 2.0 / n);
    }
    printf("\n");
    fflush(stdout);
  }
  for (auto& th : threads) th.join();
  fclose(out);
  printf("\n");
  table(done, a);
  return 0;
}
