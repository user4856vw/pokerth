// Narrow A1 only. All other baseline policy decisions unchanged.
#define KIBITZER_FACTORIAL_AB
#define KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
#include "benchmark_v116_preflop_frequency_discovery.cpp"
#include <sys/resource.h>
namespace A1 {
using namespace FrequencyDiscovery;
static bool same(const Decision&a,const Decision&b){return a.action==b.action&&a.amount==b.amount;}
static const std::array<int,5> models{0,1,2,5,6};
static void geometryTests(){
    int tested=0,changed=0;
    for(int h=2;h<=14;++h)for(int l=2;l<=h;++l)for(int suited=0;suited<2;++suited){
        if(h==l&&suited)continue;
        const int a=h-2,b=l-2+(suited?0:13);
        for(int stack=1000;stack<=2500;stack+=25)for(int high=200;high<=500;high+=25)
        for(int committed:{0,50,100}){
            const int price=high-committed,mn=price+high-100;
            KibitzerPreflop::Input in;
            in.card0=a;in.card1=b;in.alive=6;in.roleIndex=3;in.bigBlind=100;
            in.highestSet=high;in.price=price;in.stack=stack;in.heroCommitted=committed;
            in.pot=high+150+committed;in.hasRaise=true;in.minRaise=mn;in.maxRaise=stack;
            const auto old=KibitzerPreflop::choose(in);
            FactorialAB::Public x{a,b,100,price,stack,committed,high,in.pot,mn,stack,5,1,false,false,false,false,false};
            const auto d=FactorialAB::choose(x,old,old,1);
            // Independent enumeration oracle, based on the original integer
            // chart caps rather than calling candidate eligibility.
            const bool expected=h==l&&(h==12||h==13)&&
                stack+committed>1000&&old.action==Action::Fold&&
                price<=stack/4&&price>stack/5&&price+2*high>stack/2&&mn<=stack/2;
            if(expected){
                if(d.action!=Action::Raise||d.amount!=mn||d.amount>stack/2)
                    throw std::runtime_error("A1 failed expected geometry");
                ++changed;
            }else if(!same(d,old))throw std::runtime_error("A1 out of scope");
            for(int mode:{0,2})if(!same(FactorialAB::choose(x,old,old,mode),old))
                throw std::runtime_error("disabled mode changed action");
            auto z=x;z.increases=2;if(!same(FactorialAB::choose(z,old,old,1),old))throw std::runtime_error("later raise");
            z=x;z.allin=true;if(!same(FactorialAB::choose(z,old,old,1),old))throw std::runtime_error("allin");
            z=x;z.previouslyRaised=true;if(!same(FactorialAB::choose(z,old,old,1),old))throw std::runtime_error("previous raise");
            z=x;z.minraise=0;if(!same(FactorialAB::choose(z,old,old,1),old))throw std::runtime_error("unavailable raise");
            z=x;z.maxraise=mn-1;if(!same(FactorialAB::choose(z,old,old,1),old))throw std::runtime_error("illegal size");
            ++tested;
        }
    }
    if(!changed)throw std::runtime_error("no geometry changes");
    std::cerr<<"A1 GEOMETRY PASS "<<tested<<" contexts "<<changed<<" interventions\n";
}
static void local(const char* path){
    geometryTests();
    std::ifstream in(path);std::string line;int n=0;
    while(std::getline(in,line)){
        const auto c=read(line);
        const auto cards=KibitzerPreflop::cards(c.x.a,c.x.b);
        if(!cards.pair||(cards.hi!=12&&cards.hi!=13))throw std::runtime_error("non-pair fixture");
        Table root=c.x.t;
        auto old=root.hero(3200000000U+c.id);
        root.abMode=1;auto d=root.hero(3200000000U+c.id);
        if(old.action!=Action::Fold||d.action!=Action::Raise||d.amount!=root.minRaise(0)||
           root.abA!=1||root.abB)throw std::runtime_error("fixture scope");
        Table poison=root;
        for(int i=2;i<52;++i)poison.deck[i]=i%52;
        poison.board={0,1,2,3,4};poison.opponentModel=8;poison.seed=42;
        if(!same(poison.hero(3200000000U+c.id),d))throw std::runtime_error("private state dependence");
        for(int p=0;p<3;++p){
            Sampler sampler(c.x,p);
            for(int j=0;j<300;++j){
                const auto seed=3200100000U+std::uint32_t(c.id)*10000U+std::uint32_t(p)*1000U+std::uint32_t(j);
                std::mt19937 rng(seed);Table t=c.x.t;int attempts=0;
                if(!sampler.fill(t,rng,attempts))throw std::runtime_error("unsupported range");
                const int m=models[j%5];
                const double ev=continuation(t,d,seed,m);
                if(!std::isfinite(ev))throw std::runtime_error("nonfinite outcome");
                std::cout<<c.id<<','<<p<<','<<j<<','<<m<<','<<d.amount<<','<<std::setprecision(17)<<ev<<'\n';
            }
        }
        ++n;
    }
    if(n!=5)throw std::runtime_error("fixture count");
    std::cerr<<"A1 LOCAL PASS "<<n<<" states\n";
}
}
int main(int argc,char** argv){
    HandEvaluator::init();
    if(argc==3&&std::string(argv[1])=="local"){A1::local(argv[2]);return 0;}
    if(argc!=4)return 2;
    const auto seed=std::uint32_t(std::stoul(argv[1]));int mode=std::stoi(argv[2]),model=std::stoi(argv[3]);
    if((mode!=0&&mode!=1)||std::find(A1::models.begin(),A1::models.end(),model)==A1::models.end())return 2;
    Table t(seed,116);t.abMode=mode;t.opponentModel=model;t.applyExactPolicy=true;t.logging=false;
    const auto start=std::chrono::steady_clock::now();auto r=t.run();
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    rusage u{};if(getrusage(RUSAGE_SELF,&u))throw std::runtime_error("rss");
    if((!mode&&t.abA)||t.abB)throw std::runtime_error("mode leakage");
    std::cout<<seed<<','<<mode<<','<<model<<','<<r.place<<','<<r.hands<<','<<std::setprecision(17)<<r.bb<<','
        <<r.exactEligible<<','<<r.exactSelected<<','<<r.lead<<','<<r.forcedCall<<','<<r.forcedRaise<<','
        <<r.raiseUnavailable<<','<<t.abA<<','<<t.abB<<','<<t.stressFolds<<','<<t.stressCalls<<','<<t.stressRaises<<','
        <<r.exactMs<<','<<ms<<','<<u.ru_maxrss<<'\n';
}
