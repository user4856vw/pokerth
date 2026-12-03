#include "kibitzer_bb_defense_v116.h"
#include <cassert>
#include <iostream>
using namespace KibitzerV116;
static Input sample(int field,int hd,int vd,int bb,bool sparse=false){
    Input x;x.a=12;x.b=6;x.bb=bb;x.committed=bb;x.stack=(hd-1)*bb;x.price=bb;
    x.pot=7*bb/2;x.playersAlive=field;x.button=3;x.comparable=true;
    std::vector<int> ring{0};
    for(int j=1;j<field;++j)ring.push_back(sparse?10-field+j:j);
    x.dealer=ring[field-2];int sb=ring.back();
    x.opponents={{x.dealer,2*bb,(vd-2)*bb}};
    for(int j=0;j<10;++j)x.commitments.emplace_back(j,j==0?bb:j==x.dealer?2*bb:j==sb?bb/2:0);
    for(int i=1;i<field;++i){
        int j=ring[i],open=i==field-2,small=i==field-1;
        x.history.push_back({j,0,open?5:1,open?2*bb:0,small?7*bb/2:3*bb/2,small?2*bb:bb,small?bb/2:0,open?vd*bb:hd*bb-(small?bb/2:0),field-i+1});
    }
    return x;
}
static bool changes(const Input& x){
    Decision f{Action::Fold,0,true,"baseline"};
    auto d=KibitzerV116::apply(f,f,f,x);return d.action==Action::Call&&d.amount==x.price;
}
int main(){
    for(int f:{6,8,10})for(int h:{6,7,8,9,10})for(int v:{6,8,10,12,20,40})for(int bb:{20,400,1280})for(bool sparse:{false,true}){
        auto x=sample(f,h,v,bb,sparse);assert(changes(x));x.b=7;assert(changes(x));
        Decision fold{Action::Fold,0,true,"base"},call{Action::Call,bb,true,"base"},raise{Action::Raise,2*bb,true,"base"};
        assert(KibitzerV116::apply(call,fold,fold,x).action==Action::Call);
        assert(KibitzerV116::apply(raise,fold,fold,x).action==Action::Raise);
        assert(KibitzerV116::apply(fold,call,fold,x).action==Action::Fold);
        assert(KibitzerV116::apply(fold,fold,call,x).action==Action::Fold);
    }
    auto x=sample(6,8,20,400);x.b=19;assert(!changes(x));
    x=sample(6,8,20,400);x.b=8;assert(!changes(x));
    x=sample(6,8,20,400);x.a=-1;assert(!changes(x));
    x=sample(6,8,20,400);x.stack++;assert(!changes(x));
    x=sample(6,8,20,400);x.opponents[0].stack++;assert(!changes(x));
    x=sample(6,8,20,400);x.pot++;assert(!changes(x));
    x=sample(6,8,20,400);x.price++;assert(!changes(x));
    x=sample(6,8,20,400);x.sidePot=true;assert(!changes(x));
    x=sample(6,8,20,400);x.allIn=true;assert(!changes(x));
    x=sample(6,8,20,400);x.previousRaise=true;assert(!changes(x));
    x=sample(6,8,20,400);x.comparable=false;assert(!changes(x));
    x=sample(6,8,20,400);x.history.pop_back();assert(!changes(x));
    x=sample(6,8,20,400);x.history[0].action=3;assert(!changes(x));
    x=sample(6,8,20,400);x.history.back().potBefore--;assert(!changes(x));
    x=sample(6,8,20,400);x.history[0].seat=x.history[1].seat;assert(!changes(x));
    x=sample(6,8,20,400);x.commitments[1]=x.commitments[0];assert(!changes(x));
    x=sample(4,8,20,400);assert(!changes(x));
    x=sample(6,5,20,400);assert(!changes(x));
    x=sample(6,11,20,400);assert(!changes(x));
    x=sample(6,8,7,400);assert(!changes(x));
    std::cout<<"V11.6 exact-grid scope and safety checks passed\n";
}
