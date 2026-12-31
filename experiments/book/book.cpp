// A proxy opening book for the base game (4x4, draw one, four each of six colours): the first two moves of each player.
//
// A state is a board (0 to 3 pieces) and the colour just drawn, up to the board's symmetries and renaming of colours.
// For each state the rest of the bag is shuffled many times; each shuffle is solved exactly, as if both players could
// see it, after every distinct placement of the drawn piece. The book move is the one with the largest P(win) - P(loss)
// over shuffles, or alternatively the largest P(win).
//
//   book run    [--workers 6] [--rounds 40] [--batch 500] [--out FILE]   resumable; each round adds `batch` shuffles
//   book report [--out FILE] [--book FILE]                               safe while run is going
//   book states                                                          count the states
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
using std::string;
using std::vector;
typedef uint64_t u64;

// ---- exact solver for a known sequence ---------------------------------------------------------------------
static int nb[16], perm[8][16], symlo[8][256], symhi[8][256];
struct E {
  u64 a, b;
  uint32_t gen;
  int8_t lo, hi;
};
static thread_local vector<E> tt;
static thread_local uint32_t gen;  // entries from earlier sequences are ignored rather than cleared
static thread_local int seq[16];
static thread_local unsigned later[17];
struct P {
  unsigned empty, blk[6];
};
static u64 mix(u64 x) {
  x ^= x >> 31;
  x *= 0x7fb5d329728ea185ULL;
  x ^= x >> 27;
  x *= 0x81dadef4bc2dd44dULL;
  return x ^ (x >> 33);
}
// value for the player to move, who must place colour seq[d]: +1 win, 0 tie, -1 loss
static int solve(const P& p, int d, int alpha, int beta) {
  if (d == 16) return 0;
  int k = seq[d];
  unsigned open = p.empty & ~p.blk[k];
  if (!open) return -1;
  if (d == 15) return 0;
  int ns = d < 10 ? 8 : 1;
  u64 h1 = ~0ULL, h2 = ~0ULL;
  for (int s = 0; s < ns; s++) {
    auto im = [&](unsigned m) { return (u64)(symlo[s][m & 255] | symhi[s][m >> 8]); };
    u64 a = im(p.empty), b = 0;
    int sh = 16;
    for (int c = 0; c < 6; c++) {
      u64 v = (later[d] >> c & 1) ? im(p.empty & p.blk[c]) : 0;
      if (c < 3) a |= v << sh, sh += 16;
      else b |= v << (16 * (c - 3));
    }
    if (a < h1 || (a == h1 && b < h2)) h1 = a, h2 = b;
  }
  E& e = tt[mix(h1 ^ mix(h2)) & (tt.size() - 1)];
  int lo = -1, hi = 1;
  if (e.gen == gen && e.a == h1 && e.b == h2) {
    lo = e.lo, hi = e.hi;
    if (lo >= beta) return lo;
    if (hi <= alpha) return hi;
    if (lo == hi) return lo;
    alpha = std::max(alpha, lo);
    beta = std::min(beta, hi);
  }
  // try moves that leave the opponent's next colour the fewest places
  int cells[16], rank[16], n = 0;
  int k2 = seq[d + 1];
  for (unsigned m = open; m; m &= m - 1) {
    int c = __builtin_ctz(m);
    unsigned o = p.empty & ~(1u << c) & ~p.blk[k2];
    if (k2 == k) o &= ~nb[c];
    if (!o) return 1;
    int r = __builtin_popcount(o) * 32 - __builtin_popcount(open & nb[c]);
    int i = n++;
    while (i && rank[i - 1] > r) rank[i] = rank[i - 1], cells[i] = cells[i - 1], i--;
    rank[i] = r, cells[i] = c;
  }
  int best = -1, a0 = alpha;
  for (int i = 0; i < n; i++) {
    P q = p;
    int c = cells[i];
    q.empty ^= 1u << c;
    q.blk[k] |= nb[c];
    int v = -solve(q, d + 1, -beta, -std::max(alpha, best));
    if (v > best) best = v;
    if (best >= beta) break;
  }
  if (!(e.gen == gen && e.a == h1 && e.b == h2)) e.a = h1, e.b = h2, e.gen = gen, e.lo = -1, e.hi = 1;
  if (best <= a0) e.hi = std::min<int>(e.hi, best);
  else if (best >= beta) e.lo = std::max<int>(e.lo, best);
  else e.lo = e.hi = best;
  return best;
}

static void geometry() {
  for (int c = 0; c < 16; c++)
    for (int d = 0; d < 16; d++)
      if (std::max(abs(c % 4 - d % 4), abs(c / 4 - d / 4)) == 1) nb[c] |= 1 << d;
  for (int s = 0; s < 8; s++)
    for (int i = 0; i < 16; i++) {
      int x = i % 4, y = i / 4;
      if (s & 1) x = 3 - x;
      if (s & 2) y = 3 - y;
      if (s & 4) std::swap(x, y);
      int j = y * 4 + x;
      perm[s][i] = j;
      for (int b = 0; b < 256; b++) {
        if (i < 8 && (b >> i & 1)) symlo[s][b] |= 1 << j;
        if (i >= 8 && (b >> (i - 8) & 1)) symhi[s][b] |= 1 << j;
      }
    }
}

// ---- states -------------------------------------------------------------------------------------------------
// A state is written as 16 board characters ('.' or a colour letter), '/', and the drawn colour. Its canonical form
// is the least over the board symmetries, with colours renamed A, B, C in order of appearance.
static string canon(const string& board, char drawn) {
  string best;
  for (int s = 0; s < 8; s++) {
    string t(16, '.');
    for (int i = 0; i < 16; i++) t[perm[s][i]] = board[i];
    char name[128] = {0}, next = 'A';
    for (char& c : t)
      if (c != '.') {
        if (!name[(int)c]) name[(int)c] = next++;
        c = name[(int)c];
      }
    if (drawn) t += '/', t += name[(int)drawn] ? name[(int)drawn] : next;
    if (best.empty() || t < best) best = t;
  }
  return best;
}
static int pieces(const string& s) { return 16 - int(std::count(s.begin(), s.begin() + 16, '.')); }

struct State {
  string key;
  vector<int> moves;  // one cell for each distinct placement
};

static bool fits(const string& board, int cell, char colour) {
  if (board[cell] != '.') return false;
  for (int d = 0; d < 16; d++)
    if ((nb[cell] >> d & 1) && board[d] == colour) return false;
  return true;
}

static vector<State> allStates() {
  vector<State> out;
  std::set<string> frontier = {canon(string(16, '.'), 'A')};
  for (int ply = 0; ply < 4; ply++) {
    std::set<string> next;
    for (const string& key : frontier) {
      State st{key, {}};
      string board = key.substr(0, 16);
      char drawn = key[17];
      std::set<string> seen;
      for (int c = 0; c < 16; c++) {
        if (!fits(board, c, drawn)) continue;
        string child = board;
        child[c] = drawn;
        if (!seen.insert(canon(child, 0)).second) continue;
        st.moves.push_back(c);
        for (char d = 'A'; d <= 'F'; d++)
          if (std::count(child.begin(), child.end(), d) < 4) next.insert(canon(child, d));
      }
      out.push_back(st);
    }
    frontier.swap(next);
  }
  return out;
}

// ---- sampling -----------------------------------------------------------------------------------------------
// Totals over shuffles. x is the result of a move (+1, 0, -1) and w whether it won; the products between moves give
// the standard error of the difference between two moves on the same shuffles.
struct Tally {
  long n = 0;
  int m = 0;
  vector<long> win, loss, xx, ww;  // xx, ww: m*m, upper triangle used
  void init(int moves) {
    m = moves;
    win.assign(m, 0), loss.assign(m, 0), xx.assign(m * m, 0), ww.assign(m * m, 0);
  }
};

static void sample(const State& st, int round, int batch, Tally& t) {
  int k = pieces(st.key), drawn = st.key[17] - 'A';
  P start{0xFFFF, {0}};
  int left[6] = {4, 4, 4, 4, 4, 4};
  for (int c = 0; c < 16; c++)
    if (st.key[c] != '.') {
      int col = st.key[c] - 'A';
      start.empty ^= 1u << c, start.blk[col] |= nb[c], left[col]--;
    }
  left[drawn]--;
  vector<int> bag;
  for (int c = 0; c < 6; c++)
    for (int j = 0; j < left[c]; j++) bag.push_back(c);
  u64 h = 1469598103934665603ULL;
  for (unsigned char c : st.key) h = (h ^ c) * 1099511628211ULL;
  u64 rng = mix(h ^ mix(round + 1));
  auto below = [&](int n) {
    rng += 0x9e3779b97f4a7c15ULL;
    return int((unsigned __int128)mix(rng) * n >> 64);
  };
  int m = st.moves.size();
  t.init(m);
  int x[16];
  for (int s = 0; s < batch; s++) {
    seq[k] = drawn;
    for (int d = k + 1, size = bag.size(); d < 16; d++, size--) {
      int r = below(size);
      std::swap(bag[r], bag[size - 1]);
      seq[d] = bag[size - 1];
    }
    later[16] = 0;
    for (int d = 15; d >= k; d--) later[d] = later[d + 1] | 1u << seq[d];
    gen++;
    for (int i = 0; i < m; i++) {
      P q = start;
      int c = st.moves[i];
      q.empty ^= 1u << c, q.blk[drawn] |= nb[c];
      x[i] = -solve(q, k + 1, -1, 1);
      t.win[i] += x[i] > 0, t.loss[i] += x[i] < 0;
    }
    for (int i = 0; i < m; i++)
      for (int j = i; j < m; j++) t.xx[i * m + j] += x[i] * x[j], t.ww[i * m + j] += x[i] > 0 && x[j] > 0;
    t.n++;
  }
}

// Saved lines: state round n, then per move "win loss", then the products, then ".".
static std::map<string, Tally> load(const string& file, std::set<std::pair<string, int>>& done) {
  std::map<string, Tally> totals;
  std::ifstream in(file);
  string line;
  while (std::getline(in, line)) {
    if (line.size() < 2 || line.compare(line.size() - 2, 2, " .")) continue;  // cut short by a stop
    std::istringstream f(line);
    string key;
    int round, m;
    long n;
    if (!(f >> key >> round >> n >> m) || done.count({key, round})) continue;
    Tally t;
    t.init(m);
    t.n = n;
    for (int i = 0; i < m; i++) f >> t.win[i] >> t.loss[i];
    for (int i = 0; i < m; i++)
      for (int j = i; j < m; j++) f >> t.xx[i * m + j] >> t.ww[i * m + j];
    if (!f) continue;
    done.insert({key, round});
    Tally& sum = totals[key];
    if (!sum.m) sum.init(m);
    sum.n += t.n;
    for (int i = 0; i < m; i++) sum.win[i] += t.win[i], sum.loss[i] += t.loss[i];
    for (int i = 0; i < m * m; i++) sum.xx[i] += t.xx[i], sum.ww[i] += t.ww[i];
  }
  return totals;
}

// ---- the book -----------------------------------------------------------------------------------------------
struct Choice {
  int best = 0, second = -1;
  double gap = 0, se = 0;  // lead of the best over the second, and its standard error
};
// how: 0 for P(win) - P(loss), 1 for P(win)
static Choice choose(const Tally& t, int how) {
  auto mean = [&](int i) { return double(t.win[i] - (how ? 0 : t.loss[i])) / t.n; };
  Choice c;
  for (int i = 1; i < t.m; i++)
    if (mean(i) > mean(c.best)) c.best = i;
  for (int i = 0; i < t.m; i++)
    if (i != c.best && (c.second < 0 || mean(i) > mean(c.second))) c.second = i;
  if (c.second < 0) return c;
  int i = std::min(c.best, c.second), j = std::max(c.best, c.second), m = t.m;
  const vector<long>& q = how ? t.ww : t.xx;
  double square = double(q[i * m + i] + q[j * m + j] - 2 * q[i * m + j]) / t.n;
  c.gap = mean(c.best) - mean(c.second);
  c.se = std::sqrt(std::max(0.0, square - c.gap * c.gap) / std::max(1L, t.n - 1));
  return c;
}
static bool settled(const Choice& c) { return c.second < 0 || c.gap > 2 * c.se; }

static string at(int cell) { return string(1, 'a' + cell % 4) + std::to_string(cell / 4 + 1); }

static void report(const vector<State>& states, const std::map<string, Tally>& totals, const string& book) {
  FILE* out = book.empty() ? nullptr : fopen(book.c_str(), "w");
  int have[4] = {0}, all[4] = {0}, sure[2][4] = {{0}}, differ[4] = {0}, differSure[4] = {0};
  long least = -1;
  if (out)
    fprintf(out, "Cells are a1..d4: letter for the column, number for the row. 'score' is P(win) - P(loss) for the mover.\n"
                 "* marks a lead of more than two standard errors over the next best move.\n");
  for (const State& st : states) {
    int ply = pieces(st.key);
    all[ply]++;
    auto it = totals.find(st.key);
    long n = it == totals.end() ? 0 : it->second.n;
    if (least < 0 || n < least) least = n;
    if (!n) continue;
    const Tally& t = it->second;
    have[ply]++;
    Choice a = choose(t, 0), b = choose(t, 1);
    sure[0][ply] += settled(a), sure[1][ply] += settled(b);
    differ[ply] += a.best != b.best;
    differSure[ply] += a.best != b.best && settled(a) && settled(b);
    if (!out) continue;
    fprintf(out, "\nmove %d, placing %c   (%ld shuffles)\n", ply + 1, st.key[17], n);
    vector<int> order(t.m);
    for (int i = 0; i < t.m; i++) order[i] = i;
    std::sort(order.begin(), order.end(), [&](int i, int j) { return t.win[i] - t.loss[i] > t.win[j] - t.loss[j]; });
    for (int r = 0; r < 4; r++) fprintf(out, "  %d  %c %c %c %c\n", r + 1, st.key[4 * r], st.key[4 * r + 1], st.key[4 * r + 2], st.key[4 * r + 3]);
    fprintf(out, "     a b c d\n");
    fprintf(out, "  best by score: %s%s   best by P(win): %s%s\n", at(st.moves[a.best]).c_str(), settled(a) ? " *" : "",
            at(st.moves[b.best]).c_str(), settled(b) ? " *" : "");
    for (int i : order)
      fprintf(out, "    %s  score %+.3f  win %5.1f%%  loss %5.1f%%\n", at(st.moves[i]).c_str(), double(t.win[i] - t.loss[i]) / t.n,
              100.0 * t.win[i] / t.n, 100.0 * t.loss[i] / t.n);
  }
  if (out) fclose(out);
  printf("shuffles per state: at least %ld\n", std::max(0L, least));
  printf("move  states  sampled  settled(score)  settled(win)  the two choices differ (of which settled)\n");
  for (int p = 0; p < 4; p++)
    printf("%4d  %6d  %7d  %14d  %12d  %d (%d)\n", p + 1, all[p], have[p], sure[0][p], sure[1][p], differ[p], differSure[p]);
  auto first = totals.find(states[0].key);
  if (first != totals.end()) {
    const Tally& t = first->second;
    printf("first move:");
    for (int i = 0; i < t.m; i++)
      printf("  %s %+.4f (win %.2f%%)", at(states[0].moves[i]).c_str(), double(t.win[i] - t.loss[i]) / t.n, 100.0 * t.win[i] / t.n);
    printf("\n");
  }
  fflush(stdout);
}

int main(int argc, char** argv) {
  string mode = argc > 1 ? argv[1] : "", out = "results/samples.txt", book = "results/book.txt";
  int workers = 6, rounds = 40, batch = 500;
  for (int i = 2; i < argc; i += 2) {
    string name = argv[i];
    if (i + 1 >= argc) return fprintf(stderr, "missing value for %s\n", name.c_str()), 1;
    string v = argv[i + 1];
    if (name == "--workers") workers = std::stoi(v);
    else if (name == "--rounds") rounds = std::stoi(v);
    else if (name == "--batch") batch = std::stoi(v);
    else if (name == "--out") out = v;
    else if (name == "--book") book = v;
    else return fprintf(stderr, "unknown option %s\n", name.c_str()), 1;
  }
  geometry();
  vector<State> states = allStates();
  if (mode == "states") {
    int n[4] = {0}, m[4] = {0};
    for (const State& s : states) n[pieces(s.key)]++, m[pieces(s.key)] += s.moves.size();
    for (int p = 0; p < 4; p++) printf("move %d: %d states, %d placements\n", p + 1, n[p], m[p]);
    return 0;
  }
  if ((mode != "run" && mode != "report") || workers < 1 || batch < 1)
    return fprintf(stderr, "usage: book run|report|states [options]\n"), 1;
  std::set<std::pair<string, int>> done;
  std::map<string, Tally> totals = load(out, done);
  if (mode == "report") return report(states, totals, book), 0;

  struct Job {
    int round, state;
  };
  vector<Job> jobs;
  for (int r = 0; r < rounds; r++)  // whole rounds first, so that every state has samples early on
    for (int s = 0; s < (int)states.size(); s++)
      if (!done.count({states[s].key, r})) jobs.push_back({r, s});
  size_t total = jobs.size(), finished = 0;
  printf("%zu states; %zu jobs of %d shuffles already saved, %zu to do on %d workers\n", states.size(), done.size(), batch, total, workers);
  fflush(stdout);
  FILE* f = fopen(out.c_str(), "a+");
  if (!f) return perror(out.c_str()), 1;
  if (fseek(f, -1, SEEK_END) == 0 && fgetc(f) != '\n') fputc('\n', f);  // end a line cut short by a stop
  fseek(f, 0, SEEK_END);
  std::atomic<size_t> next(0);
  std::mutex lock;
  auto worker = [&]() {
    tt.assign(1 << 20, E{0, 0, 0, 0, 0});
    gen = 0;
    for (size_t j; (j = next++) < total;) {
      const State& st = states[jobs[j].state];
      Tally t;
      sample(st, jobs[j].round, batch, t);
      std::ostringstream line;
      line << st.key << ' ' << jobs[j].round << ' ' << t.n << ' ' << t.m;
      for (int i = 0; i < t.m; i++) line << ' ' << t.win[i] << ' ' << t.loss[i];
      for (int i = 0; i < t.m; i++)
        for (int k = i; k < t.m; k++) line << ' ' << t.xx[i * t.m + k] << ' ' << t.ww[i * t.m + k];
      std::lock_guard<std::mutex> g(lock);
      fprintf(f, "%s .\n", line.str().c_str());
      fflush(f);
      finished++;
    }
  };
  auto t0 = std::chrono::steady_clock::now();
  vector<std::thread> threads;
  for (int w = 0; w < workers; w++) threads.emplace_back(worker);
  double nextReport = 60;
  for (bool more = true; more;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    size_t f_;
    {
      std::lock_guard<std::mutex> g(lock);
      f_ = finished;
    }
    more = f_ < total;
    if (secs < nextReport && more) continue;
    nextReport = secs < 600 ? 600 : nextReport + 600;
    std::set<std::pair<string, int>> d;
    std::map<string, Tally> now;
    {
      std::lock_guard<std::mutex> g(lock);
      now = load(out, d);
    }
    int sure = 0, differ = 0;
    for (auto& kv : now) {
      Choice a = choose(kv.second, 0), b = choose(kv.second, 1);
      sure += settled(a), differ += a.best != b.best;
    }
    printf("%.0f min: %zu/%zu jobs (round %zu of %d)", secs / 60, f_, total, d.size() / states.size(), rounds);
    if (f_ && more) printf(", about %.1f h left", secs / f_ * (total - f_) / 3600);
    printf("; %d/%zu best moves settled, %d where score and P(win) disagree\n", sure, now.size(), differ);
    fflush(stdout);
  }
  for (auto& th : threads) th.join();
  fclose(f);
  done.clear();
  totals = load(out, done);
  report(states, totals, book);
  return 0;
}
