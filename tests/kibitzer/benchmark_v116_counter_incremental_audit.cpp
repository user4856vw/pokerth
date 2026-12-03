// Targeted, selected-state audit only; not a promotion/holdout test.
#define KIBITZER_SEQUENTIAL_ABLATION_NO_MAIN
#include "benchmark_v116_sequential_ablation.cpp"
#include <cstdint>
// Linked only with the test-specific equitycalculator copy.
std::uint32_t researchEquitySeed=0;
namespace CounterAudit {
using namespace Ablation;
static std::uint32_t mix(std::uint32_t seed,int a,int amount){
    std::uint64_t z=(std::uint64_t(seed)<<32)^std::uint32_t(a)^
        (std::uint64_t(std::uint32_t(amount))<<8);
    z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;z=(z^(z>>27))*0x94d049bb133111ebULL;z^=z>>31;
    return std::uint32_t(z)|1U;
}
static Move seededBot(Table& t,int v,std::uint32_t seed,int action,int amount){
    botRng.seed(mix(seed,action,amount));
    researchEquitySeed=mix(seed,action+101,amount);
    auto a=actualBot(t,v);researchEquitySeed=0;return a;
}
struct Stats{
    int n=0,neg=0,first=0,counter=0,changed=0,unsupported=0;
    double sum=0,sq=0,worst=0;
    void add(double d){++n;sum+=d;sq+=d*d;neg+=d<0;worst=std::min(worst,d);}
    double mean()const{return n?sum/n:0;}
    double se()const{return n>1?std::sqrt(std::max(0.,(sq/n-mean()*mean())/(n-1))):0;}
};
struct Trace{
    Move old,now;Choice choice;std::vector<Observation> history;
    Stats realized;int win=0,tie=0,loss=0;
};
using Key=std::tuple<int,int,std::vector<int>>;
static std::vector<int> key(const Snapshot& x,const std::vector<Observation>& h){
    std::vector<int> k;
    for(size_t i=x.t.hist.size();i<h.size();++i){k.push_back(h[i].seat);k.push_back(h[i].action);k.push_back(h[i].paid);}
    return k;
}
static void run(const Snapshot& x,int arm){
    constexpr int N=128; // selected-state diagnostic, independent draws, not a population test
    auto a=std::make_unique<Policy>(x,arm,A);
    auto d=std::make_unique<Policy>(x,arm,D);
    auto f=std::make_unique<Policy>(x,arm,D,true);
    std::array<Policy*,3> policies{a.get(),d.get(),f.get()};
    std::map<Key,Trace> trace;
    int v=a->v, equivalence=0, differentFirst=0;
    for(int p=0;p<3;++p){
        std::vector<double> weights;for(auto c:a->priors[p])weights.push_back(c.weight);
        std::discrete_distribution<size_t> draw(weights.begin(),weights.end());
        for(int m=0;m<7;++m){
            Stats ds,fs,diff;
            for(int j=0;j<N;++j){
                std::uint32_t seed=replaySeed(x,p,j+6000);
                std::mt19937 rng(seed);Table t=publicTable(x);t.opponentModel=m;
                fill(t,x.a,x.b,v,a->priors[p][draw(rng)],rng);
                int before=t.p[0].cash;
                apply(t,0,{Action::Check,0,1});
                if(t.p[v].actedAt>=0&&t.p[v].set>=t.high){ds.add(0);fs.add(0);diff.add(0);continue;}
                apply(t,v,seededBot(t,v,seed,-1,0));
                if(t.price(0)==0){ds.add(0);fs.add(0);diff.add(0);continue;}
                std::array<Choice,3> first;
                std::map<std::pair<int,int>,Table> states;
                for(int i=0;i<3;++i){
                    first[i]=policies[i]->choose(t.hist);
                    auto z=first[i].move;states.emplace(std::make_pair(int(z.action),z.amount),t);
                }
                if(!same(first[0].move,first[2].move)||first[2].evaluated)
                    throw std::runtime_error("first response not frozen");
                bool sameFirst=same(first[0].move,first[1].move);
                differentFirst+=!sameFirst;ds.first+=!sameFirst;
                for(auto& [k,u]:states){
                    apply(u,0,{Action(k.first),k.second,1});
                    if(u.live()==2&&u.p[v].cash>0&&u.price(v)>0)
                        apply(u,v,seededBot(u,v,seed,k.first,k.second));
                }
                std::array<double,3> ev{};
                std::array<Choice,3> second{};
                std::array<bool,3> counter{},changed{};
                std::vector<Observation> observed;
                Move prev{};
                int actualOutcome=0;
                for(int i=0;i<3;++i){
                    auto z=first[i].move;Table u=states.at({int(z.action),z.amount});
                    if(u.live()==2&&u.price(0)>0&&u.p[0].cash>0){
                        counter[i]=true;second[i]=policies[i]->choose(u.hist);
                        auto old=oldMove(reconstruct(x,u.hist),arm);
                        changed[i]=!same(old,second[i].move);
                        if(i==2&&changed[i]){
                            observed=u.hist;prev=old;
                            auto own=KibitzerBoard::value(x.a,x.b,u.board,5);
                            auto opp=KibitzerBoard::value(u.deck[2*v],u.deck[2*v+1],u.board,5);
                            actualOutcome=own>opp?1:own==opp?0:-1;
                        }
                        apply(u,0,second[i].move);
                    }
                    ev[i]=settle(u,before);
                }
                if(!changed[2]&&ev[2]!=ev[0])throw std::runtime_error("counter-only no-op payoff mismatch");
                if(sameFirst){
                    if(counter[1]!=counter[2]||(counter[1]&&!same(second[1].move,second[2].move))||ev[1]!=ev[2])
                        throw std::runtime_error("full D versus frozen D mismatch on same path");
                    ++equivalence;
                }
                ds.counter+=counter[1];fs.counter+=counter[2];ds.changed+=changed[1];fs.changed+=changed[2];
                ds.unsupported+=first[1].evaluated&&!first[1].exact;
                if(counter[1])ds.unsupported+=second[1].evaluated&&!second[1].exact;
                if(counter[2])fs.unsupported+=second[2].evaluated&&!second[2].exact;
                ds.add(ev[1]-ev[0]);fs.add(ev[2]-ev[0]);diff.add(ev[2]-ev[1]);
                if(changed[2]){
                    auto k=Key{p,m,key(x,observed)};
                    auto& q=trace[k];
                    if(q.realized.n==0){q.old=prev;q.now=second[2].move;q.choice=second[2];q.history=observed;}
                    if(!same(q.old,prev)||!same(q.now,second[2].move))
                        throw std::runtime_error("same public path produced inconsistent policy");
                    q.realized.add(ev[2]-ev[0]);q.win+=actualOutcome>0;q.tie+=actualOutcome==0;q.loss+=actualOutcome<0;
                }
            }
            if((m==3||m==4)&&(fs.counter||fs.changed||fs.mean()!=0||fs.neg))
                throw std::runtime_error("structurally terminal model violated");
            std::cout<<"AUDIT "<<x.t.seed<<" "<<x.t.hand<<" "<<x.ordinal<<" "<<p<<" "<<m
                <<" n "<<N<<" D_mean "<<ds.mean()<<" D_se "<<ds.se()<<" D_first "<<ds.first
                <<" D_counter "<<ds.counter<<" D_changes "<<ds.changed<<" D_neg "<<ds.neg<<" D_worst "<<ds.worst
                <<" F_mean "<<fs.mean()<<" F_se "<<fs.se()<<" F_counter "<<fs.counter<<" F_changes "<<fs.changed
                <<" F_neg "<<fs.neg<<" F_worst "<<fs.worst<<" F_unsupported "<<fs.unsupported
                <<" F_minus_D "<<diff.mean()<<" F_minus_D_se "<<diff.se()<<"\n";
        }
    }
    // Report cost BEFORE forensic posterior queries; same constructed public states.
    std::cout<<"COST_COMPARE "<<x.t.seed<<" "<<x.t.hand<<" "<<x.ordinal
        <<" D_queries "<<d->misses<<" D_ms "<<d->computeMs<<" D_max "<<d->maxMs
        <<" F_queries "<<f->misses<<" F_ms "<<f->computeMs<<" F_max "<<f->maxMs
        <<" same_first_replays "<<equivalence<<" D_first_differences "<<differentFirst<<"\n";
    // Held-out models 5 and 6 are evaluated here only, after policy selection.
    // Diagnostic likelihoods are exact within the APPROXIMATE reply model,
    // not exact native AI4 probabilities. Native branch frequencies/EV above
    // are a separate Monte Carlo measurement.
    Policy diag(x,arm,A);
    for(const auto& [k,q]:trace){
        const auto& [p,m,actions]=k;
        auto [pub,scenarios]=diag.posterior(q.history,m);
        Table old=pub,next=pub;apply(old,0,q.old);apply(next,0,q.now);
        auto u=diag.payoff(old),w=diag.payoff(next);
        double exactMass=0,coarseMass=0,exactDelta=0,coarseDelta=0;
        for(const auto& s:scenarios)if(s.prior==p){
            double value=0;for(size_t i=0;i<u.size();++i)value+=s.w[i]*(w[i]-u[i]);
            if(s.coarse){coarseMass=s.mass;if(s.mass>0)coarseDelta=value/s.mass;}
            else{exactMass=s.mass;if(s.mass>0)exactDelta=value/s.mass;}
        }
        std::cout<<"PATH "<<x.t.seed<<" "<<x.t.hand<<" "<<x.ordinal<<" "<<p<<" "<<m<<" history ";
        for(int i:actions)std::cout<<i<<":";
        std::cout<<" price_BB "<<double(pub.price(0))/pub.bb<<" pot_BB "<<double(pub.pot())/pub.bb
            <<" old "<<int(q.old.action)<<" new "<<int(q.now.action)<<" robust_margin "<<q.choice.margin
            <<" selection_exact_support "<<q.choice.exact<<" selection_total_support "<<q.choice.support
            <<" eval_exact_mass "<<exactMass<<" eval_exact_delta "<<exactDelta
            <<" eval_coarse_mass "<<coarseMass<<" eval_coarse_delta "<<coarseDelta
            <<" native_n "<<q.realized.n<<" native_win "<<q.win<<" native_tie "<<q.tie<<" native_loss "<<q.loss
            <<" native_mean "<<q.realized.mean()<<" native_se "<<q.realized.se()<<" native_worst "<<q.realized.worst<<"\n";
    }
}
}
int main(int argc,char** argv){
    HandEvaluator::init();std::cout<<std::setprecision(17);
    if(argc!=2)return 2;
    std::ifstream in(argv[1]);if(!in)throw std::runtime_error("missing selected public states");
    std::string line;int n=0;
    while(std::getline(in,line)){
        int arm=std::stoi(line.substr(0,line.find(' ')));
        auto x=readSnapshot(line.substr(line.find(' ')+1));CounterAudit::run(x,arm);++n;
    }
    if(n!=5)throw std::runtime_error("expected five selected states");
    std::cout<<"COMPLETE targeted forensic audit, not a holdout or release\n";
}
