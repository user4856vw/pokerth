// B3: exhaustive class coverage on six fixed PUBLIC geometries.
// Discovery only, no strategic integration, no concealed historical cards.
#define KIBITZER_FACTORIAL_AB
#define KIBITZER_B3_STRESS_LIMP
#define KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
#include "benchmark_v116_preflop_frequency_discovery.cpp"
namespace B3 {
using namespace FrequencyDiscovery;
static constexpr int draws=12,shards=6;
static const char* name(Action a){
    switch(a){case Action::Fold:return "fold";case Action::Check:return "check";case Action::Call:return "call";case Action::Raise:return "raise";}
    throw std::runtime_error("bad action");
}
static std::vector<std::pair<std::string,Decision>> actions(const Table& t){
    std::vector<std::pair<std::string,Decision>> a{{"limp",{Action::Call,t.price(0),true,"B3 limp"}}};
    if(!t.canRaise(0))return a;
    const int mn=t.minRaise(0),cash=t.p[0].cash;
    const int cover=std::max(mn,std::min(cash,t.p[t.bbi].cash+t.p[t.bbi].set-t.p[0].set));
    const int pot=std::min(cover,std::max(mn,t.pot()+2*t.price(0)));
    a.push_back({"minraise",{Action::Raise,mn,true,"B3 minraise"}});
    if(pot!=mn)a.push_back({"potraise",{Action::Raise,pot,true,"B3 potraise"}});
    if(cover!=mn&&cover!=pot)a.push_back({"effective_shove",{Action::Raise,cover,true,"B3 effective shove"}});
    return a;
}
static double replay(Table t,const Decision& d,uint32_t seed,int model){
    const int before=t.p[0].cash;
    t.seed=seed;t.opponentModel=model;t.forcePending=true;t.forced=d;
    botRng.seed(seed^0x9e3779b9U);researchEquitySeed=seed^0x517cc1b7U;
    if(!researchEquitySeed)researchEquitySeed=1;
    t.betting(0);
    if(t.forcePending)throw std::runtime_error("root action not executed");
    if(t.p[0].live){
        for(t.street=1;t.street<=3&&t.live()>1;++t.street){
            t.high=0;t.inc=t.bb;
            for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
            t.betting(t.next(t.dealer));
            if(!t.p[0].live)break;
        }
    }
    t.settle();researchEquitySeed=0;
    return double(t.p[0].cash-before)/t.bb;
}
static void run(const Case& c){
    Table root=c.x.t;
    const auto pub=root.abPublic();
    if(!FactorialAB::steal(pub,c.x.baseline))throw std::runtime_error("not unopened SB");
    if(root.deck[0]!=c.x.a||root.deck[1]!=c.x.b)throw std::runtime_error("own cards");
    // All classes classified by actual V11.6, not original census action.
    // Two explicit independent public-equity seeds; disagreement not in scope.
    auto b0=root.hero(3400000000U+2U*c.id);
    auto b1=root.hero(3400000001U+2U*c.id);
    bool eligible=b0.action==Action::Fold&&b1.action==Action::Fold;
    std::cout<<"CLASS,"<<c.id<<','<<name(b0.action)<<','<<b0.amount<<','<<name(b1.action)<<','<<b1.amount<<','<<eligible<<'\n';
    if(!eligible)return;
    const auto aa=actions(root);
    for(const auto& [label,d]:aa){
        if(d.amount<=0||d.amount>root.p[0].cash||
           (d.action==Action::Call?d.amount!=root.price(0):d.amount<root.minRaise(0)))
            throw std::runtime_error("illegal planned action");
    }
    Sampler sampler(c.x,0);
    for(int j=0;j<draws;++j){
        // Unique underlying completion ID; matched across arms/models.
        const auto seed=3400100000U+100U*uint32_t(c.id)+uint32_t(j);
        std::mt19937 rng(seed);Table t=c.x.t;int attempts=0;
        if(!sampler.fill(t,rng,attempts))throw std::runtime_error("unsupported completion");
        const double lower=-double(t.p[0].cash)/t.bb;
        const double upper=double(t.pot()+t.p[t.bbi].cash)/t.bb;
        for(int model:{0,7,8})for(const auto& [label,d]:aa){
            const auto v=replay(t,d,seed,model);
            if(!std::isfinite(v)||v<lower-1e-10||v>upper+1e-10)
                throw std::runtime_error("payoff bounds");
            std::cout<<"EV,"<<c.id<<','<<j<<','<<model<<','<<label<<','<<d.amount<<','<<std::setprecision(17)<<v<<'\n';
        }
    }
}
}
#ifndef KIBITZER_B3_NO_MAIN
int main(int argc,char** argv){
    if(argc!=3)return 2;
    HandEvaluator::init();std::ifstream in(argv[1]);if(!in)throw std::runtime_error("missing grid");
    const int shard=std::stoi(argv[2]);if(shard<0||shard>=B3::shards)return 2;
    std::string line;int n=0;
    while(std::getline(in,line)){
        const auto c=FrequencyDiscovery::read(line);
        if(c.id%B3::shards!=shard)continue;
        B3::run(c);++n;
    }
    if(n!=169)throw std::runtime_error("unexpected shard count");
    std::cerr<<"B3 COMPLETE "<<shard<<" classes "<<n<<"\n";
}

#endif // KIBITZER_B3_NO_MAIN
