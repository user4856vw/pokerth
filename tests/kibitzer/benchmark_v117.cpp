// Four-arm V11.7 research candidate; V11.6 stays frozen.
#define KIBITZER_FACTORIAL_AB
#define KIBITZER_V117
#define KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
#include "benchmark_v116_preflop_frequency_discovery.cpp"
#include <sys/resource.h>
namespace V117 {
using namespace FrequencyDiscovery;
static bool same(const Decision&a,const Decision&b){return a.action==b.action&&a.amount==b.amount;}
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static int settlement(Table t,const Decision& d,int response){
    const int v=t.bbi,before=t.p[0].cash,vc=t.p[v].cash,P=t.pot();
    const int S=std::min(before,vc+t.p[v].set-t.p[0].set),V=S+t.p[0].set-t.p[v].set;
    const int h[7]={t.deck[0],t.deck[1],t.board[0],t.board[1],t.board[2],t.board[3],t.board[4]};
    const int o[7]={t.deck[2*v],t.deck[2*v+1],t.board[0],t.board[1],t.board[2],t.board[3],t.board[4]};
    auto hr=HandEvaluator::value(h),vr=HandEvaluator::value(o);
    const int expected=response==1?P:hr>vr?P+V:hr==vr?(P+S+V)/2-S:-S;
    check(t.bb%2==0&&(P+S+V)%2==0,"odd pot");
    check(d.action==Action::Raise&&d.amount>=S&&d.amount>=t.minRaise(0)&&d.amount<=before,"root legal");
    auto n=t.hist.size();
    t.scriptedBB=response;t.forcePending=true;t.forced=d;
    t.betting(0);
    check(!t.forcePending&&t.hist.size()==n+2,"closed preflop");
    check(t.hist[n].seat==0&&t.hist[n].paid==d.amount&&t.hist[n+1].seat==v,"actual root action");
    check(response==1?t.hist[n+1].action==1:t.hist[n+1].paid==V,"actual response");
    for(t.street=1;t.street<=3&&t.live()>1;++t.street){
        t.high=0;t.inc=t.bb;
        for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
        t.betting(t.next(t.dealer));
    }
    check(t.hist.size()==n+2,"unexpected postflop action");
    t.settle();
    check(t.p[0].cash-before==expected,"incorrect settlement");
    check(t.p[v].cash-vc==P-expected,"incorrect villain settlement");
    return response==1?0:hr>vr?1:hr==vr?2:3;
}
static void fixtures(const char* path){
    std::ifstream in(path);std::string line;int na=0,nb=0,nt=0;
    std::array<int,4> outcomes{};
    while(std::getline(in,line)){
        std::istringstream ss(line);char phase;ss>>phase;std::string rest;std::getline(ss,rest);
        const auto c=read(rest);Table t=c.x.t;
        auto d0=t.hero(3700000000U+c.id);
        check(d0.action==Action::Fold,"root baseline not fold");
        for(int m=0;m<4;++m){
            Table z=t;z.abMode=m;auto d=z.hero(3700000000U+c.id);
            bool active=(phase=='A'&&(m&1))||(phase=='B'&&(m&2));
            if(active){
                check(d.action==Action::Raise&&z.abA==int(phase=='A')&&z.abB==int(phase=='B'),"intervention mismatch");
                if(phase=='A')check(d.amount==z.minRaise(0),"A1 payment");
                else check(d.amount==B4A::raiseAmount(t.b4Public(d0),B4A::caps),"B4a payment");
                Table poison=t;poison.abMode=m;
                for(int i=2;i<52;++i)poison.deck[i]=i%52;
                poison.board={0,1,2,3,4};poison.opponentModel=8;poison.seed=42;
                check(same(poison.hero(3700000000U+c.id),d),"private state influence");
            }else check(same(d,d0)&&!z.abA&&!z.abB,"unexpected intervention");
        }
        if(phase=='A'){++na;continue;}
        check(phase=='B',"phase");++nb;
        t.abMode=2;auto d=t.hero(3700000000U+c.id);Sampler sampler(c.x,0);
        for(int j=0;j<64;++j){
            std::mt19937 rng(3700100000U+c.id*1000U+j);Table z=t;int attempts=0;
            check(sampler.fill(z,rng,attempts),"completion");
            for(int response:{1,2}){++outcomes[settlement(z,d,response)];++nt;}
        }
    }
    check(na==5&&nb==17,"fixture coverage");
    // All four payoff branches and minimum raise > effective cover,
    // both unequal-stack orientations, use real betting and settlement.
    for(bool shortHero:{false,true})for(int S:{51,75,149,150,151,275}){
        Table t(1,116);t.logging=false;t.bb=100;t.street=0;t.sb=t.dealer=0;t.bbi=1;t.high=t.inc=100;
        for(auto& q:t.p){q.cash=q.set=q.total=q.action=0;q.live=false;q.actedAt=-1;}
        t.p[0].cash=shortHero?S:S+200;t.p[1].cash=shortHero?S+200:S-50;
        t.p[0].live=t.p[1].live=true;t.p[0].set=t.p[0].total=50;t.p[1].set=t.p[1].total=100;
        t.expectedChips=t.p[0].cash+t.p[1].cash+150;
        // Royal flush on board gives exact tie. Own AA is a deliberate
        // synthetic guard fixture, not a claim that baseline folds AA.
        t.deck.fill(-1);t.deck[0]=12;t.deck[1]=25;t.deck[2]=0;t.deck[3]=13;
        t.board={34,35,36,37,38}; // suit 2, ten through ace
        const Decision fold{Action::Fold,0,true,"synthetic"};
        int paid=B4A::raiseAmount(t.b4Public(fold),B4A::caps);
        check(paid==std::max(S,t.minRaise(0)),"synthetic effective sizing");
        const Decision d{Action::Raise,paid,true,"synthetic"};
        for(int response:{1,2}){++outcomes[settlement(t,d,response)];++nt;}
    }
    for(int n:outcomes)check(n>0,"missing payoff branch");
    std::cout<<"FIXTURES PASS A="<<na<<" B="<<nb<<" settlements="<<nt
        <<" fold="<<outcomes[0]<<" win="<<outcomes[1]<<" tie="<<outcomes[2]<<" loss="<<outcomes[3]<<"\n";
}
}
int main(int argc,char** argv){
    HandEvaluator::init();
    if(argc==3&&std::string(argv[1])=="fixtures"){V117::fixtures(argv[2]);return 0;}
    if(argc!=4)return 2;
    const auto seed=std::uint32_t(std::stoul(argv[1]));int mode=std::stoi(argv[2]),model=std::stoi(argv[3]);
    if(mode<0||mode>3||!(model==0||model==1||model==2||model==5||model==6||model==7||model==8))return 2;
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
