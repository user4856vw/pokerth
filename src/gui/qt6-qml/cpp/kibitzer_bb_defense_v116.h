// Expanded A8s/A9s BB defence, prospective holdout 46987267672.
// Only the exact validated geometry, not an interpolation or ICM policy.
#pragma once
#include "kibitzer_fourbet_v115.h"
namespace KibitzerV116 {
using KibitzerAutoplay::Action;
using KibitzerAutoplay::Decision;
using Input=KibitzerV11::BBInput;
inline const char* eligibility(const Input& x){
    if(!x.comparable||x.sidePot||x.allIn||x.previousRaise)return "unsupported-model-context";
    if(!KibitzerBoard::card(x.a)||!KibitzerBoard::card(x.b)||x.a==x.b)return "invalid-cards";
    const auto c=KibitzerPreflop::cards(x.a,x.b);
    if(c.hi!=14||!c.suited||(c.lo!=8&&c.lo!=9))return "outside-validated-hand-class";
    // Four-handed was tested but already called. The three intervention
    // field sizes in the holdout were six, eight and ten.
    if((x.playersAlive!=6&&x.playersAlive!=8&&x.playersAlive!=10)||
       x.button!=3||x.dealer<=0||x.opponents.size()!=1||
       x.opponents.front().id!=x.dealer)return "outside-validated-position";
    const long long bb=x.bb;
    if(bb<=0||bb%2||x.committed!=bb||x.price!=bb||
       2LL*x.pot!=7*bb||x.stack<=x.price)return "outside-validated-price";
    const auto& v=x.opponents.front();
    const long long hd=static_cast<long long>(x.committed)+x.stack;
    const long long vd=static_cast<long long>(v.committed)+v.stack;
    // Exact 6,7,8,9,10 BB hero and 6,8,10,12,20,40 BB villain grid.
    if(hd<6*bb||hd>10*bb||hd%bb||
       v.committed!=2*bb||v.stack<=0||
       (vd!=6*bb&&vd!=8*bb&&vd!=10*bb&&vd!=12*bb&&vd!=20*bb&&vd!=40*bb))
        return "outside-validated-stack-grid";
    std::set<int> seen;int sb=-1;long long total=0;
    for(auto [id,set]:x.commitments){
        if(id<0||id>=10||!seen.insert(id).second||set<0)return "invalid-ledger";
        total+=set;
        if(id==0){if(set!=bb)return "invalid-ledger";}
        else if(id==x.dealer){if(set!=2*bb)return "invalid-ledger";}
        else if(set==bb/2&&sb<0)sb=id;
        else if(set!=0)return "invalid-ledger";
    }
    if(!seen.count(0)||!seen.count(x.dealer)||sb<0||total!=x.pot)return "invalid-ledger";
    // Exactly every nonhero active seat acts once: folds preceding BTN,
    // a single legal minraise by BTN, then SB folds. No limps, no calls.
    if(x.history.size()!=static_cast<size_t>(x.playersAlive-1))return "unexpected-history-length";
    std::set<int> actors;
    long long pot=3*bb/2,high=bb;
    for(size_t i=0;i<x.history.size();++i){
        const auto& o=x.history[i];
        if(o.seat<=0||o.seat>=10||!seen.count(o.seat)||!actors.insert(o.seat).second||
           o.street!=0||o.potBefore!=pot||o.highestBefore!=high)
            return "inconsistent-public-history";
        if(i+2==x.history.size()){
            if(o.seat!=x.dealer||o.action!=5||o.committedBefore!=0||
               o.paid!=2*bb||o.stackBefore!=vd)return "unexpected-opening-history";
            pot+=o.paid;high=2*bb;
        }else if(o.action!=1||o.paid!=0||
                 o.committedBefore!=(o.seat==sb?bb/2:0)||
                 (i+1==x.history.size()?o.seat!=sb:o.seat==sb||o.seat==x.dealer))
            return "unexpected-continuation";
    }
    // IDs may be sparse after elimination. Preserve circular order, rather
    // than requiring the compact synthetic seat numbering in the experiment.
    int prev=0;for(auto o:x.history){if(o.seat<=prev)return "unexpected-seat-order";prev=o.seat;}
    return pot==x.pot?"eligible":"invalid-ledger";
}
inline Decision apply(Decision d,Decision legacy,Decision v7,const Input& x){
    // Strict subset of the tested fold-to-call candidate: never override
    // a later empirical risk veto of an otherwise recommended call.
    if(d.action==Action::Fold&&legacy.action==Action::Fold&&v7.action==Action::Fold&&
       std::string_view(KibitzerV116::eligibility(x))=="eligible")
        return {Action::Call,x.price,true,"v11.6-validated-unequal-stack-bb-minraise"};
    return d;
}
} // namespace KibitzerV116
