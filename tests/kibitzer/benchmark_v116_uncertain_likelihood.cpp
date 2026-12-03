// Targeted diagnostics only; no independent population/promotion claim.
#define KIBITZER_SEQUENTIAL_ABLATION_NO_MAIN
#include "benchmark_v116_sequential_ablation.cpp"
#include "kibitzer_river_uncertain_models.h"
#include <cstdint>
std::uint32_t researchEquitySeed=0;
namespace Audit {
using namespace UncertainRiver;
static std::uint32_t mix(std::uint32_t seed,int a,int amount){
    std::uint64_t z=(std::uint64_t(seed)<<32)^std::uint32_t(a)^(std::uint64_t(std::uint32_t(amount))<<8);
    z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;z=(z^(z>>27))*0x94d049bb133111ebULL;z^=z>>31;
    return std::uint32_t(z)|1U;
}
static Move opponent(Table& t,int v,std::uint32_t seed,int action,int amount,const BoardCache& b,int model){
    if(model<7){
        t.opponentModel=model;botRng.seed(mix(seed,action,amount));
        researchEquitySeed=mix(seed,action+101,amount);auto a=actualBot(t,v);researchEquitySeed=0;return a;
    }
    // Independent stress generators, excluded from selection. Not fitted
    // to the adverse fixtures; intentionally different sizes and rules.
    const int a=t.deck[2*v],c=t.deck[2*v+1];
    const Ranked& holding=b.all[b.pairIndex[a][c]];
    const double e=b.uniform.equity(holding);
    std::mt19937 rng(mix(seed,action,amount));
    const double u=std::generate_canonical<double,53>(rng);
    const int price=t.price(v),pot=t.pot();
    const auto raise=[&](int size){return Move{Action::Raise,std::min(t.p[v].cash,std::max(t.minRaise(v),size)),1};};
    if(model==7){ // continuous rank-dependent betting, pot-sized raises
        if(!price)return t.canRaise(v)&&u<e?raise(pot):Move{Action::Check,0,1};
        if(t.canRaise(v)&&u<e*e)return raise(price+pot);
        return {e>=double(price)/(pot+price)?Action::Call:Action::Fold,price,1};
    }
    // Polarized quartile stress: test-only quartiles, not policy parameters.
    const bool polarized=e<=.25||e>=.75;
    if(t.canRaise(v)&&polarized)return raise(t.minRaise(v)+(t.p[v].cash-t.minRaise(v))/2);
    return {price?(e>=double(price)/(pot+price)?Action::Call:Action::Fold):Action::Check,price,1};
}
static void numerical(){
    using namespace RiverLikelihood;
    for(Counts c:std::vector<Counts>{{1,2,3},{1,0,3},{0,2,3},{1,2,0},{0,1,0},{1,0,0},{0,0,1},{1,1,1000000000}}){
        for(int n:{1,2,8,17}){
            ScoreDistribution d(c,n);std::vector<long double> p(2*n+1);p[0]=1;
            long double z=c[0]+c[1]+c[2];
            for(int i=0;i<n;++i){
                std::vector<long double> q(2*n+1);
                for(int k=0;k<=2*i;++k)for(int j=0;j<3;++j)q[k+j]+=p[k]*c[j]/z;
                p=std::move(q);
            }
            for(int a=0;a<=2*n;++a)for(int b=a;b<=2*n;++b){
                long double q=0;for(int k=a;k<=b;++k)q+=p[k];
                const double actual=d.interval(a,b);
                if((q==0)!=(actual==impossible))throw std::runtime_error("numerical support oracle mismatch");
                if(q>0&&std::abs(actual-double(std::log(q)))>1e-7)throw std::runtime_error("numerical interval oracle mismatch");
            }
        }
    }
    ScoreDistribution tail({1,1,1000000},4000);
    if(!std::isfinite(tail.interval(0,0))||tail.interval(0,0)>-50000)
        throw std::runtime_error("rare event lost to underflow");
    ScoreDistribution parity({1,0,1},4000);
    if(parity.interval(1,1)!=impossible||!std::isfinite(parity.interval(0,0)))
        throw std::runtime_error("structural zero incorrectly filled");
    if(add(-100000.,-100001.)==-std::numeric_limits<double>::infinity())
        throw std::runtime_error("log posterior underflow");
    std::cout<<"NUMERICAL PASS exact DP interval oracle, extreme log tails, structural zeros\n";
}
struct Stats{
    int n=0,changes=0,negative=0,fallback=0,unsupported=0;
    double sum=0,sq=0,worst=0;
    void add(double d,bool change,bool fb,int unknown){
        ++n;changes+=change;negative+=d<0;fallback+=fb;unsupported+=unknown>0;
        sum+=d;sq+=d*d;worst=std::min(worst,d);
    }
    double mean()const{return n?sum/n:0;}
    double se()const{return n>1?std::sqrt(std::max(0.,(sq/n-mean()*mean())/(n-1))):0;}
};
static double pathLikelihood(const Snapshot& x,int v,const Ranked& c,const std::vector<Observation>& h,
    Context& ctx,const Model* model,int legacyId){
    Table t=publicTable(x);double result=0;
    for(size_t k=t.hist.size();k<h.size();++k){
        const auto& o=h[k];
        if(o.seat==v){
            double e=impossible;
            if(model)e=model->likelihood(publicView(t),v,c,o,ctx).exact;
            else{
                Cost cost;
                for(auto a:reply(publicView(t),v,c,ctx.board,legacyId,cost))
                    if(a.probability>0&&equivalent(effective(publicView(t),v,a),o))e=add(e,logp(a.probability));
            }
            result+=e;
        }
        apply(t,o.seat,move(o));
        if(!equivalent(t.hist.back(),o))throw std::runtime_error("bad actual path");
    }
    return result;
}
static void modelMass(const Snapshot& x,int arm){
    Engine e(x,arm,"ensemble");Table t=publicTable(x);
    apply(t,0,{Action::Check,0,1});
    const int v=e.base.v;
    auto verify=[&](const Table& t,const Ranked& c){
        for(const auto& m:e.registry){
            std::vector<Observation> obs;
            if(t.price(v))obs.push_back(effective(t,v,{Action::Fold,0,1}));
            obs.push_back(effective(t,v,{t.price(v)?Action::Call:Action::Check,t.price(v),1}));
            if(t.canRaise(v)){
                obs.push_back(effective(t,v,{Action::Raise,t.minRaise(v),1}));
                auto hi=effective(t,v,{Action::Raise,t.p[v].cash,1});
                if(!sameType(obs.back(),hi))obs.push_back(hi);
            }
            double mass=impossible;
            for(const auto& o:obs){
                auto q=m->likelihood(publicView(t),v,c,o,e.ctx);
                mass=add(mass,q.coarse);
            }
            if(std::abs(mass)>1e-7)throw std::runtime_error("model action mass");
        }
    };
    for(size_t i:{size_t(0),size_t(333),size_t(989)})verify(t,e.base.combos[i]);
    if(t.canRaise(v)){
        apply(t,v,{Action::Raise,t.minRaise(v),1});
        if(t.canRaise(0)){
            apply(t,0,{Action::Raise,t.minRaise(0),1});
            for(size_t i:{size_t(0),size_t(333),size_t(989)})verify(t,e.base.combos[i]);
        }
    }
    std::cout<<"MODEL_MASS PASS "<<x.t.seed<<"\n";
}
static void run(const Snapshot& x,int arm,int samples){
    // Share model distribution cache across profiles by keeping only
    // ensemble and generic separate; native-only constructed separately.
    Policy f(x,arm,D,true);
    Engine sampled(x,arm,"native"),generic(x,arm,"generic"),ensemble(x,arm,"ensemble");
    Context diag(f.cache),referenceDiag(f.cache,true);Generic ignorance(false),rank(true);
    int exactChecks=0;double maxLogError=0.;
    int v=f.v;
    std::map<std::tuple<int,int,std::vector<int>>,std::vector<double>> diagnostics;
    for(int p=0;p<3;++p){
        std::vector<double> weights;for(auto c:f.priors[p])weights.push_back(c.weight);
        std::discrete_distribution<size_t> draw(weights.begin(),weights.end());
        for(int m=0;m<9;++m){
            Stats fs,ss,gs,es;int counters=0,firsts=0,oldZero=0,newZero=0,oldRangeZero=0,newRangeZero=0,oldOutcomeZero=0,newOutcomeZero=0,genericZero=0;
            int nativePaths=0;double oldLog=0,newLog=0,genericLog=0;int oldFinite=0,newFinite=0;
            for(int j=0;j<samples;++j){
                // Same previously audited native replay draws; independent
                // generic generators are new. No population inference.
                const auto seed=replaySeed(x,p,j+6000);
                std::mt19937 rng(seed);const size_t index=draw(rng);
                Table t=publicTable(x);fill(t,x.a,x.b,v,f.priors[p][index],rng);
                int before=t.p[0].cash;
                apply(t,0,{Action::Check,0,1});
                if(t.p[v].actedAt>=0&&t.p[v].set>=t.high){for(auto z:{&fs,&ss,&gs,&es})z->add(0,false,false,0);continue;}
                apply(t,v,opponent(t,v,seed,-1,0,f.cache,m));
                if(t.price(0)==0){for(auto z:{&fs,&ss,&gs,&es})z->add(0,false,false,0);continue;}
                ++firsts;
                const auto pub=reconstruct(x,t.hist);
                const Move first=oldMove(pub,arm);
                // All candidate engines freeze the first move.
                for(auto e:{&sampled,&generic,&ensemble})if(!same(e->choose(t.hist).action,first))
                    throw std::runtime_error("first response not frozen");
                apply(t,0,first);
                if(t.live()==2&&t.p[v].cash>0&&t.price(v)>0)
                    apply(t,v,opponent(t,v,seed,int(first.action),first.amount,f.cache,m));
                if(!(t.live()==2&&t.price(0)>0&&t.p[0].cash>0)){
                    for(auto z:{&fs,&ss,&gs,&es})z->add(0,false,false,0);continue;
                }
                ++counters;
                if(m==3||m==4)throw std::runtime_error("structural terminal model reraised");
                const Move old=oldMove(reconstruct(x,t.hist),arm);
                auto oldF=f.choose(t.hist);
                auto s=sampled.choose(t.hist),g=generic.choose(t.hist),e=ensemble.choose(t.hist);
                auto pay=[&](Move a){Table u=t;apply(u,0,a);return settle(u,before);};
                const double baseline=pay(old);
                fs.add(pay(oldF.move)-baseline,!same(oldF.move,old),oldF.evaluated&&!oldF.exact,0);
                ss.add(pay(s.action)-baseline,!same(s.action,old),s.fallback,s.unknown);
                gs.add(pay(g.action)-baseline,!same(g.action,old),g.fallback,g.unknown);
                es.add(pay(e.action)-baseline,!same(e.action,old),e.fallback,e.unknown);
                if(!same(e.action,old)&&!(e.robustGain>1e-10))throw std::runtime_error("unjustified change");
                const auto& c=f.combos[index];
                const double gl=pathLikelihood(x,v,c,t.hist,diag,&ignorance,0);
                if(gl==impossible)++genericZero;else genericLog+=gl;
                if(m<7){
                    NativeSampled native(m);++nativePaths;
                    const double ol=pathLikelihood(x,v,c,t.hist,diag,nullptr,m);
                    const double nl=pathLikelihood(x,v,c,t.hist,diag,&native,m);
                    const double ref=pathLikelihood(x,v,c,t.hist,referenceDiag,&native,m);
                    if((nl==impossible)!=(ref==impossible))throw std::runtime_error("compact cache changed support");
                    if(nl!=impossible){
                        const double err=std::abs(nl-ref);maxLogError=std::max(maxLogError,err);
                        if(err>1e-7)throw std::runtime_error("compact cache changed native likelihood");
                    }
                    ++exactChecks;
                    oldZero+=ol==impossible;newZero+=nl==impossible;
                    if(ol!=impossible){oldLog+=ol;++oldFinite;}
                    if(nl!=impossible){newLog+=nl;++newFinite;}
                    const auto k=std::make_tuple(p,m,Engine::key(x,t.hist));
                    auto it=diagnostics.find(k);
                    if(it==diagnostics.end()){
                        auto prev=f.posterior(t.hist,m).second;
                        auto next=sampled.infer(t.hist,native);
                        std::vector<double> q(8);
                        const unsigned own=KibitzerBoard::value(x.a,x.b,x.t.board,5);
                        for(const auto& z:prev)if(z.prior==p&&!z.coarse){
                            q[0]=z.mass>0;
                            for(size_t i=0;i<z.w.size();++i)if(z.w[i]>0)q[1+(f.combos[i].value<own?0:f.combos[i].value==own?1:2)]=1;
                        }
                        for(const auto& z:next)if(z.prior==p&&!z.coarse){
                            q[4]=z.supported();
                            for(size_t i=0;i<z.logWeight.size();++i)if(z.logWeight[i]!=impossible)q[5+(f.combos[i].value<own?0:f.combos[i].value==own?1:2)]=1;
                        }
                        it=diagnostics.emplace(k,q).first;
                    }
                    const auto& q=it->second;
                    oldRangeZero+=!q[0];newRangeZero+=!q[4];
                    const unsigned own=KibitzerBoard::value(x.a,x.b,x.t.board,5);
                    int outcome=c.value<own?0:c.value==own?1:2;
                    oldOutcomeZero+=!q[1+outcome];newOutcomeZero+=!q[5+outcome];
                    if(nl==impossible||!q[4]||!q[5+outcome]){
                        std::cout<<"REMAINING_NATIVE_ZERO "<<x.t.seed<<" "<<p<<" "<<m<<" draw "<<j
                            <<" raw "<<(nl==impossible)<<" range "<<!q[4]<<" outcome "<<!q[5+outcome]<<"\n";
                    }
                }
            }
            if(genericZero)throw std::runtime_error("legal observation unsupported by ignorance");
            auto report=[&](const char* label,const Stats& z){
                std::cout<<"RESULT "<<x.t.seed<<" "<<p<<" "<<m<<" "<<label<<" n "<<z.n
                    <<" mean "<<z.mean()<<" se "<<z.se()<<" changes "<<z.changes<<" negative "<<z.negative
                    <<" worst "<<z.worst<<" fallback "<<z.fallback<<" unknown "<<z.unsupported<<"\n";
            };
            report("F",fs);report("sampled",ss);report("generic",gs);report("ensemble",es);
            std::cout<<"SUPPORT "<<x.t.seed<<" "<<p<<" "<<m<<" first "<<firsts<<" counters "<<counters
                <<" native_paths "<<nativePaths<<" old_raw_zero "<<oldZero<<" sampled_raw_zero "<<newZero
                <<" old_range_zero "<<oldRangeZero<<" sampled_range_zero "<<newRangeZero
                <<" old_outcome_zero "<<oldOutcomeZero<<" sampled_outcome_zero "<<newOutcomeZero
                <<" generic_zero "<<genericZero<<" old_finite "<<oldFinite<<" sampled_finite "<<newFinite
                <<" old_log_sum "<<oldLog<<" sampled_log_sum "<<newLog<<" generic_log_sum "<<genericLog<<"\n";
        }
    }
    std::cout<<"CACHE_EQUIVALENCE "<<x.t.seed<<" checks "<<exactChecks<<" max_log_error "<<maxLogError<<"\n";
    for(auto e:{&sampled,&generic,&ensemble})
        std::cout<<"COST "<<x.t.seed<<" "<<e->registry.front()->name()<<" models "<<e->registry.size()
            <<" queries "<<e->queries<<" ms "<<e->computeMs<<" max_ms "<<e->maxMs
            <<" partitions "<<e->ctx.compact.size()<<" scalars "<<e->ctx.compact.scalarCount()
            <<" cache_hits "<<e->ctx.compact.hits<<" misses "<<e->ctx.compact.misses<<" evictions "<<e->ctx.compact.evictions<<"\n";
}
}
int main(int argc,char** argv){
    HandEvaluator::init();std::cout<<std::setprecision(17);
    Audit::numerical();
    if(argc==2&&std::string(argv[1])=="numerical")return 0;
    if(argc!=3)return 2;
    const int draws=std::stoi(argv[2]);if(draws<1)return 2;
    std::ifstream in(argv[1]);if(!in)throw std::runtime_error("missing selected fixtures");
    std::string line;int n=0;
    while(std::getline(in,line)){
        int arm=std::stoi(line.substr(0,line.find(' ')));
        auto x=readSnapshot(line.substr(line.find(' ')+1));Audit::modelMass(x,arm);Audit::run(x,arm,draws);++n;
    }
    if(n!=5)throw std::runtime_error("expected five selected cases");
    std::cout<<"COMPLETE targeted support diagnostic, no promotion\n";
}
