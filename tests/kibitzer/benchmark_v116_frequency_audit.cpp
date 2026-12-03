// Frequency census, not a candidate policy. Frozen V11.6.
#define KIBITZER_FREQUENCY_AUDIT
#define KIBITZER_SEQUENTIAL_ABLATION_NO_MAIN
#include "benchmark_v116_sequential_ablation.cpp"
#include <fstream>
namespace Frequency {
using namespace Ablation;
static std::ofstream journal,meta,screen;
static int decisions=0,screened=0;
static double screenMs=0;
static const char* actionName(Action a){
    switch(a){case Action::Fold:return "fold";case Action::Check:return "check";
    case Action::Call:return "call";case Action::Raise:return "raise";}
    throw std::runtime_error("unknown action");
}
static Snapshot publicSnapshot(const FrequencyPublic& f){
    Snapshot x;auto& t=x.t;x.a=f.a;x.b=f.b;x.ordinal=f.ordinal;
    t.seed=f.seed;t.hand=f.hand;t.street=f.street;t.bb=f.bb;t.dealer=f.dealer;t.sb=f.sb;
    t.bbi=f.bbi;t.high=f.high;t.inc=f.inc;t.board=f.board;t.p=f.p;t.hist=f.hist;
    t.deck.fill(-1);t.deck[0]=f.a;t.deck[1]=f.b;t.logging=false;
    t.expectedChips=0;for(auto q:t.p)t.expectedChips+=q.cash+q.total;
    x.baseline={f.action,f.paid,true,"observed baseline"};
    return x;
}
static void record(const FrequencyPublic& f){
    ++decisions;
    if(f.ordinal!=decisions||f.bb<=0||f.street<0||f.street>3||!f.p[0].live)
        throw std::runtime_error("bad census identity");
    const int n=f.street?f.street+2:0;
    for(int k=n;k<5;++k)if(f.board[k]!=-1)throw std::runtime_error("future board in audit");
    int opp=0,allin=0,field=0,pot=0,maxCover=0,seat=-1,aggressions=0;
    for(int i=0;i<10;++i){
        auto q=f.p[i];pot+=q.total;field+=q.cash+q.total>0;
        if(i&&q.live){++opp;allin+=q.cash==0;seat=i;maxCover=std::max(maxCover,q.cash+q.set-f.p[0].set);}
    }
    for(auto o:f.hist)if(o.street==f.street&&KibitzerOpponent::aggression(o))++aggressions;
    const auto own=f.p[0];
    const bool huClosed=f.price>0&&opp==1&&(own.cash==f.price||f.p[seat].cash==0);
    const bool riverTerminal=f.street==3&&f.price>0&&opp==1&&
        (f.p[seat].cash==0||(f.p[seat].actedAt>=0&&f.p[seat].set>=f.high));
    const bool priced=f.price>0,raise=f.maxRaise>0;
    std::string family;
    if(!priced)family=f.street==0?"preflop_free":"postflop_free";
    else if(huClosed)family="hu_allin_callfold";
    else if(opp==1)family=riverTerminal?"hu_river_priced":"hu_priced";
    else family="multiway_priced";
    meta<<f.seed<<','<<f.ordinal<<','<<f.hand<<','<<f.street<<','<<f.bb<<','<<own.cash<<','<<own.set
        <<','<<pot<<','<<f.price<<','<<f.minRaise<<','<<f.maxRaise<<','<<opp<<','<<allin<<','<<field<<','
        <<f.role<<','<<(f.dealer==0)<<','<<(f.sb==0)<<','<<(f.bbi==0)<<','<<std::max(0,std::min(own.cash,maxCover))
        <<','<<aggressions<<','<<own.raised<<','<<actionName(f.action)<<','<<f.paid<<','<<family<<','
        <<huClosed<<','<<riverTerminal<<','<<raise<<'\n';
    // Complete public snapshots for future counterfactual work, including
    // multiway states; this is a new schema, not the HU-only readSnapshot.
    journal<<"F "<<f.seed<<' '<<f.hand<<' '<<f.ordinal<<' '<<f.street<<' '<<f.bb<<' '<<f.dealer<<' '
        <<f.sb<<' '<<f.bbi<<' '<<f.high<<' '<<f.inc<<' '<<f.a<<' '<<f.b;
    for(auto c:f.board)journal<<' '<<c;
    for(auto q:f.p)journal<<' '<<q.cash<<' '<<q.set<<' '<<q.total<<' '<<q.action<<' '<<q.actedAt
        <<' '<<q.live<<' '<<q.raised<<' '<<q.paidRiver;
    journal<<' '<<f.hist.size();
    for(auto o:f.hist)journal<<' '<<o.seat<<' '<<o.street<<' '<<o.action<<' '<<o.paid<<' '<<o.potBefore
        <<' '<<o.highestBefore<<' '<<o.committedBefore<<' '<<o.stackBefore<<' '<<o.players;
    journal<<' '<<actionName(f.action)<<' '<<f.paid<<'\n';
    // First inexpensive EV screen: only genuinely terminal HU river
    // call/fold. Exact chip settlement, no future actions or hidden data.
    // Priors are inherited hypotheses, not a statistical guarantee.
    if(!riverTerminal||(f.action!=Action::Call&&f.action!=Action::Fold))return;
    const auto start=Clock::now();
    auto x=publicSnapshot(f);Policy p(x,4,A);
    Table c=publicTable(x),d=c;
    apply(c,0,{Action::Call,f.price,1});apply(d,0,{Action::Fold,0,1});
    auto cp=p.payoff(c),fp=p.payoff(d);
    std::array<double,3> ev{};
    double low=std::numeric_limits<double>::infinity(),high=-low;
    for(size_t i=0;i<cp.size();++i){
        const double delta=(cp[i]-fp[i])*(f.action==Action::Fold?1.:-1.);
        low=std::min(low,delta);high=std::max(high,delta);
        for(int r=0;r<3;++r)ev[r]+=p.priors[r][i].weight*delta;
    }
    const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    screenMs+=ms;++screened;
    screen<<f.seed<<','<<f.ordinal<<','<<f.hand<<','<<actionName(f.action)<<','
        <<std::setprecision(17)<<ev[0]<<','<<ev[1]<<','<<ev[2]<<','<<low<<','<<high<<','<<ms<<'\n';
}
}
static void frequencyRecord(const FrequencyPublic& f){Frequency::record(f);}
int main(int argc,char** argv){
    if(argc!=4)return 2;
    HandEvaluator::init();
    auto seed=std::uint32_t(std::stoul(argv[1]));int model=std::stoi(argv[2]);
    std::string dir=argv[3];
    using namespace Frequency;
    meta.open(dir+"/decisions.csv",std::ios::app);
    journal.open(dir+"/public-states.txt",std::ios::app);
    screen.open(dir+"/river-screen.csv",std::ios::app);
    if(!meta||!journal||!screen)throw std::runtime_error("audit output unavailable");
    Table t(seed,116);t.opponentModel=model;t.applyExactPolicy=true;t.logging=false;
    auto r=t.run();
    std::cout<<seed<<','<<model<<','<<r.place<<','<<r.hands<<','<<std::setprecision(17)<<r.bb<<','
        <<r.exactEligible<<','<<r.exactSelected<<','<<r.lead<<','<<r.forcedCall<<','<<r.forcedRaise<<','
        <<r.raiseUnavailable<<','<<decisions<<','<<screened<<','<<screenMs<<'\n';
}
