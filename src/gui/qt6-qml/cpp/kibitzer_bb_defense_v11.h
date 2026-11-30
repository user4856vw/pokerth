// Narrow EXPERIMENTAL continuation candidate, derived from the fixed-grid
// independent short-stack study (run 46387398593). Minraise-only subset
// was selected after validation; requires a new prospective holdout.
// Keep the V10 fallback outside the tested geometry; do not broaden a
// risk-model veto, change raises, or replace the entire short-stack chart.
#pragma once
#include "kibitzer_consistency_v10.h"
#include <string_view>
namespace KibitzerV11 {
using KibitzerAutoplay::Action;
using KibitzerAutoplay::Decision;
struct BBInput{
    int a=-1,b=-1,bb=0,pot=0,committed=0,stack=0,price=0;
    int playersAlive=0,button=0,dealer=-1;
    bool comparable=false,sidePot=false,allIn=false,previousRaise=false;
    std::vector<KibitzerV9::Seat> opponents;
    std::vector<std::pair<int,int>> commitments;
    std::vector<KibitzerOpponent::Observation> history;
};
inline const char* eligibility(const BBInput& x){
    if(!x.comparable||x.sidePot||x.allIn||x.previousRaise)return "unsupported-model-context";
    const auto c=KibitzerPreflop::cards(x.a,x.b);
    if(c.hi!=14||!c.suited||(c.lo!=8&&c.lo!=9))return "outside-validated-hand-class";
    // Exactly the tested ten-seat BTN vs BB, with dead half-BB.
    if(x.playersAlive!=10||x.button!=3||x.dealer<=0||
       x.opponents.size()!=1||x.opponents.front().id!=x.dealer)return "outside-validated-position";
    if(x.bb<=0||x.bb%2||x.committed!=x.bb||x.price!=x.bb||
       2LL*x.pot!=7LL*x.bb||x.stack<=x.price)return "outside-validated-price";
    const auto& v=x.opponents.front();
    const long long depth=static_cast<long long>(x.committed)+x.stack;
    // The prospective confirmation also samples half-BB steps.
    // 6..10 inclusive corresponds to the observed missing-call interval,
    // not a claim about a new optimal stack cutoff. Equal starting stacks
    // are the benchmark's scope; do not silently extrapolate asymmetry.
    if(depth<6LL*x.bb||depth>10LL*x.bb||
       2*depth%x.bb!=0||v.committed!=2LL*x.bb||v.stack<=0||
       static_cast<long long>(v.committed)+v.stack!=depth)
        return "outside-validated-stack-geometry";
    std::set<int> seen;int deadSmallBlind=0;long long total=0;
    for(auto [id,set]:x.commitments){
        if(!seen.insert(id).second||set<0)return "invalid-ledger";
        total+=set;
        if(id==0){if(set!=x.bb)return "invalid-ledger";}
        else if(id==x.dealer){if(set!=2LL*x.bb)return "invalid-ledger";}
        else if(set==x.bb/2)++deadSmallBlind;
        else if(set!=0)return "invalid-ledger";
    }
    if(!seen.count(0)||!seen.count(x.dealer)||deadSmallBlind!=1||
       total!=x.pot)return "invalid-ledger";
    // One ordinary public price increase, not a call/reraise war.
    int aggressive=0;
    for(const auto& o:x.history){
        if(o.street!=0)return "unexpected-street";
        if(o.action==3||o.action==6)return "unexpected-continuation";
        if(KibitzerOpponent::aggression(o)){
            if(o.seat!=x.dealer||o.action!=5||o.highestBefore!=x.bb||
               o.committedBefore!=0||o.paid!=2LL*x.bb||o.stackBefore!=depth||
               o.potBefore!=3LL*x.bb/2)return "unexpected-opening-history";
            ++aggressive;
        }else if(o.action!=1)return "unexpected-opening-history";
    }
    return aggressive==1?"eligible":"missing-or-multiple-open";
}
inline Decision apply(Decision d,Decision legacy,Decision v7,const BBInput& x){
    // Only the inherited chart's missed participation. Preserve later
    // V8/V9 vetoes of an otherwise recommended call.
    if(d.action==Action::Fold&&legacy.action==Action::Fold&&v7.action==Action::Fold&&
       std::string_view(eligibility(x))=="eligible")
        return {Action::Call,x.price,true,"v11-experimental-bb-a8s-a9s-minraise"};
    return d;
}
} // namespace KibitzerV11
