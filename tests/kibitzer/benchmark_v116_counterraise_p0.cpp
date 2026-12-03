// P0 forensic regression: only original public snapshots and observed
// public action amounts. No actual opponent cards or outcomes in inference.
#define main exact_benchmark_main
#include "benchmark_v116_river_exact_optimized.cpp"
#undef main
namespace {
struct Fixture {uint32_t seed;int hand,bet,raise,counter,call,beaten;};
constexpr Fixture fixtures[]={
    {2600008515U,15,2085,3154,0,0,6},
    {2600014648U,7,662,1324,2895,2233,1},
    {2600015968U,15,572,1144,2501,1876,18},
    {2600019509U,16,1892,3375,0,0,51}
};
using namespace ExactRiver;
// Exact observed action likelihood, after the native adapter's legal
// action coercion. Coarse variant is a separately labelled sensitivity
// ignoring size evidence, not a way to silently rescue unsupported models.
double likelihood(const Table& t,int v,const Ranked& c,const BoardCache& cache,
                  int model,int paid,bool coarse){
    Cost cost;double p=0;
    for(auto m:reply(t,v,c,cache,model,cost)){
        Table after=t;apply(after,v,m);
        const auto& obs=after.hist.back();
        if(KibitzerOpponent::aggression(obs)&&(coarse||obs.paid==paid))p+=m.probability;
    }
    if(!std::isfinite(p)||p<0||p>1+1e-12)throw std::runtime_error("likelihood");
    return p;
}
void actualRaise(Table& t,int seat,int paid){
    apply(t,seat,{Action::Raise,paid,1});
    auto a=t.hist.back();
    if(a.paid!=paid||!KibitzerOpponent::aggression(a))throw std::runtime_error("fixture action mismatch");
}
struct Distribution {double mass=0,equity=0;int combos=0;};
Distribution summarize(const Solver& s,const Range& prior,const std::vector<double>& w,unsigned own){
    Distribution d;
    for(size_t i=0;i<w.size();++i){
        if(prior[i].a!=s.combos[i].a||prior[i].b!=s.combos[i].b)throw std::runtime_error("range order");
        double p=prior[i].weight*w[i];d.mass+=p;d.combos+=p>0;
        d.equity+=p*(own>s.combos[i].value?1.:own==s.combos[i].value?.5:0.);
    }
    if(d.mass>0)d.equity/=d.mass;else d.equity=std::numeric_limits<double>::quiet_NaN();
    return d;
}
std::vector<double> continuation(Solver& s,Table t,const std::vector<double>& likelihoods,int model){
    std::vector<Item> items;
    for(size_t i=0;i<likelihoods.size();++i)if(likelihoods[i]>0)items.push_back({i,likelihoods[i]});
    s.mass.assign(likelihoods.size(),0);s.payoff.assign(likelihoods.size(),0);
    if(!items.empty())s.visit(t,items,1,model,0,0);
    for(size_t i=0;i<likelihoods.size();++i)
        if(std::abs(s.mass[i]-likelihoods[i])>1e-10)throw std::runtime_error("conditional mass");
    return s.payoff;
}
double weighted(const Range& prior,const std::vector<double>& pay,double mass){
    if(mass<=0)return std::numeric_limits<double>::quiet_NaN();
    double total=0;for(size_t i=0;i<pay.size();++i)total+=prior[i].weight*pay[i];
    return total/mass;
}
void audit(Snapshot x,const Fixture& f){
    if(x.t.seed!=f.seed||x.t.hand!=f.hand||x.kind!=1||x.t.street!=3||x.t.price(0)!=0)
        throw std::runtime_error("fixture identity");
    auto& t=x.t;t.deck.fill(-1);t.deck[0]=x.a;t.deck[1]=x.b;t.exactHeroRiver=true;t.logging=false;
    BoardCache cache(t.board);Solver s(x,cache);const int v=s.v;
    const auto own=KibitzerBoard::value(x.a,x.b,t.board,5);
    int beaten=0;for(auto c:s.combos)beaten+=c.value>own;
    if(beaten!=f.beaten)throw std::runtime_error("rank oracle");
    std::array<Range,3> priors;for(int p=0;p<3;++p)priors[p]=rangeFor(x,v,p,t.hist);
    Table checked=t;apply(checked,0,{Action::Check,0,1});
    Table bet=checked;actualRaise(bet,v,f.bet);
    if(bet.minRaise(0)!=f.raise)throw std::runtime_error("actual minraise");
    Table called=bet;apply(called,0,{Action::Call,f.bet,1});
    Table raised=bet;actualRaise(raised,0,f.raise);
    Table counter=raised;
    int eligible=0;
    if(f.counter){
        actualRaise(counter,v,f.counter);
        if(counter.price(0)!=f.call)throw std::runtime_error("counter price");
        eligible=counter.pot()-std::max(0,counter.high-counter.p[0].set-counter.p[0].cash);
        const auto old=counter.hero(1);
        std::cerr<<"ACTUAL "<<f.seed<<" price "<<f.call<<" eligible "<<eligible
                 <<" required "<<double(f.call)/(eligible+f.call)<<" old_action "<<int(old.action)<<" "<<old.reason<<"\n";
        // Context 8 has zero training observations. Prove the existing
        // empirical posterior is unchanged by this actual counterraise.
        auto before=raised.hist,after=counter.hist;
        const auto& event=after.back();
        if(KibitzerEmpirical::context(event,t.bb,true)!=8||
           KibitzerEmpirical::training[8].opportunities!=0||
           KibitzerEmpirical::training[8].raiseOpportunities!=0)
            throw std::runtime_error("priced river context changed; re-audit");
        for(auto shape:{KibitzerEmpirical::Shape::Power,KibitzerEmpirical::Shape::TopTail}){
            auto p=KibitzerEmpirical::posterior(x.a,x.b,t.board,5,v,before,t.bb,shape);
            auto q=KibitzerEmpirical::posterior(x.a,x.b,t.board,5,v,after,t.bb,shape);
            if(p.informative!=q.informative||p.range.size()!=q.range.size())throw std::runtime_error("posterior context mismatch");
            double d=0;for(size_t i=0;i<p.range.size();++i)d=std::max(d,std::abs(p.range[i].weight-q.range[i].weight));
            if(d>1e-12)throw std::runtime_error("unexpected priced-response update");
            std::cerr<<"MISSING_EVIDENCE "<<f.seed<<" "<<int(shape)<<" max_weight_delta "<<d<<"\n";
        }
    }
    for(int model=0;model<7;++model)for(bool coarse:{false,true}){
        std::vector<double> w(s.combos.size()),w2(w.size());
        for(size_t i=0;i<w.size();++i){
            w[i]=likelihood(checked,v,s.combos[i],cache,model,f.bet,coarse);
            if(f.counter&&w[i]>0)w2[i]=w[i]*likelihood(raised,v,s.combos[i],cache,model,f.counter,coarse);
        }
        auto payCall=continuation(s,called,w,model);
        auto payRaise=continuation(s,raised,w,model);
        for(int p=0;p<3;++p){
            auto d=summarize(s,priors[p],w,own),e=summarize(s,priors[p],w2,own);
            double diff=weighted(priors[p],payRaise,d.mass)-weighted(priors[p],payCall,d.mass);
            double ev=f.counter&&e.mass>0?(e.equity*(eligible+double(f.call))-f.call)/t.bb:
                std::numeric_limits<double>::quiet_NaN();
            std::cout<<f.seed<<','<<p<<','<<model<<','<<coarse<<','<<std::setprecision(17)
                <<d.mass<<','<<d.equity<<','<<diff<<','<<e.mass<<','<<e.equity<<','<<ev<<','<<d.combos<<','<<e.combos<<'\n';
            // Independent enumeration oracle (uniform prior, default AI4).
            // KK: 20/21 wins, 77: 3/21 wins after exact recorded re-raise.
            if(!coarse&&model==0&&p==0&&f.counter){
                double expected=f.beaten==1?20./21:3./21;
                if(e.combos!=21||std::abs(e.equity-expected)>1e-12)
                    throw std::runtime_error("independent counterraise equity mismatch");
            }
        }
    }
}
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    HandEvaluator::init();std::ifstream in(argv[1]);std::string line;
    size_t i=0;
    std::cout<<"seed,profile,model,coarse,bet_mass,bet_equity,raise_minus_call_BB,counter_mass,counter_equity,counter_call_EV_BB,bet_combos,counter_combos\n";
    while(std::getline(in,line)){
        if(i>=std::size(fixtures))return 2;
        audit(readSnapshot(line),fixtures[i++]);
    }
    return i==std::size(fixtures)?0:2;
}
