#include "kibitzer_bb_defense_v11.h"
#include <cassert>
#include <iostream>
using namespace KibitzerV11;
static BBInput sample(int depthChips=800){
    BBInput x;
    x.a=12;x.b=6;x.bb=100;x.pot=350;x.committed=100;
    x.stack=depthChips-100;x.price=100;x.playersAlive=10;x.button=3;x.dealer=8;
    x.comparable=true;x.opponents={{8,200,depthChips-200}};
    for(int i=0;i<10;++i)x.commitments.emplace_back(i,i==0?100:i==8?200:i==9?50:0);
    for(int i=1;i<8;++i)x.history.push_back({i,0,1,0,150,100,0,depthChips,11-i});
    x.history.push_back({8,0,5,200,150,100,0,depthChips,3});
    x.history.push_back({9,0,1,0,350,200,50,depthChips-50,3});
    return x;
}
int main(){
    Decision fold{Action::Fold,0,true,"legacy"},call{Action::Call,100,true,"legacy-call"},
        raise{Action::Raise,300,true,"legacy-raise"};
    auto promote=[&](const BBInput& x){return apply(fold,fold,fold,x).action==Action::Call;};
    for(int depth=600;depth<=1000;depth+=50){
        auto x=sample(depth);assert(promote(x));x.b=7;assert(promote(x));
        assert(apply(fold,fold,fold,x).amount==100);
        assert(apply(fold,call,call,x).action==Action::Fold);
        assert(apply(fold,fold,call,x).action==Action::Fold);
        assert(apply(call,fold,fold,x).action==Action::Call);
        assert(apply(raise,fold,fold,x).action==Action::Raise);
    }
    for(int depth:{500,550,599,601,625,1001,1050,1100})assert(!promote(sample(depth)));
    auto x=sample();x.b=19;assert(!promote(x)); // offsuit A8
    x=sample();x.b=5;assert(!promote(x));x.b=8;assert(!promote(x));
    x=sample();x.price=150;assert(!promote(x));
    x=sample();x.pot=351;assert(!promote(x));
    x=sample();x.opponents[0].stack++;assert(!promote(x));
    x=sample();x.opponents.push_back({2,200,600});assert(!promote(x));
    x=sample();x.dealer=7;assert(!promote(x));
    x=sample();x.playersAlive=9;assert(!promote(x));
    x=sample();x.button=2;assert(!promote(x));
    x=sample();x.previousRaise=true;assert(!promote(x));
    x=sample();x.allIn=true;assert(!promote(x));
    x=sample();x.sidePot=true;assert(!promote(x));
    x=sample();x.comparable=false;assert(!promote(x));
    x=sample();x.history.clear();assert(!promote(x));
    x=sample();x.history.push_back(x.history.back());x.history.back().action=3;assert(!promote(x));
    x=sample();x.history.push_back(x.history[7]);assert(!promote(x));
    x=sample();x.commitments[9].second=0;assert(!promote(x));
    x=sample();x.commitments.push_back({9,50});assert(!promote(x));
    x=sample();x.history[7].potBefore=250;assert(!promote(x));
    std::cout<<"V11 BB candidate eligibility, protection and boundary regressions passed\n";
}
