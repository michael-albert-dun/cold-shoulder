// Two stones a turn, six colours: checks the centre-square strategies with and without the "first six different" rule,
// and lists positions where the first player can only safely put one stone in the centre.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
using namespace std;
typedef uint64_t u64;
static int N, CELLS, K=6, TIE, SYM=8, DIFF=0;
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
  for(int i=0;i<K;i++){ if(!s.c[i]){ if(f2) continue; f2=true; } if(s.c[i] && __builtin_popcount(occ)<DIFF) continue; for(unsigned m=empty&~blk[i];m;m&=m-1){int c=__builtin_ctz(m); int rank=__builtin_popcount(empty&nb[c]&~blk[i]); for(int j=0;j<K;j++) if(s.c[j]&&j!=i) rank+=!(blk[j]>>c&1); mv[n++]={(int8_t)i,(int8_t)c,rank};} }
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
static const unsigned CEN=0x0660;
struct Turn{St s;unsigned occ;int ncen;};
static unsigned blkc(uint16_t m){unsigned b=0;for(unsigned x=m;x;x&=x-1)b|=nb[__builtin_ctz(x)];return b;}
static vector<pair<St,unsigned>> one(const St&s,unsigned occ){vector<pair<St,unsigned>>o;bool fresh=false;for(int i=0;i<6;i++){if(!s.c[i]){if(fresh)continue;fresh=true;} else if(__builtin_popcount(occ)<DIFF)continue;
  for(unsigned m=0xffff&~occ&~blkc(s.c[i]);m;m&=m-1){St t=s;t.c[i]|=m&-m;o.push_back({t,occ|(m&-m)});}}return o;}
static vector<Turn> turns(const St&s,unsigned occ){vector<Turn>r;for(auto&a:one(s,occ))for(auto&b:one(a.first,a.second))r.push_back({b.first,b.second,__builtin_popcount(b.second&~occ&CEN)});return r;}
// opponent to move; strat has had 'done' turns
static std::set<vector<unsigned>> ok[2];
static long bad[2], some[2];
// the strategy side is to move, having had 'done' turns (P1's opening stone counts as one)
static bool reply(const St&s,unsigned occ,int done,int side);
static bool mine(const St&s,unsigned occ,int done,int side){
  auto m=turns(s,occ); int need=0;for(auto&t:m)need=max(need,t.ncen); need=min(need,2);
  if(side==0&&need==2){ bool h=false; for(auto&t:m) if(t.ncen==2 && solve(t.s,t.occ,2,-1,1)<=0){h=true;break;} if(!h){need=1; some[0]++;} } // the exception
  bool any=false,all=true;
  for(auto&t:m){ if(t.ncen<need)continue; bool h=solve(t.s,t.occ,2,-1,1)<=0 && reply(t.s,t.occ,done+1,side); if(h)any=true; else all=false; if(any&&(!all||side==0))break; }
  if(!any) bad[side]++;
  else if(!all&&side==1) some[1]++;
  return any;
}
static bool reply(const St&s,unsigned occ,int done,int side){
  if(done >= (side==0?3:2)) return true;
  for(auto&o:turns(s,occ)) if(!mine(o.s,o.occ,done,side)) return false;
  return true;
}
static void checks(){ N=4;K=6;TIE=1;CELLS=16;FULL=0xffff;
  for(int c=0;c<0;c++)for(int d=0;d<16;d++)if(c!=d&&abs(c/4-d/4)<=1&&abs(c%4-d%4)<=1)nb[c]|=1u<<d;
  for(int s=0;s<0;s++){for(int i=0;i<16;i++){int x=i%4,y=i/4;if(s&1)x=3-x;if(s&2)y=3-y;if(s&4)swap(x,y);perm[s][i]=y*4+x;}
    for(int h=0;h<2;h++)for(int b=0;b<256;b++){uint16_t m=0;for(int i=0;i<8;i++)if(b>>i&1)m|=1u<<perm[s][8*h+i];tab[s][h][b]=m;}}
  tt.assign(1<<24,E{0,0,0,0,0});
  for(int d=6;d>=0;d-=6){ DIFF=d; std::fill(tt.begin(),tt.end(),E{0,0,0,0,0}); bad[0]=bad[1]=some[0]=some[1]=0;
    printf("%s\n",d?"first six different":"original rules");
    // second player: all first stones
    bool p2=true; for(int c:{0,1,5}){St s={{0}};s.c[0]=1u<<c; p2&=mine(s,1u<<c,0,1);} 
    printf(" second player fills centres: %s; positions where not every such turn works: %ld\n",p2?"works":"FAILS",some[1]); fflush(stdout);
    // first player: stone in centre, then two centres on the second turn
    bad[0]=some[0]=0; St s={{0}};s.c[0]=1u<<5; bool p1=reply(s,1u<<5,1,0);
    printf(" first player centre then two more centres: %s; positions needing the exception (only one centre stone): %ld\n",p1?"works":"FAILS",some[0]); fflush(stdout); }
}
static string show(const St&s){string o;for(int i=0;i<16;i++){char ch='.';for(int k=0;k<6;k++)if(s.c[k]>>i&1)ch='A'+k;o+=ch;if(i%4==3)o+='/';}return o;}
int main(){
  setvbuf(stdout,0,_IOLBF,0); N=4;K=6;TIE=1;CELLS=16;FULL=0xffff;DIFF=6;
  for(int c=0;c<16;c++)for(int d=0;d<16;d++)if(c!=d&&abs(c/4-d/4)<=1&&abs(c%4-d%4)<=1)nb[c]|=1u<<d;
  for(int s=0;s<8;s++){for(int i=0;i<16;i++){int x=i%4,y=i/4;if(s&1)x=3-x;if(s&2)y=3-y;if(s&4)swap(x,y);perm[s][i]=y*4+x;}
    for(int h=0;h<2;h++)for(int b=0;b<256;b++){uint16_t m=0;for(int i=0;i<8;i++)if(b>>i&1)m|=1u<<perm[s][8*h+i];tab[s][h][b]=m;}}
  tt.assign(1<<24,E{0,0,0,0,0});
  printf("first six different: positions where no two-centre turn holds (examples)\n");
  St s={{0}};s.c[0]=1u<<5; int shown=0; std::set<string> seen;
  for(auto&o:turns(s,1u<<5)){ auto m=turns(o.s,o.occ); int two=0,twoH=0; std::set<string>h1,h0;
    for(auto&t:m){bool h=solve(t.s,t.occ,2,-1,1)<=0; if(t.ncen==2){two++;twoH+=h;} if(h&&t.ncen==1)h1.insert(show(t.s)); if(h&&t.ncen==0)h0.insert(show(t.s));}
    if(two&&!twoH){ string k=show(o.s); printf("opp leaves %s centresFilledByOpp=%d two-centre turns=%d one-centre holding=%zu none=%zu  e.g. %s\n",k.c_str(),o.ncen,two,h1.size(),h0.size(),h1.empty()?"":h1.begin()->c_str()); if(++shown>=12)break; } }
  checks();
}
