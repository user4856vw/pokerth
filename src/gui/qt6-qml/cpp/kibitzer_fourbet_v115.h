// Frozen experimental holdout subset: ATo/KQo only (46828165208).
// Every numeric geometry constraint comes from the actual tested grid.
// Not a general fold chart, nor evidence at untested prices or depths.
#pragma once
#include "kibitzer_bb_defense_v11.h"
namespace KibitzerV115 {
using KibitzerAutoplay::Action;
using KibitzerAutoplay::Decision;
using Input=KibitzerV11::BBInput; // same public preflop snapshot, no hidden cards
inline const char* eligibility(const Input& x){
    if(!x.comparable||x.sidePot||x.allIn||!x.previousRaise)return "unsupported-model-context";
    const auto c=KibitzerPreflop::cards(x.a,x.b);
    if(c.suited||!((c.hi==14&&c.lo==10)||(c.hi==13&&c.lo==12)))
        return "outside-validated-hand-class";
    if(x.playersAlive!=10||x.opponents.size()!=1)return "outside-validated-table";
    const auto& v=x.opponents.front();
    // Seat IDs on a full ten-seat table; precisely the tested BTN vs
    // UTG or BB vs BTN configurations. No interpolation between positions.
    const bool ip=x.button==1&&x.dealer==0&&v.id==3;
    const bool oop=x.button==3&&x.dealer==8&&v.id==8;
    if(!ip&&!oop)return "outside-validated-position";
    const long long bb=x.bb;
    if(bb<=0||bb%2||x.committed!=9*bb||2LL*v.committed!=63*bb||
       2LL*x.price!=45*bb||x.stack<=x.price||v.stack<=0||
       x.pot!=(ip?42:41)*bb)return "outside-validated-price";
    const long long depth=static_cast<long long>(x.committed)+x.stack;
    if(static_cast<long long>(v.committed)+v.stack!=depth||
       (depth!=40*bb&&depth!=75*bb&&depth!=125*bb&&depth!=250*bb))
        return "outside-validated-stack-grid";
    // Replay the precise public action sequence from the posted blinds.
    // Validate the ledger independently, including dead money.
    std::array<long long,10> sets{};
    sets[ip?1:9]=bb/2;sets[ip?2:0]=bb;
    long long pot=3*bb/2,high=bb;
    const std::array<int,11> actors=ip?
        std::array<int,11>{3,4,5,6,7,8,9,0,1,2,3}:
        std::array<int,11>{1,2,3,4,5,6,7,8,9,0,8};
    if(x.history.size()!=actors.size())return "unexpected-history-length";
    for(size_t i=0;i<actors.size();++i){
        const auto& o=x.history[i];const int id=actors[i];
        if(o.seat!=id||o.street!=0||o.potBefore!=pot||
           o.highestBefore!=high||o.committedBefore!=sets[id])
            return "inconsistent-public-history";
        long long target=0;
        if(i==(ip?0U:7U))target=3*bb;
        else if(i==(ip?7U:9U))target=9*bb;
        else if(i==10)target=63*bb/2;
        if(target){
            if(o.action!=5||o.paid!=target-sets[id]||
               o.stackBefore!=depth-sets[id])
                return "outside-validated-raise-sequence";
            pot+=o.paid;sets[id]=target;high=target;
        }else if(o.action!=1||o.paid!=0)return "unexpected-continuation";
    }
    if(pot!=x.pot||high!=v.committed||x.commitments.size()!=sets.size())
        return "invalid-ledger";
    std::set<int> seen;
    for(auto [id,set]:x.commitments){
        if(id<0||id>=int(sets.size())||!seen.insert(id).second||sets[id]!=set)
            return "invalid-ledger";
    }
    return "eligible";
}
inline Decision apply(Decision d,const Input& x){
    if(d.action==Action::Call&&d.amount==x.price&&std::string_view(KibitzerV115::eligibility(x))=="eligible")
        return {Action::Fold,0,true,"v11.5-validated-expensive-fourbet-ato-kqo-fold"};
    return d;
}
} // namespace KibitzerV115
