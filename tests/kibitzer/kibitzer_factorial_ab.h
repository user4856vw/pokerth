#pragma once
// Research policy only. No live Table, actual opponent card/model, seed or
// future board. All numerical rules are inherited geometry or action sizes.
namespace FactorialAB {
using KibitzerAutoplay::Action;
using KibitzerAutoplay::Decision;
struct Public {
    int a,b,bb,price,stack,committed,high,pot,minraise,maxraise,opponents,increases;
    bool allin,previouslyRaised,heroSB,bbOnly,unopened;
};
inline bool geometry(const Public& x,const Decision& legacy,const Decision& old){
    if(old.action!=Action::Fold||legacy.action!=Action::Fold||
       std::string_view(legacy.reason)!="preflop-raise-fold-outside-range"||
       x.bb<=0||x.price<=0||x.stack<=0||x.committed<0||x.high<=x.bb||
       x.allin||x.previouslyRaised||x.increases!=1||x.minraise<=0||
       x.maxraise<x.minraise||x.maxraise>x.stack)return false;
    const auto c=KibitzerPreflop::cards(x.a,x.b);
    return KibitzerPreflop::premium(c)&&!(c.pair&&c.hi==14)&&
        KibitzerPreflopRanges::valueThreeBet(KibitzerPreflopRanges::decode(x.a,x.b))&&
        1LL*x.stack+x.committed>10LL*x.bb&&
        x.price<=x.stack/4&&x.price>x.stack/5&&
        1LL*x.price+2LL*std::max(x.bb,x.high)>x.stack/2&&x.minraise<=x.stack/2;
}
inline bool steal(const Public& x,const Decision& old){
    return old.action==Action::Fold&&x.bb>0&&x.price>0&&x.stack>0&&
        x.heroSB&&x.bbOnly&&x.opponents==1&&x.unopened&&!x.allin&&
        !x.previouslyRaised&&x.increases==0&&x.high==x.bb&&
        x.committed==x.bb/2&&x.price==x.bb-x.committed&&
        x.minraise>0&&x.maxraise>=x.minraise&&x.maxraise<=x.stack;
}
inline Decision choose(const Public& x,const Decision& legacy,const Decision& old,int mode){
    if((mode&1)&&geometry(x,legacy,old))
        return {Action::Raise,x.minraise,true,"AB-A-geometry-minraise"};
    if((mode&2)&&steal(x,old)){
        const auto size=std::min<long long>(x.maxraise,std::max<long long>(x.minraise,1LL*x.pot+2LL*x.price));
        return {Action::Raise,int(size),true,"AB-B-unopened-SB-potraise"};
    }
    return old;
}
}
