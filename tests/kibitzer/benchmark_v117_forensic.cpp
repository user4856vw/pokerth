// Read-only forensic replay of frozen V11.7; public-only EV evaluation.
#define KIBITZER_FACTORIAL_AB
#define KIBITZER_V117
#define KIBITZER_V117_FORENSIC
#define KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
#include "benchmark_v116_preflop_frequency_discovery.cpp"
namespace Forensic {
using namespace FrequencyDiscovery;
static double replay(Table t,const Decision& d,uint32_t seed,int model){
    const int before=t.p[0].cash;
    t.seed=seed;t.abMode=0;t.forensic=false;t.logging=false;t.opponentModel=model;
    t.forcePending=true;t.forced=d;
    botRng.seed(seed^0x9e3779b9U);researchEquitySeed=seed^0x517cc1b7U;
    if(!researchEquitySeed)researchEquitySeed=1;
    t.betting(0);
    if(t.forcePending)throw std::runtime_error("unexecuted");
    if(t.p[0].live)for(t.street=1;t.street<=3&&t.live()>1;++t.street){
        t.high=0;t.inc=t.bb;
        for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
        t.betting(t.next(t.dealer));
        if(!t.p[0].live)break;
    }
    t.settle();researchEquitySeed=0;
    return double(t.p[0].cash-before)/t.bb;
}
static void eval(const Case& c,char phase,int selected,int actualModel){
    Table root=c.x.t;
    auto baseline=root.hero(3800000000U+c.id);
    if(baseline.action!=Action::Fold)throw std::runtime_error("baseline not fold");
    root.abMode=phase=='A'?1:2;
    auto chosen=root.hero(3800000000U+c.id);
    if(chosen.action!=Action::Raise||chosen.amount!=selected)throw std::runtime_error("candidate mismatch");
    root.abMode=0;
    std::vector<std::pair<std::string,Decision>> a{{"fold",{Action::Fold,0,true,"audit fold"}},{"call",{Action::Call,root.price(0),true,"audit call"}}};
    auto add=[&](std::string name,int paid){
        if(!root.canRaise(0)||paid<root.minRaise(0)||paid>root.p[0].cash)throw std::runtime_error("illegal arm");
        for(const auto& [label,d]:a)if(d.action==Action::Raise&&d.amount==paid)return;
        a.push_back({name,{Action::Raise,paid,true,"audit raise"}});
    };
    add("selected",selected);add("minraise",root.minRaise(0));
    add("potraise",std::min(root.p[0].cash,std::max(root.minRaise(0),root.pot()+2*root.price(0))));
    add("shove",root.p[0].cash);
    std::set<int> models{0,actualModel};
    if(phase=='A'){models.insert(5);models.insert(6);}
    else{models.insert(7);models.insert(8);}
    int profiles=phase=='A'?3:1,draws=phase=='A'?48:96;
    for(const auto& [label,d]:a)std::cout<<"ARM,"<<c.id<<','<<label<<','<<d.amount<<'\n';
    for(int p=0;p<profiles;++p){
        Sampler sampler(c.x,p);
        for(int j=0;j<draws;++j){
            auto seed=3810000000U+1000U*c.id+100U*p+j;
            Table t=c.x.t;std::mt19937 rng(seed);int attempts=0;
            if(!sampler.fill(t,rng,attempts))throw std::runtime_error("unsupported sampling");
            for(int m:models){
                double fold=replay(t,a[0].second,seed,m);
                if(!std::isfinite(fold))throw std::runtime_error("nonfinite fold");
                for(std::size_t k=1;k<a.size();++k){
                    auto v=replay(t,a[k].second,seed,m);
                    if(!std::isfinite(v))throw std::runtime_error("nonfinite payoff");
                    std::cout<<"EV,"<<c.id<<','<<p<<','<<j<<','<<m<<','<<a[k].first<<','<<std::setprecision(17)<<v-fold<<'\n';
                }
            }
        }
    }
}
}
int main(int argc,char** argv){
    HandEvaluator::init();
    if(argc==5&&std::string(argv[1])=="trace"){
        uint32_t seed=std::stoul(argv[2]);int mode=std::stoi(argv[3]),model=std::stoi(argv[4]);
        Table t(seed,116);t.abMode=mode;t.opponentModel=model;t.applyExactPolicy=true;t.logging=false;t.forensic=true;
        auto r=t.run();
        std::cout<<seed<<','<<mode<<','<<model<<','<<r.place<<','<<r.hands<<','<<std::setprecision(17)<<r.bb<<','
            <<r.exactEligible<<','<<r.exactSelected<<','<<r.lead<<','<<r.forcedCall<<','<<r.forcedRaise<<','
            <<r.raiseUnavailable<<','<<t.abA<<','<<t.abB<<','<<t.stressFolds<<','<<t.stressCalls<<','<<t.stressRaises<<",0,0,0\n";
    }else if(argc==4&&std::string(argv[1])=="eval"){
        std::ifstream in(argv[2]);if(!in)throw std::runtime_error("plan");
        int shard=std::stoi(argv[3]);if(shard<0||shard>=8)return 2;
        std::string line;
        while(std::getline(in,line)){
            std::istringstream ss(line);char phase;int paid,model;ss>>phase>>paid>>model;
            std::string rest;std::getline(ss,rest);auto c=FrequencyDiscovery::read(rest);
            if(c.id%8==shard)Forensic::eval(c,phase,paid,model);
        }
    }else return 2;
}
