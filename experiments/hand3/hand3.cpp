// The choose-from-three variant of Cold Shoulder, in C++: exact solver and simulated games.
//
// A shared row of discs is visible to both players. The mover plays one of them on an empty cell with no equal colour
// among its king neighbours, then the row is topped up from the pool (or uniformly from K colours: "random:K").
// The row holds 3; with the opening ramp it holds 1, 2, 3, 3, ... A mover who can place none of the row loses;
// a full board, or an empty row, is a tie.
//
// With --preview L there is no choice of colour: the row is a queue of L discs, the mover must play the front one, and
// the new draw joins the back. L = 1 is the original Cold Shoulder, L = 3 shows the next three tiles.
//
//   hand3 solve [--ramp] [--n 3] [--pools "3,3,2,1;random:6"]     exact values
//   hand3 sim   [--ramp] [--n 4] [--games 2000] [--workers 6] [--pools ..] [--playouts 100000] [--exact 8] [--memo 2000000] [--out FILE]
//   hand3 report (same options as sim)                            table from the saved games; safe while sim runs
//   hand3 value  --n N --pools P [--ramp] --board 0120.. --hand 1,0,2 [--a best] [--b random]   one position
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

using std::string;
using std::vector;
typedef uint64_t u64;
const int MAXK = 9;

struct Rng {
  u64 s;
  explicit Rng(u64 seed) : s(seed) {}
  u64 next() {
    u64 z = (s += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
  }
  int below(int n) { return int((unsigned __int128)next() * n >> 64); }
};
static u64 hashText(const string& t) {
  u64 h = 1469598103934665603ULL;
  for (unsigned char c : t) h = (h ^ c) * 1099511628211ULL;
  return h;
}

struct Setup {
  int n = 4, cells = 16, K = 6;
  bool ramp = false, finite = true;
  int preview = 0;  // 0: choose any disc in the row; L: a queue of L discs, front one must be played
  int counts[MAXK] = {0};
  uint16_t nb[16] = {0};
  uint16_t sym[8][2][256];  // image of a cell mask under symmetry s, low and high byte
  Setup(int n_, const string& spec, bool ramp_, int preview_ = 0) : n(n_), cells(n_ * n_), ramp(ramp_), preview(preview_) {
    if (preview < 0 || preview > 3 || (preview && ramp)) {
      fprintf(stderr, "preview must be 1 to 3, without --ramp\n");
      exit(1);
    }
    if (spec.rfind("random:", 0) == 0) {
      finite = false;
      K = atoi(spec.c_str() + 7);
    } else {
      std::stringstream in(spec);
      string part;
      K = 0;
      while (std::getline(in, part, ',') && K < MAXK) counts[K++] = atoi(part.c_str());
    }
    if (n < 2 || n > 4 || K < 1 || K > MAXK) {
      fprintf(stderr, "bad size or pool\n");
      exit(1);
    }
    for (int c = 0; c < cells; c++)
      for (int d = 0; d < cells; d++)
        if (c != d && abs(c / n - d / n) <= 1 && abs(c % n - d % n) <= 1) nb[c] |= 1u << d;
    for (int s = 0; s < 8; s++) {
      int perm[16];
      for (int r = 0; r < n; r++)
        for (int c = 0; c < n; c++) {
          int rr = r, cc = c;
          if (s & 1) cc = n - 1 - cc;
          if (s & 2) rr = n - 1 - rr;
          if (s & 4) std::swap(rr, cc);
          perm[r * n + c] = rr * n + cc;
        }
      for (int half = 0; half < 2; half++)
        for (int b = 0; b < 256; b++) {
          uint16_t m = 0;
          for (int i = 0; i < 8; i++)
            if ((b >> i & 1) && 8 * half + i < cells) m |= 1u << perm[8 * half + i];
          sym[s][half][b] = m;
        }
    }
  }
  uint16_t image(int s, uint16_t m) const { return sym[s][0][m & 255] | sym[s][1][m >> 8]; }
};

// A position: which cells are empty, which cells each colour may no longer use, the row and what is left to draw.
struct Pos {
  uint16_t empty;
  uint16_t blocked[MAXK];
  uint8_t hand[MAXK];
  uint8_t left[MAXK];  // undrawn discs; 1 each (never decreasing) in the fully random version
  uint8_t rowSize, leftTotal;
  uint8_t queue[3];  // the row in order, front first (used only with a preview)
};

static Pos startPos(const Setup& S) {
  Pos p = {};
  p.empty = uint16_t((1u << S.cells) - 1);
  for (int k = 0; k < S.K; k++) {
    p.left[k] = S.finite ? S.counts[k] : 1;
    p.leftTotal += p.left[k];
  }
  return p;
}
static inline uint16_t legal(const Pos& p, int k) { return p.empty & ~p.blocked[k]; }
static inline bool playable(const Setup& S, const Pos& p, int k) {
  return p.hand[k] && (!S.preview || k == p.queue[0]) && legal(p, k);
}
static inline int target(const Setup& S, const Pos& p) {
  if (S.preview) return S.preview;
  return S.ramp ? std::min(3, S.cells - __builtin_popcount(p.empty) + 1) : 3;
}
static inline void place(const Setup& S, Pos& p, int k, int c) {
  p.empty &= ~(1u << c);
  p.blocked[k] |= S.nb[c];
  p.hand[k]--;
  p.rowSize--;
  if (S.preview) p.queue[0] = p.queue[1], p.queue[1] = p.queue[2];
}
static inline void take(const Setup& S, Pos& p, int k) {  // move a disc of colour k from the pool into the row
  if (S.preview) p.queue[p.rowSize] = k;
  p.hand[k]++;
  p.rowSize++;
  if (S.finite) {
    p.left[k]--;
    p.leftTotal--;
  }
}
static inline void untake(const Setup& S, Pos& p, int k) {
  p.hand[k]--;
  p.rowSize--;
  if (S.finite) {
    p.left[k]++;
    p.leftTotal++;
  }
}
static inline void refill(const Setup& S, Pos& p, Rng& rng) {
  for (int t = target(S, p); p.rowSize < t && p.leftTotal;) {
    int r = rng.below(p.leftTotal), k = 0;
    while (r >= p.left[k]) r -= p.left[k++];
    take(S, p, k);
  }
}
static inline int nthBit(uint16_t m, int i) {
  while (i--) m &= m - 1;
  return __builtin_ctz(m);
}
// A random playable disc from the row, then a random legal cell for it. False if nothing can be played.
static inline bool randomMove(const Setup& S, const Pos& p, Rng& rng, int& colour, int& cell) {
  int discs = 0;
  for (int k = 0; k < S.K; k++)
    if (playable(S, p, k)) discs += p.hand[k];
  if (!discs) return false;
  int r = rng.below(discs), k = 0;
  for (;; k++) {
    if (!playable(S, p, k)) continue;
    if (r < p.hand[k]) break;
    r -= p.hand[k];
  }
  uint16_t m = legal(p, k);
  colour = k;
  cell = nthBit(m, rng.below(__builtin_popcount(m)));
  return true;
}

// ---- exact solver ------------------------------------------------------------------------------------------
struct Val {
  double w, t;  // P(win), P(tie) for the player about to choose
};
static inline bool better(const Val& a, const Val& b) {  // expected score, then P(win)
  double sa = 2 * a.w + a.t, sb = 2 * b.w + b.t;
  return sa > sb + 1e-9 || (std::fabs(sa - sb) <= 1e-9 && a.w > b.w + 1e-9);
}
struct Key {
  u64 a, b;
  bool operator==(const Key& o) const { return a == o.a && b == o.b; }
};
struct KeyHash {
  size_t operator()(const Key& k) const { return size_t(k.a); }
};

struct Solver {
  const Setup& S;
  bool best[2];
  bool symmetricPolicies;
  size_t maxMemo;
  std::unordered_map<Key, Val, KeyHash> memo;
  Solver(const Setup& s, bool bestA = true, bool bestB = true, size_t cap = 2000000)
      : S(s), best{bestA, bestB}, symmetricPolicies(bestA == bestB), maxMemo(cap) {}

  // The future depends only on the empty cells and, per colour, (undrawn, in the row, empty cells it may not use);
  // colours are interchangeable, so sort those triples, and take the least over the 8 board symmetries.
  // The key is a 128-bit hash of that description (a collision is vanishingly unlikely).
  Key key(const Pos& p, int side) const {
    u64 bestSig[MAXK + 1] = {0}, sig[MAXK + 1];
    for (int s = 0; s < 8; s++) {
      sig[0] = S.image(s, p.empty);
      for (int k = 0; k < S.K; k++) {
        u64 row = p.hand[k];
        if (S.preview) {  // which places in the queue hold this colour
          row = 0;
          for (int j = 0; j < p.rowSize; j++) row |= u64(p.queue[j] == k) << j;
        }
        u64 v = (u64(S.finite ? p.left[k] : 0) << 24) | (row << 16) | S.image(s, p.empty & p.blocked[k]);
        int i = k;
        while (i > 0 && sig[i] > v) sig[i + 1] = sig[i], i--;
        sig[i + 1] = v;
      }
      if (s == 0 || std::lexicographical_compare(sig, sig + S.K + 1, bestSig, bestSig + S.K + 1))
        std::copy(sig, sig + S.K + 1, bestSig);
    }
    u64 a = symmetricPolicies ? 1 : 2 + side, b = 0x243f6a8885a308d3ULL;
    for (int i = 0; i <= S.K; i++) {
      a = Rng(a ^ bestSig[i]).next();
      b = Rng(b + bestSig[i] * 0xff51afd7ed558ccdULL).next();
    }
    return {a, b};
  }

  Val afterDraws(Pos& p, int side, int missing) {
    if (missing <= 0 || !p.leftTotal) return value(p, side);
    double w = 0, t = 0;
    int total = p.leftTotal;
    for (int k = 0; k < S.K; k++) {
      int weight = p.left[k];
      if (!weight) continue;
      take(S, p, k);
      Val v = afterDraws(p, side, missing - 1);
      untake(S, p, k);
      w += v.w * weight / total;
      t += v.t * weight / total;
    }
    return {w, t};
  }

  // Value to the mover of playing colour k on cell c.
  Val outcome(const Pos& p, int side, int k, int c) {
    Pos q = p;
    place(S, q, k, c);
    Val v = {0, 1};
    if (q.empty) v = afterDraws(q, side ^ 1, target(S, q) - q.rowSize);
    return {1 - v.w - v.t, v.t};
  }

  Val value(const Pos& p, int side) {
    if (!p.empty || !p.rowSize) return {0, 1};
    Key id = key(p, side);
    auto hit = memo.find(id);
    if (hit != memo.end()) return hit->second;
    Val result = {0, 0};
    bool any = false;
    if (best[side]) {
      for (int k = 0; k < S.K; k++) {
        if (!playable(S, p, k)) continue;
        for (uint16_t m = legal(p, k); m; m &= m - 1) {
          Val o = outcome(p, side, k, __builtin_ctz(m));
          if (!any || better(o, result)) result = o, any = true;
        }
      }
    } else {  // weighted as randomMove: disc first, then cell
      int discs = 0;
      for (int k = 0; k < S.K; k++)
        if (playable(S, p, k)) discs += p.hand[k];
      for (int k = 0; k < S.K; k++) {
        if (!playable(S, p, k)) continue;
        uint16_t all = legal(p, k);
        for (uint16_t m = all; m; m &= m - 1) {
          Val o = outcome(p, side, k, __builtin_ctz(m));
          double pr = double(p.hand[k]) / discs / __builtin_popcount(all);
          result.w += pr * o.w;
          result.t += pr * o.t;
        }
      }
    }
    if (memo.size() >= maxMemo) memo.clear();
    memo.emplace(id, result);
    return result;
  }

  Val root() {
    Pos p = startPos(S);
    return afterDraws(p, 0, target(S, p));
  }
};

// ---- sampling player ---------------------------------------------------------------------------------------
// Random play to the end with the opponent to move; the result from our point of view.
static inline int playout(const Setup& S, Pos p, Rng& rng) {
  for (int turn = 1;; turn ^= 1) {
    if (!p.empty || !p.rowSize) return 0;
    int k, c;
    if (!randomMove(S, p, rng, k, c)) return turn ? 1 : -1;
    place(S, p, k, c);
    refill(S, p, rng);
  }
}

// Equal numbers of random playouts after each candidate; exact once `exact` or fewer cells are empty.
static bool cleverMove(const Setup& S, Solver& solver, const Pos& p, Rng& rng, int playouts, int exact, int& colour, int& cell) {
  int ks[MAXK * 16], cs[MAXK * 16], n = 0;
  for (int k = 0; k < S.K; k++) {
    if (!playable(S, p, k)) continue;
    for (uint16_t m = legal(p, k); m; m &= m - 1) ks[n] = k, cs[n] = __builtin_ctz(m), n++;
  }
  if (!n) return false;
  int chosen = 0, ties = 1;
  if (n > 1) {
    bool solve = __builtin_popcount(p.empty) <= exact;
    int per = std::max(20, playouts / n);
    Val bestVal = {0, 0};
    long bestSum = 0;
    for (int i = 0; i < n; i++) {
      int cmp;
      if (solve) {
        Val o = solver.outcome(p, 0, ks[i], cs[i]);
        cmp = i == 0 || better(o, bestVal) ? 1 : better(bestVal, o) ? -1 : 0;
        if (cmp > 0) bestVal = o;
      } else {
        long sum = 0;
        for (int j = 0; j < per; j++) {
          Pos q = p;
          place(S, q, ks[i], cs[i]);
          refill(S, q, rng);
          sum += playout(S, q, rng);
        }
        cmp = i == 0 || sum > bestSum ? 1 : sum < bestSum ? -1 : 0;
        if (cmp > 0) bestSum = sum;
      }
      if (cmp > 0) chosen = i, ties = 1;
      else if (cmp == 0 && rng.below(++ties) == 0) chosen = i;
    }
  }
  colour = ks[chosen];
  cell = cs[chosen];
  return true;
}

// ---- games ---------------------------------------------------------------------------------------------------
struct Options {
  string mode, pools, board, hand, out, a = "best", b = "best";
  int n = 0, games = 2000, workers = 0, playouts = 100000, exact = 8;
  long memo = 2000000;
  bool ramp = false;
  int preview = 0;
  string queue;
};
static const char* NAME[2] = {"random", "clever"};
static const int MATCH[4][2] = {{1, 1}, {1, 0}, {0, 1}, {0, 0}};
struct Rec {
  int r, turns, choices;
};
static vector<string> split(const string& s, char sep) {
  vector<string> out;
  std::stringstream in(s);
  string part;
  while (std::getline(in, part, sep)) out.push_back(part);
  return out;
}
static string jobId(const string& pool, int m, int i) { return pool + " " + std::to_string(m) + " " + std::to_string(i); }

// One saved game per line: pool matchup game result turns turns-with-a-choice-of-colour, then "." to mark it complete.
static std::map<string, Rec> load(const string& file) {
  std::map<string, Rec> done;
  std::ifstream in(file);
  string line;
  while (std::getline(in, line)) {
    std::istringstream f(line);
    string pool, end;
    int m, i;
    Rec r;
    if (f >> pool >> m >> i >> r.r >> r.turns >> r.choices >> end && end == ".") done[jobId(pool, m, i)] = r;
  }
  return done;
}

static void report(const std::map<string, Rec>& done, const Options& o) {
  for (const string& pool : split(o.pools, ';')) {
    printf("pool %s, %dx%d%s\n", pool.c_str(), o.n, o.n, o.ramp ? ", opening ramp" : o.preview ? (", preview " + std::to_string(o.preview)).c_str() : "");
    for (int m = 0; m < 4; m++) {
      int n = 0, w = 0, t = 0, l = 0;
      long turns = 0, choices = 0;
      for (int i = 0; i < o.games; i++) {
        auto it = done.find(jobId(pool, m, i));
        if (it == done.end()) continue;
        const Rec& r = it->second;
        n++, w += r.r > 0, t += r.r == 0, l += r.r < 0, turns += r.turns, choices += r.choices;
      }
      if (!n) continue;
      double mean = double(w - l) / n, se = std::sqrt(std::max(0.0, double(w + l) / n - mean * mean) / n);
      printf("  %-7s (1st) vs %-7s first player win %5.1f%% tie %5.1f%% loss %5.1f%%   score %6.3f +- %.3f   choice of colour %.0f%% of turns   (%d games)\n",
             NAME[MATCH[m][0]], NAME[MATCH[m][1]], 100.0 * w / n, 100.0 * t / n, 100.0 * l / n, mean, se,
             turns ? 100.0 * choices / turns : 0.0, n);
    }
  }
}

static Rec play(const Setup& S, Solver& solver, const Options& o, const string& pool, int m, int i) {
  // The draws depend only on (pool, game number), so the four matchups are dealt from the same stream.
  Rng deal(hashText(pool + " " + std::to_string(i)) ^ (o.ramp ? 1 : 0));
  Rng think(hashText(jobId(pool, m, i)) + 17);
  Pos p = startPos(S);
  refill(S, p, deal);
  Rec r = {0, 0, 0};
  for (int mover = 0;; mover ^= 1) {
    if (!p.empty || !p.rowSize) return r;
    int colours = 0, k = 0, c = 0;
    for (int j = 0; j < S.K; j++) colours += playable(S, p, j);
    if (!colours) {
      r.r = mover == 0 ? -1 : 1;
      return r;
    }
    r.choices += colours > 1;
    r.turns++;
    if (MATCH[m][mover]) cleverMove(S, solver, p, think, o.playouts, o.exact, k, c);
    else randomMove(S, p, think, k, c);
    place(S, p, k, c);
    refill(S, p, deal);
  }
}

static int sim(const Options& o) {
  std::map<string, Rec> done = load(o.out);
  if (o.mode == "report") {
    report(done, o);
    return 0;
  }
  struct Job {
    string pool;
    int m, i;
  };
  vector<Job> jobs;
  vector<string> pools = split(o.pools, ';');
  for (int i = 0; i < o.games; i++)  // ordered by game number, so a partial run is balanced
    for (const string& pool : pools)
      for (int m = 0; m < 4; m++)
        if (!done.count(jobId(pool, m, i))) jobs.push_back({pool, m, i});
  size_t total = jobs.size();
  printf("%zu games already saved, %zu to play on %d workers; saving to %s\n", done.size(), total, o.workers, o.out.c_str());
  fflush(stdout);
  FILE* out = fopen(o.out.c_str(), "a+");
  if (!out) {
    perror(o.out.c_str());
    return 1;
  }
  if (fseek(out, -1, SEEK_END) == 0 && fgetc(out) != '\n') fputc('\n', out);  // end a line cut short by a stop
  fseek(out, 0, SEEK_END);
  std::atomic<size_t> next(0);
  std::mutex lock;
  size_t finished = 0;
  auto worker = [&]() {
    std::map<string, std::pair<Setup*, Solver*>> players;
    for (size_t j; (j = next++) < total;) {
      const Job& job = jobs[j];
      auto& pl = players[job.pool];
      if (!pl.first) {
        pl.first = new Setup(o.n, job.pool, o.ramp, o.preview);
        pl.second = new Solver(*pl.first, true, true, size_t(o.memo));
      }
      Rec r = play(*pl.first, *pl.second, o, job.pool, job.m, job.i);
      std::lock_guard<std::mutex> g(lock);
      fprintf(out, "%s %d %d %d %d %d .\n", job.pool.c_str(), job.m, job.i, r.r, r.turns, r.choices);
      fflush(out);
      done[jobId(job.pool, job.m, job.i)] = r;
      finished++;
    }
  };
  auto t0 = std::chrono::steady_clock::now();
  vector<std::thread> threads;
  for (int w = 0; w < o.workers; w++) threads.emplace_back(worker);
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
    printf("; clever v clever W/T/L");
    for (const string& pool : pools) {
      int n = 0, w = 0, t = 0;
      for (int i = 0; i < o.games; i++) {
        auto it = done.find(jobId(pool, 0, i));
        if (it != done.end()) n++, w += it->second.r > 0, t += it->second.r == 0;
      }
      if (n) printf("  %s: %d/%d/%d", pool.c_str(), 100 * w / n, 100 * t / n, 100 * (n - w - t) / n);
    }
    printf("\n");
    fflush(stdout);
  }
  for (auto& th : threads) th.join();
  fclose(out);
  report(done, o);
  return 0;
}

int main(int argc, char** argv) {
  Options o;
  if (argc > 1) o.mode = argv[1];
  for (int i = 2; i < argc; i++) {
    string name = argv[i];
    if (name == "--ramp") {
      o.ramp = true;
      continue;
    }
    if (i + 1 >= argc) return fprintf(stderr, "missing value for %s\n", name.c_str()), 1;
    string v = argv[++i];
    if (name == "--pools") o.pools = v;
    else if (name == "--n") o.n = stoi(v);
    else if (name == "--preview") o.preview = stoi(v);
    else if (name == "--queue") o.queue = v;
    else if (name == "--games") o.games = stoi(v);
    else if (name == "--workers") o.workers = stoi(v);
    else if (name == "--playouts") o.playouts = stoi(v);
    else if (name == "--exact") o.exact = stoi(v);
    else if (name == "--memo") o.memo = stol(v);
    else if (name == "--out") o.out = v;
    else if (name == "--board") o.board = v;
    else if (name == "--hand") o.hand = v;
    else if (name == "--a") o.a = v;
    else if (name == "--b") o.b = v;
    else return fprintf(stderr, "unknown option %s\n", name.c_str()), 1;
  }
  if (!o.workers) o.workers = 6;
  if (o.mode == "solve") {
    if (!o.n) o.n = 3;
    if (o.pools.empty()) o.pools = "3,3,2,1;2,2,2,1,1,1;2,2,2,2,1;3,2,1,1,1,1;3,2,2,1,1;3,3,1,1,1;4,1,1,1,1,1;4,2,1,1,1;4,2,2,1;random:4;random:5;random:6";
    const char* label[4] = {"best vs best", "best (1st) vs random", "random (1st) vs best", "random vs random"};
    const bool pol[4][2] = {{true, true}, {true, false}, {false, true}, {false, false}};
    for (const string& pool : split(o.pools, ';')) {
      printf("pool %s%s%s\n", pool.c_str(), o.ramp ? ", opening ramp" : "",
             o.preview ? (", preview " + std::to_string(o.preview)).c_str() : "");
      Setup S(o.n, pool, o.ramp, o.preview);
      for (int i = 0; i < 4; i++) {
        auto t0 = std::chrono::steady_clock::now();
        Solver solver(S, pol[i][0], pol[i][1], 20000000);
        Val v = solver.root();
        printf("  %-22s first player: win %.4f  tie %.4f  loss %.4f   (%.2f s)\n", label[i], v.w, v.t, 1 - v.w - v.t,
               std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        fflush(stdout);
      }
    }
    return 0;
  }
  if (!o.n) o.n = 4;
  if (o.mode == "value") {
    Setup S(o.n, o.pools, o.ramp, o.preview);
    Pos p = startPos(S);
    for (int c = 0; c < S.cells; c++) {
      int k = o.board[c] - '1';
      if (k < 0) continue;
      p.empty &= ~(1u << c);
      p.blocked[k] |= S.nb[c];
      if (S.finite) p.left[k]--, p.leftTotal--;
    }
    if (o.preview) {
      for (const string& c : split(o.queue, ',')) take(S, p, stoi(c) - 1);
    } else {
      vector<string> h = split(o.hand, ',');
      for (int k = 0; k < S.K; k++)
        for (int j = 0; j < stoi(h[k]); j++) take(S, p, k);
    }
    Solver solver(S, o.a == "best", o.b == "best");
    Val v = solver.value(p, 0);
    printf("%.10f %.10f\n", v.w, v.t);
    return 0;
  }
  if (o.mode == "sim" || o.mode == "report") {
    if (o.pools.empty()) o.pools = "3,3,3,3,2,2;random:6";
    if (o.out.empty())
      o.out = "results/cpp-sim-" + std::to_string(o.n) + "x" + std::to_string(o.n) + "-p" + std::to_string(o.playouts) + "-e" +
              std::to_string(o.exact) + (o.ramp ? "-ramp" : "") + (o.preview ? "-q" + std::to_string(o.preview) : "") + ".txt";
    return sim(o);
  }
  fprintf(stderr, "usage: hand3 solve|sim|report|value [options]  (see the top of hand3.cpp)\n");
  return 1;
}
