// Research only: costly 3bet/4bet continuation, relative to folding now.
// Reuse the native AI4 and V10 headless adapter. V11's minraise-only
// correction cannot apply to these states.
#define main previous_tournament_main
#include "benchmark_v10_tournaments.cpp"
#undef main
#include "holecardsrange.h"
#include <iomanip>
#include <string>
using Pair=std::array<int,2>;
using Combos=std::vector<Pair>;
constexpr int trials=2000;
static const char* const hands[]={"ATo","AJs","AQo","KQo","KJo","AKo","JJ","AA"};
// Explicit conditional range hypotheses, not observed probabilities.
// Profile 1 for 3bets is native AI4's actual value three-bet chart.
// 4bet profiles reproduce the earlier V9 closed-fourbet stress shapes.
static const char* const range3[]={"88+, ATs+, KJs+, QJs, AJo+, KQo","JJ+, AKs, AQs, AKo","QQ+, AKs, AKo"};
static const char* const range4[]={"TT+, AQs+, AQo+","QQ+, AKs, AKo","QQ+, AKs, AKo, A4s, A5s","99+, AJs+, AQo+, KQs, A4s, A5s"};
struct Scenario{int h,depth,level,ip,size,profile;};
static std::vector<Scenario> grid(){
    std::vector<Scenario> out;
    // Primary frozen rule: fold instead of call, four specified hands,
    // 31.5 BB fourbet, original stack geometries. Intermediate geometry,
    // extra range and protected controls reported separately.
    for(int h:{0,1,2,3,5,6,7})for(int depth:{40,75,125,250})
        for(int ip:{0,1})for(int size:{0,1,2})for(int profile:{0,1,2,3})
            out.push_back({h,depth,4,ip,size,profile});
    // Journal-inspired KJo short stack threebet: exact 2.5/7.5 sizes,
    // surrounding depths. Exploratory, not part of confirmatory gate.
    for(int depth:{12,14,15,18,20,25,30})for(int ip:{0,1})for(int profile:{0,1,2})
        out.push_back({4,depth,3,ip,0,profile});
    return out;
}
static Combos combos(const char* notation){
    HoleCardsRange r(notation);Combos c;
    for(int a=0;a<52;++a)for(int b=a+1;b<52;++b)if(r.contains(a,b))c.push_back({a,b});
    if(c.empty())throw std::runtime_error("empty range");return c;
}
static void action(Table& t,int i,int act,int target=0){
    auto& q=t.p[i];if(!q.live)throw std::runtime_error("action by folded seat");
    const int paid=act==1?0:target-q.set;
    t.hist.push_back({i,0,act,paid,t.pot(),t.high,q.set,q.cash,t.live()});
    if(act==1)q.live=false;else t.pay(i,paid);
    if(act==5){
        int delta=q.set-t.high;
        if(delta<t.inc)throw std::runtime_error("illegal synthetic raise");
        t.inc=delta;t.high=q.set;q.raised=true;
    }
    q.action=act;q.actedAt=t.high;
}
static int setup(Table& t,const Scenario& s){
    t.bb=400;t.hand=1;t.street=0;t.inc=t.high=t.bb;
    t.expectedChips=10*s.depth*t.bb;
    for(auto& q:t.p){q=Player{};q.cash=s.depth*t.bb;}
    // Observed sizes in the nightly journal: opens 2.5–3BB, 3bets
    // 8.75–11.25BB; hero 3bet approximately 9BB, 4bets 20.65–31.5BB.
    // 21BB rounds the smaller historical 4bet for the research grid.
    int v=-1;
    if(s.level==3){
        if(s.ip){t.dealer=0;t.sb=1;t.bbi=2;v=2;}
        else{t.dealer=7;t.sb=8;t.bbi=9;v=7;}
    }else{
        if(s.ip){t.dealer=0;t.sb=1;t.bbi=2;v=3;}
        else{t.dealer=8;t.sb=9;t.bbi=0;v=8;}
    }
    t.pay(t.sb,t.bb/2);t.pay(t.bbi,t.bb);
    if(s.level==3){
        const int opening=5*t.bb/2,target=15*t.bb/2;
        if(s.ip){
            for(int j=3;j<10;++j)action(t,j,1);
            action(t,0,5,opening);action(t,1,1);action(t,v,5,target);
        }else{
            action(t,0,5,opening);
            for(int j=1;j<7;++j)action(t,j,1);
            action(t,v,5,target);action(t,8,1);action(t,9,1);
        }
    }else{
        const int opening=3*t.bb,three=9*t.bb,target=s.size==2?63*t.bb/2:s.size==1?27*t.bb:21*t.bb;
        if(s.ip){
            action(t,v,5,opening);
            for(int j=4;j<10;++j)action(t,j,1);
            action(t,0,5,three);action(t,1,1);action(t,2,1);action(t,v,5,target);
        }else{
            for(int j=1;j<8;++j)action(t,j,1);
            action(t,v,5,opening);action(t,9,1);action(t,0,5,three);action(t,v,5,target);
        }
    }
    if(t.live()!=2||t.p[v].cash<=0||t.p[0].cash<=t.price(0)||
       t.p[v].set!=t.high||t.p[0].actedAt>=t.high)throw std::runtime_error("invalid priced snapshot");
    return v;
}
static void deal(Table& t,int v,const Combos& hero,const Combos& villain,std::mt19937& rng){
    std::uniform_int_distribution<size_t> ph(0,hero.size()-1),pv(0,villain.size()-1);
    auto h=hero[ph(rng)];t.deck[0]=h[0];t.deck[1]=h[1];
    uint64_t used=(1ULL<<h[0])|(1ULL<<h[1]);
    bool ok=false;
    for(int i=0;i<10000;++i){
        auto x=villain[pv(rng)];uint64_t bits=(1ULL<<x[0])|(1ULL<<x[1]);
        if(used&bits)continue;
        t.deck[2*v]=x[0];t.deck[2*v+1]=x[1];used|=bits;ok=true;break;
    }
    if(!ok)throw std::runtime_error("blocked range");
    std::vector<int> rest;for(int i=0;i<52;++i)if(!(used&(1ULL<<i)))rest.push_back(i);
    std::shuffle(rest.begin(),rest.end(),rng);size_t pos=0;
    for(int j=1;j<10;++j)if(j!=v){t.deck[2*j]=rest.at(pos++);t.deck[2*j+1]=rest.at(pos++);}
    for(int j=20;j<52;++j)t.deck[j]=rest.at(pos++);
    for(int j=0;j<5;++j)t.board[j]=t.deck[20+j];
    auto check=t.deck;std::sort(check.begin(),check.end());for(int j=0;j<52;++j)assert(check[j]==j);
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    auto cells=grid();int index=std::stoi(argv[1]);if(index<0||index>=int(cells.size()))return 2;
    auto s=cells[index];HandEvaluator::init();
    const auto hero=combos(hands[s.h]),villain=combos((s.level==3?range3:range4)[s.profile]);
    // Distinct from previous experiments; independent process per cell.
    const uint32_t base=1600000000U+uint32_t(index)*100003U;
    botRng.seed(base^0x9e3779b9U);
    for(int run=0;run<trials;++run){
        uint32_t seed=base+uint32_t(run);std::mt19937 rng(seed);
        Table t(seed,true);int v=setup(t,s);deal(t,v,hero,villain,rng);
        const int before=t.p[0].cash,price=t.price(0),committed=t.p[0].set,pot=t.pot();
        const auto d=t.hero(seed|1U);
        int fold=d.action==Action::Fold,call=d.action==Action::Call,raise=d.action==Action::Raise;
        if(fold+call+raise!=1)throw std::runtime_error("unexpected baseline decision");
        // Evaluate call vs immediate fold. Raises are abstentions, not
        // evaluated as call-equivalent or zero chip EV.
        double ev=0;int abandonment=0,flopFold=0;
        if(fold||call){
            action(t,0,3,t.high);
            auto count=t.hist.size();t.betting(t.next(0));
            if(t.hist.size()!=count)throw std::runtime_error("call did not close action");
            for(t.street=1;t.street<=3&&t.live()>1;++t.street){
                t.high=0;t.inc=t.bb;
                for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
                t.betting(t.next(t.dealer));
                if(!t.p[0].live&&abandonment==0){abandonment=t.street;flopFold=t.street==1;}
            }
            t.settle();ev=double(t.p[0].cash-before)/t.bb;
            if(ev< -double(before)/t.bb||ev>double(t.expectedChips-before)/t.bb)
                throw std::runtime_error("invalid incremental EV");
        }
        std::cout<<index<<','<<run<<','<<seed<<','<<hands[s.h]<<','<<s.depth<<','<<s.level<<','
            <<s.ip<<','<<s.size<<','<<s.profile<<','<<fold<<','<<call<<','<<raise<<','
            <<double(price)/t.bb<<','<<double(committed)/t.bb<<','<<double(pot)/t.bb<<','
            <<abandonment<<','<<flopFold<<','<<std::setprecision(10)<<ev<<'\n';
    }
}
