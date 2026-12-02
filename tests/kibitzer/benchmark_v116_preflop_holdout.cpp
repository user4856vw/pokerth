// Independent exploratory grid: first 3bet vs flat and unequal stacks.
// Same release policy and native AI4 adapter as the V11.6 replay study.
#define main previous_research_main
#include "benchmark_v116_research.cpp"
#undef main
#include "holecardsrange.h"
using Pair=std::array<int,2>;
static constexpr int trials=1000;
static const char* const hands[]={"ATo","AJs","AQo","KQo","AKo","JJ","A8s","A9s"};
static const char* const wide="22+, A2s+, K7s+, Q8s+, J8s+, T8s+, 97s+, 87s, 76s, 65s, A9o+, KTo+, QTo+, JTo";
static const char* const nativeEarly="66+, ATs+, KTs+, QTs+, JTs, AJo+, KQo";
static const char* const stress="77+, AJs+, KQs, AQo+";
static const char* const nativeButton="22+, A2s+, K2s+, Q5s+, J7s+, T7s+, 96s+, 86s+, 75s+, 64s+, 54s, A2o+, K7o+, Q8o+, J8o+, T8o+, 98o, 87o";
struct Cell{int kind,h,heroDepth,villainDepth,field,ip,profile;};
static std::vector<Cell> grid(){
    std::vector<Cell> cells;
    // Freeze candidate rules before looking at fresh outcomes.
    for(int h:{1,2})for(int depth:{40,75,125,250})for(int ip:{0,1})for(int profile:{0,1,2,3})
        cells.push_back({1,h,depth,depth,10,ip,profile});
    for(int h:{6,7})for(int hd:{6,7,8,9,10})for(int vd:{6,8,10,12,20,40})for(int field:{4,6,8,10})for(int profile:{0,1,2,3})
        cells.push_back({2,h,hd,vd,field,0,profile});
    return cells;
}
static std::vector<Pair> combos(const char* notation){
    HoleCardsRange r(notation);std::vector<Pair> out;
    for(int a=0;a<52;++a)for(int b=a+1;b<52;++b)if(r.contains(a,b))out.push_back({a,b});
    if(out.empty())throw std::runtime_error("empty constructed range");return out;
}
static void publicAction(Table& t,int i,int act,int target=0){
    auto& q=t.p[i];if(!q.live)throw std::runtime_error("folded actor");
    int paid=act==1?0:target-q.set;
    t.hist.push_back({i,0,act,paid,t.pot(),t.high,q.set,q.cash,t.live()});
    if(act==1)q.live=false;
    else{
        t.pay(i,paid);int delta=q.set-t.high;
        if(delta<t.inc)throw std::runtime_error("illegal synthetic open");
        t.inc=delta;t.high=q.set;q.raised=true;
    }
    q.action=act;q.actedAt=t.high;
}
static int setup(Table& t,const Cell& c){
    // 400 chips/BB permits all sampled blind fractions exactly.
    t.bb=400;t.hand=1;t.street=0;t.inc=t.high=t.bb;t.logging=false;
    for(int j=0;j<10;++j){t.p[j]=Player{};t.p[j].cash=j<c.field?c.heroDepth*t.bb:0;t.p[j].live=j<c.field;}
    int v=-1;
    if(c.kind==1&&c.ip){
        t.dealer=0;t.sb=1;t.bbi=2;v=3;
    }else if(c.field==2){
        t.dealer=t.sb=v=1;t.bbi=0;
    }else{
        t.dealer=v=c.field-2;t.sb=c.field-1;t.bbi=0;
    }
    t.p[v].cash=c.villainDepth*t.bb;
    t.expectedChips=0;for(auto q:t.p)t.expectedChips+=q.cash;
    t.pay(t.sb,t.bb/2);t.pay(t.bbi,t.bb);
    if(c.kind==1&&c.ip){
        // BTN has not yet acted; SB and BB remain genuinely live.
        // Do not assume their future folds, unlike the fourbet snapshot.
        publicAction(t,v,5,3*t.bb);
        for(int j=4;j<10;++j)publicAction(t,j,1);
        assert(t.live()==4&&t.pot()==9*t.bb/2);
    }else{
        for(int j=1;j<v;++j)publicAction(t,j,1);
        publicAction(t,v,5,(c.kind==1?3:2)*t.bb);
        if(c.field>2)publicAction(t,t.sb,1);
        assert(t.live()==2);
    }
    if(t.price(0)<=0||t.p[0].cash<=t.price(0)||t.p[v].cash<=0)
        throw std::runtime_error("invalid non-all-in experiment");
    return v;
}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    const auto cells=grid();int index=std::stoi(argv[1]),arm=std::stoi(argv[2]);
    if(index<0||index>=int(cells.size()))return 2;
    const auto c=cells[index];
    if(arm<0||arm>1)return 2;
    HandEvaluator::init();
    const auto hero=combos(hands[c.h]);
    const auto villainCombos=combos(c.profile==0?wide:c.profile==1?nativeEarly:c.profile==2?stress:nativeButton);
    // Three common imposed range hypotheses reused from V11 holdout.
    // They are not a measured position-specific opening distribution.
    const uint32_t base=3100000000U+uint32_t(index)*100003U;
    botRng.seed(base^0x9e3779b9U);
    for(int run=0;run<trials;++run){
        uint32_t seed=base+uint32_t(run);std::mt19937 rng(seed);
        Table t(seed,115);int v=setup(t,c);
        std::uniform_int_distribution<size_t> ph(0,hero.size()-1),pv(0,villainCombos.size()-1);
        auto h=hero[ph(rng)];uint64_t used=(1ULL<<h[0])|(1ULL<<h[1]);
        Pair o;int attempts=0;do{o=villainCombos[pv(rng)];if(++attempts>10000)throw std::runtime_error("blocked range");}
        while(used&((1ULL<<o[0])|(1ULL<<o[1])));
        // fill() samples every unobserved board/folded/other live card.
        t.board.fill(-1);fill(t,h[0],h[1],v,{o[0],o[1],1.},rng);
        const int before=t.p[0].cash,price=t.price(0);
        const auto baseline=t.hero(seed|1U);
        Decision first=baseline;
        // Change only the specified baseline action. Existing calls,
        // raises outside candidate scope and folds are protected.
        if(arm==1&&((c.kind==1&&baseline.action==Action::Raise)||
                    (c.kind==2&&baseline.action==Action::Fold)))
            first={Action::Call,price,true,"frozen-holdout-candidate"};
        double ev=0;int abandoned=0;
        if(first.action!=Action::Fold){
            t.forcePending=true;t.forced=first;t.betting(0);
            if(t.forcePending)throw std::runtime_error("first action not exercised");
            for(t.street=1;t.street<=3&&t.live()>1;++t.street){
                t.high=0;t.inc=t.bb;
                for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
                t.betting(t.next(t.dealer));
                if(!t.p[0].live&&!abandoned)abandoned=t.street;
            }
            t.settle();ev=double(t.p[0].cash-before)/t.bb;
        }
        std::cout<<index<<','<<run<<','<<seed<<','<<c.kind<<','<<hands[c.h]<<','<<c.heroDepth<<','<<c.villainDepth<<','<<c.field<<','<<c.ip<<','<<c.profile<<','<<arm<<','
            <<static_cast<int>(baseline.action)<<','<<baseline.amount<<','<<(first.action!=baseline.action)<<','<<abandoned<<','<<std::setprecision(17)<<ev<<'\n';
    }
}
