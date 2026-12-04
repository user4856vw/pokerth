// Terminal heads-up pocket-pair audit. No actual hidden cards, no policy calls.
#define KIBITZER_FACTORIAL_AB
#define KIBITZER_V117
#define KIBITZER_PREFLOP_DISCOVERY_NO_MAIN
#include "benchmark_v116_preflop_frequency_discovery.cpp"
namespace P1 {
struct State{int id,a,b,paid,villain;std::string action;Table t{0,116};};
State readState(const std::string& line){
    std::istringstream s(line);State x{};auto& t=x.t;char tag;int ordinal;
    s>>x.id>>tag>>t.seed>>t.hand>>ordinal>>t.street>>t.bb>>t.dealer>>t.sb>>t.bbi>>t.high>>t.inc>>x.a>>x.b;
    if(tag!='F'||t.street<1||t.street>3||t.bb<=0||x.a%13!=x.b%13)throw std::runtime_error("invalid root");
    int n=t.street+2;
    for(int& c:t.board)s>>c;
    if(!KibitzerBoard::valid(x.a,x.b,t.board,n))throw std::runtime_error("invalid public cards");
    for(int k=n;k<5;++k)if(t.board[k]!=-1)throw std::runtime_error("future card");
    for(auto& q:t.p)s>>q.cash>>q.set>>q.total>>q.action>>q.actedAt>>q.live>>q.raised>>q.paidRiver;
    std::size_t nh;s>>nh;if(nh>400)throw std::runtime_error("history");
    for(std::size_t i=0;i<nh;++i){Observation o;s>>o.seat>>o.street>>o.action>>o.paid>>o.potBefore>>o.highestBefore>>o.committedBefore>>o.stackBefore>>o.players;t.hist.push_back(o);}
    s>>x.action>>x.paid;
    if(!s||!t.p[0].live||t.live()!=2||t.price(0)<=0)throw std::runtime_error("HU priced only");
    x.villain=-1;
    for(int i=1;i<10;++i)if(t.p[i].live)x.villain=i;
    const auto& v=t.p[x.villain];
    if(!(t.price(0)==t.p[0].cash||v.cash==0||(t.street==3&&v.actedAt>=0&&v.set>=t.high)))throw std::runtime_error("not closed");
    if((x.action!="fold"&&x.action!="call"&&x.action!="raise")||
       (x.action=="fold"&&x.paid)||(x.action=="call"&&x.paid!=t.price(0)))throw std::runtime_error("bad actual action");
    t.expectedChips=0;for(auto q:t.p)t.expectedChips+=q.cash+q.total;
    t.deck.fill(-1);t.deck[0]=x.a;t.deck[1]=x.b;
    return x;
}
// Exact independent chip ledger for fold and hypothetical call. Outcome is
// +1 hero wins, 0 tie, -1 loses. Replicates odd-chip action order.
int cashDelta(const State& x,bool call,int outcome){
    auto p=x.t.p;int price=call?x.t.price(0):0;
    p[0].total+=price;p[0].live=call;
    std::set<int> levels;for(auto q:p)if(q.total>0)levels.insert(q.total);
    int prev=0,credit=0;
    for(int level:levels){
        int count=0;for(auto q:p)count+=q.total>=level;
        const int money=(level-prev)*count;prev=level;
        bool h=p[0].live&&p[0].total>=level,v=p[x.villain].live&&p[x.villain].total>=level;
        if(!h&&!v){
            if(count!=1)throw std::runtime_error("empty contested tier");
            if(p[0].total>=level)credit+=money;
        }else if(h&&!v)credit+=money;
        else if(h&&v){
            if(outcome>0)credit+=money;
            else if(outcome==0)credit+=money/2+(money%2&&((0-x.t.dealer-1+20)%10<(x.villain-x.t.dealer-1+20)%10));
        }
    }
    return credit-price;
}
void verifyLedger(const State& x,const Board& bd,int a,int b,bool call,int expected){
    Table t=x.t;t.board=bd;t.deck[2*x.villain]=a;t.deck[2*x.villain+1]=b;
    int before=t.p[0].cash;
    if(call)t.pay(0,t.price(0));else t.p[0].live=false;
    t.settle();
    if(t.p[0].cash-before!=expected)throw std::runtime_error("independent settlement mismatch");
}
struct Result{double mass=0,ev=0,share=0,strongMass=0,strongEV=0,weakMass=0,weakEV=0;};
void evaluate(const State& x){
    using namespace KibitzerOpponent;
    const auto& t=x.t;int n=t.street+2;
    auto u=uniform(x.a,x.b,t.board,n);
    if(u.empty()||!normalize(u))throw std::runtime_error("uniform prior");
    std::array<Range,6> ranges{u,posterior(u,t.board,n,x.villain,t.hist,t.bb,Profile::Balanced),
        posterior(u,t.board,n,x.villain,t.hist,t.bb,Profile::ValueHeavy),
        posterior(u,t.board,n,x.villain,t.hist,t.bb,Profile::BluffHeavy),
        KibitzerEmpirical::posterior(x.a,x.b,t.board,n,x.villain,t.hist,t.bb,KibitzerEmpirical::Shape::Power).range,
        KibitzerEmpirical::posterior(x.a,x.b,t.board,n,x.villain,t.hist,t.bb,KibitzerEmpirical::Shape::TopTail).range};
    std::array<std::array<double,2704>,6> weights{};
    for(int r=0;r<6;++r){
        if(!normalize(ranges[r])||ranges[r].size()!=u.size())throw std::runtime_error("range mismatch");
        for(auto c:ranges[r]){
            if(c.a>=c.b||c.a<0||c.b>=52||c.weight<0||!std::isfinite(c.weight))throw std::runtime_error("invalid weight");
            weights[r][52*c.a+c.b]=c.weight;
        }
    }
    int fold=cashDelta(x,false,0);
    std::array<int,3> delta{cashDelta(x,true,-1)-fold,cashDelta(x,true,0)-fold,cashDelta(x,true,1)-fold};
    if(!(delta[0]<=delta[1]&&delta[1]<=delta[2]))throw std::runtime_error("nonmonotone payout");
    std::array<bool,3> checked{};bool foldChecked=false;
    const uint64_t known=KibitzerBoard::mask(x.a,x.b,t.board,n);
    unsigned ownNow=KibitzerBoard::value(x.a,x.b,t.board,n);
    std::array<Result,6> results{};
    double minEV=1e100,maxEV=-1e100;uint64_t total=0;
    for(auto c:u){
        uint64_t used=known|(1ULL<<c.a)|(1ULL<<c.b);
        int wins=0,ties=0,losses=0;
        bool stronger=KibitzerBoard::value(c.a,c.b,t.board,n)>ownNow;
        auto evaluateBoard=[&](const Board& bd){
            unsigned h=KibitzerBoard::value(x.a,x.b,bd,5),v=KibitzerBoard::value(c.a,c.b,bd,5);
            int k=h>v?2:h==v?1:0;wins+=k==2;ties+=k==1;losses+=k==0;
            if(!checked[k]){verifyLedger(x,bd,c.a,c.b,true,delta[k]+fold);checked[k]=true;}
            if(!foldChecked){verifyLedger(x,bd,c.a,c.b,false,fold);foldChecked=true;}
        };
        Board bd=t.board;
        if(n==5)evaluateBoard(bd);
        else if(n==4){for(int k=0;k<52;++k)if(!(used&(1ULL<<k))){bd[4]=k;evaluateBoard(bd);}}
        else{for(int j=0;j<51;++j)if(!(used&(1ULL<<j)))for(int k=j+1;k<52;++k)if(!(used&(1ULL<<k))){bd[3]=j;bd[4]=k;evaluateBoard(bd);}}
        int count=wins+ties+losses,expected=n==5?1:n==4?44:990;
        if(count!=expected)throw std::runtime_error("runout count");
        total+=count;
        double e=double(wins*int64_t(delta[2])+ties*int64_t(delta[1])+losses*int64_t(delta[0]))/count/t.bb;
        double share=(wins+.5*ties)/count;
        minEV=std::min(minEV,e);maxEV=std::max(maxEV,e);
        for(int r=0;r<6;++r){double w=weights[r][52*c.a+c.b];auto& z=results[r];z.mass+=w;z.ev+=w*e;z.share+=w*share;
            if(stronger){z.strongMass+=w;z.strongEV+=w*e;}else{z.weakMass+=w;z.weakEV+=w*e;}}
    }
    std::cout<<std::setprecision(17);
    for(int r=0;r<6;++r){
        auto z=results[r];if(std::abs(z.mass-1)>1e-9)throw std::runtime_error("mass");
        double s=z.strongMass?z.strongEV/z.strongMass:0,w=z.weakMass?z.weakEV/z.weakMass:0;
        // Mixture of currently stronger vs not-stronger holdings, not a
        // literal bluff rate. Conditional within-group distributions fixed.
        double threshold=z.strongMass&&z.weakMass&&s<0&&w>0?-s/(w-s):-1;
        std::cout<<x.id<<','<<r<<','<<z.ev<<','<<z.share<<','<<z.strongMass<<','<<s<<','<<w<<','<<threshold<<','
            <<minEV<<','<<maxEV<<','<<delta[0]<<','<<delta[1]<<','<<delta[2]<<','<<fold<<','<<u.size()<<','<<total<<'\n';
    }
}
}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    HandEvaluator::init();std::ifstream in(argv[1]);if(!in)return 2;
    int shard=std::stoi(argv[2]);if(shard<0||shard>=8)return 2;
    std::string line;int n=0;
    while(std::getline(in,line)){auto x=P1::readState(line);if(x.id%8!=shard)continue;P1::evaluate(x);++n;}
    std::cerr<<"P1 COMPLETE "<<shard<<" states "<<n<<'\n';
}
