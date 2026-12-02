// Exact-card enumeration of two real river snapshots. Research only.
// Separate fresh process for each first-action arm and replicate.
#define main previous_tournament_main
#include "benchmark_v10_tournaments.cpp"
#undef main
#include <iomanip>
struct Fixture{
    int a,b,v,dealer,sb,bbi,heroCash,villainCash,contribution,dead;
    Board board;std::vector<Observation> obs;
};
static const std::array<Fixture,2> fixtures{{
    // Session 28, hand 9, 2026-12-02T01:17:56Z; before villain river check.
    {1,27,4,8,9,0,4720,432,280,20,{22,6,34,14,42},
     {{4,0,5,135,60,40,0,712,7},{4,1,2,0,290,0,0,577,2},{4,2,3,145,435,145,0,577,2}}},
    // Session 28, hand 10, 2026-12-02T01:35:36Z; before villain river check.
    {35,23,1,9,0,1,4560,4590,400,0,{42,36,31,49,1},
     {{1,0,3,60,140,100,40,4950,2},{1,1,3,100,300,100,0,4890,2},{1,2,4,200,400,0,0,4790,2}}}
}};
static Table state(const Fixture& f,const KibitzerOpponent::Combo& c,uint32_t seed){
    Table t(seed,true);t.hand=1;t.street=3;t.bb=40;t.high=0;t.inc=40;
    t.dealer=f.dealer;t.sb=f.sb;t.bbi=f.bbi;t.board=f.board;t.hist=f.obs;
    for(auto& q:t.p){q=Player{};q.live=false;}
    t.p[0].live=t.p[f.v].live=true;t.p[0].cash=f.heroCash;t.p[f.v].cash=f.villainCash;
    t.p[0].total=t.p[f.v].total=f.contribution;
    if(f.dead){t.p[f.sb].cash-=f.dead;t.p[f.sb].total=f.dead;}
    t.expectedChips=0;for(auto q:t.p)t.expectedChips+=q.cash+q.total;
    t.deck[0]=f.a;t.deck[1]=f.b;t.deck[2*f.v]=c.a;t.deck[2*f.v+1]=c.b;
    uint64_t mask=KibitzerBoard::mask(f.a,f.b,f.board,5)|(1ULL<<c.a)|(1ULL<<c.b);
    std::vector<int> rest;for(int j=0;j<52;++j)if(!(mask&(1ULL<<j)))rest.push_back(j);
    // Folded cards never enter either player's decision. Fill all slots
    // anyway, preserving a complete disjoint deck.
    size_t k=0;
    for(int j=1;j<10;++j)if(j!=f.v){t.deck[2*j]=rest.at(k++);t.deck[2*j+1]=rest.at(k++);}
    for(int j=0;j<5;++j)t.deck[20+j]=f.board[j];
    for(int j=25;j<52;++j)t.deck[j]=rest.at(k++);
    auto check=t.deck;std::sort(check.begin(),check.end());for(int j=0;j<52;++j)assert(check[j]==j);
    return t;
}
int main(int argc,char** argv){
    if(argc!=4)return 2;
    int id=std::stoi(argv[1]),arm=std::stoi(argv[2]),rep=std::stoi(argv[3]);
    if(id<0||id>=2||arm<0||arm>=5||rep<0||rep>=8)return 2;
    HandEvaluator::init();const auto& f=fixtures[id];
    auto uniform=KibitzerOpponent::uniform(f.a,f.b,f.board,5);
    auto power=KibitzerEmpirical::posterior(f.a,f.b,f.board,5,f.v,f.obs,40,KibitzerEmpirical::Shape::Power).range;
    auto tail=KibitzerEmpirical::posterior(f.a,f.b,f.board,5,f.v,f.obs,40,KibitzerEmpirical::Shape::TopTail).range;
    if(uniform.size()!=990||power.size()!=990||tail.size()!=990||
       !KibitzerOpponent::normalize(uniform)||!KibitzerOpponent::normalize(power)||!KibitzerOpponent::normalize(tail))
        throw std::runtime_error("invalid exact ranges");
    // Match random initial streams across arms; subsequent actions may
    // consume different numbers of RNG draws. No claim of identical RNG
    // per subsequent action. Fresh process isolates thread-local AI4 RNG.
    const uint32_t base=2200000000U+uint32_t(id)*1000000U+uint32_t(rep)*10000U;
    botRng.seed(base^0x9e3779b9U);
    for(size_t j=0;j<uniform.size();++j){
        auto c=uniform[j];
        assert(power[j].a==c.a&&power[j].b==c.b&&tail[j].a==c.a&&tail[j].b==c.b);
        auto t=state(f,c,base+uint32_t(j));const int pot=t.pot(),cap=std::min(f.heroCash,f.villainCash);
        // Predeclared action set: check, one-third, half, three-quarter
        // pot and effective-stack cap. Clamp candidate size to cap.
        int bet=arm==0?0:std::min(cap,arm==1?pot/3:arm==2?pot/2:arm==3?3*pot/4:cap);
        if(bet&&bet<40)throw std::runtime_error("illegal bet");
        if(bet){t.pay(0,bet);t.high=t.inc=bet;t.p[0].raised=true;}
        t.p[0].actedAt=t.high;t.p[0].action=bet?4:2;
        t.hist.push_back({0,3,bet?4:2,bet,pot,0,0,f.heroCash,2});
        // Actual native opponent response and subsequent V10 hero policy.
        t.betting(t.next(0));
        int reply=0,replyPaid=0;
        for(auto o:t.hist)if(o.street==3&&o.seat==f.v){reply=o.action;replyPaid=o.paid;break;}
        t.settle();double ev=t.p[0].cash-f.heroCash;
        std::cout<<id<<','<<arm<<','<<rep<<','<<j<<','<<bet<<','<<reply<<','<<replyPaid<<','<<ev<<','
          <<std::setprecision(17)<<uniform[j].weight<<','<<power[j].weight<<','<<tail[j].weight<<'\n';
    }
}
