// Frozen synthetic response models from SM-001/002; native hand evaluator.
// Retain ranks +2 in the original five-card classification.
#include "handevaluator.h"
#include <algorithm>
#include <random>
#include <vector>
#include <array>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <string>
using namespace std;
using H=array<int,2>;using B=array<int,3>;
int card(string s){return string("23456789TJQKA").find(s[0])+13*string("dhsc").find(s[1]);}
uint64_t mask(H h){return (1ULL<<h[0])|(1ULL<<h[1]);}
int crank(int c){return c%13;}
int straight(int m){for(int h=12;h>=4;--h)if((m&(31<<(h-4)))==(31<<(h-4)))return h+2;return (m&0x100f)==0x100f?5:0;}
unsigned val(H h,B b,int t=-1,int r=-1){int c[7]={h[0],h[1],b[0],b[1],b[2],t,r};return HandEvaluator::value(c,5+(t>=0)+(r>=0));}
int cat(H h,B b){return val(h,b)>>20;}
int pairrank(H h,B b){return ((val(h,b)>>16)&15)+2;}
bool fd(H h,B b){int s[4]={};for(int c:{h[0],h[1],b[0],b[1],b[2]})s[c/13]++;return *max_element(s,s+4)==4;}
bool sd(H h,B b){int m=0;for(int c:{h[0],h[1],b[0],b[1],b[2]})m|=1<<crank(c);if(straight(m))return false;for(int r=0;r<13;r++)if(!(m&(1<<r))&&straight(m|(1<<r)))return true;return false;}
double base(H h,int profile){int a=max(crank(h[0]),crank(h[1])),b=min(crank(h[0]),crank(h[1]));bool s=h[0]/13==h[1]/13;char l=string("23456789TJQKA")[b];if(profile==0)return 1;if(a==b)return a>=9?.25:1;if(a==12&&b>=10)return .25;string z;if(s){switch(a){case 12:z="23456789TJ";break;case 11:z="23456789TJQ";break;case 10:z="56789TJ";break;case 9:z="789T";break;case 8:z="789";break;case 7:z="678";break;case 6:z="567";break;case 5:z="56";break;case 4:z="45";break;case 3:z="34";break;case 2:z="3";break;}}else{switch(a){case 12:z="23456789TJ";break;case 11:z="89TJQ";break;case 10:z="89TJ";break;case 9:z="89T";break;case 8:z="9";break;case 7:z="8";break;}}if(z.find(l)==string::npos)return 0;return a==12&&profile==2?2:a==12&&profile==3?.25:1;}
double bet(H h,B b){int k=cat(h,b);if(k>=2)return 1;if(k==1)return pairrank(h,b)>=crank(b[0])+2?.9:.45;return fd(h,b)||sd(h,b)?.5:.10;}
struct Dist{vector<H> hs;discrete_distribution<int> d;Dist(H hero,B b,int profile,int bettor){vector<double>w;uint64_t used=mask(hero);for(int c:b)used|=1ULL<<c;for(int i=0;i<52;i++)for(int j=i+1;j<52;j++){H h{i,j};if(mask(h)&used)continue;double l=bettor?bet(h,b):1;if(bettor==2){int k=cat(h,b);l=k>=2?1:k==1&&pairrank(h,b)==14?.15:fd(h,b)||sd(h,b)?.10:.01;}double p=base(h,profile)*l;if(p>0){hs.push_back(h);w.push_back(p);}}d=discrete_distribution<int>(w.begin(),w.end());}H draw(mt19937&g){return hs[d(g)];}};
double share(unsigned hero,const vector<unsigned>&other){int ties=1;for(auto v:other){if(v>hero)return 0;ties+=(v==hero);}return 1.0/ties;}
int next(mt19937&g,uint64_t &u){uniform_int_distribution<int>d(0,51);int c;do{c=d(g);}while(u&(1ULL<<c));u|=1ULL<<c;return c;}
struct Stat{double s=0;int n=0;void add(double x){s+=x;n++;}double mean(){return s/n;}};
void sm1(H hero,B b,int profile,int n,int N){mt19937 g(12082026);Dist btr(hero,b,profile,1),other(hero,b,profile,0);uint64_t known=mask(hero);for(int c:b)known|=1ULL<<c;Stat eq,flop,hit[2],lead[2],fin[2];for(int j=0;j<N;j++){vector<H> vs;uint64_t u;do{vs.clear();u=known;for(int i=0;i<n;i++){H h=i?other.draw(g):btr.draw(g);if(mask(h)&u)break;vs.push_back(h);u|=mask(h);}}while((int)vs.size()!=n);int t=next(g,u),r=next(g,u);vector<unsigned> vf,vt,vr;for(auto h:vs){vf.push_back(val(h,b));vt.push_back(val(h,b,t));vr.push_back(val(h,b,t,r));}double x=share(val(hero,b,t,r),vr);eq.add(x);flop.add(share(val(hero,b),vf));for(int i=0;i<2;i++){bool h=crank(t)==crank(hero[i]);hit[i].add(h);if(h){lead[i].add(share(val(hero,b,t),vt));fin[i].add(x);}}}cout<<"SM1,"<<profile<<','<<n<<','<<crank(hero[0])<<','<<crank(hero[1])<<','<<eq.mean()<<','<<flop.mean();for(int i=0;i<2;i++)cout<<','<<hit[i].mean()<<','<<lead[i].mean()<<','<<fin[i].mean();cout<<'\n';}
void sm2(H hero,B b,int profile,int response,int N,int strong=0){mt19937 g(8202612);Dist btr(hero,b,profile,strong?2:1),oth(hero,b,profile,0);uint64_t known=mask(hero);for(int c:b)known|=1ULL<<c;Stat ce,re,ds,dc;uniform_real_distribution<double> un(0,1);for(int j=0;j<N;j++){H v,w;uint64_t u;do{v=btr.draw(g);w=oth.draw(g);}while(mask(v)&mask(w));u=known|mask(v)|mask(w);int t=next(g,u),r=next(g,u);auto h=val(hero,b,t,r),a=val(v,b,t,r),z=val(w,b,t,r);int k=cat(w,b);bool top=k==1&&pairrank(w,b)>=14;bool draw=fd(w,b)||sd(w,b);int tier=k>=2?4:top?3:draw?2:k==1?1:0;double pcall[]={.10,.70,.90,.98,1};double pr1[]={.02,.18,.60,.90,1},pr2[]={.05,.50,.82,.96,1},pr3[]={.01,.07,.30,.75,1};double* pr=response==1?pr2:response==2?pr3:pr1;double x=un(g);bool c=x<pcall[tier],q=x<pr[tier];int three=response==3&&cat(v,b)>=2?1:0;double ec=share(h,c?vector<unsigned>{a,z}:vector<unsigned>{a}),er=share(h,q?vector<unsigned>{a,z}:vector<unsigned>{a});double ic=ec*(2+c)-1,ir=er*(4+2*q+three*(2+q))-(2+three);ce.add(ec);re.add(er);dc.add(ir-ic);ds.add(er-ec);}cout<<"SM2,"<<profile+10*strong<<','<<response<<','<<ce.mean()<<','<<re.mean()<<','<<ds.mean()<<','<<dc.mean()<<'\n';}
int main(){HandEvaluator::init();cout<<setprecision(9);B b{card("Tc"),card("7d"),card("4h")};for(int p=0;p<4;p++)for(int n:{1,3})for(auto h:{H{card("Ks"),card("Qc")},H{card("As"),card("Kc")}})sm1(h,b,p,n,400000);B b2{card("Ad"),card("Tc"),card("3d")};for(int p:{1,2})for(int r=0;r<4;r++)sm2(H{card("As"),card("Kc")},b2,p,r,400000);for(int r=0;r<4;r++)sm2(H{card("As"),card("Kc")},b2,1,r,400000,1);}
