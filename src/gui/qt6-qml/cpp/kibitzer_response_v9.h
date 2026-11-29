// V9 response-aware experiments: no concealed cards, no future actions.
// Read docs/kibitzer-v9-model.md for empirical counts and limitations.
#pragma once
#include "kibitzer_empirical_model.h"
#include <numeric>
#include <limits>
#include <array>
#include <vector>
#include <map>
#include <random>

namespace KibitzerV9 {
using KibitzerOpponent::Observation;
using KibitzerOpponent::Range;
using KibitzerBoard::Board;
using KibitzerAutoplay::Action;
using KibitzerAutoplay::Decision;
using KibitzerEmpirical::Shape;
using KibitzerEmpirical::rate;
struct Frequency {int continued,observations,raised;};
// Frozen from complete public journals of Nov 28/29 V8 analysis export.
// Strict first-response extraction, not pooled with old censored prefixes.
inline constexpr std::array<Frequency,3> shoveCounts{{{11,20,0},{11,43,0},{12,58,0}}};
inline constexpr std::array<Frequency,2> riverCounts{{{1,2,0},{26,37,0}}};
inline int shoveBucket(int price,int bb){
    if(price<=0||bb<=0)return -1;
    if(price<=2LL*bb)return 0;
    if(price<=5LL*bb)return 1;
    if(price<=10LL*bb)return 2;
    return -1; // outside supported price range
}
struct Seat {int id=0,committed=0,stack=0;};
struct ShoveInput {
    int a=-1,b=-1,bb=0,pot=0,committed=0,stack=0;
    std::vector<Seat> opponents;
    std::vector<int> folded;
};
inline bool valid(const ShoveInput& in){
    if(!KibitzerBoard::valid(in.a,in.b,Board{},0)||in.bb<=0||in.pot<=0||
       in.committed<0||in.stack<=0||in.opponents.empty()||in.opponents.size()>9)return false;
    long long total=in.committed;
    const long long target=static_cast<long long>(in.committed)+in.stack;
    if(target>std::numeric_limits<int>::max())return false;
    std::set<int> ids;
    for(const auto& s:in.opponents){
        if(s.id==0||!ids.insert(s.id).second||s.committed<0||s.committed>in.bb||
           s.stack<=0)return false;
        total+=s.committed;
        const int price=static_cast<int>(std::min<long long>(s.stack,std::max(0LL,target-s.committed)));
        if(price>0&&shoveBucket(price,in.bb)<0)return false;
    }
    for(int x:in.folded){if(x!=0)return false;total+=x;}
    int maxPosted=0;
    for(auto s:in.opponents)maxPosted=std::max(maxPosted,s.committed);
    for(auto s:in.opponents)
        if(std::min(target,static_cast<long long>(s.committed)+s.stack)<maxPosted)return false;
    return total==in.pot;
}
// Full-deck percentile interval of each two-card class, including ties.
// Independent of hero's private cards: actual joint dealing accounts for
// card removal. Opponent cannot change its range based on hero's cards.
inline std::pair<double,double> percentile(int a,int b){
    static const auto intervals=[] {
        std::map<unsigned,int> counts;
        for(int x=0;x<51;++x)for(int y=x+1;y<52;++y)
            ++counts[KibitzerEmpirical::preflopRank(x,y)];
        std::map<unsigned,std::pair<double,double>> result;
        int seen=0;
        for(auto [score,n]:counts){
            result[score]={seen/1326.0,(seen+n)/1326.0};seen+=n;
        }
        return result;
    }();
    return intervals.at(KibitzerEmpirical::preflopRank(a,b));
}
inline double continueProbability(int a,int b,double q,Shape shape){
    if(q<=0)return 0;
    if(q>=1)return 1;
    auto [lo,hi]=percentile(a,b);
    const double mass=hi-lo;
    if(shape==Shape::TopTail)
        return std::clamp((hi-std::max(lo,1-q))/mass,0.0,1.0);
    return std::clamp(q*(std::pow(hi,1/q)-std::pow(lo,1/q))/mass,0.0,1.0);
}
struct Estimate {bool valid=false;double ev=0,se=0,allFold=0;int samples=0;};
struct Moments {
    double mean=0,m2=0;int n=0,folds=0;
    void add(double v,bool allFold=false){++n;double d=v-mean;mean+=d/n;m2+=d*(v-mean);folds+=allFold;}
    Estimate result()const{return {n>1,mean,n>1?std::sqrt(std::max(0.0,m2/(n-1)/n)):0,
        n?double(folds)/n:0,n};}
};
// Chips returned by hero's eligible pot tiers, less actual incremental
// risk. The pre-action pot includes hero's sunk blind. All-fold payoff
// is exactly that pot; uncalled excess is not risked.
inline double shovePayoff(const ShoveInput& in,const std::vector<bool>& calls,
                           unsigned own,const std::vector<unsigned>& values){
    long long cap=in.committed;
    std::vector<long long> contributions;
    contributions.reserve(in.opponents.size());
    const long long target=static_cast<long long>(in.committed)+in.stack;
    bool any=false;
    for(size_t i=0;i<in.opponents.size();++i){
        const auto& s=in.opponents[i];
        const long long c=calls[i]?std::min(target,static_cast<long long>(s.committed)+s.stack):s.committed;
        contributions.push_back(c);
        if(calls[i]){any=true;cap=std::max(cap,c);}
    }
    if(!any)return in.pot;
    // Hero's contribution cannot exceed the largest contested stake.
    std::set<long long> levels{cap};
    for(long long c:contributions)if(c>0&&c<cap)levels.insert(c);
    for(int c:in.folded)if(c>0&&c<cap)levels.insert(c);
    double payout=0;long long prev=0;
    for(long long l:levels){
        if(l<=0)continue;
        long long count=1;bool beaten=false;int ties=0;
        for(size_t i=0;i<contributions.size();++i)if(contributions[i]>=l){
            ++count;if(calls[i]){beaten=beaten||values[i]>own;ties+=values[i]==own;}
        }
        for(int c:in.folded)count+=c>=l;
        if(!beaten)payout+=double((l-prev)*count)/(1+ties);
        prev=l;
    }
    // Unsupported excess dead contributions are excluded by assessShove.
    return payout-double(cap-in.committed);
}
// Deal every active opponent before seeing their action. This naturally
// handles blockers, correlated cards and multiple callers without using
// independent showdown ranges or looking at actual concealed holdings.
inline Estimate simulate(const ShoveInput& in,const std::array<double,3>& q,
                         Shape shape,int samples,uint32_t seed){
    if(!valid(in)||samples<2)return {};
    for(double x:q)if(!std::isfinite(x)||x<0||x>1)return {};
    std::array<int,50> deck{};size_t d=0;
    for(int c=0;c<52;++c)if(c!=in.a&&c!=in.b)deck[d++]=c;
    std::mt19937 rng(seed);std::uniform_real_distribution<double> u(0,1);
    std::vector<bool> calls(in.opponents.size());
    std::vector<unsigned> values(in.opponents.size());
    std::vector<int> buckets;const int target=in.committed+in.stack;
    for(auto s:in.opponents)buckets.push_back(shoveBucket(std::min(s.stack,std::max(0,target-s.committed)),in.bb));
    // Precompute probabilities once per scenario, rather than evaluating
    // powers inside the deal loop. Array dimensions are physical deck size.
    double prob[3][52][52]{};
    for(int k=0;k<3;++k)for(int a=0;a<51;++a)for(int b=a+1;b<52;++b)
        prob[k][a][b]=prob[k][b][a]=continueProbability(a,b,q[k],shape);
    Moments m;const size_t cards=2*in.opponents.size()+5;
    for(int t=0;t<samples;++t){
        for(size_t i=0;i<cards;++i){
            std::uniform_int_distribution<size_t> pick(i,deck.size()-1);
            std::swap(deck[i],deck[pick(rng)]);
        }
        bool any=false;
        for(size_t i=0;i<in.opponents.size();++i){
            const int k=buckets[i];
            calls[i]=k<0||u(rng)<prob[k][deck[2*i]][deck[2*i+1]];
            any=any||calls[i];
        }
        if(!any){m.add(in.pot,true);continue;}
        Board b{};for(size_t i=0;i<5;++i)b[i]=deck[2*in.opponents.size()+i];
        const auto own=KibitzerBoard::value(in.a,in.b,b,5);
        for(size_t i=0;i<calls.size();++i)if(calls[i])
            values[i]=KibitzerBoard::value(deck[2*i],deck[2*i+1],b,5);
        m.add(shovePayoff(in,calls,own,values));
    }
    return m.result();
}
struct ShoveAssessment {
    bool valid=false;double lo=0,hi=0;
    std::array<Estimate,9> scenarios{};
};
inline ShoveAssessment assessShove(const ShoveInput& in,int samples,uint32_t seed){
    ShoveAssessment out;if(!valid(in))return out;
    // Do not guess dead side-pot allocation in sub-blind commitments.
    const long long target=static_cast<long long>(in.committed)+in.stack;
    for(auto s:in.opponents)if(s.committed>target)return out;
    for(int c:in.folded)if(c>0)return out; // first-in ordinary blinds only
    // All supported callers must reach at least the largest posted blind;
    // this avoids allocating a dead overblind to the wrong side pot.
    int maxPosted=0;for(auto s:in.opponents)maxPosted=std::max(maxPosted,s.committed);
    for(auto s:in.opponents)if(std::min(target,static_cast<long long>(s.committed)+s.stack)<maxPosted)return out;
    out.lo=std::numeric_limits<double>::infinity();out.hi=-out.lo;
    // Six observed-frequency hypotheses, plus three independent
    // top-tail benchmarks from the controlled JJ--KJ study. The latter
    // use its 258/1326 five-BB range width and the 10%, 164/1326,
    // 15.2% ten-BB sensitivity widths, not new fitted constants.
    constexpr std::array<double,3> referenceTen{{.10,164.0/1326,.152}};
    for(int i=0;i<9;++i){
        std::array<double,3> q{};
        for(size_t k=0;k<q.size();++k){
            const auto c=shoveCounts[k];const auto f=rate(c.continued,c.observations);
            q[k]=i%3==0?f.lo:i%3==1?f.point:f.hi;
        }
        if(i>=6){
            q[1]=258.0/1326;
            q[2]=referenceTen[static_cast<size_t>(i-6)];
        }
        auto x=simulate(in,q,(i>=3&&i<6)?Shape::Power:Shape::TopTail,samples,seed);
        if(!x.valid)return {};
        out.scenarios[static_cast<size_t>(i)]=x;
        out.lo=std::min(out.lo,x.ev-1.96*x.se);
        out.hi=std::max(out.hi,x.ev+1.96*x.se);
    }
    out.valid=true;return out;
}
inline Decision applyShove(Decision old,const ShoveAssessment& x,int a,int b){
    if(old.action!=Action::Raise||!x.valid)return old;
    if(a%13==12&&b%13==12)return old;
    // Same declared minimax-regret criterion as V8 calls, here for
    // shove vs fold only. No fabricated EV for a smaller raise.
    if(std::max(0.0,-x.lo)>std::max(0.0,x.hi))
        return {Action::Fold,0,true,x.hi<0?
            "v9-first-in-shove-negative-across-response-scenarios":
            "v9-first-in-shove-minimax-regret-fold"};
    return old;
}
enum class FourBetRange { Tight, Broad, Polarized };
inline bool fourBetContains(int a,int b,FourBetRange r){
    const auto c=KibitzerPreflop::cards(a,b);
    if(c.pair)return c.hi>=(r==FourBetRange::Broad?10:12);
    if(c.hi!=14)return false;
    if(c.lo>= (r==FourBetRange::Broad?12:13))return true;
    return r==FourBetRange::Polarized&&c.suited&&(c.lo==4||c.lo==5);
}
struct CallStress {bool valid=false;double lo=0,hi=0;std::array<Estimate,3> scenarios{};};
inline CallStress fourBetCall(int a,int b,int pot,int price,int samples,uint32_t seed){
    CallStress out;if(pot<=0||price<=0||samples<2)return out;
    const Board b0{};auto prior=KibitzerOpponent::uniform(a,b,b0,0);
    if(prior.empty())return out;
    out.lo=std::numeric_limits<double>::infinity();out.hi=-out.lo;
    for(size_t i=0;i<3;++i){
        auto r=prior;
        for(auto& c:r)c.weight=fourBetContains(c.a,c.b,static_cast<FourBetRange>(i))?1:0;
        if(!KibitzerOpponent::normalize(r))return {};
        const auto e=KibitzerOpponent::monteCarlo(a,b,b0,0,{r},samples,seed);
        if(!e.valid)return {};
        const double total=double(pot)+price;
        const Estimate x{true,e.equity*total-price,e.standardError*total,0,e.samples};
        out.scenarios[i]=x;
        out.lo=std::min(out.lo,x.ev-1.96*x.se);out.hi=std::max(out.hi,x.ev+1.96*x.se);
    }
    out.valid=true;return out;
}
// Only use in a genuinely closed heads-up all-in decision, and only
// when both V8 inferred ranges and independent explicit ranges agree.
// No raw showdown equity promotion in an open future-betting tree.
inline Decision applyClosedCall(Decision old,const CallStress& stress,
    const KibitzerEmpirical::Assessment& empirical,int price,int a,int b){
    if(!stress.valid||!empirical.valid||price<=0||(a%13==12&&b%13==12))return old;
    if(old.action==Action::Fold&&stress.lo>0&&empirical.lo>0)
        return {Action::Call,price,true,"v9-closed-fourbet-positive-under-both-range-families"};
    if(old.action==Action::Call&&stress.hi<0&&empirical.hi<0)
        return {Action::Fold,0,true,"v9-closed-fourbet-negative-under-both-range-families"};
    return old;
}
struct RiverCandidate {bool valid=false;int bet=0;double lo=0,hi=0;};
inline RiverCandidate riverProbe(int a,int b,const Board& board,int villain,
                  const std::vector<Observation>& history,int bb,int pot,int bet){
    RiverCandidate out;
    if(pot<=0||bet<=0||2LL*bet>pot||!KibitzerBoard::valid(a,b,board,5))return out;
    const size_t bucket=3LL*bet<=pot?0:1;
    const auto c=riverCounts[bucket];const auto q=rate(c.continued,c.observations);
    const auto rr=rate(c.raised,c.observations);
    if(!q.valid||!rr.valid)return out;
    out.bet=bet;out.lo=std::numeric_limits<double>::infinity();out.hi=-out.lo;
    // Include a uniform prior and both V8 value-selective priors. Their
    // uncertainty is not equivalent to population confidence coverage.
    for(int p=0;p<3;++p){
        Range base=p==0?KibitzerOpponent::uniform(a,b,board,5):
            KibitzerEmpirical::posterior(a,b,board,5,villain,history,bb,
                p==1?Shape::Power:Shape::TopTail).range;
        if(!KibitzerOpponent::normalize(base))return {};
        const auto e0=KibitzerOpponent::exactHU(a,b,board,5,base,{});
        if(!e0.valid)return {};
        const auto scores=KibitzerEmpirical::scores(base,board,5);
        for(Shape s:{Shape::Power,Shape::TopTail})for(double f:{q.lo,q.point,q.hi}){
            auto cont=base;if(!KibitzerEmpirical::select(cont,scores,f,s))return {};
            const auto e=KibitzerOpponent::exactHU(a,b,board,5,cont,{});
            if(!e.valid)return {};
            const double delta=(1-f)*pot+f*(e.equity*(double(pot)+2.0*bet)-bet)-e0.equity*pot;
            out.lo=std::min(out.lo,delta-rr.hi*(double(pot)+2.0*bet));
            out.hi=std::max(out.hi,delta);
        }
    }
    out.valid=true;return out;
}
inline Decision applyRiver(Decision old,const RiverCandidate& small,const RiverCandidate& half){
    if(old.action!=Action::Check)return old;
    const RiverCandidate* best=nullptr;
    for(const auto* x:{&small,&half})if(x->valid&&x->lo>0&&(!best||x->lo>best->lo))best=x;
    return best?Decision{Action::Raise,best->bet,true,"v9-terminal-river-positive-worst-tested-bet-ev"}:old;
}
} // namespace KibitzerV9
