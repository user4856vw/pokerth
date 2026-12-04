// Read-only pocket-pair census of frozen V11.6 in the V11.7 harness.
#define KIBITZER_FREQUENCY_AUDIT
#define KIBITZER_PAIR_CENSUS
#define KIBITZER_FACTORIAL_AB
#define KIBITZER_V117
#define KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
#include "benchmark_v116_preflop_frequency_discovery.cpp"
namespace PairCensus {
static long long total=0,post=0,pairs=0;
static const char* actionName(Action a){
    switch(a){case Action::Fold:return "fold";case Action::Check:return "check";case Action::Call:return "call";case Action::Raise:return "raise";}
    throw std::runtime_error("unknown action");
}
}
static void frequencyRecord(const FrequencyPublic& f){
    using namespace PairCensus;
    if(++total!=f.ordinal)throw std::runtime_error("decision ordinal");
    if(!f.street)return;
    ++post;
    if(f.a%13!=f.b%13)return;
    ++pairs;
    int n=f.street+2;
    if(n<3||n>5||!KibitzerBoard::valid(f.a,f.b,f.board,n))throw std::runtime_error("invalid public board");
    for(int k=n;k<5;++k)if(f.board[k]!=-1)throw std::runtime_error("future board in census");
    std::cerr<<"F "<<f.seed<<' '<<f.hand<<' '<<f.ordinal<<' '<<f.street<<' '<<f.bb<<' '<<f.dealer<<' '
        <<f.sb<<' '<<f.bbi<<' '<<f.high<<' '<<f.inc<<' '<<f.a<<' '<<f.b;
    for(int c:f.board)std::cerr<<' '<<c;
    for(auto q:f.p)std::cerr<<' '<<q.cash<<' '<<q.set<<' '<<q.total<<' '<<q.action<<' '<<q.actedAt<<' '<<q.live<<' '<<q.raised<<' '<<q.paidRiver;
    std::cerr<<' '<<f.hist.size();
    for(auto o:f.hist)std::cerr<<' '<<o.seat<<' '<<o.street<<' '<<o.action<<' '<<o.paid<<' '<<o.potBefore<<' '<<o.highestBefore<<' '<<o.committedBefore<<' '<<o.stackBefore<<' '<<o.players;
    std::cerr<<' '<<actionName(f.action)<<' '<<f.paid<<'\n';
}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    HandEvaluator::init();
    const auto seed=std::uint32_t(std::stoul(argv[1]));int model=std::stoi(argv[2]);
    Table t(seed,116);t.abMode=0;t.opponentModel=model;t.applyExactPolicy=true;t.logging=false;
    const auto r=t.run();
    if(t.abA||t.abB)throw std::runtime_error("baseline intervention");
    std::cout<<seed<<",0,"<<model<<','<<r.place<<','<<r.hands<<','<<std::setprecision(17)<<r.bb<<','
        <<r.exactEligible<<','<<r.exactSelected<<','<<r.lead<<','<<r.forcedCall<<','<<r.forcedRaise<<','
        <<r.raiseUnavailable<<",0,0,"<<t.stressFolds<<','<<t.stressCalls<<','<<t.stressRaises<<",0,0,0\n";
    std::cerr<<"T "<<seed<<' '<<model<<' '<<PairCensus::total<<' '<<PairCensus::post<<' '<<PairCensus::pairs<<'\n';
    return 0;
}
