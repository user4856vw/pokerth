// Public-only adapter for the first, unacted preflop decision.
// This is an integration guard, not a new poker strategy. Reconstruct the
// ledger independently rather than trusting cached GUI amounts.
#pragma once
#include "kibitzer_v117_preflop.h"
#include "kibitzer_opponent_model.h"
#include "game_defs.h"
#include <array>
#include <limits>
#include <vector>

namespace KibitzerV117Adapter {
using KibitzerAutoplay::Decision;
using Observation=KibitzerOpponent::Observation;
struct Seat {
    int id,button,cash,committed,action;
    bool active;
};
struct Snapshot {
    int a=-1,b=-1,bb=0,pot=0,price=0,minRaise=0,maxRaise=0,high=0,increment=0;
    bool priorHeroAction=false,fullBetRule=false,comparable=false,defaultChart=false;
    std::vector<Seat> seats;
    std::vector<Observation> journal;
};
struct Projection {
    bool valid=false;
    const char* reason="unavailable";
    KibitzerV117::PublicPreflop input{};
};
inline Projection project(const Snapshot& s){
    auto reject=[](const char* reason){return Projection{false,reason,{}};};
    if(!s.comparable||!s.defaultChart)return reject("unvalidated-model-or-chart");
    if(!KibitzerBoard::valid(s.a,s.b,{},0))return reject("invalid-hero-cards");
    if(s.priorHeroAction)return reject("prior-hero-action-not-replayed");
    if(s.fullBetRule)return reject("raise-not-reopened");
    if(s.bb<=0||s.bb%2||s.seats.size()>MAX_NUMBER_OF_PLAYERS)
        return reject("unsupported-blinds-or-table");
    std::array<const Seat*,MAX_NUMBER_OF_PLAYERS> seats{};
    std::array<long long,MAX_NUMBER_OF_PLAYERS> cash{},set{};
    std::array<bool,MAX_NUMBER_OF_PLAYERS> live{};
    std::array<int,MAX_NUMBER_OF_PLAYERS> action{};
    int sb=-1,bb=-1,alive=0;
    for(const auto& p:s.seats){
        if(p.id<0||p.id>=MAX_NUMBER_OF_PLAYERS||seats[p.id]||p.cash<0||p.committed<0)
            return reject("invalid-seat");
        seats[p.id]=&p;
        if(!p.active){
            // Do not mistake a folded participant or dead money for an
            // eliminated seat. An inactive seat must have no chips at risk.
            if(p.cash||p.committed)return reject("inactive-seat-has-chips");
            continue;
        }
        ++alive;live[p.id]=true;
        cash[p.id]=static_cast<long long>(p.cash)+p.committed;
        if(p.button==BUTTON_SMALL_BLIND){if(sb>=0)return reject("duplicate-small-blind");sb=p.id;}
        if(p.button==BUTTON_BIG_BLIND){if(bb>=0)return reject("duplicate-big-blind");bb=p.id;}
    }
    if(!seats[0]||!live[0]||sb<0||bb<0||alive<2||seats[0]->action!=PLAYER_ACTION_NONE)
        return reject("unconfirmed-first-action");
    set[sb]=s.bb/2;set[bb]=s.bb;
    cash[sb]-=set[sb];cash[bb]-=set[bb];
    if(cash[sb]<=0||cash[bb]<=0)return reject("short-or-all-in-blind");
    long long pot=set[sb]+set[bb],high=s.bb,inc=s.bb;
    int count=alive,increases=0;
    auto next=[&](int i){
        for(int n=1;n<=MAX_NUMBER_OF_PLAYERS;++n){
            const int j=(i+n)%MAX_NUMBER_OF_PLAYERS;
            if(live[j]&&cash[j]>0)return j;
        }
        return -1;
    };
    int actor=next(bb);
    for(const auto& e:s.journal){
        if(actor<0||e.seat!=actor||e.seat==0||e.street!=0||e.players!=count||
           e.paid<0||e.paid>=cash[actor]||e.potBefore!=pot||e.highestBefore!=high||
           e.committedBefore!=set[actor]||e.stackBefore!=cash[actor])
            return reject("incomplete-or-inconsistent-public-journal");
        const auto owed=high-set[actor];
        switch(e.action){
        case PLAYER_ACTION_FOLD:
            if(e.paid!=0)return reject("invalid-fold-payment");
            live[actor]=false;--count;break;
        case PLAYER_ACTION_CHECK:
            if(owed||e.paid)return reject("invalid-check-payment");
            break;
        case PLAYER_ACTION_CALL:
            if(owed<=0||e.paid!=owed)return reject("invalid-call-payment");
            break;
        case PLAYER_ACTION_RAISE: {
            const auto increase=set[actor]+e.paid-high;
            if(increase<inc)return reject("short-or-invalid-raise");
            high+=increase;inc=increase;++increases;break;
        }
        default:return reject("unsupported-action-or-all-in");
        }
        cash[actor]-=e.paid;set[actor]+=e.paid;pot+=e.paid;action[actor]=e.action;
        actor=next(actor);
    }
    if(actor!=0||count<2)return reject("not-reconciled-hero-turn");
    for(const auto& p:s.seats)if(p.active){
        if(cash[p.id]!=p.cash||set[p.id]!=p.committed||action[p.id]!=p.action||
           p.cash<=0||live[p.id]!=(p.action!=PLAYER_ACTION_FOLD))
            return reject("current-seat-ledger-mismatch");
    }
    const auto price=std::min(cash[0],high-set[0]);
    const auto minRaise=std::min(cash[0],high-set[0]+inc);
    if(pot!=s.pot||high!=s.high||inc!=s.increment||price!=s.price||
       price<=0||cash[0]<=price||s.maxRaise!=cash[0]||s.minRaise!=minRaise||
       s.minRaise<=s.price)
        return reject("engine-legal-amount-mismatch");
    Projection out;
    out.valid=true;out.reason="reconciled-first-preflop-action";
    const bool onlyBB=count==2&&bb!=0&&live[bb];
    const auto& hero=*seats[0];
    out.input.a1={s.a,s.b,s.bb,s.price,hero.cash,hero.committed,s.high,s.pot,
        s.minRaise,s.maxRaise,count-1,increases,false,false,sb==0,onlyBB,s.journal.empty()};
    const auto& big=*seats[bb];
    out.input.b4a={s.a,s.b,s.bb,s.pot,hero.committed,big.committed,hero.cash,big.cash,
        s.price,s.minRaise,s.maxRaise,count,alive,0,static_cast<int>(s.journal.size()),
        sb==0,onlyBB,false,false,false};
    return out;
}
} // namespace KibitzerV117Adapter
