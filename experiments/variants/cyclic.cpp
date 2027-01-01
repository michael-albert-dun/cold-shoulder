// Pick one of a pool, topped up from the fixed cycle ABC..ABC.. (four of each colour). 4x4, perfect information.
//
//   cyclic colours pool [symmetries]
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
static unsigned nb[16]; static uint16_t tab[8][2][256]; static int K,M,SYM=8,LEN;
struct St{uint16_t c[6];};
struct E{u64 k; int8_t lo,hi;}; static vector<E> tt; static u64 nodes;
static u64 mix(u64 x){x^=x>>31;x*=0x7fb5d329728ea185ULL;x^=x>>27;x*=0x81dadef4bc2dd44dULL;return x^(x>>33);}
static u64 key(const St&s){ u64 best=~0ULL; for(int y=0;y<SYM;y++){u64 p0=0,p1=0,p2=0; uint16_t v[6]; for(int i=0;i<6;i++)v[i]=tab[y][0][s.c[i]&255]|tab[y][1][s.c[i]>>8];
    // three bit planes of (colour+1) per cell
    p0=v[0]|v[2]|v[4]; p1=v[1]|v[2]|v[5]; p2=v[3]|v[4]|v[5]; best=min(best,p0|p1<<16|p2<<32);} return best; }
static int solve(const St&s,unsigned occ,int n,int alpha,int beta){
  if(occ==0xffff) return 0;
  u64 k=key(s); size_t h=mix(k)&(tt.size()-1); int lo=-1,hi=1;
  {E&e=tt[h]; if(e.k==k){lo=e.lo;hi=e.hi; if(lo>=beta)return lo; if(hi<=alpha)return hi; if(lo==hi)return lo; alpha=max(alpha,lo);beta=min(beta,hi);}}
  nodes++;
  int drawn=min(LEN,n+M); unsigned empty=0xffff&~occ;
  struct Mv{int8_t col,cell;int rank;} mv[96]; int m=0; unsigned blk[6]; int avail[6];
  for(int i=0;i<K;i++){int d=drawn/K+(i<drawn%K); avail[i]=d-__builtin_popcount(s.c[i]); unsigned b=0;for(unsigned x=s.c[i];x;x&=x-1)b|=nb[__builtin_ctz(x)];blk[i]=b;}
  for(int i=0;i<K;i++) if(avail[i]>0) for(unsigned x=empty&~blk[i];x;x&=x-1){int c=__builtin_ctz(x); int rank=__builtin_popcount(empty&nb[c]&~blk[i]); for(int j=0;j<K;j++) if(j!=i) rank+=!(blk[j]>>c&1); mv[m++]={(int8_t)i,(int8_t)c,rank};}
  if(!m) return -1;
  sort(mv,mv+m,[](const Mv&a,const Mv&b){return a.rank>b.rank;});
  int best=-1,a0=alpha;
  for(int i=0;i<m;i++){St t=s;t.c[mv[i].col]|=1u<<mv[i].cell; int v=-solve(t,occ|1u<<mv[i].cell,n+1,-beta,-max(alpha,best)); if(v>best)best=v; if(best>=beta)break;}
  E&e=tt[h]; if(e.k!=k) e={k,-1,1}; if(best<=a0) e.hi=min<int>(e.hi,best); else if(best>=beta) e.lo=max<int>(e.lo,best); else e.lo=e.hi=best;
  return best;
}
int main(int argc,char**argv){
  if(argc<3){fprintf(stderr,"usage: cyclic colours pool [symmetries]\n");return 1;}
  K=atoi(argv[1]);M=atoi(argv[2]); if(argc>3)SYM=atoi(argv[3]); LEN=4*K;
  for(int c=0;c<16;c++)for(int d=0;d<16;d++)if(c!=d&&abs(c/4-d/4)<=1&&abs(c%4-d%4)<=1)nb[c]|=1u<<d;
  for(int s=0;s<8;s++)for(int h=0;h<2;h++)for(int b=0;b<256;b++){uint16_t m=0;for(int i=0;i<8;i++)if(b>>i&1){int c=8*h+i,x=c%4,y=c/4;if(s&1)x=3-x;if(s&2)y=3-y;if(s&4)swap(x,y);m|=1u<<(y*4+x);}tab[s][h][b]=m;}
  tt.assign(1<<25,E{~0ULL,-1,1});
  auto t0=chrono::steady_clock::now(); printf("K=%d pick %d:",K,M);
  const char*nm[3]={"corner","edge","centre"};int f[3]={0,1,5};
  for(int q=0;q<3;q++){printf("  %s",nm[q]); for(int col=0;col<min(M,K);col++){St s={{0}};s.c[col]=1u<<f[q]; int v=-solve(s,1u<<f[q],1,-1,1); printf(" %c=%s",'A'+col,v>0?"P1":v<0?"P2":"tie");fflush(stdout);} }
  printf("   (%.1fs, %llu nodes)\n",chrono::duration<double>(chrono::steady_clock::now()-t0).count(),(unsigned long long)nodes);
}
