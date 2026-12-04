// Educational analysis only; never consulted by the playing policy.
// Public board + hero cards are the entire information boundary.
#pragma once
#include "kibitzer_board_analysis.h"
#include <vector>
#include <cstdint>
#include <utility>

namespace KibitzerEducation {
using KibitzerBoard::Board;
using Count=std::int64_t;
inline constexpr int deckSize=52;
inline constexpr int maxExactOpponents=2;
inline constexpr Count pairs(int cards){return Count(cards)*(cards-1)/2;}

// A tie of two or three winners contributes one half or one third of
// the pot, respectively. All counts refer to labelled opponent seats.
struct Outcomes {
    Count wins=0,tieTwo=0,tieThree=0,losses=0;
    Count total()const{return wins+tieTwo+tieThree+losses;}
    double equity()const{return total()?(wins+tieTwo/2.0+tieThree/3.0)/total():0;}
    void add(const Outcomes& b){wins+=b.wins;tieTwo+=b.tieTwo;tieThree+=b.tieThree;losses+=b.losses;}
};
enum Relation { Worse, Equal, Better };
struct Holding {int a,b;Relation relation;};
struct Evaluation {
    Outcomes outcomes;
    std::vector<int> certainThreats;
    std::vector<Holding> holdings;
};

// Classify each legal holding relative to hero. For two opponents use
// inclusion-exclusion: count second-seat pairs of a given relation,
// subtract pairs touching either card of the first holding, restore
// the identical pair once. This counts disjoint labelled deals, not
// independent opponent probabilities; complexity O(unseen^2).
inline Evaluation evaluate(int a,int b,const Board& board,int n,int opponents){
    Evaluation out;
    if(n<3||!KibitzerBoard::valid(a,b,board,n)||opponents<1||opponents>maxExactOpponents)return out;
    const auto known=KibitzerBoard::mask(a,b,board,n);
    const auto hero=KibitzerBoard::value(a,b,board,n);
    std::array<Count,3> counts{};
    std::array<std::array<Count,3>,deckSize> incidence{};
    for(int x=0;x<deckSize;++x)if(!(known&(1ULL<<x)))
        for(int y=x+1;y<deckSize;++y)if(!(known&(1ULL<<y))){
            const auto v=KibitzerBoard::value(x,y,board,n);
            const auto relation=v<hero?Worse:v==hero?Equal:Better;
            ++counts[relation];++incidence[x][relation];++incidence[y][relation];
            out.holdings.push_back({x,y,relation});
        }
    const int unseen=deckSize-2-n;
    // A card is a certain *current* threat only if every legal holding
    // containing it beats hero. Joint threats (e.g. a pocket pair) need
    // not contain any such card. Never claim this list is exhaustive.
    for(int c=0;c<deckSize;++c)
        if(incidence[c][Better]==unseen-1)out.certainThreats.push_back(c);
    auto& o=out.outcomes;
    if(opponents==1){o={counts[Worse],counts[Equal],0,counts[Better]};return out;}
    const auto total=pairs(unseen)*pairs(unseen-2);
    for(const auto& h:out.holdings){
        if(h.relation==Better)continue;
        const auto compatible=[&](Relation r){
            return counts[r]-incidence[h.a][r]-incidence[h.b][r]+(h.relation==r?1:0);
        };
        if(h.relation==Worse){o.wins+=compatible(Worse);o.tieTwo+=compatible(Equal);}
        else {o.tieTwo+=compatible(Worse);o.tieThree+=compatible(Equal);}
    }
    o.losses=total-o.wins-o.tieTwo-o.tieThree;
    return out;
}

struct NextCard {int card;Outcomes outcomes;int category;bool rankImproves;};
struct Analysis {
    bool valid=false;
    int opponents=0,category=0,unseen=0;
    Outcomes current,afterNext;
    std::vector<int> certainThreats;
    std::vector<NextCard> next;
};
inline Analysis analyze(int a,int b,const Board& board,int n,int opponents){
    Analysis out;
    if(n<3||!KibitzerBoard::valid(a,b,board,n)||opponents<1||opponents>maxExactOpponents)return out;
    out.valid=true;out.opponents=opponents;out.unseen=deckSize-2-n;
    const auto rank=KibitzerBoard::value(a,b,board,n);
    out.category=KibitzerBoard::category(rank);
    auto current=evaluate(a,b,board,n,opponents);
    out.current=current.outcomes;out.certainThreats=std::move(current.certainThreats);
    // Enumerate the next public card first. With uniform holdings this
    // is equivalent to dealing opponents first. Each next-card branch
    // has the same number of compatible deals. Flop: next-street rank
    // share ONLY; turn: complete showdown equity; river: current=final.
    if(n<5){
        const auto known=KibitzerBoard::mask(a,b,board,n);
        for(int c=0;c<deckSize;++c)if(!(known&(1ULL<<c))){
            Board next=board;next[n]=c;
            auto e=evaluate(a,b,next,n+1,opponents);
            const auto nextRank=KibitzerBoard::value(a,b,next,n+1);
            out.afterNext.add(e.outcomes);
            out.next.push_back({c,e.outcomes,KibitzerBoard::category(nextRank),nextRank>rank});
        }
    }
    return out;
}
} // namespace KibitzerEducation
