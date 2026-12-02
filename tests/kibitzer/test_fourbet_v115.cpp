#include "kibitzer_fourbet_v115.h"
#include <cassert>
#include <iostream>
using namespace KibitzerV115;
static Input sample(bool ip,int depthBB,int bb=400){
    Input x;
    x.a=12;x.b=21; // A diamond, T heart
    x.bb=bb;x.committed=9*bb;x.stack=(depthBB-9)*bb;x.price=45*bb/2;
    x.pot=(ip?42:41)*bb;x.playersAlive=10;x.button=ip?1:3;x.dealer=ip?0:8;
    x.comparable=true;x.previousRaise=true;
    const int v=ip?3:8,depth=depthBB*bb;
    x.opponents={{v,63*bb/2,depth-63*bb/2}};
    std::array<int,10> sets{};sets[ip?1:9]=bb/2;sets[ip?2:0]=bb;
    int pot=3*bb/2,high=bb,players=10;
    std::array<int,11> actors=ip?std::array<int,11>{3,4,5,6,7,8,9,0,1,2,3}:
        std::array<int,11>{1,2,3,4,5,6,7,8,9,0,8};
    for(size_t i=0;i<actors.size();++i){
        int id=actors[i],target=i==10?63*bb/2:i==(ip?0U:7U)?3*bb:i==(ip?7U:9U)?9*bb:0;
        const int paid=target?target-sets[id]:0;
        x.history.push_back({id,0,target?5:1,paid,pot,high,sets[id],depth-sets[id],players});
        if(target){sets[id]=target;high=target;pot+=paid;}else --players;
    }
    for(int id=0;id<10;++id)x.commitments.emplace_back(id,sets[id]);
    return x;
}
static bool veto(const Input& x){
    Decision d{Action::Call,x.price,true,"baseline-call"};
    return apply(d,x).action==Action::Fold;
}
int main(){
    for(bool ip:{false,true})for(int depth:{40,75,125,250})for(int bb:{20,400,1280}){
        auto x=sample(ip,depth,bb);assert(veto(x));
        x.a=11;x.b=23;assert(veto(x)); // KQo
        const auto d=apply({Action::Call,x.price,true,"base"},x);
        assert(d.amount==0&&d.action==Action::Fold);
        assert(apply({Action::Raise,x.stack,true,"base"},x).action==Action::Raise);
        assert(std::string_view(apply({Action::Fold,0,true,"base"},x).reason)=="base");
        assert(apply({Action::Call,x.price-1,true,"base"},x).action==Action::Call);
    }
    auto x=sample(true,75);x.b=8;assert(!veto(x)); // ATs
    x=sample(true,75);x.b=22;assert(!veto(x)); // AJo
    x=sample(true,75);x.b=23;assert(!veto(x)); // AQo
    x=sample(true,75);x.b=24;assert(!veto(x)); // AKo
    x=sample(true,75);x.b=25;assert(!veto(x)); // AA
    x=sample(true,75);x.a=9;x.b=22;assert(!veto(x)); // JJ
    x=sample(true,75);x.a=11;x.b=10;assert(!veto(x)); // KQs
    x=sample(true,75);x.stack++;assert(!veto(x));
    x=sample(true,74);assert(!veto(x));
    x=sample(true,75);x.opponents[0].stack++;assert(!veto(x));
    x=sample(true,75);x.price--;assert(!veto(x));
    x=sample(true,75);x.pot++;assert(!veto(x));
    x=sample(true,75);x.history.back().paid--;assert(!veto(x));
    x=sample(true,75);x.history[7].action=3;assert(!veto(x));
    x=sample(true,75);x.history[7].seat=2;assert(!veto(x));
    x=sample(true,75);x.history.pop_back();assert(!veto(x));
    x=sample(true,75);x.commitments[1].second=0;assert(!veto(x));
    x=sample(true,75);x.commitments[1]=x.commitments[2];assert(!veto(x));
    x=sample(true,75);x.opponents.push_back({2,400,20000});assert(!veto(x));
    x=sample(true,75);x.opponents[0].id=4;assert(!veto(x));
    x=sample(true,75);x.playersAlive=9;assert(!veto(x));
    x=sample(true,75);x.button=2;assert(!veto(x));
    x=sample(true,75);x.previousRaise=false;assert(!veto(x));
    x=sample(true,75);x.comparable=false;assert(!veto(x));
    x=sample(true,75);x.allIn=true;assert(!veto(x));
    x=sample(true,75);x.sidePot=true;assert(!veto(x));
    std::cout<<"V11.5 fourbet scope, replay, ledger and protection tests passed\n";
}
