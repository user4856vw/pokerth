#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
// Research-only public input. No live table, concealed information,
// RNG, opponent identity/model, or prior private data.
namespace B4A {
struct Public {
    int a,b,bb,pot,heroSet,bbSet,heroCash,bbCash,price,minRaise,maxRaise;
    int livePlayers,tablePlayers,street,priorActions;
    bool heroSB,onlyBB,heroRaised,opponentAllIn,baselineFold;
};
// Match the canonical grid order, invariant under suit permutations.
constexpr int handClass(int a,int b){
    if(a<0||a>=52||b<0||b>=52||a==b)return -1;
    const int hi=std::max(a%13,b%13),lo=std::min(a%13,b%13);
    return hi*hi+(hi==lo?2*hi:2*lo+(a/13!=b/13));
}
inline int raiseAmount(const Public& x,const std::array<int,169>& cap){
    // Full even blinds and actual HU, before either player acts.
    // Even BB makes the called pot even; no odd-chip uncertainty.
    if(!x.baselineFold||!x.heroSB||!x.onlyBB||x.heroRaised||x.opponentAllIn||
       x.street!=0||x.priorActions!=0||x.livePlayers!=2||x.tablePlayers!=2||
       x.bb<=0||x.bb%2||x.heroSet!=x.bb/2||x.bbSet!=x.bb||
       int64_t(x.pot)!=int64_t(x.heroSet)+x.bbSet||x.heroCash<=0||x.bbCash<=0||
       x.price!=x.bb-x.heroSet||x.minRaise<=0||x.maxRaise<x.minRaise||
       x.maxRaise!=x.heroCash||
       x.minRaise!=std::min<int64_t>(x.heroCash,int64_t(x.price)+x.bb))return 0;
    const int cls=handClass(x.a,x.b);if(cls<0||cap[cls]<4||cap[cls]>80)return 0;
    const int64_t S=std::min<int64_t>(x.heroCash,int64_t(x.bbCash)+x.bbSet-x.heroSet);
    if(S<=x.price||8*S>int64_t(cap[cls])*x.bb)return 0;
    // If effective cover is smaller than the legal minimum, the
    // unmatched excess is refunded at settlement.
    const int64_t paid=std::max<int64_t>(S,x.minRaise);
    return paid<=x.maxRaise?int(paid):0;
}
}
