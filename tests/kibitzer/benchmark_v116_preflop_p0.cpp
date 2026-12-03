// P0 confirmation: reuse the public-state replay engine, freeze actions.
#define main discovery_main
#include "benchmark_v116_preflop_frequency_discovery.cpp"
#undef main
namespace P0 {
using namespace FrequencyDiscovery;
static std::vector<std::pair<std::string,Decision>> available(const Table& t){
    auto a=alternatives(t);
    if(t.canRaise(0)&&std::none_of(a.begin(),a.end(),[&](const auto& x){return x.second.action==Action::Raise&&x.second.amount==t.p[0].cash;}))
        a.push_back({"shove",{Action::Raise,t.p[0].cash,true,"P0 shove"}});
    return a;
}
static void trace(const Case& c){
    Table t=c.x.t;
    const auto hand=KibitzerPreflopRanges::decode(c.x.a,c.x.b);
    const int price=t.price(0),stack=t.p[0].cash,desired=price+2*std::max(t.bb,t.high);
    const bool chart=KibitzerPreflopRanges::valueThreeBet(hand);
    const auto d=t.hero(2800800001U);
    std::cerr<<"KK_TRACE chart "<<chart<<" price "<<price<<" stack "<<stack<<" desired "<<desired
        <<" minraise "<<t.minRaise(0)<<" half_limit "<<stack/2<<" flat_limit "<<stack/5
        <<" legacy "<<t.lastLegacy.reason<<" v7 "<<t.lastV7.reason<<" final "<<d.reason<<"\n";
    if(!chart||price>stack/4||desired<=stack/2||price<=stack/5||
       t.lastLegacy.action!=Action::Fold||t.lastV7.action!=Action::Fold||d.action!=Action::Fold||
       std::string(t.lastLegacy.reason)!="preflop-raise-fold-outside-range")
        throw std::runtime_error("KK root-cause hypothesis failed");
}
static void run(const Case& c,int draws,int profiles,const std::string& labels){
    const auto all=available(c.x.t);
    std::vector<std::pair<std::string,Decision>> a;
    std::istringstream ls(labels);std::string label;
    while(std::getline(ls,label,'+')){
        auto it=std::find_if(all.begin(),all.end(),[&](auto& x){return x.first==label;});
        if(it==all.end())throw std::runtime_error("planned action unavailable: "+label);
        a.push_back(*it);
    }
    if(a.empty())throw std::runtime_error("empty action plan");
    for(int p=0;p<profiles;++p){
        Sampler sampler(c.x,p);
        for(int j=0;j<draws;++j){
            // New disjoint direct seed domain, unique per case/profile/draw.
            const auto seed=2800800000U+std::uint32_t(c.id)*10000U+std::uint32_t(p)*1000U+std::uint32_t(j);
            std::mt19937 rng(seed);Table t=c.x.t;int attempts=0;
            const int model=j%3==0?0:j%3==1?5:6;
            if(!sampler.fill(t,rng,attempts)){
                std::cout<<c.id<<','<<p<<','<<j<<','<<model<<",unsupported,0,0,"<<attempts<<'\n';continue;
            }
            for(const auto& [label,d]:a){
                const double ev=continuation(t,d,seed,model);
                if(!std::isfinite(ev))throw std::runtime_error("nonfinite outcome");
                std::cout<<c.id<<','<<p<<','<<j<<','<<model<<','<<label<<','<<d.amount<<','
                    <<std::setprecision(17)<<ev<<','<<attempts<<'\n';
            }
        }
    }
}
}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    HandEvaluator::init();std::ifstream in(argv[1]);if(!in)throw std::runtime_error("missing plan");
    const int shard=std::stoi(argv[2]);if(shard<0||shard>=4)return 2;
    std::string line;int n=0;
    while(std::getline(in,line)){
        std::istringstream s(line);std::string phase,labels,rest;int draws,profiles;
        s>>phase>>draws>>profiles>>labels;std::getline(s,rest);
        const auto c=FrequencyDiscovery::read(rest);
        if(c.id%4!=shard)continue;
        if(draws<3||draws%3||draws>=1000||profiles<1||profiles>3)throw std::runtime_error("bad plan");
        if(phase=="KK")P0::trace(c);
        P0::run(c,draws,profiles,labels);++n;
    }
    std::cerr<<"P0 COMPLETE shard "<<shard<<" cases "<<n<<"\n";
}
