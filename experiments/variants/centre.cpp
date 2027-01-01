// One stone a turn, six colours: can either player force the tie by taking centre squares? Also tests some rules for
// choosing which centre square and colour.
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
    int v = -solve(t,o,1,-beta,-al);
    if(v>best)best=v; if(best>=beta)break; }
  E&e=tt[h]; if(!(e.used&&e.a==a&&e.b==b)) e={a,b,-1,1,1};
  if(best<=a0) e.hi=min<int>(e.hi,best); else if(best>=beta) e.lo=max<int>(e.lo,best); else e.lo=e.hi=best;
  return best;
}

static const unsigned CEN=0x0660;
static unsigned blkc(uint16_t m){unsigned b=0;for(unsigned x=m;x;x&=x-1)b|=nb[__builtin_ctz(x)];return b;}
static vector<pair<St,unsigned>> one(const St&s,unsigned occ){vector<pair<St,unsigned>>o;bool fresh=false;for(int i=0;i<6;i++){if(!s.c[i]){if(fresh)continue;fresh=true;} else if(__builtin_popcount(occ)<DIFF)continue;
  for(unsigned m=0xffff&~occ&~blkc(s.c[i]);m;m&=m-1){St t=s;t.c[i]|=m&-m;o.push_back({t,occ|(m&-m)});}}return o;}
static bool opp(const St&s,unsigned occ,bool forAll);
// follower to move; does filling centres (every choice, or some choice) keep at least a tie?
static bool fol(const St&s,unsigned occ,bool forAll){
  if((occ&CEN)==CEN) return true;
  auto m=one(s,occ); vector<pair<St,unsigned>> c; for(auto&x:m) if((x.second&~occ)&CEN) c.push_back(x);
  if(c.empty()) return solve(s,occ,1,-1,1)>=0;
  for(auto&x:c){ bool r=opp(x.first,x.second,forAll); if(forAll&&!r)return false; if(!forAll&&r)return true; }
  return forAll;
}
static bool opp(const St&s,unsigned occ,bool forAll){
  if((occ&CEN)==CEN) return true;
  auto m=one(s,occ); if(m.empty()) return true;
  for(auto&x:m) if(!fol(x.first,x.second,forAll)) return false;
  return true;
}
static int RULE;
static int ncol(const St&s,int c){int k=0;for(int i=0;i<6;i++)k+=(s.c[i]&nb[c])!=0;return k;}
static double score(const St&s,unsigned occ,const pair<St,unsigned>&x){
  int cell=__builtin_ctz(x.second&~occ); double threat=ncol(s,cell); int mx=0,sum=0; for(unsigned e=CEN&~x.second;e;e&=e-1){int k=ncol(x.first,__builtin_ctz(e));mx=max(mx,k);sum+=k;}
  switch(RULE){ case 0: return threat; case 1: return -(mx*100+sum); case 2: return -(sum*100+mx); case 3: return threat*1000-(mx*100+sum); default: return -(mx*1000+sum*10)+threat; } }
static bool o2(const St&s,unsigned occ);
static bool f2(const St&s,unsigned occ){
  if((occ&CEN)==CEN) return true;
  vector<pair<St,unsigned>> c; for(auto&x:one(s,occ)) if((x.second&~occ)&CEN) c.push_back(x);
  if(c.empty()) return solve(s,occ,1,-1,1)>=0;
  double best=-1e18; for(auto&x:c)best=max(best,score(s,occ,x));
  for(auto&x:c) if(score(s,occ,x)==best && !o2(x.first,x.second)) return false;
  return true;
}
static bool o2(const St&s,unsigned occ){ if((occ&CEN)==CEN) return true; for(auto&x:one(s,occ)) if(!f2(x.first,x.second)) return false; return true; }
int main(){ N=4;K=6;TIE=1;CELLS=16;FULL=0xffff;
  for(int c=0;c<16;c++)for(int d=0;d<16;d++)if(c!=d&&abs(c/4-d/4)<=1&&abs(c%4-d%4)<=1)nb[c]|=1u<<d;
  for(int s=0;s<8;s++){for(int i=0;i<16;i++){int x=i%4,y=i/4;if(s&1)x=3-x;if(s&2)y=3-y;if(s&4)swap(x,y);perm[s][i]=y*4+x;}
    for(int h=0;h<2;h++)for(int b=0;b<256;b++){uint16_t m=0;for(int i=0;i<8;i++)if(b>>i&1)m|=1u<<perm[s][8*h+i];tab[s][h][b]=m;}}
  tt.assign(1<<24,E{0,0,0,0,0});
  for(int d:{0,6}){ DIFF=d; std::fill(tt.begin(),tt.end(),E{0,0,0,0,0});
    printf("%s\n",d?"first six different":"free colours");
    const char*nm[3]={"corner","edge","centre"}; int f[3]={0,1,5};
    for(int i=0;i<3;i++){St s={{0}};s.c[0]=1u<<f[i]; int v=-solve(s,1u<<f[i],1,-1,1); printf(" first %s: %s",nm[i],v>0?"P1 WIN":v<0?"P2 WIN":"TIE");fflush(stdout);} printf("\n");
    bool every=true,some=true; for(int i=0;i<3;i++){St s={{0}};s.c[0]=1u<<f[i]; every&=fol(s,1u<<f[i],true); some&=fol(s,1u<<f[i],false);} 
    printf(" second player takes centres: any choice %s, well-chosen %s\n",every?"holds":"FAILS",some?"holds":"FAILS");
    St s={{0}};s.c[0]=1u<<5; printf(" first player takes centres: any choice %s, well-chosen %s\n",opp(s,1u<<5,true)?"holds":"FAILS",opp(s,1u<<5,false)?"holds":"FAILS"); fflush(stdout);
    const char*rn[5]={"most threatened centre","colour that keeps the worst centre low","colour that keeps the total low","most threatened centre, then low worst","low worst, then most threatened"};
    for(RULE=0;RULE<5;RULE++){ bool ok=true; for(int c:{0,1,5}){St s={{0}};s.c[0]=1u<<c; ok&=f2(s,1u<<c);} printf("  rule, %s: %s\n",rn[RULE],ok?"holds":"fails");fflush(stdout);}
  }
}
