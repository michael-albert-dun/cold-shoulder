// Exact solver for the "two stones" variant: a perfect-information game on an n x n board with K colours. The first
// player places one stone; after that each turn is two stones, of any colours, no colour ever adjacent to itself (king
// moves). A player who cannot place a stone loses.
//
//   two n K tie [symmetries]
//
// tie = 1: filling the board is a tie (even part way through a turn). tie = 0: whoever is left with only part of a turn
// loses. symmetries = 1 switches off the board symmetries, as a check (default 8). n is 3 or 4, K at most 6.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace std;
typedef uint64_t u64;
static int N, CELLS, K=6, TIE, SYM=8;
static unsigned nb[16], FULL; static int perm[8][16]; static uint16_t tab[8][2][256];
struct St { uint16_t c[6]; };
struct E { u64 a; uint32_t b; int8_t lo, hi, used; };
static vector<E> tt; static u64 nodes;
static u64 mix(u64 x){x^=x>>31;x*=0x7fb5d329728ea185ULL;x^=x>>27;x*=0x81dadef4bc2dd44dULL;return x^(x>>33);}
static void key(const St&s,u64&a,uint32_t&b){
  uint16_t best[6]={0},cur[6]; 
  for(int y=0;y<SYM;y++){ for(int i=0;i<K;i++){uint16_t v=tab[y][0][s.c[i]&255]|tab[y][1][s.c[i]>>8]; int j=i; while(j&&cur[j-1]<v){cur[j]=cur[j-1];j--;} cur[j]=v;}
    if(!y||lexicographical_compare(cur,cur+K,best,best+K)) memcpy(best,cur,sizeof best); }
  a=(u64)best[0]|(u64)best[1]<<16|(u64)best[2]<<32|(u64)best[3]<<48; b=best[4]|(uint32_t)best[5]<<16;
}
// value for the player whose turn it is; r = stones still to place this turn
static int solve(const St&s,unsigned occ,int r,int alpha,int beta){
  unsigned empty=FULL&~occ;
  if(!empty) return TIE ? 0 : -1;
  u64 a; uint32_t b; key(s,a,b);
  size_t h=mix(a^mix(b+1))&(tt.size()-1);
  int lo=-1,hi=1; { E&e=tt[h]; if(e.used&&e.a==a&&e.b==b){lo=e.lo;hi=e.hi; if(lo>=beta)return lo; if(hi<=alpha)return hi; if(lo==hi)return lo; alpha=max(alpha,lo); beta=min(beta,hi);} }
  nodes++;
  struct M{int8_t col,cell; int rank;} mv[96]; int n=0; bool fresh=false; unsigned blk[6];
  for(int i=0;i<K;i++){ if(!s.c[i]){ if(fresh) continue; fresh=true; } unsigned bl=0; for(unsigned m=s.c[i];m;m&=m-1) bl|=nb[__builtin_ctz(m)]; blk[i]=bl; }
  // how many (colour, cell) pairs each move removes: try the most restrictive first
  bool f2=false;
  for(int i=0;i<K;i++){ if(!s.c[i]){ if(f2) continue; f2=true; } for(unsigned m=empty&~blk[i];m;m&=m-1){int c=__builtin_ctz(m); int rank=__builtin_popcount(empty&nb[c]&~blk[i]); for(int j=0;j<K;j++) if(s.c[j]&&j!=i) rank+=!(blk[j]>>c&1); mv[n++]={(int8_t)i,(int8_t)c,rank};} }
  if(!n) return -1;
  stable_sort(mv,mv+n,[](const M&x,const M&y){return x.rank>y.rank;});
  int best=-1,a0=alpha;
  for(int i=0;i<n;i++){ St t=s; t.c[mv[i].col]|=1u<<mv[i].cell; unsigned o=occ|1u<<mv[i].cell; int al=max(alpha,best);
    int v = r==2 ? solve(t,o,1,al,beta) : -solve(t,o,2,-beta,-al);
    if(v>best)best=v; if(best>=beta)break; }
  E&e=tt[h]; if(!(e.used&&e.a==a&&e.b==b)) e={a,b,-1,1,1};
  if(best<=a0) e.hi=min<int>(e.hi,best); else if(best>=beta) e.lo=max<int>(e.lo,best); else e.lo=e.hi=best;
  return best;
}
int main(int argc,char**argv){
  if(argc<4){fprintf(stderr,"usage: two n colours tie(0|1) [symmetries]\n");return 1;}
  N=atoi(argv[1]); K=atoi(argv[2]); TIE=atoi(argv[3]); if(argc>4) SYM=atoi(argv[4]); CELLS=N*N; FULL=(1u<<CELLS)-1;
  for(int c=0;c<CELLS;c++)for(int d=0;d<CELLS;d++)if(c!=d&&abs(c/N-d/N)<=1&&abs(c%N-d%N)<=1)nb[c]|=1u<<d;
  for(int s=0;s<8;s++){for(int i=0;i<CELLS;i++){int x=i%N,y=i/N;if(s&1)x=N-1-x;if(s&2)y=N-1-y;if(s&4)swap(x,y);perm[s][i]=y*N+x;}
    for(int h=0;h<2;h++)for(int b=0;b<256;b++){uint16_t m=0;for(int i=0;i<8;i++)if((b>>i&1)&&8*h+i<CELLS)m|=1u<<perm[s][8*h+i];tab[s][h][b]=m;}}
  tt.assign(1<<24,E{0,0,0,0,0});
  auto t0=chrono::steady_clock::now();
  printf("n=%d K=%d full-board=%s sym=%d:",N,K,TIE?"tie":"loss",SYM);
  vector<int> firsts = N==4? vector<int>{0,1,5} : vector<int>{0,1,4};
  for(int c:firsts){ St s={{0}}; s.c[0]=1u<<c; int v=-solve(s,1u<<c,2,-1,1); printf("  first at cell %d: %s",c,v>0?"WIN":v<0?"LOSS":"TIE"); fflush(stdout); }
  printf("  (%llu nodes, %.1fs)\n",(unsigned long long)nodes,chrono::duration<double>(chrono::steady_clock::now()-t0).count());
}
