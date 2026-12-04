#include "kibitzer_v117_preflop.h"
#include <cassert>
#include <iostream>
using namespace KibitzerV117;
int main(){
    const Decision fold{Action::Fold,0,true,"preflop-raise-fold-outside-range"};
    const Decision check{Action::Check,0,true,"baseline"};
    PublicPreflop p{};
    // QQ: first raise, 11 BB starting stack, price between 1/5 and 1/4 of remaining stack.
    p.a1={10,23,100,240,1000,100,340,540,480,1000,1,1,false,false,false,false,false};
    auto r=apply(p,fold,fold);
    assert(r.a1&&!r.b4a&&!r.conflict&&r.decision.action==Action::Raise&&r.decision.amount==480);
    assert(apply(p,check,fold).decision.action==Action::Fold);
    p.a1.a=9;p.a1.b=22;assert(!apply(p,fold,fold).a1);
    p={};
    p.b4a={12,25,100,150,50,100,250,250,50,150,250,2,2,0,0,true,true,false,false,true};
    r=apply(p,fold,fold);
    assert(!r.a1&&r.b4a&&!r.conflict&&r.decision.action==Action::Raise&&r.decision.amount==250);
    assert(apply(p,fold,check).decision.action==Action::Check);
    p.b4a.tablePlayers=3;assert(!apply(p,fold,fold).b4a);
    p.b4a.tablePlayers=2;p.b4a.priorActions=1;assert(!apply(p,fold,fold).b4a);
    std::cout<<"V117_STAGED_PREFLOP_PASS\n";
}
