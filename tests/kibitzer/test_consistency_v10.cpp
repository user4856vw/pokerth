#include "kibitzer_consistency_v10.h"
#include "kibitzer_call_shadow_v10.h"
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
    assert(x.valid&&x.eligibleForOverride&&x.lo<=x.hi);
    const Decision call{Action::Call,1621,true,"recorded-v7"};
    const Decision fold{Action::Fold,0,true,"recorded-v9"};
    const auto d=reconsiderRiver(fold,call,1621,x);
    assert(d.action==Action::Call);
    std::cout<<"AQ river existing "<<e.lo<<".."<<e.hi<<" prior-only "
        <<x.priorPowerEV<<"/"<<x.priorTailEV<<" envelope "<<x.lo<<".."<<x.hi
        <<" -> "<<d.reason<<"\n";
    assert(!riverStress(12,36,river,2,riverHistory,40,7748,1621,e).valid);
    auto over=riverHistory;over.back().potBefore=3000;
    assert(!riverStress(12,36,river,2,over,40,4621,1621,e).eligibleForOverride);
    auto notAllin=riverHistory;notAllin.back().action=4;
    const auto ordinary=riverStress(12,36,river,2,notAllin,40,7749,1621,e);
    assert(ordinary.valid&&!ordinary.eligibleForOverride);
    RiverStress synthetic{true,2500,2000,-1000,2500,1000,2500,true};
    assert(reconsiderRiver(fold,call,1621,synthetic).action==Action::Call);
    synthetic.priorTailEV=-1;
    assert(reconsiderRiver(fold,call,1621,synthetic).action==Action::Call);
    synthetic.regretFold=synthetic.regretCall;
    assert(reconsiderRiver(fold,call,1621,synthetic).action==Action::Fold);
    assert(reconsiderRiver(fold,fold,1621,synthetic).action==Action::Fold);
    // Session 25: two independent ordinary river-bet controls, observable data only.
    auto control=[&](const char* label,int a,int b,const Board& bd,int bb,int seat,
                     int pot,int price,const std::vector<Observation>& hist,uint32_t seed){
        auto old=KibitzerEmpirical::assess(a,b,bd,5,{seat},hist,bb,
            KibitzerEmpirical::singlePot(pot,price,1),5000,seed,KibitzerBoard::analyze(a,b,bd,5));
        assert(old.valid&&old.hi<0);
        auto stress=riverStress(a,b,bd,seat,hist,bb,pot,price,old);
        assert(stress.valid&&!stress.eligibleForOverride);
        assert(stress.regretFold<=stress.regretCall);
        assert(reconsiderRiver(fold,{Action::Call,price,true,"recorded-v7"},price,stress).action==Action::Fold);
        std::cout<<label<<" existing "<<old.lo<<".."<<old.hi<<" expanded "
            <<stress.lo<<".."<<stress.hi<<" -> FOLD\n";
    };
    control("99 23:09",20,33,Board{{9,10,35,44,18}},40,1,900,300,
        {{1,0,5,260,140,100,40,4950,2},{1,1,2,0,600,0,0,4690,2},
         {1,2,2,0,600,0,0,4690,2},{1,3,4,300,600,0,0,4690,2}},1371813573U);
    control("AQ 04:14",38,23,Board{{42,3,14,44,16}},80,4,2666,946,
        {{4,0,5,800,320,200,0,4970,6},{4,1,2,0,1720,0,0,4170,2},
         {4,2,2,0,1720,0,0,4170,2},{4,3,4,946,1720,0,0,4170,2}},2619568521U);
    // Exact 60BB A7s minraise BB reference vs five committed opponents.
    std::vector<KibitzerV9::Seat> seats;
    for(int id=1;id<=5;++id)seats.push_back({id,200,5800});
    auto sr=callReference(12,5,100,1150,100,5900,100,seats);
    assert(sr.valid&&sr.exactDepth&&sr.lo>0&&sr.depthLow==60);
    auto off=callReference(12,18,100,1150,100,5900,100,seats);
    assert(off.valid&&off.lo<0&&off.hi>0);
    assert(!callReference(12,5,100,1151,100,5900,100,seats).valid);
    assert(!callReference(12,5,100,1150,100,5900,99,seats).valid);
    // No silent interpolation or extrapolation; minraise grid only at 60BB.
    seats[0].stack=5700;
    assert(!callReference(12,5,100,1150,100,5900,100,seats).valid);
    for(auto& q:seats){q.committed=250;q.stack=5750;}
    auto grid=callReference(12,5,100,1400,100,4900,150,seats);
    assert(grid.valid&&!grid.exactDepth&&grid.depthLow==30&&grid.depthHigh==60);
    seats[0].committed=100;
    assert(!callReference(12,5,100,1400,100,4900,150,seats).valid);
    std::cout<<"V10 consistency and AQ incident regressions passed\n";
}
