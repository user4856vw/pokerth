// Research-only continuation policy. All decisions receive a public
// snapshot and observed public actions, never a dealt opponent holding.
#define main previous_exact_main
#include "benchmark_v116_river_exact_optimized.cpp"
#undef main
namespace Sequential {
using namespace ExactRiver;
struct Scenario {int model,prior;bool coarse;std::vector<double> w;double mass=0;};
struct Choice {
    Move move{Action::Fold,0,1};int support=0,exact=0;
    double fold=0,call=0,raise=0,ms=0;
};
static bool same(Move a,Move b){return a.action==b.action&&a.amount==b.amount;}
static Move move(const Observation& o){
    return {KibitzerOpponent::aggression(o)?Action::Raise:o.action==1?Action::Fold:
        o.action==2?Action::Check:Action::Call,o.paid,1};
}
static bool equivalent(const Observation& a,const Observation& b){
    return std::tie(a.seat,a.street,a.action,a.paid,a.potBefore,a.highestBefore,a.committedBefore,a.stackBefore,a.players)==
        std::tie(b.seat,b.street,b.action,b.paid,b.potBefore,b.highestBefore,b.committedBefore,b.stackBefore,b.players);
}
static Table publicTable(const Snapshot& x){
    Table t=x.t;t.deck.fill(-1);t.deck[0]=x.a;t.deck[1]=x.b;
    t.logging=false;t.exactHeroRiver=true;t.applyExactPolicy=false;t.shadowExactPolicy=false;
    t.forcePending=t.checkRaisePending=t.checkCallPending=false;
    return t;
}
static Move oldMove(Table t,int arm){
    if(t.price(0)<=0)throw std::runtime_error("unpriced continuation");
    if(!t.p[0].raised&&arm==3)return {Action::Call,t.price(0),1};
    if(!t.p[0].raised&&arm==4&&t.canRaise(0))return {Action::Raise,t.minRaise(0),1};
    auto d=t.hero(1);
    if(d.action!=Action::Call&&d.action!=Action::Fold)throw std::runtime_error("unexpected legacy priced continuation");
    return {d.action,d.amount,1};
}
// Call, fold or an explicitly allowed single minraise. All subsequent
// decisions in this restricted river experiment are terminal call/fold.
struct Policy {
    Snapshot x;BoardCache cache;int v,arm;
    std::vector<Ranked> combos;
    std::array<Range,3> priors;
    std::map<std::vector<int>,Choice> memo;
    long long misses=0,hits=0;double computeMs=0,maxMs=0;
    explicit Policy(const Snapshot& s,int a):x(s),cache(s.t.board),v(villain(s.t)),arm(a){
        if(a!=3&&a!=4)throw std::runtime_error("not a check plan");
        x.t=publicTable(s);
        const uint64_t mask=(1ULL<<x.a)|(1ULL<<x.b);
        for(auto c:cache.all)if(!(c.mask&mask))combos.push_back(c);
        if(combos.size()!=990)throw std::runtime_error("combo count");
        for(int p=0;p<3;++p){
            priors[p]=rangeFor(x,v,p,x.t.hist);
            if(priors[p].size()!=combos.size())throw std::runtime_error("prior support");
            for(size_t i=0;i<combos.size();++i)
                if(priors[p][i].a!=combos[i].a||priors[p][i].b!=combos[i].b)throw std::runtime_error("prior order");
        }
    }
    // Reconstruct from public history alone. Coarse sensitivity ignores
    // paid amount but never the observed action type or legal coercion.
    // Zero-mass scenarios are explicitly unsupported, not assigned EV 0.
    std::pair<Table,std::vector<Scenario>> posterior(const std::vector<Observation>& h){
        Table t=publicTable(x);
        if(h.size()<=t.hist.size()||h.size()>t.hist.size()+5)throw std::runtime_error("unsupported history length");
        for(size_t k=0;k<t.hist.size();++k)if(!equivalent(h[k],t.hist[k]))throw std::runtime_error("changed public prefix");
        std::vector<Scenario> s;
        for(int m=0;m<5;++m)for(int p=0;p<3;++p)for(bool coarse:{false,true}){
            Scenario z{m,p,coarse,{}};for(auto c:priors[p])z.w.push_back(c.weight);
            s.push_back(std::move(z));
        }
        const size_t start=t.hist.size();
        for(size_t k=start;k<h.size();++k){
            const auto o=h[k];if(o.street!=3||(o.seat!=0&&o.seat!=v))throw std::runtime_error("not HU river suffix");
            if(o.seat==v){
                for(int m=0;m<5;++m){
                    std::vector<double> exact(combos.size()),coarse(combos.size());
                    Cost cost;
                    for(size_t i=0;i<combos.size();++i){
                        for(auto a:reply(t,v,combos[i],cache,m,cost)){
                            Table after=t;apply(after,v,a);const auto z=after.hist.back();
                            if(z.action==o.action&&KibitzerOpponent::aggression(z)==KibitzerOpponent::aggression(o)){
                                coarse[i]+=a.probability;
                                if(z.paid==o.paid)exact[i]+=a.probability;
                            }
                        }
                    }
                    for(auto& q:s)if(q.model==m)for(size_t i=0;i<combos.size();++i)
                        q.w[i]*=q.coarse?coarse[i]:exact[i];
                }
            }
            apply(t,o.seat,move(o));
            if(!equivalent(t.hist.back(),o))throw std::runtime_error("public replay mismatch");
        }
        for(auto& q:s){q.mass=std::accumulate(q.w.begin(),q.w.end(),0.0);if(!std::isfinite(q.mass)||q.mass<0)throw std::runtime_error("posterior mass");}
        return {std::move(t),std::move(s)};
    }
    // Exact integer settlement, including odd chips and uncalled excess.
    // At HU terminal nodes only the ordering (win/tie/loss) matters.
    std::vector<double> payoff(Table t){
        std::array<double,3> value{};std::array<bool,3> done{};
        std::vector<double> out;out.reserve(combos.size());
        const auto own=KibitzerBoard::value(x.a,x.b,t.board,5);
        for(auto c:combos){
            const int k=c.value<own?0:c.value==own?1:2;
            if(!done[k]){
                Table leaf=t;leaf.deck[2*v]=c.a;leaf.deck[2*v+1]=c.b;
                leaf.settle();value[k]=double(leaf.p[0].cash-x.t.p[0].cash)/t.bb;done[k]=true;
            }
            out.push_back(value[k]);
        }
        return out;
    }
    std::vector<double> raisedPayoff(Table t,int model){
        // Integrate villain replies grouped by the OBSERVED effective
        // action and payment. Each public counterraise obtains the same
        // policy across all models, not the model that generated it.
        std::map<std::pair<int,int>,std::vector<Item>> branches;
        std::map<std::pair<int,int>,Table> states;
        Cost cost;
        for(size_t i=0;i<combos.size();++i){
            double mass=0;
            for(auto a:reply(t,v,combos[i],cache,model,cost)){
                mass+=a.probability;if(a.probability==0)continue;
                Table u=t;apply(u,v,a);const auto o=u.hist.back();
                auto key=std::make_pair(o.action,o.paid);
                branches[key].push_back({i,a.probability});states.emplace(key,std::move(u));
            }
            if(std::abs(mass-1)>1e-12)throw std::runtime_error("response mass");
        }
        std::vector<double> ev(combos.size()),mass(combos.size());
        for(auto& [key,items]:branches){
            Table u=states.at(key);
            if(u.live()==2&&u.price(0)>0&&u.p[0].cash>0){
                auto d=choose(u.hist);
                if(d.move.action!=Action::Fold&&d.move.action!=Action::Call)throw std::runtime_error("second raise prohibited");
                apply(u,0,d.move);
            }
            auto values=payoff(u);
            for(auto i:items){mass[i.i]+=i.probability;ev[i.i]+=i.probability*values[i.i];}
        }
        for(double m:mass)if(std::abs(m-1)>1e-10)throw std::runtime_error("raise terminal mass");
        return ev;
    }
    Choice choose(const std::vector<Observation>& h){
        // Key consists only of public actors/action codes/chips. Prefix
        // and full pot/stack fields are independently reconciled above.
        std::vector<int> key;
        for(size_t k=x.t.hist.size();k<h.size();++k){key.push_back(h[k].seat);key.push_back(h[k].action);key.push_back(h[k].paid);}
        if(auto it=memo.find(key);it!=memo.end()){++hits;return it->second;}
        const auto start=Clock::now();++misses;
        auto [t,scenarios]=posterior(h);
        if(t.deck[2*v]!=-1||t.deck[2*v+1]!=-1||t.price(0)<=0||t.live()!=2)throw std::runtime_error("invalid priced state");
        Choice out;const Move old=oldMove(t,arm);out.move=old;
        for(const auto& z:scenarios){out.support+=z.mass>0;out.exact+=!z.coarse&&z.mass>0;}
        auto finish=[&](){
            out.ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            computeMs+=out.ms;maxMs=std::max(maxMs,out.ms);memo.emplace(key,out);return out;
        };
        // At least one exact-size model/prior must explain the observation.
        // Otherwise preserve the old policy. Coarse hypotheses are stress
        // tests, not a way to turn an impossible observation into evidence.
        if(!out.exact)return finish();
        Table folded=t,called=t;apply(folded,0,{Action::Fold,0,1});apply(called,0,{Action::Call,t.price(0),1});
        const auto f=payoff(folded),c=payoff(called);
        const bool allowRaise=!t.p[0].raised&&t.canRaise(0);
        std::array<std::vector<double>,5> raise;
        if(allowRaise){
            Table raised=t;apply(raised,0,{Action::Raise,t.minRaise(0),1});
            for(int m=0;m<5;++m){
                bool supported=false;for(auto& z:scenarios)supported|=z.model==m&&z.mass>0;
                if(supported)raise[m]=raisedPayoff(raised,m);
            }
        }
        out.fold=0;out.call=std::numeric_limits<double>::infinity();
        out.raise=allowRaise?std::numeric_limits<double>::infinity():-std::numeric_limits<double>::infinity();
        for(const auto& q:scenarios)if(q.mass>0){
            double cv=0,rv=0;
            for(size_t i=0;i<combos.size();++i){
                cv+=q.w[i]*(c[i]-f[i]);
                if(allowRaise)rv+=q.w[i]*(raise[q.model][i]-f[i]);
            }
            out.call=std::min(out.call,cv/q.mass);
            if(allowRaise)out.raise=std::min(out.raise,rv/q.mass);
        }
        // Frozen maximin conditional chip EV, relative to folding at the
        // actual state. No stack-percent threshold or tuned risk haircut.
        // Retain legacy action on numerical ties.
        std::array<std::pair<Move,double>,3> actions{{{{Action::Fold,0,1},out.fold},
            {{Action::Call,t.price(0),1},out.call},{{Action::Raise,t.minRaise(0),1},out.raise}}};
        double best=-std::numeric_limits<double>::infinity();
        for(auto a:actions)if(same(a.first,old))best=a.second;
        for(auto a:actions)if(a.second>best+1e-10){best=a.second;out.move=a.first;}
        return finish();
    }
};
static Move actualBot(Table& t,int v){
    auto d=t.bot(v);
    return {d.action==PLAYER_ACTION_FOLD?Action::Fold:d.action==PLAYER_ACTION_CHECK?Action::Check:
        d.action==PLAYER_ACTION_CALL?Action::Call:Action::Raise,
        d.action==PLAYER_ACTION_ALLIN?t.p[v].cash:d.action==PLAYER_ACTION_BET?d.bet:
        d.action==PLAYER_ACTION_RAISE?t.high-t.p[v].set+d.raise:t.price(v),1};
}
struct Trial {double oldEV=0,newEV=0;int firstChange=0,counterChange=0,unsupported=0,bet=0,counter=0;};
static double settle(Table t,int start){t.settle();return double(t.p[0].cash-start)/t.bb;}
static Trial trial(Policy& policy,const Range& r,int profile,int model,int j){
    auto& x=policy.x;int v=policy.v;
    std::vector<double> weights;for(auto c:r)weights.push_back(c.weight);
    std::discrete_distribution<size_t> draw(weights.begin(),weights.end());
    uint32_t seed=replaySeed(x,profile,j+2000);std::mt19937 rng(seed);
    Table t=publicTable(x);t.opponentModel=model;
    fill(t,x.a,x.b,v,r[draw(rng)],rng);botRng.seed(seed^0x9e3779b9U);
    int before=t.p[0].cash;Trial out;
    apply(t,0,{Action::Check,0,1});
    // An IP check when villain has already acted ends the hand.
    if(t.p[v].actedAt>=0&&t.p[v].set>=t.high){out.oldEV=out.newEV=settle(t,before);return out;}
    apply(t,v,actualBot(t,v));
    if(t.price(0)==0){out.oldEV=out.newEV=settle(t,before);return out;}
    out.bet=1;
    auto sanitized=publicTable(x); // reconstruct old continuation using public history
    for(size_t k=x.t.hist.size();k<t.hist.size();++k)apply(sanitized,t.hist[k].seat,move(t.hist[k]));
    auto old=oldMove(sanitized,policy.arm);auto c=policy.choose(t.hist);auto next=c.move;
    out.unsupported+=c.exact==0;out.firstChange=!same(old,next);
    auto first=[&](Move a){Table u=t;apply(u,0,a);
        if(u.live()==2&&u.p[v].cash>0&&u.price(v)>0)apply(u,v,actualBot(u,v));
        return u;
    };
    // Share actual opponent response until the first policy divergence.
    // Native EquityCalculator RNG after divergence is not claimed paired.
    Table a=first(old),b=same(old,next)?a:first(next);
    auto last=[&](Table u,bool candidate){
        if(u.live()==2&&u.price(0)>0&&u.p[0].cash>0){
            ++out.counter;
            if(candidate){
                auto z=policy.choose(u.hist);out.unsupported+=z.exact==0;
                Table pub=publicTable(x);
                for(size_t k=x.t.hist.size();k<u.hist.size();++k)apply(pub,u.hist[k].seat,move(u.hist[k]));
                out.counterChange+=!same(oldMove(pub,policy.arm),z.move);
                apply(u,0,z.move);
            }else{
                Table pub=publicTable(x);
                for(size_t k=x.t.hist.size();k<u.hist.size();++k)apply(pub,u.hist[k].seat,move(u.hist[k]));
                apply(u,0,oldMove(pub,policy.arm));
            }
        }
        return settle(u,before);
    };
    out.oldEV=last(a,false);out.newEV=last(b,true);
    return out;
}
static void fixture(const Snapshot& x,int arm,int bet,int raise,int counter){
    Policy p(x,arm);
    Table t=publicTable(x);apply(t,0,{Action::Check,0,1});apply(t,p.v,{Action::Raise,bet,1});
    auto a=p.choose(t.hist);
    std::cerr<<"FIXTURE "<<x.t.seed<<" first "<<int(a.move.action)<<" exact "<<a.exact<<" support "<<a.support<<" call_worst "<<a.call<<" raise_worst "<<a.raise<<"\n";
    if(counter){
        apply(t,0,{Action::Raise,raise,1});apply(t,p.v,{Action::Raise,counter,1});
        auto b=p.choose(t.hist);
        std::cerr<<"FIXTURE "<<x.t.seed<<" counter "<<int(b.move.action)<<" exact "<<b.exact<<" support "<<b.support<<" call_worst "<<b.call<<"\n";
        // Positive worst-case KK must remain a call. 77 is a diagnostic
        // rather than a tunable acceptance criterion.
        if(x.t.seed==2600014648U&&b.move.action!=Action::Call)throw std::runtime_error("KK overcorrection");
    }
}
}
int main(int argc,char** argv){
    HandEvaluator::init();
    if(argc==3&&std::string(argv[1])=="fixtures"){
        std::ifstream in(argv[2]);std::string line;int i=0;
        const int bets[]={2085,662,572,1892},raises[]={3154,1324,1144,3375},counters[]={0,2895,2501,0};
        while(std::getline(in,line)){
            if(i>=4)return 2;
            Sequential::fixture(readSnapshot(line),4,bets[i],raises[i],counters[i]);++i;
        }
        return i==4?0:2;
    }
    if(argc!=2)return 2;
    std::ifstream in(argv[1]);if(!in)throw std::runtime_error("missing independent cases");
    std::string line;
    std::cout<<"seed,hand,ordinal,arm,profile,model,mean,se,lo3,hi3,negative_draws,worst_draw,first_changes,counter_changes,bets,counter_events,unsupported,old_mean,new_mean\n";
    while(std::getline(in,line)){
        int arm=std::stoi(line.substr(0,line.find(' ')));
        auto x=readSnapshot(line.substr(line.find(' ')+1));Sequential::Policy p(x,arm);
        for(int profile=0;profile<3;++profile)for(int model=0;model<7;++model){
            constexpr int N=64;double sum=0,sq=0,old=0,next=0,worst=0;
            int first=0,counter=0,bets=0,reraises=0,unsupported=0,negative=0;
            for(int j=0;j<N;++j){
                auto a=Sequential::trial(p,p.priors[profile],profile,model,j);double d=a.newEV-a.oldEV;
                sum+=d;sq+=d*d;old+=a.oldEV;next+=a.newEV;worst=std::min(worst,d);negative+=d<0;
                first+=a.firstChange;counter+=a.counterChange;bets+=a.bet;reraises+=a.counter;unsupported+=a.unsupported;
            }
            double mean=sum/N,se=std::sqrt(std::max(0.,(sq/N-mean*mean)/(N-1)));
            std::cout<<x.t.seed<<','<<x.t.hand<<','<<x.ordinal<<','<<arm<<','<<profile<<','<<model<<','<<std::setprecision(17)<<mean<<','<<se<<','<<mean-3*se<<','<<mean+3*se<<','<<negative<<','<<worst<<','<<first<<','<<counter<<','<<bets<<','<<reraises<<','<<unsupported<<','<<old/N<<','<<next/N<<'\n';
        }
        std::cerr<<"COST "<<x.t.seed<<" "<<x.t.hand<<" "<<x.ordinal<<" "<<p.misses<<" "<<p.hits<<" "<<p.computeMs<<" "<<p.maxMs<<"\n";
    }
}
