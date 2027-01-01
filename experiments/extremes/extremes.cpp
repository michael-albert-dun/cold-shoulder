// Which eight-piece positions give one player a big edge? Draw one, 4x4, four each of six colours. Every legal board of
// eight pieces, up to the board's symmetries and renaming of colours, is solved exactly (best play, draws unknown).
// The player to move is the first player. score = P(win) - P(loss) for that player.
//
//   extremes count
//   extremes run [--workers 6] [--limit N] [--out FILE]     resumable; boards are taken in a fixed random order, so a
//                                                          stopped run is a uniform sample of them
//   extremes report [--out FILE]                            safe while run is going
#define main hand3_main
#include "../hand3/hand3.cpp"
#undef main
#include <algorithm>
#include <cstring>
#include <functional>
#include <random>

static const int PIECES = 8;

// Boards as 16 characters, colours named A, B, ... in order of appearance; kept if least among its 8 images.
static vector<string> allBoards() {
  int perm[8][16];
  for (int s = 0; s < 8; s++)
    for (int i = 0; i < 16; i++) {
      int x = i % 4, y = i / 4;
      if (s & 1) x = 3 - x;
      if (s & 2) y = 3 - y;
      if (s & 4) std::swap(x, y);
      perm[s][i] = y * 4 + x;
    }
  vector<string> out;
  string b(16, '.');
  int size[6] = {0};
  std::function<void(int, int, int)> place_ = [&](int cell, int stones, int colours) {
    if (stones == PIECES) {
      for (int s = 1; s < 8; s++) {
        char t[16], name[6] = {0}, next = 'A';
        for (int i = 0; i < 16; i++) t[perm[s][i]] = b[i];
        for (int i = 0; i < 16; i++)
          if (t[i] != '.') {
            char& n = name[t[i] - 'A'];
            if (!n) n = next++;
            t[i] = n;
          }
        if (memcmp(t, b.data(), 16) < 0) return;
      }
      out.push_back(b);
      return;
    }
    if (16 - cell < PIECES - stones) return;
    place_(cell + 1, stones, colours);
    int x = cell % 4, y = cell / 4;
    for (int c = 0; c < std::min(colours + 1, 6); c++) {
      char ch = 'A' + c;
      if (size[c] == 4 || (x && b[cell - 1] == ch) || (y && b[cell - 4] == ch) || (x && y && b[cell - 5] == ch) ||
          (y && x < 3 && b[cell - 3] == ch))
        continue;
      b[cell] = ch, size[c]++;
      place_(cell + 1, stones + 1, colours + (c == colours));
      b[cell] = '.', size[c]--;
    }
  };
  place_(0, 0, 0);
  std::mt19937_64 rng(2027);  // a fixed shuffle
  for (size_t i = out.size(); i > 1; i--) std::swap(out[i - 1], out[rng() % i]);
  return out;
}

struct Row {
  string board;
  double w, t;
  double score() const { return 2 * w + t - 1; }
};

// Saved lines: number board win tie .
static vector<Row> loadRows(const string& file, std::set<long>& done) {
  vector<Row> rows;
  std::ifstream in(file);
  string line;
  while (std::getline(in, line)) {
    if (line.size() < 2 || line.compare(line.size() - 2, 2, " .")) continue;  // cut short by a stop
    std::istringstream f(line);
    long i;
    Row r;
    if (f >> i >> r.board >> r.w >> r.t && done.insert(i).second) rows.push_back(r);
  }
  return rows;
}

// Sizes of the colour classes, largest first, e.g. "3221".
static string shape(const string& b) {
  int n[6] = {0};
  for (char c : b)
    if (c != '.') n[c - 'A']++;
  std::sort(n, n + 6, std::greater<int>());
  string s;
  for (int i = 0; i < 6 && n[i]; i++) s += char('0' + n[i]);
  return s;
}
// Empty cells that have some colour (of those still in the bag) barred, and the number of (empty cell, piece) pairs open.
static double openness(const string& b) {
  int left[6] = {4, 4, 4, 4, 4, 4};
  for (char c : b)
    if (c != '.') left[c - 'A']--;
  int open = 0;
  for (int i = 0; i < 16; i++) {
    if (b[i] != '.') continue;
    for (int k = 0; k < 6; k++) {
      bool ok = true;
      for (int j = 0; j < 16; j++)
        if (b[j] == 'A' + k && abs(i % 4 - j % 4) <= 1 && abs(i / 4 - j / 4) <= 1) ok = false;
      if (ok) open += left[k];
    }
  }
  return open / (8.0 * 16);  // share of the (empty cell, remaining piece) pairs that are legal
}

static void show(const vector<Row>& rows, size_t from, size_t count) {
  for (size_t i = from; i < from + count; i += 4) {
    size_t end = std::min(i + 4, from + count);
    for (int r = 0; r < 4; r++) {
      printf("  ");
      for (size_t j = i; j < end; j++) printf("  %c %c %c %c       ", rows[j].board[4 * r], rows[j].board[4 * r + 1], rows[j].board[4 * r + 2], rows[j].board[4 * r + 3]);
      printf("\n");
    }
    printf("  ");
    for (size_t j = i; j < end; j++) printf("  %+.3f t%2.0f%%    ", rows[j].score(), 100 * rows[j].t);
    printf("\n\n");
  }
}

static void report(vector<Row> rows, size_t total) {
  if (rows.size() < 100) {
    printf("only %zu boards solved so far\n", rows.size());
    return;
  }
  std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.score() > b.score(); });
  size_t n = rows.size();
  printf("%zu of %zu boards solved\nscore percentiles:", n, total);
  for (double q : {0.0, 0.001, 0.01, 0.1, 0.5, 0.9, 0.99, 0.999, 1.0}) printf("  %g%%: %+.3f", 100 * q, rows[size_t((1 - q) * (n - 1))].score());
  printf("\n\nbest for the player to move (score, chance of a tie):\n");
  show(rows, 0, 12);
  printf("best for the other player:\n");
  vector<Row> low(rows.rbegin(), rows.rbegin() + 12);
  show(low, 0, 12);
  struct Sum {
    long n = 0, top = 0, bottom = 0;
    double s = 0, t = 0, lo = 2, hi = -2;
  };
  auto table = [&](const char* title, std::function<string(const Row&)> key) {
    std::map<string, Sum> groups;
    for (size_t i = 0; i < n; i++) {
      Sum& g = groups[key(rows[i])];
      double s = rows[i].score();
      g.n++, g.s += s, g.t += rows[i].t, g.lo = std::min(g.lo, s), g.hi = std::max(g.hi, s);
      g.top += i < n / 100, g.bottom += i >= n - n / 100;
    }
    printf("%s\n  %-10s %9s %8s %7s %8s %8s %14s %14s\n", title, "group", "boards", "mean", "tie%", "min", "max", "% in top 1%",
           "% in bottom 1%");
    for (auto& kv : groups) {
      Sum& g = kv.second;
      printf("  %-10s %9ld %+8.3f %7.1f %+8.3f %+8.3f %14.2f %14.2f\n", kv.first.c_str(), g.n, g.s / g.n, 100 * g.t / g.n, g.lo,
             g.hi, 100.0 * g.top / g.n, 100.0 * g.bottom / g.n);
    }
    printf("\n");
  };
  table("by colour counts on the board (3221 = three of one, two of two others, one of a fourth):",
        [](const Row& r) { return shape(r.board); });
  table("by how open the board is (share of empty cell and remaining piece pairs that are legal):", [](const Row& r) {
    char buf[16];
    int band = int(openness(r.board) * 20);
    snprintf(buf, sizeof buf, "%2d-%2d%%", band * 5, band * 5 + 5);
    return string(buf);
  });
}

int main(int argc, char** argv) {
  string mode = argc > 1 ? argv[1] : "", out = "results/solved.txt";
  int workers = 6;
  long limit = -1;
  for (int i = 2; i + 1 < argc; i += 2) {
    string name = argv[i], v = argv[i + 1];
    if (name == "--workers") workers = stoi(v);
    else if (name == "--limit") limit = std::stol(v);
    else if (name == "--out") out = v;
    else return fprintf(stderr, "unknown option %s\n", name.c_str()), 1;
  }
  if ((mode != "count" && mode != "run" && mode != "report") || workers < 1)
    return fprintf(stderr, "usage: extremes count|run|report [options]\n"), 1;
  vector<string> boards = allBoards();
  if (mode == "count") return printf("%zu boards\n", boards.size()), 0;
  std::set<long> done;
  vector<Row> rows = loadRows(out, done);
  if (mode == "report") return report(rows, boards.size()), 0;
  vector<long> todo;
  for (long i = 0; i < (long)boards.size() && (limit < 0 || i < limit); i++)
    if (!done.count(i)) todo.push_back(i);
  printf("%zu boards; %zu already solved, %zu to do on %d workers\n", boards.size(), done.size(), todo.size(), workers);
  fflush(stdout);
  FILE* f = fopen(out.c_str(), "a+");
  if (!f) return perror(out.c_str()), 1;
  if (fseek(f, -1, SEEK_END) == 0 && fgetc(f) != '\n') fputc('\n', f);
  fseek(f, 0, SEEK_END);
  Setup S(4, "4,4,4,4,4,4", false, 1);
  std::atomic<size_t> next(0), finished(0);
  std::mutex lock;
  double low = 2, high = -2;
  for (const Row& r : rows) low = std::min(low, r.score()), high = std::max(high, r.score());
  auto work = [&]() {
    Solver solver(S, true, true, 1500000);
    for (size_t j; (j = next++) < todo.size();) {
      const string& b = boards[todo[j]];
      Pos p = startPos(S);
      for (int c = 0; c < 16; c++)
        if (b[c] != '.') {
          int k = b[c] - 'A';
          p.empty &= ~(1u << c), p.blocked[k] |= S.nb[c], p.left[k]--, p.leftTotal--;
        }
      Val v = solver.afterDraws(p, 0, 1);
      std::lock_guard<std::mutex> g(lock);
      fprintf(f, "%ld %s %.6f %.6f .\n", todo[j], b.c_str(), v.w, v.t);
      fflush(f);
      double s = 2 * v.w + v.t - 1;
      low = std::min(low, s), high = std::max(high, s);
      finished++;
    }
  };
  vector<std::thread> threads;
  auto t0 = std::chrono::steady_clock::now();
  for (int w = 0; w < workers; w++) threads.emplace_back(work);
  double nextReport = 60;
  while (finished < todo.size()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    if (secs < nextReport) continue;
    nextReport = secs < 600 ? 600 : nextReport + 600;
    std::lock_guard<std::mutex> g(lock);
    size_t n = finished;
    printf("%.0f min: %zu/%zu boards, about %.0f min left; scores so far %+.3f to %+.3f\n", secs / 60, n, todo.size(),
           n ? secs / n * (todo.size() - n) / 60 : 0, low, high);
    fflush(stdout);
  }
  for (auto& t : threads) t.join();
  fclose(f);
  done.clear();
  report(loadRows(out, done), boards.size());
  return 0;
}
