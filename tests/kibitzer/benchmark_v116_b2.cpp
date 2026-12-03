// Diagnostic only. No B2 policy or training on concealed cards.
#define KIBITZER_FACTORIAL_AB
#define KIBITZER_FREQUENCY_AUDIT
#define KIBITZER_B2_JOURNAL
#define KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
#include "benchmark_v116_preflop_frequency_discovery.cpp"
namespace B2 {
using namespace FrequencyDiscovery;
static bool journal=false;
static std::ofstream out;
static void opportunity(const FrequencyPublic& f){
    if(!journal||f.street!=0||f.sb!=0||f.action!=Action::Fold||f.price<=0||f.maxRaise<=0)return;
    int live=0;for(int i=1;i<10;++i)if(f.p[i].live){++live;if(i!=f.bbi||f.p[i].cash==0)return;}
    if(live!=1||f.high!=f.bb||f.p[0].set!=f.bb/2)return;
    if(!std::all_of(f.hist.begin(),f.hist.end(),[](auto o){return o.street==0&&o.action==1&&o.paid==0;}))return;
    out<<"O,"<<f.seed<<','<<f.hand<<','<<f.bbi<<','<<f.hist.size()<<'\n';
}
static void hand(uint32_t seed,int hand,int bb,int sb,int bbi,const std::vector<Observation>& hist){
    if(!journal)return;
    out<<"H,"<<seed<<','<<hand<<','<<bb<<','<<sb<<','<<bbi<<'\n';
    for(auto o:hist)if(o.street==0)
        out<<"P,"<<seed<<','<<hand<<','<<o.seat<<','<<o.action<<','<<o.paid<<','<<o.potBefore<<','
           <<o.highestBefore<<','<<o.committedBefore<<','<<o.stackBefore<<','<<o.players<<'\n';
}
struct Outcome{double ev;char response;int stressFolds,stressCalls,stressRaises;};
static Outcome replay(Table t,const Decision& d,uint32_t seed,int model){
    const int before=t.p[0].cash,bb=t.bb,v=t.bbi;
    const auto offset=t.hist.size();
    if(t.live()!=2||v==0||!t.p[v].live||t.p[v].cash<=0||t.sb!=0||
       d.action!=Action::Raise||!t.canRaise(0))throw std::runtime_error("invalid SB replay");
    t.seed=seed;t.opponentModel=model;t.forcePending=true;t.forced=d;
    botRng.seed(seed^0x9e3779b9U);researchEquitySeed=seed^0x517cc1b7U;
    if(!researchEquitySeed)researchEquitySeed=1;
    t.betting(0);
    if(t.forcePending||t.hist.size()<offset+2)throw std::runtime_error("missing first response");
    const auto a=t.hist[offset],b=t.hist[offset+1];
    if(a.seat!=0||a.paid!=d.amount||a.committedBefore+a.paid<=a.highestBefore||
       b.seat!=v||b.street!=0)throw std::runtime_error("wrong first response");
    const char response=b.action==1?'F':b.committedBefore+b.paid>b.highestBefore?'R':'C';
    if(response=='C'&&b.paid!=std::min(b.stackBefore,b.highestBefore-b.committedBefore))
        throw std::runtime_error("call size mismatch");
    if(t.p[0].live){
        for(t.street=1;t.street<=3&&t.live()>1;++t.street){
            t.high=0;t.inc=t.bb;
            for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
            t.betting(t.next(t.dealer));
            if(!t.p[0].live)break;
        }
    }
    // Always settle, including folds, to check chip conservation and
    // account for uncalled excess. Fold-to-steal payoff is exact pre-pot.
    t.settle();researchEquitySeed=0;
    const double ev=double(t.p[0].cash-before)/bb;
    if(response=='F'&&std::abs(ev-double(a.potBefore)/bb)>1e-10)
        throw std::runtime_error("fold payoff not pre-action pot");
    return {ev,response,t.stressFolds,t.stressCalls,t.stressRaises};
}
static void local(const char* path,int shard){
    std::ifstream in(path);std::string line;int n=0;
    while(std::getline(in,line)){
        const auto c=read(line);
        if(c.id%2!=shard)continue;
        Table root=c.x.t;
        auto actions=alternatives(root);
        actions.erase(std::remove_if(actions.begin(),actions.end(),[](auto& x){return x.second.action!=Action::Raise;}),actions.end());
        if(actions.empty())throw std::runtime_error("missing legal raise");
        const auto scope=root.abPublic();
        if(!FactorialAB::steal(scope,c.x.baseline))throw std::runtime_error("out of SB scope");
        Sampler sampler(c.x,0);
        for(int j=0;j<64;++j){
            // Distinct completion IDs; common deck/initial RNG deliberately
            // crossed with all tested models and action arms.
            const auto seed=3300100000U+std::uint32_t(c.id)*10000U+std::uint32_t(j);
            std::mt19937 rng(seed);Table t=c.x.t;int attempts=0;
            if(!sampler.fill(t,rng,attempts))throw std::runtime_error("unsupported completion");
            for(int model:{0,7,8})for(const auto& [label,d]:actions){
                const auto o=replay(t,d,seed,model);
                if(!std::isfinite(o.ev))throw std::runtime_error("nonfinite outcome");
                if(o.ev<-double(t.p[0].cash)/t.bb-1e-9||o.ev>double(t.pot()+t.p[t.bbi].cash)/t.bb+1e-9)
                    throw std::runtime_error("payoff bounds");
                std::cout<<c.id<<','<<j<<','<<model<<','<<label<<','<<d.amount<<','<<o.response<<','
                    <<std::setprecision(17)<<o.ev<<','<<o.stressFolds<<','<<o.stressCalls<<','<<o.stressRaises<<'\n';
            }
        }
        ++n;
    }
    std::cerr<<"B2 RESPONSE COMPLETE shard "<<shard<<" states "<<n<<"\n";
}
}
static void frequencyRecord(const FrequencyPublic& f){B2::opportunity(f);}
static void b2Journal(uint32_t seed,int hand,int bb,int sb,int bbi,const std::vector<Observation>& hist){B2::hand(seed,hand,bb,sb,bbi,hist);}
int main(int argc,char** argv){
    HandEvaluator::init();
    if(argc==4&&std::string(argv[1])=="local"){B2::local(argv[2],std::stoi(argv[3]));return 0;}
    if(argc!=4)return 2;
    uint32_t seed=std::stoul(argv[1]);int model=std::stoi(argv[2]);
    B2::journal=true;B2::out.open(argv[3],std::ios::app);
    if(!B2::out)throw std::runtime_error("journal open");
    Table t(seed,116);t.opponentModel=model;t.applyExactPolicy=true;t.logging=false;
    const auto r=t.run();
    std::cout<<seed<<','<<model<<','<<r.place<<','<<r.hands<<','<<std::setprecision(17)<<r.bb<<','
        <<r.exactEligible<<','<<r.exactSelected<<','<<r.lead<<','<<r.forcedCall<<','<<r.forcedRaise<<','
        <<r.raiseUnavailable<<'\n';
}
