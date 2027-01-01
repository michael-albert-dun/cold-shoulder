// How much does it matter where the first eight pieces went? 4x4, four each of six colours, draw one (--preview 1) or
// pick from three (--preview 0).
// A fixed sequence of eight colours is placed at random, legally (each legal cell equally likely), and the position is
// then solved exactly: best play on both sides, the draws unknown. P(win) is for the player to move, who is the
// first player again. Each position is valued twice: averaged over what is drawn next, and with one random draw
// showing (the piece, or the row of three, that the mover actually faces).
//
//   midgame [--preview 0|1] [--seqs ABCDEFAB,...] [--placements 2000] [--workers 6]
//
// Saves one line per placement to results/midgame-qL.txt (sequence, number, redraws, board, win, tie, win and tie with
// the draw seen, "."), so a stopped run resumes. and prints a summary per sequence.
#define main hand3_main
#include "../hand3/hand3.cpp"
#undef main

static void summary(const string& seq, const vector<Val>& v, const vector<Val>& seen, long rejected) {
  double n = v.size(), sw = 0, sw2 = 0, st = 0, ss = 0, ss2 = 0;
  vector<double> w;
  int hist[10] = {0}, sure[3] = {0};
  for (const Val& x : v) {
    double l = 1 - x.w - x.t, s = x.w - l;
    sw += x.w, sw2 += x.w * x.w, st += x.t, ss += s, ss2 += s * s;
    w.push_back(x.w);
    hist[std::min(9, int(x.w * 10))]++;
    sure[0] += x.w > 1 - 1e-9, sure[1] += l > 1 - 1e-9, sure[2] += x.t > 1 - 1e-9;
  }
  std::sort(w.begin(), w.end());
  auto q = [&](double f) { return 100 * w[size_t(f * (n - 1))]; };
  printf("\n%s  (%.0f placements; %.1f%% of attempts got stuck and were redrawn)\n", seq.c_str(), n, 100.0 * rejected / (n + rejected));
  printf("  P(win): mean %.1f%%  sd %.1f  | 10%% %.0f  25%% %.0f  median %.0f  75%% %.0f  90%% %.0f\n", 100 * sw / n,
         100 * std::sqrt(std::max(0.0, sw2 / n - sw * sw / n / n)), q(.1), q(.25), q(.5), q(.75), q(.9));
  printf("  score P(win)-P(loss): mean %+.3f  sd %.3f   mean P(tie) %.1f%%\n", ss / n,
         std::sqrt(std::max(0.0, ss2 / n - ss * ss / n / n)), 100 * st / n);
  printf("  decided already: win %.1f%%  loss %.1f%%  tie %.1f%%\n", 100 * sure[0] / n, 100 * sure[1] / n, 100 * sure[2] / n);
  for (int i = 0; i < 10; i++)
    printf("  %3d-%3d%% %6.1f%% %s\n", 10 * i, 10 * i + 10, 100 * hist[i] / n, string(int(100 * hist[i] / n + 0.5), '#').c_str());
  double a = 0, b = 0;
  int won = 0, lost = 0, tied = 0;
  vector<double> u;
  for (const Val& x : seen) {
    a += x.w, b += x.w * x.w, u.push_back(x.w);
    won += x.w > 1 - 1e-9, lost += 1 - x.w - x.t > 1 - 1e-9, tied += x.t > 1 - 1e-9;
  }
  std::sort(u.begin(), u.end());
  printf("  once the draw is seen: P(win) mean %.1f%%  sd %.1f  | 10%% %.0f  90%% %.0f | certain win %.1f%%  loss %.1f%%  tie %.1f%%\n",
         100 * a / n, 100 * std::sqrt(std::max(0.0, b / n - a * a / n / n)), 100 * u[size_t(.1 * (n - 1))],
         100 * u[size_t(.9 * (n - 1))], 100 * won / n, 100 * lost / n, 100 * tied / n);
  fflush(stdout);
}

int main(int argc, char** argv) {
  string seqs = "ABCDEFAB,ABCADBEC,AABBCCDD,AAABBBCD", out;
  int placements = 2000, workers = 6, preview = 1;
  for (int i = 1; i + 1 < argc; i += 2) {
    string name = argv[i], v = argv[i + 1];
    if (name == "--seqs") seqs = v;
    else if (name == "--placements") placements = stoi(v);
    else if (name == "--workers") workers = stoi(v);
    else if (name == "--out") out = v;
    else if (name == "--preview") preview = stoi(v);
    else return fprintf(stderr, "unknown option %s\n", name.c_str()), 1;
  }
  if (preview < 0 || preview > 1 || placements < 1 || workers < 1) return fprintf(stderr, "bad options\n"), 1;
  if (out.empty()) out = "results/midgame-q" + std::to_string(preview) + ".txt";
  Setup S(4, "4,4,4,4,4,4", false, preview);
  printf("%s\n", preview ? "draw one" : "pick from three");
  std::map<std::pair<string, int>, string> saved;
  {
    std::ifstream in(out);
    string line;
    while (std::getline(in, line)) {
      if (line.size() < 2 || line.compare(line.size() - 2, 2, " .")) continue;  // cut short by a stop
      std::istringstream fields(line);
      string seq;
      int i;
      if (fields >> seq >> i) saved[{seq, i}] = line;
    }
  }
  FILE* f = fopen(out.c_str(), "a+");
  if (!f) return perror(out.c_str()), 1;
  if (fseek(f, -1, SEEK_END) == 0 && fgetc(f) != '\n') fputc('\n', f);
  fseek(f, 0, SEEK_END);
  std::mutex lock;
  auto last = std::chrono::steady_clock::now();
  for (const string& seq : split(seqs, ',')) {
    int used[6] = {0};
    bool ok = seq.size() == 8;
    for (char c : seq) ok = ok && c >= 'A' && c <= 'F' && ++used[c - 'A'] <= 4;
    if (!ok) return fprintf(stderr, "a sequence is 8 letters A to F, at most 4 of each: %s\n", seq.c_str()), 1;
    vector<Val> values(placements), seen(placements);
    vector<string> boards(placements);
    std::atomic<int> next(0);
    std::atomic<long> rejected(0);
    std::atomic<int> finished(0);
    auto work = [&]() {
      Solver solver(S, true, true, 2000000);
      for (int i; (i = next++) < placements;) {
        auto old = saved.find({seq, i});
        if (old != saved.end()) {
          std::istringstream fields(old->second);
          string name;
          int number;
          long redraws;
          fields >> name >> number >> redraws >> boards[i] >> values[i].w >> values[i].t >> seen[i].w >> seen[i].t;
          rejected += redraws;
          finished++;
          continue;
        }
        long redraws = 0;
        Rng rng(hashText(seq + " " + std::to_string(i)));
        for (;;) {
          Pos p = startPos(S);
          string board(16, '.');
          bool stuck = false;
          for (char ch : seq) {
            int k = ch - 'A';
            take(S, p, k);
            uint16_t m = legal(p, k);
            if (!m) {
              stuck = true;
              break;
            }
            int c = nthBit(m, rng.below(__builtin_popcount(m)));
            place(S, p, k, c);
            board[c] = ch;
          }
          if (stuck) {
            rejected++, redraws++;
            continue;
          }
          boards[i] = board;
          values[i] = solver.afterDraws(p, 0, target(S, p));
          refill(S, p, rng);
          seen[i] = solver.value(p, 0);
          std::lock_guard<std::mutex> g(lock);
          fprintf(f, "%s %d %ld %s %.6f %.6f %.6f %.6f .\n", seq.c_str(), i, redraws, board.c_str(), values[i].w, values[i].t,
                  seen[i].w, seen[i].t);
          fflush(f);
          finished++;
          auto now = std::chrono::steady_clock::now();
          if (now - last >= std::chrono::minutes(10)) {
            last = now;
            printf("%s: %d of %d placements done\n", seq.c_str(), int(finished), placements);
            fflush(stdout);
          }
          break;
        }
      }
    };
    vector<std::thread> threads;
    for (int w = 0; w < workers; w++) threads.emplace_back(work);
    for (auto& t : threads) t.join();
    summary(seq, values, seen, rejected);
  }
  fclose(f);
  return 0;
}
