#include "kibitzer_consistency_v10.h"
#include <cassert>
#include <iostream>
using namespace KibitzerV10;
int main(){
    // Session 24 hand 16, exact observable snapshot; no villain hole cards.
    const std::vector<Observation> beforeTurn{
        {2,0,5,450,160,100,0,4450,7},
        {2,1,4,847,1370,0,0,4000,3}};
    const Board turn{{35,10,5,17,-1}};
    const auto p=KibitzerEmpirical::probe(12,36,turn,4,2,beforeTurn,40,3064,1532,
        5000,3060076941U,KibitzerBoard::analyze(12,36,turn,4));
    assert(p.valid&&p.hi<0);
    const Decision bet{Action::Raise,1532,true,"recorded-v9"};
    assert(suppressUnsupportedTurnBet(bet,4,0,p).action==Action::Check);
    assert(suppressUnsupportedTurnBet(bet,3,0,p).action==Action::Raise);
    assert(suppressUnsupportedTurnBet(bet,4,100,p).action==Action::Raise);
    auto modeled=bet;modeled.provisional=false;
    assert(suppressUnsupportedTurnBet(modeled,4,0,p).action==Action::Raise);
    auto mixed=p;mixed.hi=1;
    assert(suppressUnsupportedTurnBet(bet,4,0,mixed).action==Action::Raise);
    assert(suppressUnsupportedTurnBet(bet,4,0,{}).action==Action::Raise);
    std::cout<<"AQ turn recorded probe "<<p.lo<<" to "<<p.hi<<" -> CHECK\n";
    auto riverHistory=beforeTurn;
    riverHistory.push_back({2,2,3,1532,4596,1532,0,3153,2});
    riverHistory.push_back({2,3,6,1621,6128,0,0,1621,2});
    const Board river{{35,10,5,17,31}};
    const auto e=KibitzerEmpirical::assess(12,36,river,5,{2},riverHistory,40,
        KibitzerEmpirical::singlePot(7749,1621,1),5000,3618105009U,
        KibitzerBoard::analyze(12,36,river,5));
    assert(e.valid&&e.power.exact&&e.tail.exact&&e.hi<0);
    const auto x=riverStress(12,36,river,2,riverHistory,40,7749,1621,e);
    assert(x.valid&&x.lo<=x.hi);
    const Decision call{Action::Call,1621,true,"recorded-v7"};
    const Decision fold{Action::Fold,0,true,"recorded-v9"};
    const auto d=reconsiderRiver(fold,call,1621,x);
    std::cout<<"AQ river existing "<<e.lo<<".."<<e.hi<<" prior-only "
        <<x.priorPowerEV<<"/"<<x.priorTailEV<<" envelope "<<x.lo<<".."<<x.hi
        <<" -> "<<d.reason<<"\n";
    assert(!riverStress(12,36,river,2,riverHistory,40,7748,1621,e).valid);
    auto over=riverHistory;over.back().potBefore=3000;
    assert(!riverStress(12,36,river,2,over,40,4621,1621,e).valid);
    auto notAllin=riverHistory;notAllin.back().action=4;
    assert(!riverStress(12,36,river,2,notAllin,40,7749,1621,e).valid);
    RiverStress synthetic{true,2500,2000,-1000,2500,1000,2500};
    assert(reconsiderRiver(fold,call,1621,synthetic).action==Action::Call);
    synthetic.priorTailEV=-1;
    assert(reconsiderRiver(fold,call,1621,synthetic).action==Action::Fold);
    assert(reconsiderRiver(fold,fold,1621,synthetic).action==Action::Fold);
    std::cout<<"V10 consistency and AQ incident regressions passed\n";
}
