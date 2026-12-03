// Public-state counterfactual discovery. Frozen V11.6 continuation;
// no fitted changes, no actual dealt opponent cards, no selection on outcomes.
#define main previous_exact_main
#include "benchmark_v116_river_exact_optimized.cpp"
#undef main
#include <memory>
std::uint32_t researchEquitySeed=0;
namespace FrequencyDiscovery {
struct Case{int id;Snapshot x;};
static Case read(const std::string& line){
    std::istringstream s(line);Case c;auto& x=c.x;auto& t=x.t;
    char tag;std::string action;
    s>>c.id>>tag>>t.seed>>t.hand>>x.ordinal>>t.street>>t.bb>>t.dealer>>t.sb>>t.bbi>>t.high>>t.inc>>x.a>>x.b;
    if(tag!='F'||t.street!=0||t.bb<=0)throw std::runtime_error("invalid preflop snapshot");
    for(int& v:t.board){s>>v;if(v!=-1)throw std::runtime_error("future board visible");}
    for(auto& q:t.p)s>>q.cash>>q.set>>q.total>>q.action>>q.actedAt>>q.live>>q.raised>>q.paidRiver;
    std::size_t n;s>>n;if(n>400)throw std::runtime_error("invalid history");
    for(std::size_t i=0;i<n;++i){Observation o;s>>o.seat>>o.street>>o.action>>o.paid>>o.potBefore>>o.highestBefore>>o.committedBefore>>o.stackBefore>>o.players;t.hist.push_back(o);}
    int paid;s>>action>>paid;
    if(!s||action!="fold"||paid||!t.p[0].live||t.price(0)<=0||t.live()<2)
        throw std::runtime_error("not priced baseline fold");
    t.expectedChips=0;for(auto q:t.p)t.expectedChips+=q.cash+q.total;
    t.deck.fill(-1);t.deck[0]=x.a;t.deck[1]=x.b;
    t.logging=false;t.version=116;t.applyExactPolicy=true;
    x.baseline={Action::Fold,0,true,"census fold"};
    return c;
}
static std::uint32_t mix(std::uint32_t s,int ordinal,int profile,int draw){
    std::uint64_t z=(std::uint64_t(s)<<32)^std::uint32_t(ordinal)^
        (std::uint64_t(std::uint32_t(profile))<<20)^std::uint32_t(draw+2600800000U);
    z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;z=(z^(z>>27))*0x94d049bb133111ebULL;z^=z>>31;
    return std::uint32_t(z)|1U;
}
struct RangeDraw{
    int seat;
    KibitzerOpponent::Range range;
    std::discrete_distribution<std::size_t> draw;
};
struct Sampler{
    int a,b;std::vector<RangeDraw> informed;
    Sampler(const Snapshot& x,int profile):a(x.a),b(x.b){
        if(!profile)return;
        for(int i=1;i<10;++i)if(x.t.p[i].live){
            auto p=KibitzerEmpirical::posterior(a,b,x.t.board,0,i,x.t.hist,x.t.bb,
                profile==1?KibitzerEmpirical::Shape::Power:KibitzerEmpirical::Shape::TopTail);
            if(p.range.empty())throw std::runtime_error("empty inherited posterior");
            if(!p.informative)continue;
            std::vector<double> w;for(auto c:p.range)w.push_back(c.weight);
            informed.push_back({i,std::move(p.range),std::discrete_distribution<std::size_t>(w.begin(),w.end())});
        }
    }
    // Independent informed marginal draws, joint rejection on blockers.
    // Uninformed and folded seats are uniform over remaining cards. This
    // deliberately does NOT infer folded cards from their fold decisions.
    // Conditioning on no collisions is exact for this declared product model.
    bool fill(Table& t,std::mt19937& rng,int& attempts){
        for(attempts=1;attempts<=4096;++attempts){
            t.deck.fill(-1);t.deck[0]=a;t.deck[1]=b;
            uint64_t used=(1ULL<<a)|(1ULL<<b);bool ok=true;
            for(auto& q:informed){
                const auto c=q.range[q.draw(rng)];const uint64_t mask=(1ULL<<c.a)|(1ULL<<c.b);
                if(used&mask){ok=false;break;}
                used|=mask;t.deck[2*q.seat]=c.a;t.deck[2*q.seat+1]=c.b;
            }
            if(!ok)continue;
            std::vector<int> rest;for(int k=0;k<52;++k)if(!(used&(1ULL<<k)))rest.push_back(k);
            std::shuffle(rest.begin(),rest.end(),rng);std::size_t j=0;
            for(auto& v:t.deck)if(v==-1)v=rest.at(j++);
            for(int k=0;k<5;++k)t.board[k]=t.deck[20+k];
            auto sorted=t.deck;std::sort(sorted.begin(),sorted.end());
            for(int k=0;k<52;++k)if(sorted[k]!=k)throw std::runtime_error("illegal card completion");
            return true;
        }
        return false;
    }
};
static std::vector<std::pair<std::string,Decision>> alternatives(const Table& t){
    std::vector<std::pair<std::string,Decision>> out;
    const int price=t.price(0),cash=t.p[0].cash;
    out.push_back({"call",{Action::Call,price,true,"audit call"}});
    if(t.canRaise(0)){
        const int mn=t.minRaise(0);
        out.push_back({"minraise",{Action::Raise,mn,true,"audit minimum raise"}});
        // Pot-sized raise: call price + pot after call. Clamp to legal
        // min/max. Diagnostic action geometry, not a strategy threshold.
        const int pot=std::min(cash,std::max(mn,t.pot()+2*price));
        if(pot!=mn)out.push_back({"potraise",{Action::Raise,pot,true,"audit pot raise"}});
    }
    return out;
}
static double continuation(Table t,const Decision& d,std::uint32_t seed,int model){
    const int before=t.p[0].cash;
    t.seed=seed;t.opponentModel=model;t.forcePending=true;t.forced=d;
    // Identical per-deal initial streams in all action arms. Native equity
    // test shim uses an isolated seed increment per call. Divergent action
    // paths do not imply identical later random consumption.
    botRng.seed(seed^0x9e3779b9U);researchEquitySeed=seed^0x517cc1b7U;
    if(!researchEquitySeed)researchEquitySeed=1;
    t.betting(0);
    if(t.forcePending)throw std::runtime_error("forced action not exercised");
    // Once hero folds there is no further hero payoff; remaining opponents'
    // actions cannot return chips to a folded seat in a priced pot.
    if(!t.p[0].live){researchEquitySeed=0;return double(t.p[0].cash-before)/t.bb;}
    for(t.street=1;t.street<=3&&t.live()>1;++t.street){
        t.high=0;t.inc=t.bb;
        for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
        t.betting(t.next(t.dealer));
        if(!t.p[0].live){researchEquitySeed=0;return double(t.p[0].cash-before)/t.bb;}
    }
    t.settle();researchEquitySeed=0;
    return double(t.p[0].cash-before)/t.bb;
}
static void run(const Case& c,int draws){
    const auto& x=c.x;
    const auto actions=alternatives(x.t);
    for(int profile=0;profile<3;++profile){
        Sampler sampler(x,profile);
        for(int j=0;j<draws;++j){
            const auto seed=mix(x.t.seed,x.ordinal,profile,j);
            std::mt19937 rng(seed);Table t=x.t;int attempts=0;
            const int model=j%3==0?0:j%3==1?5:6;
            if(!sampler.fill(t,rng,attempts)){
                std::cout<<c.id<<','<<profile<<','<<j<<','<<model<<",unsupported,0,0,"<<attempts<<'\n';continue;
            }
            // Fold EV exactly zero relative to the pre-action cash stack;
            // hero has a positive price, hence cannot reclaim uncalled excess.
            for(const auto& [label,d]:actions){
                const double ev=continuation(t,d,seed,model);
                if(!std::isfinite(ev))throw std::runtime_error("nonfinite outcome");
                std::cout<<c.id<<','<<profile<<','<<j<<','<<model<<','<<label<<','<<d.amount<<','
                    <<std::setprecision(17)<<ev<<','<<attempts<<'\n';
            }
        }
    }
}
}
#ifndef KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
int main(int argc,char** argv){
    if(argc!=4)return 2;
    HandEvaluator::init();std::ifstream in(argv[1]);if(!in)throw std::runtime_error("missing cases");
    const int shard=std::stoi(argv[2]),draws=std::stoi(argv[3]);
    if(shard<0||shard>=4||draws<3||draws%3)return 2;
    std::string line;int n=0;
    while(std::getline(in,line)){
        auto c=FrequencyDiscovery::read(line);
        if(c.id%4!=shard)continue;
        FrequencyDiscovery::run(c,draws);++n;
    }
    std::cerr<<"COMPLETE shard "<<shard<<" cases "<<n<<" draws/profile "<<draws<<"\n";
}

#endif
