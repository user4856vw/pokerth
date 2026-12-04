// P3: HU overpair value-extraction pilot; inherits tested P2 completion and continuation machinery.
// P2-only opponent models use own cards + public board/ledger, never hero cards.
#define KIBITZER_FACTORIAL_AB
#define KIBITZER_V117
#define KIBITZER_PAIR_P2
#define KIBITZER_PAIR_P3
#define KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
#include "benchmark_v116_preflop_frequency_discovery.cpp"
namespace P2 {
struct Root{int id,a,b,ordinal,paid;std::string action;Table t{0,116};};
Root readRoot(const std::string& line){
    std::istringstream s(line);Root x{};auto& t=x.t;char tag;
    s>>x.id>>tag>>t.seed>>t.hand>>x.ordinal>>t.street>>t.bb>>t.dealer>>t.sb>>t.bbi>>t.high>>t.inc>>x.a>>x.b;
    if(tag!='F'||t.street<1||t.street>3||t.bb<=0||x.a%13!=x.b%13)throw std::runtime_error("invalid root");
    int n=t.street+2;for(int& c:t.board)s>>c;
    if(!KibitzerBoard::valid(x.a,x.b,t.board,n))throw std::runtime_error("cards");
    for(int k=n;k<5;++k)if(t.board[k]!=-1)throw std::runtime_error("future card");
    for(auto& q:t.p)s>>q.cash>>q.set>>q.total>>q.action>>q.actedAt>>q.live>>q.raised>>q.paidRiver;
    std::size_t nh;s>>nh;if(nh>400)throw std::runtime_error("history");
    for(std::size_t i=0;i<nh;++i){Observation o;s>>o.seat>>o.street>>o.action>>o.paid>>o.potBefore>>o.highestBefore>>o.committedBefore>>o.stackBefore>>o.players;t.hist.push_back(o);}
    s>>x.action>>x.paid;
    if(!s||!t.p[0].live||t.live()!=2||t.price(0)!=0||x.action!="check"||x.paid||!t.canRaise(0)||t.high!=0||t.p[0].set!=0||t.p[0].raised)
        throw std::runtime_error("invalid free HU root");
    int nActive=0;
    for(int i=1;i<10;++i)if(t.p[i].live&&t.p[i].cash>0)++nActive;
    if(nActive!=1)throw std::runtime_error("no responding villain");
    for(int k=0;k<n;++k)if(t.board[k]%13>=x.a%13)throw std::runtime_error("not overpair");
    t.expectedChips=0;for(auto q:t.p)t.expectedChips+=q.cash+q.total;
    t.deck.fill(-1);t.deck[0]=x.a;t.deck[1]=x.b;t.logging=false;t.applyExactPolicy=true;t.abMode=0;
    return x;
}
struct RangeDraw{
    int seat;
    KibitzerOpponent::Range range;
    std::discrete_distribution<size_t> draw;
};
struct Sampler{
    int a,b,n;Board visible;std::vector<RangeDraw> informed;
    Sampler(const Root& x,int profile):a(x.a),b(x.b),n(x.t.street+2),visible(x.t.board){
        if(!profile)return;
        for(int i=1;i<10;++i)if(x.t.p[i].live){
            auto p=KibitzerEmpirical::posterior(a,b,visible,n,i,x.t.hist,x.t.bb,
                profile==1?KibitzerEmpirical::Shape::Power:KibitzerEmpirical::Shape::TopTail);
            if(p.range.empty())throw std::runtime_error("empty posterior");
            if(!p.informative)continue;
            std::vector<double> w;for(auto c:p.range)w.push_back(c.weight);
            informed.push_back({i,std::move(p.range),std::discrete_distribution<size_t>(w.begin(),w.end())});
        }
    }
    bool fill(Table& t,std::mt19937& rng,int& attempts){
        for(attempts=1;attempts<=4096;++attempts){
            t.deck.fill(-1);t.deck[0]=a;t.deck[1]=b;
            uint64_t used=KibitzerBoard::mask(a,b,visible,n);
            for(int k=0;k<n;++k)t.deck[20+k]=visible[k];
            bool ok=true;
            for(auto& q:informed){
                auto c=q.range[q.draw(rng)];uint64_t m=(1ULL<<c.a)|(1ULL<<c.b);
                if(used&m){ok=false;break;}used|=m;t.deck[2*q.seat]=c.a;t.deck[2*q.seat+1]=c.b;
            }
            if(!ok)continue;
            std::vector<int> rest;for(int k=0;k<52;++k)if(!(used&(1ULL<<k)))rest.push_back(k);
            std::shuffle(rest.begin(),rest.end(),rng);size_t j=0;
            for(auto& v:t.deck)if(v==-1)v=rest.at(j++);
            for(int k=0;k<5;++k)t.board[k]=t.deck[20+k];
            auto sorted=t.deck;std::sort(sorted.begin(),sorted.end());for(int k=0;k<52;++k)if(sorted[k]!=k)throw std::runtime_error("completion permutation");
            for(int k=0;k<n;++k)if(t.board[k]!=visible[k])throw std::runtime_error("visible changed");
            return true;
        }
        return false;
    }
};
struct Outcome{double ev;int paidAfter,decisionsAfter,folded,showdown,firstResponse;};
Outcome play(Table t,const Decision& d,uint32_t seed,int model,bool checkdown){
    int before=t.p[0].cash,street=t.street,nh=t.hist.size();
    t.seed=seed;t.opponentModel=model;t.forcePending=true;t.forced=d;
    t.checkCallPending=t.checkRaisePending=t.exactHeroRiver=false;
    botRng.seed(seed^0x9e3779b9U);researchEquitySeed=seed^0x517cc1b7U;
    if(!researchEquitySeed)researchEquitySeed=1;
    if(checkdown){
        // A static showdown comparison, not a legal future policy in open
        // multiway action: all active seats call the CURRENT outstanding
        // price, then check down. In HU this matches a closed street.
        if(d.action==Action::Fold)t.p[0].live=false;
        else t.pay(0,t.price(0));
        for(int i=1;i<10;++i)if(t.p[i].live&&t.p[i].cash>0)t.pay(i,t.price(i));
    }else{
        t.betting(0);
        if(t.forcePending)throw std::runtime_error("unexecuted forced action");
        for(t.street=street+1;t.street<=3&&t.live()>1&&t.p[0].live;++t.street){
            t.high=0;t.inc=t.bb;
            for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
            t.betting(t.next(t.dealer));
        }
    }
    // If hero folded in a multiway pot, no further betting is needed for
    // hero cash; settlement still returns any unmatched public excess.
    int paid=0,dec=0;bool first=true;
    for(size_t j=nh;j<t.hist.size();++j)if(t.hist[j].seat==0){if(first)first=false;else{paid+=t.hist[j].paid;++dec;}}
    int response=0;
    for(size_t j=nh;j<t.hist.size();++j)if(t.hist[j].seat!=0&&t.hist[j].street==street){const auto& o=t.hist[j];response=o.action==1?1:KibitzerOpponent::aggression(o)?4:o.action==3||o.action==6?3:2;break;}
    bool folded=!t.p[0].live,showdown=t.p[0].live&&t.live()>1;
    t.settle();researchEquitySeed=0;
    return {double(t.p[0].cash-before)/t.bb,paid,dec,folded,showdown,response};
}
void evaluate(const Root& x,int draws){
    const int cap=std::min(x.t.p[0].cash,[&](){for(int i=1;i<10;++i)if(x.t.p[i].live)return x.t.p[i].cash;return 0;}());
    int mn=x.t.minRaise(0);
    if(cap<mn||mn<=0)throw std::runtime_error("unsupported effective cap");
    std::vector<std::pair<int,Decision>> actions;
    // Candidate payments in chips; de-duplicate identical legal sizes.
    for(auto [id,target]:std::array<std::pair<int,int>,3>{{{1,x.t.pot()/3},{2,x.t.pot()/2},{3,x.t.pot()}}}){
        int paid=std::min(cap,std::max(mn,target));
        if(std::any_of(actions.begin(),actions.end(),[&](const auto& z){return z.second.amount==paid;}))continue;
        actions.push_back({id,{Action::Raise,paid,true,"P3 forced bet"}});
    }
    Decision check{Action::Check,0,true,"P3 forced check"};
    for(int profile=0;profile<3;++profile){
        Sampler sampler(x,profile);
        for(int j=0;j<draws;++j){
            uint32_t seed=3830000000U+1000U*x.id+200U*profile+j;
            Table t=x.t;std::mt19937 rng(seed);int attempts=0;
            if(!sampler.fill(t,rng,attempts)){
                std::cout<<x.id<<','<<profile<<','<<j<<",unsupported,"<<attempts<<'\n';continue;
            }
            for(int model:{0,9,10,11}){
                const auto base=play(t,check,seed,model,false);
                for(const auto& [id,action]:actions){
                    const auto bet=play(t,action,seed,model,false);
                    if(bet.firstResponse!=1&&bet.firstResponse!=3&&bet.firstResponse!=4)throw std::runtime_error("missing priced response");
                    std::cout<<x.id<<','<<profile<<','<<j<<','<<model<<','<<id<<','<<action.amount<<','<<attempts<<','<<std::setprecision(17)
                        <<bet.ev-base.ev<<','<<base.ev<<','<<bet.ev<<','<<bet.paidAfter<<','<<bet.folded<<','<<bet.showdown<<','<<bet.firstResponse<<'\n';
                }
            }
        }
    }
}
}
int main(int argc,char** argv){
    if(argc!=4)return 2;
    HandEvaluator::init();std::ifstream in(argv[1]);if(!in)return 2;
    int shard=std::stoi(argv[2]),draws=std::stoi(argv[3]);if(shard<0||shard>=8||draws<1||draws>128)return 2;
    std::string line;int n=0;
    while(std::getline(in,line)){auto x=P2::readRoot(line);if(x.id%8!=shard)continue;P2::evaluate(x,draws);++n;}
    std::cerr<<"P3 COMPLETE "<<shard<<" states "<<n<<" draws/profile "<<draws<<'\n';
}
