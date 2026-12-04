#include "kibitzer_v117_public_adapter.h"
#include <cassert>
#include <iostream>
using namespace KibitzerV117Adapter;
using KibitzerAutoplay::Action;
const Decision fold{Action::Fold,0,true,"preflop-raise-fold-outside-range"};
static Snapshot a1(){
    Snapshot s;
    s.a=10;s.b=23;s.bb=100;s.pot=490;s.price=240;s.minRaise=480;s.maxRaise=1000;
    s.high=340;s.increment=240;s.comparable=true;s.defaultChart=true;
    s.seats={{0,BUTTON_BIG_BLIND,1000,100,PLAYER_ACTION_NONE,true},
             {2,BUTTON_DEALER,660,340,PLAYER_ACTION_RAISE,true},
             {7,BUTTON_SMALL_BLIND,950,50,PLAYER_ACTION_FOLD,true}};
    s.journal={{2,0,PLAYER_ACTION_RAISE,340,150,100,0,1000,3},
               {7,0,PLAYER_ACTION_FOLD,0,490,340,50,950,3}};
    return s;
}
static Snapshot b4a(){
    Snapshot s;
    s.a=12;s.b=25;s.bb=100;s.pot=150;s.price=50;s.minRaise=150;s.maxRaise=250;
    s.high=100;s.increment=100;s.comparable=true;s.defaultChart=true;
    s.seats={{0,BUTTON_SMALL_BLIND,250,50,PLAYER_ACTION_NONE,true},
             {7,BUTTON_BIG_BLIND,250,100,PLAYER_ACTION_NONE,true}};
    return s;
}
int main(){
    auto s=a1();auto p=project(s);assert(p.valid);
    auto r=KibitzerV117::apply(p.input,fold,fold);
    assert(r.a1&&!r.b4a&&r.decision.amount==480);
    s=b4a();p=project(s);assert(p.valid);
    r=KibitzerV117::apply(p.input,fold,fold);
    assert(r.b4a&&!r.a1&&r.decision.amount==250);
    // Nonadjacent seats, seat-list order, and empty eliminated seats do not
    // change the public geometry or confuse alive and live counts.
    s.seats.push_back({3,BUTTON_NONE,0,0,PLAYER_ACTION_NONE,false});
    std::reverse(s.seats.begin(),s.seats.end());p=project(s);assert(p.valid);
    assert(KibitzerV117::apply(p.input,fold,fold).b4a);
    // All rejected mutations are integration faults, not strategy thresholds.
    s=a1();s.journal.pop_back();assert(!project(s).valid);
    s=a1();s.journal[0].potBefore++;assert(!project(s).valid);
    s=a1();s.journal[0].stackBefore++;assert(!project(s).valid);
    s=a1();s.journal[1].players--;assert(!project(s).valid);
    s=a1();std::swap(s.journal[0],s.journal[1]);assert(!project(s).valid);
    s=a1();s.journal[1].seat=0;assert(!project(s).valid);
    s=a1();s.seats[2].active=false;assert(!project(s).valid);
    s=a1();s.seats[1].cash++;assert(!project(s).valid);
    s=a1();s.pot++;assert(!project(s).valid);
    s=b4a();s.priorHeroAction=true;assert(!project(s).valid);
    s=b4a();s.fullBetRule=true;assert(!project(s).valid);
    s=b4a();s.defaultChart=false;assert(!project(s).valid);
    s=b4a();s.comparable=false;assert(!project(s).valid);
    s=b4a();s.bb++;assert(!project(s).valid);
    s=b4a();s.minRaise--;assert(!project(s).valid);
    s=b4a();s.maxRaise--;assert(!project(s).valid);
    s=b4a();s.increment++;assert(!project(s).valid);
    s=b4a();s.seats[1].cash=0;assert(!project(s).valid);
    s=b4a();s.seats[0].action=PLAYER_ACTION_CALL;assert(!project(s).valid);
    s=b4a();s.seats.push_back({4,BUTTON_NONE,100,0,PLAYER_ACTION_NONE,false});assert(!project(s).valid);
    s=b4a();s.a=s.b;assert(!project(s).valid);
    std::cout<<"V117_PUBLIC_ADAPTER_PASS\n";
}
