// How much does the first move matter when the whole colour sequence is known to both players?
// Each job is a random sequence of 16 colours (6 colours, at most 4 of each, uniform over such sequences), solved
// exactly after each of the three first moves (corner, edge, interior). Job i depends only on i, so runs can be
// stopped and resumed.
//
//   first run <jobs> <workers> <file>
//   first report <file>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>
using namespace std;
typedef uint64_t u64;
static int nb[16], symlo[8][256], symhi[8][256]; static thread_local int seq[16]; static thread_local unsigned later[17];
struct E{u64 a,b; int8_t lo,hi;};
static thread_local vector<E> tt;
struct P{unsigned empty, blk[6];};
static u64 mix(u64 x){x^=x>>31;x*=0x7fb5d329728ea185ULL;x^=x>>27;x*=0x81dadef4bc2dd44dULL;x^=x>>33;return x;}
// value for the player to move: +1 win, 0 tie, -1 loss
int solve(const P&p,int d,int alpha,int beta){
  if(d==16) return 0;
  int k=seq[d]; unsigned open=p.empty&~p.blk[k];
  if(!open) return -1;
  if(d==15) return 0;
  int ns=d<10?8:1; u64 h1=~0ULL,h2=~0ULL;
  for(int s=0;s<ns;s++){
    auto im=[&](unsigned m){return (u64)(symlo[s][m&255]|symhi[s][m>>8]);};
    u64 a=im(p.empty),b=0; int sh=16;
    for(int c=0;c<6;c++){u64 v=(later[d]>>c&1)?im(p.empty&p.blk[c]):0; if(c<3){a|=v<<sh; sh+=16;} else b|=v<<(16*(c-3));}
    if(a<h1||(a==h1&&b<h2)){h1=a;h2=b;}
  }
  E&e=tt[mix(h1^mix(h2))&(tt.size()-1)];
  int lo=-1,hi=1;
  if(e.a==h1&&e.b==h2){lo=e.lo;hi=e.hi; if(lo>=beta) return lo; if(hi<=alpha) return hi; if(lo==hi) return lo; alpha=max(alpha,lo); beta=min(beta,hi);}
  // try moves that leave the opponent's next colour the fewest places
  int cells[16],rank[16],n=0; int k2=seq[d+1];
  for(unsigned m=open;m;m&=m-1){int c=__builtin_ctz(m); unsigned o=p.empty&~(1u<<c)&~p.blk[k2]; if(k2==k) o&=~nb[c];
    int r=__builtin_popcount(o)*32-__builtin_popcount(open&nb[c]); if(!o) return 1;
    int i=n++; while(i&&rank[i-1]>r){rank[i]=rank[i-1];cells[i]=cells[i-1];i--;} rank[i]=r;cells[i]=c;}
  int best=-1, a0=alpha;
  for(int i=0;i<n;i++){P q=p; int c=cells[i]; q.empty^=1u<<c; q.blk[k]|=nb[c];
    int v=-solve(q,d+1,-beta,-max(alpha,best)); if(v>best)best=v; if(best>=beta)break;}
  if(!(e.a==h1&&e.b==h2)){e.a=h1;e.b=h2;e.lo=-1;e.hi=1;}
  if(best<=a0) e.hi=min<int>(e.hi,best); else if(best>=beta) e.lo=max<int>(e.lo,best); else e.lo=e.hi=best;
  return best;
}
struct Row { long id; int v[3]; };

static vector<Row> load(const char *path) {
  vector<Row> rows;
  set<long> seen;
  FILE *f = fopen(path, "r");
  if (!f) return rows;
  char line[128];
  while (fgets(line, sizeof line, f)) {
    Row r;
    char s[32], end;
    // only complete lines count, so a run killed mid-write is simply redone
    if (sscanf(line, "%ld %16s %d %d %d%c", &r.id, s, &r.v[0], &r.v[1], &r.v[2], &end) == 6 && end == '\n' &&
        seen.insert(r.id).second)
      rows.push_back(r);
  }
  fclose(f);
  return rows;
}

static void report(const char *path) {
  vector<Row> rows = load(path);
  double n = rows.size();
  if (!n) { puts("no results"); return; }
  auto pct = [&](long c) { return 100.0 * c / n; };
  long same[3] = {0}, best[3] = {0}, per[3][3] = {{0}}, top[3] = {0}, only[3] = {0};
  map<array<int, 3>, long> patterns;
  for (const Row &r : rows) {
    int hi = max({r.v[0], r.v[1], r.v[2]}), lo = min({r.v[0], r.v[1], r.v[2]});
    best[hi + 1]++;
    if (hi == lo) same[hi + 1]++;
    for (int i = 0; i < 3; i++) {
      per[i][r.v[i] + 1]++;
      if (r.v[i] == hi) {
        top[i]++;
        if (r.v[(i + 1) % 3] < hi && r.v[(i + 2) % 3] < hi) only[i]++;
      }
    }
    patterns[{r.v[0], r.v[1], r.v[2]}]++;
  }
  printf("%.0f sequences (standard error at most %.2f points)\n", n, 50.0 / sqrt(n));
  printf("first player, best first move:  win %.2f%%  tie %.2f%%  loss %.2f%%\n", pct(best[2]), pct(best[1]), pct(best[0]));
  printf("first move makes no difference: %.2f%%  (always win %.2f, always tie %.2f, always loss %.2f)\n",
         pct(same[0] + same[1] + same[2]), pct(same[2]), pct(same[1]), pct(same[0]));
  const char *name[3] = {"corner", "edge", "interior"};
  printf("\n%-10s %7s %7s %7s %9s %11s\n", "opening", "win%", "tie%", "loss%", "is best%", "only best%");
  for (int i = 0; i < 3; i++)
    printf("%-10s %7.2f %7.2f %7.2f %9.2f %11.2f\n", name[i], pct(per[i][2]), pct(per[i][1]), pct(per[i][0]), pct(top[i]), pct(only[i]));
  printf("\noutcome after corner, edge, interior:\n");
  for (auto &p : patterns) {
    for (int v : p.first) printf("  %c", "LTW"[v + 1]);
    printf("  %6.2f%%\n", pct(p.second));
  }
}

int main(int argc, char **argv) {
  if (argc == 3 && !strcmp(argv[1], "report")) { report(argv[2]); return 0; }
  if (argc != 5 || strcmp(argv[1], "run")) {
    fprintf(stderr, "usage: %s run <jobs> <workers> <file> | report <file>\n", argv[0]);
    return 1;
  }
  long jobs = atol(argv[2]);
  int workers = atoi(argv[3]);
  const char *path = argv[4];
  if (jobs < 1 || workers < 1) { fprintf(stderr, "jobs and workers must be positive\n"); return 1; }

  for (int c = 0; c < 16; c++)
    for (int d = 0; d < 16; d++)
      if (max(abs(c % 4 - d % 4), abs(c / 4 - d / 4)) == 1) nb[c] |= 1 << d;
  for (int s = 0; s < 8; s++)
    for (int i = 0; i < 16; i++) {
      int x = i % 4, y = i / 4;
      if (s & 1) x = 3 - x;
      if (s & 2) y = 3 - y;
      if (s & 4) swap(x, y);
      int j = y * 4 + x;
      for (int b = 0; b < 256; b++) {
        if (i < 8 && (b >> i & 1)) symlo[s][b] |= 1 << j;
        if (i >= 8 && (b >> (i - 8) & 1)) symhi[s][b] |= 1 << j;
      }
    }

  set<long> done;
  for (const Row &r : load(path))
    if (r.id < jobs) done.insert(r.id);
  vector<long> todo;
  for (long i = 0; i < jobs; i++)
    if (!done.count(i)) todo.push_back(i);
  printf("%zu sequences already saved, %zu to do, %d workers\n", done.size(), todo.size(), workers);
  fflush(stdout);
  FILE *out = fopen(path, "a+");
  if (!out) { perror(path); return 1; }
  // close off any partial line left by an interrupted run
  if (fseek(out, -1, SEEK_END) == 0 && fgetc(out) != '\n') { fseek(out, 0, SEEK_END); fputc('\n', out); }
  fseek(out, 0, SEEK_END);

  atomic<size_t> next{0}, finished{0};
  mutex lock;
  auto work = [&] {
    tt.assign(1 << 21, E{0, 0, 0, 0});
    for (;;) {
      size_t t = next++;
      if (t >= todo.size()) break;
      long id = todo[t];
      mt19937_64 rng(mix(id + 0x9e3779b97f4a7c15ULL));
      for (;;) {
        int cnt[6] = {0};
        bool ok = true;
        for (int i = 0; i < 16; i++) {
          seq[i] = rng() % 6;
          if (++cnt[seq[i]] > 4) ok = false;
        }
        if (ok) break;
      }
      later[16] = 0;
      for (int d = 15; d >= 0; d--) later[d] = later[d + 1] | 1u << seq[d];
      fill(tt.begin(), tt.end(), E{0, 0, 0, 0});
      char name[17] = {0};
      for (int i = 0; i < 16; i++) name[i] = 'A' + seq[i];
      int v[3], i = 0;
      for (int c : {0, 1, 5}) {
        P q{0xFFFF, {0}};
        q.empty ^= 1u << c;
        q.blk[seq[0]] |= nb[c];
        v[i++] = -solve(q, 1, -1, 1);
      }
      lock_guard<mutex> hold(lock);
      fprintf(out, "%ld %s %d %d %d\n", id, name, v[0], v[1], v[2]);
      fflush(out);
      finished++;
    }
  };
  vector<thread> pool;
  for (int w = 0; w < workers; w++) pool.emplace_back(work);
  auto start = chrono::steady_clock::now(), last = start;
  while (finished < todo.size()) {
    this_thread::sleep_for(chrono::milliseconds(500));
    auto now = chrono::steady_clock::now();
    if (now - last >= chrono::minutes(10)) {
      last = now;
      double secs = chrono::duration<double>(now - start).count();
      size_t f = finished;
      printf("%zu of %zu done, about %.0f min left\n", f, todo.size(), f ? secs / f * (todo.size() - f) / 60 : 0);
      fflush(stdout);
    }
  }
  for (auto &t : pool) t.join();
  fclose(out);
  printf("\n");
  report(path);
  return 0;
}
