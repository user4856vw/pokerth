// Compare the deck-free release implementation against the frozen
// simulator oracle. This translation unit deliberately contains the
// simulator only on the test side; production never links it.
#define main archived_benchmark_main
#include "benchmark_v116_river_exact_optimized.cpp"
#undef main
#include "kibitzer_river_public_solver.h"

namespace P=KibitzerRiverPublic;
static Snapshot oracle(const P::State& s){
    Snapshot x;x.a=s.a;x.b=s.b;x.kind=1;
    auto& t=x.t;t.board=s.board;t.hist=s.hist;t.street=s.street;
    t.bb=s.bb;t.dealer=s.dealer;t.high=s.high;t.inc=s.inc;
    t.version=116;t.exactHeroRiver=true;t.logging=false;
    t.deck.fill(-1);t.deck[0]=s.a;t.deck[1]=s.b;
    t.expectedChips=0;
    for(int i=0;i<P::seatCount;++i){
        const auto q=s.p[i];
        t.p[i]={q.cash,q.set,q.total,q.action,q.actedAt,q.live,q.raised,q.paidRiver};
        t.expectedChips+=q.cash+q.total;
    }
    return x;
}
static void compare(const P::State& s){
    assert(s.validRoot());
    auto x=oracle(s);
    // Compare every modeled continuation payoff, not merely the
    // selected root action (which could hide equal/opposite errors).
    KibitzerRiverExact::BoardCache cache(s.board);
    ExactRiver::Solver archived(x,cache);
    std::array<KibitzerOpponent::Range,3> priors;
    for(int p=0;p<3;++p)priors[p]=rangeFor(x,s.villain(),p,s.hist);
    const auto fresh=P::solve(s);
    int chosen=0;double best=0;
    P::Matrix ev{};
    for(int model=0;model<P::modelCount;++model)
        for(int arm=0;arm<P::armCount;++arm){
            ev[model][arm]=archived.run(model,arm,priors);
            for(int p=0;p<P::priorCount;++p)
                assert(std::abs(fresh.ev[model][arm][p]-ev[model][arm][p])<=P::massTolerance);
        }
    for(int arm=1;arm<P::armCount;++arm){
        double lower=std::numeric_limits<double>::infinity();
        for(int model=0;model<P::modelCount;++model)for(int p=0;p<P::priorCount;++p)
            lower=std::min(lower,ev[model][arm][p]-ev[model][0][p]);
        if(lower>best+P::massTolerance){chosen=arm;best=lower;}
    }
    assert(fresh.arm==chosen&&std::abs(fresh.margin-best)<=P::massTolerance);
    std::cout<<"RIVER_MATRIX_PARITY arm "<<chosen<<" worst-case delta "<<best<<" BB\n";
    // Ordinary exact hero continuation on a priced river.
    auto next=s;
    P::apply(next,0,{Action::Check,0,1});
    P::apply(next,next.villain(),{Action::Raise,next.bb,1});
    if(next.price(0)>0){
        auto old=oracle(next).t;
        const auto a=next.hero(),b=old.hero(1);
        assert(a.action==b.action&&a.amount==b.amount&&std::string_view(a.reason)==b.reason);
    }
}
int main(){
    HandEvaluator::init();
    // Public synthetic roots: nonadjacent opponent, folded money,
    // asymmetric stacks, different betting positions and board texture.
    P::State s;
    s.a=10;s.b=23;s.board={{36,6,40,39,2}}; // three queens, unpaired board
    s.bb=20;s.inc=20;s.dealer=0;
    s.p[0]={900,0,100,0,-1,true,false,false};
    s.p[7]={899,0,100,2,0,true,false,false};
    s.p[3]={999,0,1,1,-1,false,false,false};
    s.hist.push_back({7,3,2,0,201,0,0,899,2});
    // 201-chip pot: tie odd chip goes clockwise after dealer (seat 7).
    assert(s.settledHeroCash(0)==1101);
    assert(s.settledHeroCash(1)==1000);
    assert(s.settledHeroCash(2)==900);
    compare(s);
    // Opponent's short effective stack: cap, short raises and refunds.
    auto t=s;t.dealer=7;t.p[7].cash=35;t.p[7].action=0;t.p[7].actedAt=-1;
    t.hist.clear();t.a=12;t.b=25;t.board={{38,9,22,44,41}};
    assert(t.settledHeroCash(1)==1001); // odd chip now goes to hero
    compare(t);
    auto refund=s;refund.p[0].cash-=60;refund.p[0].total+=60;
    refund.p[0].set=60;refund.high=60;
    assert(refund.settledHeroCash(2)==900); // unmatched 60 refunded
    auto bad=s;bad.board[0]=bad.a;assert(!bad.validRoot());
    bad=s;bad.p[7].cash=0;assert(!bad.validRoot());
    bad=s;bad.p[0].set=1;assert(!bad.validRoot());
    bad=s;bad.p[3].live=true;assert(!bad.validRoot());
    std::cout<<"PUBLIC_RIVER_SOLVER_PARITY_PASS\n";
}
