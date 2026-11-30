// V10 first consistency pass. Scope: free-action unmodeled heads-up
// turn bet, and a terminal heads-up stack-capped first river bet.
#pragma once
#include "kibitzer_response_v9.h"

namespace KibitzerV10 {
using KibitzerAutoplay::Action;
using KibitzerAutoplay::Decision;
using KibitzerBoard::Board;
using KibitzerOpponent::Observation;
using KibitzerEmpirical::Shape;

// The existing probe is a check-down sensitivity calculation, not full
// turn action-tree EV. Veto only an unmodeled provisional bet where
// every existing tested scenario (including sampling envelope) is
// negative. Checking does not precommit to folding a later bet.
inline Decision suppressUnsupportedTurnBet(Decision d, int boardSize,
            int price,const KibitzerEmpirical::Probe& p){
    if(boardSize==4&&price==0&&d.action==Action::Raise&&d.provisional&&
       p.valid&&std::isfinite(p.hi)&&p.hi<0)
        return {Action::Check,0,true,"v10-turn-provisional-bet-negative-checkdown-stress"};
    return d;
}
struct RiverStress{
    bool valid=false;
    double priorPowerEV=0,priorTailEV=0,lo=0,hi=0;
    double regretCall=0,regretFold=0;
    bool eligibleForOverride=false;
};
// Stress the assumption that a capped all-in of <= half pot must be
// strongly value-selective. Half pot is the larger of the two studied
// ordinary bet sizes in V9, not a purported optimal cutoff. Limit to
// first river bet with exact pot reconciliation. No effect on overbets,
// re-raises, multiway or manual ranges.
// The competing sensitivity hypothesis: conditional on the prior public
// history, the final bet does not further select by strength. Multiplying
// all prior combinations by the same observed probability cancels on
// normalization. This is an explicit stress hypothesis, NOT a calibrated
// claim that an actual opponent shoves all hands.
inline RiverStress riverStress(int a,int b,const Board& board,int villain,
          const std::vector<Observation>& history,int bb,int pot,int price,
          const KibitzerEmpirical::Assessment& empirical){
    RiverStress x;
    if(!empirical.valid||!empirical.power.exact||!empirical.tail.exact||
       pot<=price||price<=0||!KibitzerBoard::valid(a,b,board,5))return x;
    const Observation* last=nullptr;int riverActions=0;
    std::vector<Observation> prior;
    for(const auto& o:history){
        if(o.seat==villain&&o.street==3){
            if(KibitzerOpponent::aggression(o)){++riverActions;last=&o;}
        }else prior.push_back(o);
    }
    if(!last||riverActions!=1||(last->action!=4&&last->action!=6)||
       last->highestBefore!=0||last->committedBefore!=0||
       last->paid!=price||last->potBefore!=pot-price||
       last->paid>last->stackBefore||last->players!=2)return x;
    // Compute diagnostic stress for all reconciled first HU river bets.
    // Live intervention remains limited to the V10 capped-bet scope.
    x.eligibleForOverride=last->action==6&&last->paid==last->stackBefore&&
        2LL*price<=last->potBefore;
    auto eq=[&](Shape s,double& ev){
        auto r=KibitzerEmpirical::posterior(a,b,board,5,villain,prior,bb,s);
        if(r.informative==0||r.range.empty())return false;
        const auto e=KibitzerOpponent::exactHU(a,b,board,5,r.range,{});
        if(!e.valid)return false;
        ev=e.equity*(double(pot)+price)-price;
        return std::isfinite(ev);
    };
    if(!eq(Shape::Power,x.priorPowerEV)||!eq(Shape::TopTail,x.priorTailEV))return {};
    x.lo=std::min({empirical.lo,x.priorPowerEV,x.priorTailEV});
    x.hi=std::max({empirical.hi,x.priorPowerEV,x.priorTailEV});
    x.regretCall=std::max(0.0,-x.lo);x.regretFold=std::max(0.0,x.hi);
    x.valid=true;return x;
}
// Only reconsider an actual V7 call vetoed by V8/V9, not arbitrary
// chart folds. Apply the same minimax-regret criterion as V8 to the
// expanded envelope; no additional unanimity requirement. Ties retain V9.
// The prior-only endpoints are model sensitivities, not empirical bounds.
inline Decision reconsiderRiver(Decision d,Decision v7,int price,const RiverStress& x){
    if(d.action==Action::Fold&&v7.action==Action::Call&&price>0&&x.valid&&
       x.eligibleForOverride&&x.regretFold>x.regretCall)
        return {Action::Call,price,true,"v10-stack-capped-river-range-stress-call"};
    return d;
}
} // namespace KibitzerV10
