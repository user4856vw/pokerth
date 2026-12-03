#define KIBITZER_FACTORIAL_AB
#define KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
#include "benchmark_v116_preflop_frequency_discovery.cpp"
#include <sys/resource.h>
namespace ABTest {
using namespace FrequencyDiscovery;
static bool same(const Decision&a,const Decision&b){return a.action==b.action&&a.amount==b.amount;}
static void geometryTests(){
    int tests=0,changes=0;
    // Existing chart membership and exact integer geometry boundaries.
    for(int h=2;h<=14;++h)for(int l=2;l<=h;++l)for(int suited=0;suited<2;++suited){
        if(h==l&&suited)continue;
        int a=h-2,b=l-2+(suited?0:13);
        for(int stack=1000;stack<=2500;stack+=25)for(int price=200;price<=500;price+=25){
            KibitzerPreflop::Input in;
            in.card0=a;in.card1=b;in.alive=6;in.roleIndex=3;in.bigBlind=100;
            in.highestSet=price;in.price=price;in.stack=stack;in.pot=price+150;
            in.hasRaise=true;in.minRaise=2*price-100;in.maxRaise=stack;
            const auto old=KibitzerPreflop::choose(in);
            FactorialAB::Public x{a,b,100,price,stack,0,price,in.pot,in.minRaise,stack,5,1,false,false,false,false,false};
            auto d=FactorialAB::choose(x,old,old,1);
            const bool qualifies=FactorialAB::geometry(x,old,old);
            if(qualifies){
                if(d.action!=Action::Raise||d.amount!=in.minRaise||d.amount>stack/2)throw std::runtime_error("A bound");
                ++changes;
            }else if(!same(d,old))throw std::runtime_error("A outside scope");
            auto z=x;z.increases=2;if(!same(FactorialAB::choose(z,old,old,1),old))throw std::runtime_error("later raise");
            z=x;z.allin=true;if(!same(FactorialAB::choose(z,old,old,1),old))throw std::runtime_error("allin");
            z=x;z.minraise=0;if(!same(FactorialAB::choose(z,old,old,1),old))throw std::runtime_error("unavailable");
            if(!same(FactorialAB::choose(x,old,old,0),old))throw std::runtime_error("baseline");
            ++tests;
        }
    }
    if(!changes)throw std::runtime_error("geometry test empty");
    const Decision fold{Action::Fold,0,true,"test"};
    FactorialAB::Public b{1,2,100,50,1000,50,100,150,150,1000,1,0,false,false,true,true,true};
    if(FactorialAB::choose(b,fold,fold,2).amount!=250)throw std::runtime_error("pot sizing");
    auto q=b;q.unopened=false;if(!same(FactorialAB::choose(q,fold,fold,2),fold))throw std::runtime_error("limper");
    q=b;q.heroSB=false;if(!same(FactorialAB::choose(q,fold,fold,2),fold))throw std::runtime_error("not SB");
    q=b;q.allin=true;if(!same(FactorialAB::choose(q,fold,fold,2),fold))throw std::runtime_error("allin SB");
    q=b;q.stack=q.maxraise=180;if(FactorialAB::choose(q,fold,fold,2).amount!=180)throw std::runtime_error("cap");
    std::cout<<"GEOMETRY PASS "<<tests<<" contexts "<<changes<<" interventions\n";
}
static void local(const char* path,int shard){
    geometryTests();
    std::ifstream in(path);std::string line;int n=0;
    while(std::getline(in,line)){
        std::istringstream ss(line);std::string phase,rest;int draws,profiles;ss>>phase>>draws>>profiles;std::getline(ss,rest);
        const auto c=read(rest);if(c.id%4!=shard)continue;
        const int mode=phase=="A"?1:2;
        Table root=c.x.t;auto old=root.hero(3100000000U+c.id);
        root.abMode=mode;const auto d=root.hero(3100000000U+c.id);
        if(old.action!=Action::Fold||d.action!=Action::Raise||
           (mode==1?root.abA!=1:root.abB!=1))throw std::runtime_error("fixture does not exercise candidate");
        // Poison unused hidden deck, future board, actual model and seed:
        // same public snapshot and isolated explicit equity RNG.
        Table poisoned=root;poisoned.abA=poisoned.abB=0;
        for(int i=2;i<52;++i)poisoned.deck[i]=i%52;
        poisoned.board={0,1,2,3,4};poisoned.opponentModel=8;poisoned.seed=42;
        const auto check=poisoned.hero(3100000000U+c.id);
        if(!same(check,d))throw std::runtime_error("private state influenced candidate");
        std::cerr<<"LOCAL "<<c.id<<" "<<phase<<" size "<<d.amount<<" reason "<<d.reason<<"\n";
        for(int p=0;p<profiles;++p){
            Sampler sampler(c.x,p);
            for(int j=0;j<draws;++j){
                const auto seed=3100100000U+std::uint32_t(c.id)*10000U+std::uint32_t(p)*1000U+std::uint32_t(j);
                std::mt19937 rng(seed);Table t=c.x.t;int attempts=0;
                if(!sampler.fill(t,rng,attempts))throw std::runtime_error("unsupported sampled range");
                const int m=phase=="A"?std::array<int,3>{0,5,6}[j%3]:std::array<int,3>{0,7,8}[j%3];
                const double ev=continuation(t,d,seed,m);
                if(!std::isfinite(ev))throw std::runtime_error("nonfinite local");
                std::cout<<"LOCAL_RESULT,"<<c.id<<','<<phase<<','<<p<<','<<j<<','<<m<<','<<d.amount<<','<<std::setprecision(17)<<ev<<'\n';
            }
        }
        ++n;
    }
    std::cerr<<"LOCAL COMPLETE "<<n<<"\n";
}
}
int main(int argc,char** argv){
    HandEvaluator::init();
    if(argc==4&&std::string(argv[1])=="local"){ABTest::local(argv[2],std::stoi(argv[3]));return 0;}
    if(argc!=4)return 2;
    const auto seed=std::uint32_t(std::stoul(argv[1]));int mode=std::stoi(argv[2]),model=std::stoi(argv[3]);
    if(mode<0||mode>3||!(model==0||model==5||model==6||model==7||model==8))return 2;
    Table t(seed,116);t.abMode=mode;t.opponentModel=model;t.applyExactPolicy=true;t.logging=false;
    const auto start=std::chrono::steady_clock::now();auto r=t.run();
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    rusage u{};if(getrusage(RUSAGE_SELF,&u))throw std::runtime_error("rss");
    if((!(mode&1)&&t.abA)||(!(mode&2)&&t.abB))throw std::runtime_error("mode leakage");
    std::cout<<seed<<','<<mode<<','<<model<<','<<r.place<<','<<r.hands<<','<<std::setprecision(17)<<r.bb<<','
        <<r.exactEligible<<','<<r.exactSelected<<','<<r.lead<<','<<r.forcedCall<<','<<r.forcedRaise<<','
        <<r.raiseUnavailable<<','<<t.abA<<','<<t.abB<<','<<t.stressFolds<<','<<t.stressCalls<<','<<t.stressRaises<<','
        <<r.exactMs<<','<<ms<<','<<u.ru_maxrss<<'\n';
}
