#include "kibitzer_river_exact_cache.h"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace KibitzerRiverExact;
int main(){
    HandEvaluator::init();
    // Public paired-board river: Ts Tc 7d Kd Ks.
    const Board b{{34,47,5,11,37}};
    BoardCache cache(b);
    // Independent exhaustive rank-index oracle for all legal holdings
    // and both source-derived native range charts.
    cache.verify();
    const std::vector<Observation> journal{
        {0,0,5,540,240,160,0,5000,9},
        {0,1,4,816,1320,0,0,4460,2},
        {0,2,4,1826,2952,0,0,3644,2},
        {0,3,4,1253,6604,0,0,1818,2}
    };
    // Compare the optimized posterior to the existing, unoptimized
    // public-history implementation, not to the cache itself.
    const int bb=160;
    for(std::size_t i: {std::size_t(0),cache.all.size()/4,cache.all.size()/2,cache.all.size()-1}){
        const auto c=cache.all[i];
        for(int model:{3,4}){
            const auto prior=KibitzerEmpirical::posterior(c.a,c.b,b,5,0,journal,bb,
                model==3?KibitzerEmpirical::Shape::Power:KibitzerEmpirical::Shape::TopTail).range;
            const auto expected=KibitzerOpponent::exactHU(c.a,c.b,b,5,prior,{});
            assert(expected.valid);
            const double actual=cache.stress(c,model,journal,bb);
            assert(std::abs(actual-expected.equity)<1e-10);
            assert(cache.stress(c,model,journal,bb)==actual);
        }
    }
    assert(cache.posteriorHits>0&&cache.posteriorMisses>0);
    std::cout<<"RIVER_EXACT_PUBLIC_CACHE_PASS\n";
}
