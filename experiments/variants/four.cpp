// Two stones a turn, four colours: the first player wins. Checks that the win is always available without adding a
// corner stone on the first two two-stone turns, and how often the third turn can finish at once.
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
static unsigned nb[16];
struct P{ uint16_t c[4]; unsigned occ() const {return c[0]|c[1]|c[2]|c[3];} };
static uint16_t perm8[8][16];
typedef uint64_t u64;
static u64 key(const P&p,int r){ u64 best=~0ULL; for(int s=0;s<8;s++){u64 k[4];for(int i=0;i<4;i++){unsigned v=0;for(unsigned m=p.c[i];m;m&=m-1)v|=1u<<perm8[s][__builtin_ctz(m)];k[i]=v;} sort(k,k+4); u64 a=k[0]|k[1]<<16|k[2]<<32|k[3]<<48; best=min(best,a);} return best*2+(r==1);}
static unordered_map<u64,bool> memo;
static unsigned blocked(uint16_t m){unsigned b=0;for(unsigned x=m;x;x&=x-1)b|=nb[__builtin_ctz(x)];return b;}
// can the player to move (r stones left this turn) win?
static bool win(const P&p,int r){
  unsigned empty=0xffff&~p.occ(); if(!empty) return false; // full board cannot occur as a win
  u64 k=key(p,r); auto it=memo.find(k); if(it!=memo.end()) return it->second;
  bool res=false;
  for(int i=0;i<4&&!res;i++){ unsigned m=empty&~blocked(p.c[i]); for(;m&&!res;m&=m-1){P q=p;q.c[i]|=m&-m; if(r==2){res=win(q,1);} else res=!win(q,2);} }
  memo[k]=res; return res;
}
static vector<P> turns(const P&p){ vector<P> out; unsigned empty=0xffff&~p.occ(); vector<u64> seen;
  for(int i=0;i<4;i++)for(unsigned m=empty&~blocked(p.c[i]);m;m&=m-1){P q=p;q.c[i]|=m&-m; unsigned e2=0xffff&~q.occ();
    for(int j=0;j<4;j++)for(unsigned m2=e2&~blocked(q.c[j]);m2;m2&=m2-1){P t=q;t.c[j]|=m2&-m2; u64 raw=(u64)t.c[0]|(u64)t.c[1]<<16|(u64)t.c[2]<<32|(u64)t.c[3]<<48; if(find(seen.begin(),seen.end(),raw)==seen.end()){seen.push_back(raw);out.push_back(t);}}}
  return out; }
static int live(const P&p){unsigned e=0xffff&~p.occ(),any=0;for(int i=0;i<4;i++)any|=e&~blocked(p.c[i]);return __builtin_popcount(any);}
static int pairs(const P&p){unsigned e=0xffff&~p.occ();int n=0;for(int i=0;i<4;i++)n+=__builtin_popcount(e&~blocked(p.c[i]));return n;}
static void init(){for(int c=0;c<16;c++)for(int d=0;d<16;d++)if(c!=d&&abs(c/4-d/4)<=1&&abs(c%4-d%4)<=1)nb[c]|=1u<<d;
 for(int s=0;s<8;s++)for(int i=0;i<16;i++){int x=i%4,y=i/4;if(s&1)x=3-x;if(s&2)y=3-y;if(s&4)swap(x,y);perm8[s][i]=y*4+x;}}
static string show(const P&p){string s;for(int i=0;i<16;i++){char ch='.';for(int k=0;k<4;k++)if(p.c[k]>>i&1)ch='A'+k;s+=ch;if(i%4==3&&i<15)s+='/';}return s;}
static unordered_map<u64,bool> pm[3];
static const unsigned corners=0x9009;
static bool stuck(const P&t){ return turns(t).empty(); }
// P2 just moved: can P1 still force the win, never adding a corner stone on turns 1..lim ?
static bool ok(const P&p,int lim,int v){
  u64 k=key(p,2); auto it=pm[v].find(k); if(it!=pm[v].end()) return it->second;
  int turn=(__builtin_popcount(p.occ())+1)/4+1; bool res=false;
  for(auto&t:turns(p)){ if(turn<=lim && ((t.occ()&~p.occ())&corners)) continue; if(win(t,2)) continue; bool all=true; for(auto&q:turns(t)) if(!ok(q,lim,v)){all=false;break;} if(all){res=true;break;} }
  return pm[v][k]=res; }
int main(){ init(); int firsts[3]={0,1,5}; const char*nm[3]={"corner","edge","centre"};
  for(int fi=0;fi<3;fi++){ printf("%s:",nm[fi]); for(int lim=1;lim<=2;lim++){ pm[lim].clear(); P s={{0}}; s.c[0]=1u<<firsts[fi]; bool all=true; for(auto&q:turns(s)) if(!ok(q,lim,lim)){all=false;break;} printf("  no corners on turns 1-%d: %s",lim,all?"always possible":"not always"); fflush(stdout);} printf("\n"); }
  // how often can turn 3 win at once
  mt19937 rng(3); int n=0,w=0; for(int g=0;g<3000;g++){ P p={{0}}; p.c[0]=1u<<firsts[g%3]; bool good=true; for(int turn=1;turn<=2&&good;turn++){ auto a=turns(p); p=a[rng()%a.size()]; vector<P>ws; for(auto&t:turns(p)) if(!win(t,2)) ws.push_back(t); if(ws.empty()){good=false;break;} p=ws[rng()%ws.size()]; }
    if(!good) continue; auto a=turns(p); p=a[rng()%a.size()]; bool any=false; for(auto&t:turns(p)) if(stuck(t)){any=true;break;} n++; w+=any; }
  printf("after two good turns, third turn can win at once: %d/%d\n",w,n);
}
