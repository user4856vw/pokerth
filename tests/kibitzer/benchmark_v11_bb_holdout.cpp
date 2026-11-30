// Conditional preflop-state experiment, using the existing native AI4 / V10 adapter.
// The only intervention is one call in place of a V10 fold; all subsequent
// decisions use the unchanged V10 policy. No tournament-policy changes.
#define main previous_tournament_main
#include "benchmark_v10_tournaments.cpp"
#undef main
#include "holecardsrange.h"
#include "kibitzer_bb_defense_v11.h"
#include <iomanip>
#include <string>
using Pair=std::array<int,2>;
using Combos=std::vector<Pair>;
constexpr int holdoutDeals=2000;
struct Scenario{int rank,suited,depth,kind,open2,n,profile;};
static const HoleCardsRange tightOpen("66+, ATs+, KTs+, QTs+, JTs, AJo+, KQo");
static const HoleCardsRange wideOpen("22+, A2s+, K7s+, Q8s+, J8s+, T8s+, 97s+, 87s, 76s, 65s, A9o+, KTo+, QTo+, JTo");
static const HoleCardsRange tightFlat("55+, ATs+, KJs+, QJs, AQo+");
static const HoleCardsRange wideFlat("22+, A9s+, KTs+, QTs+, JTs, T9s, 98s, AJo+, KQo");
static const HoleCardsRange threeBet("JJ+, AKs, AQs, AKo");
static const HoleCardsRange limpWide("22-TT, A2s+, K9s+, QTs+, J9s+, T9s, 98s, 87s, 76s, 65s, 54s");
static const HoleCardsRange limpTight("22-TT, A9s+, KTs+, QTs+, JTs, T9s, 98s");
Combos combos(const HoleCardsRange& r,bool excludeThreeBet=false){
    Combos c;for(int a=0;a<52;++a)for(int b=a+1;b<52;++b)
        if(r.contains(a,b)&&(!excludeThreeBet||!threeBet.contains(a,b)))c.push_back({a,b});
    if(c.empty())throw std::runtime_error("empty experimental range");return c;
}
// Profiles 0 and 1 retain the prior experiment's ranges, profile 2
// deliberately tightens the opener as a predeclared external stress case.
static const HoleCardsRange stressOpen("77+, AJs+, KQs, AQo+");
// depth is twice BB units here: 12..20 gives 6, 6.5, ... 10.
std::vector<Scenario> grid(){
    std::vector<Scenario> out;
    for(int r:{6,7})for(int depth2=12;depth2<=20;++depth2)
        for(int profile:{0,1,2})out.push_back({r,1,depth2,0,4,1,profile});
    return out;
}
static void deal(Table& t,const Scenario& s,std::mt19937& rng,
                 const Combos& opener,const Combos& caller,const Combos& limper){
    // Conditional on hero class: random suit pattern. All opponent
    // ranges are sampled jointly with complete rejection on collisions.
    std::uniform_int_distribution<int> suit(0,3);
    int h=suit(rng),l=s.suited?h:suit(rng);
    if(!s.suited)while(l==h)l=suit(rng);
    t.deck[0]=h*13+12;t.deck[1]=l*13+s.rank;
    uint64_t known=(1ULL<<t.deck[0])|(1ULL<<t.deck[1]);
    std::vector<std::pair<int,const Combos*>> constrained;
    if(s.kind==0)for(int j=9-s.n;j<=8;++j)
        constrained.push_back({j,j==9-s.n?&opener:&caller});
    else for(int j=3;j<3+s.n;++j)constrained.push_back({j,&limper});
    uint64_t used=0;bool accepted=false;
    for(int attempt=0;attempt<100000;++attempt){
        used=known;bool ok=true;
        for(auto [j,range]:constrained){
            std::uniform_int_distribution<size_t> pick(0,range->size()-1);
            auto pair=(*range)[pick(rng)];uint64_t bits=(1ULL<<pair[0])|(1ULL<<pair[1]);
            if(used&bits){ok=false;break;}used|=bits;t.deck[2*j]=pair[0];t.deck[2*j+1]=pair[1];
        }
        if(ok){accepted=true;break;}
    }
    if(!accepted)throw std::runtime_error("joint deal rejection limit");
    std::vector<int> rest;for(int i=0;i<52;++i)if(!(used&(1ULL<<i)))rest.push_back(i);
    std::shuffle(rest.begin(),rest.end(),rng);size_t pos=0;
    for(int j=1;j<10;++j)if(std::none_of(constrained.begin(),constrained.end(),[&](auto v){return v.first==j;})){
        t.deck[2*j]=rest.at(pos++);t.deck[2*j+1]=rest.at(pos++);
    }
    for(int j=20;j<52;++j)t.deck[j]=rest.at(pos++);
    for(int j=0;j<5;++j)t.board[j]=t.deck[20+j];
    auto check=t.deck;std::sort(check.begin(),check.end());
    for(int j=0;j<52;++j)assert(check[j]==j);
}
static void action(Table& t,int i,int act,int paid){
    auto& q=t.p[i];
    t.hist.push_back({i,0,act,paid,t.pot(),t.high,q.set,q.cash,t.live()});
    if(act==1)q.live=false;else t.pay(i,paid);
    if(act==5){t.inc=q.set-t.high;t.high=q.set;q.raised=true;}
    q.action=act;q.actedAt=t.high;
}
static void setup(Table& t,const Scenario& s){
    t.bb=100;t.hand=1;t.street=0;t.inc=t.high=t.bb;
    t.expectedChips=10*s.depth*t.bb;
    for(auto& q:t.p){q=Player{};q.cash=s.depth*t.bb;}
    t.dealer=s.kind==0?8:0;t.sb=s.kind==0?9:1;t.bbi=s.kind==0?0:2;
    t.pay(t.sb,t.bb/2);t.pay(t.bbi,t.bb);
    if(s.kind==0){
        int target=s.open2*t.bb/2;
        for(int j=1;j<=9;++j){
            if(j==9-s.n)action(t,j,5,target);
            else if(j>9-s.n&&j<=8)action(t,j,3,target);
            else action(t,j,1,0);
        }
        assert(t.live()==s.n+1&&t.pot()==target*s.n+150);
        for(int j=1;j<10;++j)if(t.p[j].live)assert(t.p[j].actedAt==target&&t.p[j].set==target);
    }else{
        for(int j=3;j<10;++j)action(t,j,j<3+s.n?3:1,j<3+s.n?t.bb:0);
        assert(t.live()==s.n+3&&t.pot()==s.n*t.bb+150);
        assert(t.p[t.sb].actedAt<0&&t.p[t.bbi].actedAt<0);
    }
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    const auto cells=grid();int index=std::stoi(argv[1]);
    if(index<0||index>=int(cells.size()))return 2;
    const auto s=cells[index];HandEvaluator::init();
    const auto opener=combos(s.profile==2?stressOpen:s.profile==1?tightOpen:wideOpen);
    const auto caller=combos(wideFlat,true),limper=combos(limpWide);
    // New nonoverlapping seeds, not used to select the minraise subset.
    const uint32_t base=800000000U+uint32_t(index)*100003U;
    botRng.seed(base^0x9e3779b9U);
    for(int run=0;run<holdoutDeals;++run){
        uint32_t seed=base+uint32_t(run);std::mt19937 rng(seed);
        Table t(seed,true);auto integer=s;integer.depth=s.depth/2;setup(t,integer);
        // Same initial observable state as a half-BB stack setup.
        if(s.depth%2){
            for(auto& q:t.p)q.cash+=t.bb/2;
            for(auto& o:t.hist)o.stackBefore+=t.bb/2;
            t.expectedChips+=10*t.bb/2;
        }
        deal(t,s,rng,opener,caller,limper);
        const int before=t.p[0].cash,price=t.price(0);
        const auto baseline=t.hero(seed|1U);
        KibitzerV11::BBInput x;
        x.a=t.deck[0];x.b=t.deck[1];x.bb=t.bb;x.pot=t.pot();x.committed=t.p[0].set;
        x.stack=before;x.price=price;x.playersAlive=t.alive();x.button=3;x.dealer=t.dealer;
        x.comparable=true;x.previousRaise=t.p[0].raised;
        for(int j=0;j<10;++j){
            x.commitments.emplace_back(j,t.p[j].set);
            if(j&&t.p[j].live){x.opponents.push_back({j,t.p[j].set,t.p[j].cash});x.allIn|=t.p[j].cash==0;}
        }
        x.sidePot=x.opponents.size()>1&&x.allIn;x.history=t.hist;
        const auto candidate=KibitzerV11::apply(baseline,t.lastLegacy,t.lastV7,x);
        if(std::string_view(KibitzerV11::eligibility(x))!="eligible")
            throw std::runtime_error(KibitzerV11::eligibility(x));
        if(baseline.action!=Action::Fold||candidate.action!=Action::Call||candidate.amount!=price)
            throw std::runtime_error("expected intervention missing");
        action(t,0,3,candidate.amount);
        const auto n=t.hist.size();t.betting(t.next(0));
        if(t.hist.size()!=n)throw std::runtime_error("preflop not closed");
        for(t.street=1;t.street<=3&&t.live()>1;++t.street){
            t.high=0;t.inc=t.bb;
            for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
            t.betting(t.next(t.dealer));
        }
        t.settle();double ev=double(t.p[0].cash-before)/t.bb;
        if(ev<-(s.depth/2.0-1)||ev>s.depth/2.0+1.5)throw std::runtime_error("invalid payoff");
        std::cout<<index<<','<<run<<','<<seed<<','<<s.rank<<','<<s.depth<<','<<s.profile<<','<<std::setprecision(10)<<ev<<'\n';
    }
}
