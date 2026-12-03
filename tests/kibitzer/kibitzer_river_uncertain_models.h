#pragma once
// Included after the existing public river adapter. No actual hero cards,
// live opponent holding, evaluator personality or replay RNG enters a model.
#include "kibitzer_river_partition_cache.h"
namespace UncertainRiver {
using namespace Ablation;
using RiverLikelihood::impossible;
using RiverLikelihood::add;
using RiverLikelihood::logp;
using Counts=std::array<std::uint64_t,3>;
struct Evidence{double exact=impossible,coarse=impossible;};
static Table publicView(const Table& src){
    Table t(0,115);t.deck.fill(-1);t.p=src.p;t.board=src.board;t.hist=src.hist;
    t.bb=src.bb;t.street=src.street;t.high=src.high;t.inc=src.inc;t.dealer=src.dealer;
    t.sb=src.sb;t.bbi=src.bbi;t.logging=false;
    return t;
}
static bool sameType(const Observation& a,const Observation& b){
    return a.action==b.action&&KibitzerOpponent::aggression(a)==KibitzerOpponent::aggression(b);
}
static Observation effective(Table t,int v,Move a){apply(t,v,a);return t.hist.back();}
static void addMove(Evidence& e,const Table& t,int v,Move a,double logWeight,const Observation& o){
    if(logWeight==impossible)return;
    const auto z=effective(t,v,a);
    if(sameType(z,o)){
        e.coarse=add(e.coarse,logWeight);
        if(z.paid==o.paid)e.exact=add(e.exact,logWeight);
    }
}
struct Context{
    const BoardCache& board;
    std::map<std::tuple<int,int,bool>,Counts> counts;
    // The full cache is available ONLY for test-oracle comparisons.
    std::map<std::pair<Counts,int>,RiverLikelihood::ScoreDistribution> referenceDistributions;
    RiverLikelihood::PartitionCache compact;
    bool reference;
    explicit Context(const BoardCache& b,bool ref=false,std::size_t capacity=1024)
        :board(b),compact(capacity),reference(ref){}
    Counts nativeCounts(const Ranked& c,bool raised){
        auto key=std::make_tuple(c.a,c.b,raised);
        if(auto it=counts.find(key);it!=counts.end())return it->second;
        const RankIndex* index=raised?&board.raised:&board.limped;
        std::vector<int> values;
        auto collect=[&](){
            for(const auto& z:board.all)if(!(z.mask&c.mask)&&index->included[z.a][z.b])
                values.push_back(z.value<c.value?2:z.value==c.value?1:0);
        };
        collect();if(values.empty()){index=&board.uniform;collect();}
        if(values.empty())throw std::runtime_error("no native holdings");
        // Source uses rng() % list.size(). Count the exact marginal
        // multiplicities of 32-bit RNG outputs in enumeration order.
        constexpr std::uint64_t words=std::uint64_t(1)<<32;
        const std::uint64_t q=words/values.size(),r=words%values.size();
        Counts out{};
        for(size_t i=0;i<values.size();++i)out[values[i]]+=q+(i<r);
        return counts.emplace(key,out).first->second;
    }
    std::vector<double> intervals(const Ranked& c,bool raised,int samples,const std::vector<int>& cuts){
        const auto counts=nativeCounts(c,raised);
        if(!reference)return compact.partition(counts,samples,cuts);
        const auto key=std::make_pair(counts,samples);
        auto it=referenceDistributions.try_emplace(key,counts,samples).first;
        std::vector<double> out;
        for(std::size_t i=1;i<cuts.size();++i)out.push_back(it->second.interval(cuts[i-1],cuts[i]-1));
        return out;
    }
};
struct Model{
    virtual ~Model()=default;
    virtual std::string name()const=0;
    virtual bool informative()const=0;
    virtual Evidence likelihood(const Table& publicState,int v,const Ranked& hypothetical,
        const Observation& observed,Context& ctx)const=0;
};
struct NativeSampled final:Model{
    int id,samples;
    explicit NativeSampled(int model,int n=4000):id(model),samples(n){
        if(id<0||id>6||id==3||id==4||samples<1)throw std::runtime_error("invalid native configuration");
    }
    std::string name()const override{return "sampled-"+std::to_string(id)+"-n"+std::to_string(samples);}
    bool informative()const override{return true;}
    Evidence likelihood(const Table& t,int v,const Ranked& c,const Observation& o,Context& ctx)const override{
        const int price=t.price(v),pot=t.pot(),bb=std::max(1,2*(t.bb/2));
        const auto p=personality(id);const auto& q=t.p[v];
        const bool ip=!(t.p[0].cash>0&&t.p[0].action==0);
        const int raises=t.p[0].action==4||t.p[0].action==5;
        const double odds=price?double(price)/(pot+price):0;
        auto first=[&](double threshold,bool strict){
            int lo=0,hi=2*samples+1;
            while(lo<hi){
                int k=lo+(hi-lo)/2;double e=double(k)/(2*samples);
                if(strict?e>threshold:e>=threshold)hi=k;else lo=k+1;
            }
            return lo;
        };
        std::vector<int> cut{0,2*samples+1};
        if(price==0){
            if(ctx.reference)cut.push_back(first(.5*1.5/p.looseness,true));
            else{
                // Canonical partition shared across all supported native
                // personalities; each model sums its own action intervals.
                for(int m:{0,1,2,5,6})cut.push_back(first(.5*1.5/personality(m).looseness,true));
            }
            cut.push_back(first(.5*2.2,true));
        }
        else {cut.push_back(first(odds,false));cut.push_back(first(.5*1.9,true));cut.push_back(first(.25,true));}
        std::sort(cut.begin(),cut.end());cut.erase(std::unique(cut.begin(),cut.end()),cut.end());
        const auto masses=ctx.intervals(c,pot>6LL*bb,samples,cut);
        Evidence out;
        for(size_t k=1;k<cut.size();++k){
            const int start=cut[k-1];
            const double mass=masses[k-1];
            if(mass==impossible)continue;
            const double e=double(start)/(2*samples);
            auto emit=[&](Move a,double pr=1.){
                if(pr>0)addMove(out,t,v,a,mass+logp(pr),o);
            };
            auto random=[&](int threshold,Move a,Action fallback){
                const double pr=std::clamp(threshold,0,100)/100.;
                emit(a,pr);emit({fallback,price,1},1-pr);
            };
            if(!price){
                if(e>.5*1.5/p.looseness){
                    double fraction=(e>.5*2.2?.75:.55)*p.aggression;
                    emit(raiseTo(t,v,q.set+std::max(bb,int(pot*fraction))));
                }else if(ip)random(int(18*p.bluffRate),raiseTo(t,v,q.set+std::max(bb,int(pot*.5))),Action::Check);
                else emit({Action::Check,0,1});
            }else if(e>=odds){
                if(e>.5*1.9&&raises<3)emit(raiseTo(t,v,t.high+std::max(t.inc,int(pot*.7*p.aggression))));
                else emit({Action::Call,price,1});
            }else if(ip&&e>.25)random(int(12*p.bluffRate),raiseTo(t,v,t.high+std::max(t.inc,int(pot*.6))),Action::Fold);
            else emit({Action::Fold,0,1});
        }
        return out;
    }
};
// Two generic hypotheses. All legal action types receive equal mass in
// ignorance. Conditional on a raise, effective integer payments are uniform.
// Rank model: two independent fair win/tie-split comparisons against
// uniform holdings, 0/1/2 successes represent fold/call/raise preference.
// This is an explicit stylized hypothesis, NOT a calibrated human model.
struct Generic final:Model{
    bool rank;
    explicit Generic(bool r):rank(r){}
    std::string name()const override{return rank?"rank-two-comparisons":"maximum-entropy-legal";}
    bool informative()const override{return rank;}
    Evidence likelihood(const Table& t,int v,const Ranked& c,const Observation& o,Context& ctx)const override{
        const int price=t.price(v);const bool raises=t.canRaise(v);
        std::array<double,3> p{};
        if(!rank){
            const int n=1+int(price>0)+int(raises);
            p={price?1./n:0.,1./n,raises?1./n:0.};
        }else{
            const double e=ctx.board.uniform.equity(c);
            if(e<0||e>1)throw std::runtime_error("invalid generic rank");
            p={(1-e)*(1-e),2*e*(1-e),e*e};
            if(!price){p[1]+=p[0];p[0]=0;}
            if(!raises){p[1]+=p[2];p[2]=0;}
        }
        Evidence out;
        if(p[0])addMove(out,t,v,{Action::Fold,0,1},logp(p[0]),o);
        if(p[1])addMove(out,t,v,{price?Action::Call:Action::Check,price,1},logp(p[1]),o);
        if(p[2]){
            const int lo=t.minRaise(v),hi=t.p[v].cash;
            if(lo<=0||hi<lo)throw std::runtime_error("invalid legal raise domain");
            // Coarse groups all legally effective raises, including
            // all-in action code. Ordinary raises and all-in raises have
            // distinct public action codes; do not merge them accidentally.
            const auto low=effective(t,v,{Action::Raise,lo,1});
            const auto high=effective(t,v,{Action::Raise,hi,1});
            int count=0;
            if(sameType(low,o))count+=hi-lo;
            if(sameType(high,o))++count;
            if(count){
                const double q=logp(p[2])-std::log(double(hi-lo+1));
                out.coarse=add(out.coarse,q+std::log(double(count)));
                if(o.paid>=lo&&o.paid<=hi){
                    const auto actual=effective(t,v,{Action::Raise,o.paid,1});
                    if(equivalent(actual,o))out.exact=add(out.exact,q);
                }
            }
        }
        return out;
    }
};
struct Scenario{
    std::string model;int prior;bool coarse,informative;
    std::vector<double> logWeight;
    double logEvidence=impossible;
    bool supported()const{return logEvidence!=impossible;}
};
struct Result{
    Move baseline,action;double robustGain=0;
    int exact=0,coarse=0,unknown=0,informativeExact=0;
    bool fallback=false;
};
struct Engine{
    Policy base;
    Context ctx;
    std::vector<std::unique_ptr<Model>> registry;
    std::map<std::vector<int>,std::vector<Scenario>> memo;
    long long queries=0;double computeMs=0,maxMs=0;
    explicit Engine(const Snapshot& x,int arm,const std::string& config):base(x,arm,A),ctx(base.cache){
        // Configurable model composition; no dependency on native models
        // in infer(), posterior normalization or incremental EV.
        if(config=="native"||config=="ensemble"){
            for(int m:{0,1,2})registry.push_back(std::make_unique<NativeSampled>(m));
        }
        if(config=="generic"||config=="ensemble"){
            registry.push_back(std::make_unique<Generic>(true));
            registry.push_back(std::make_unique<Generic>(false));
        }
        if(registry.empty())throw std::runtime_error("unknown model configuration");
    }
    std::vector<Scenario> infer(const std::vector<Observation>& h,const Model& model){
        Table t=publicTable(base.x);
        if(h.size()<=t.hist.size()||h.size()>t.hist.size()+5)throw std::runtime_error("unsupported history");
        for(size_t k=0;k<t.hist.size();++k)if(!equivalent(h[k],t.hist[k]))throw std::runtime_error("prefix changed");
        std::vector<Scenario> s;
        for(int p=0;p<3;++p)for(bool coarse:{false,true}){
            Scenario z{model.name(),p,coarse,model.informative(),{},impossible};
            for(auto c:base.priors[p])z.logWeight.push_back(logp(c.weight));
            s.push_back(std::move(z));
        }
        const size_t start=t.hist.size();
        for(size_t k=start;k<h.size();++k){
            const auto& o=h[k];
            if(o.street!=3||(o.seat!=0&&o.seat!=base.v))throw std::runtime_error("invalid HU river suffix");
            if(o.seat==base.v){
                const Table pub=publicView(t);
                for(size_t i=0;i<base.combos.size();++i){
                    const auto e=model.likelihood(pub,base.v,base.combos[i],o,ctx);
                    if(std::isnan(e.exact)||std::isnan(e.coarse)||e.exact>e.coarse+1e-10||e.coarse>1e-10)
                        throw std::runtime_error("invalid log likelihood");
                    for(auto& q:s)q.logWeight[i]+=q.coarse?e.coarse:e.exact;
                }
            }
            apply(t,o.seat,move(o));
            if(!equivalent(t.hist.back(),o))throw std::runtime_error("public replay mismatch");
        }
        for(auto& q:s)q.logEvidence=RiverLikelihood::sum(q.logWeight);
        return s;
    }
    static std::vector<int> key(const Snapshot& x,const std::vector<Observation>& h){
        std::vector<int> k;
        for(size_t i=x.t.hist.size();i<h.size();++i){k.push_back(h[i].seat);k.push_back(h[i].action);k.push_back(h[i].paid);}
        return k;
    }
    const std::vector<Scenario>& scenarios(const std::vector<Observation>& h){
        auto k=key(base.x,h);if(auto it=memo.find(k);it!=memo.end())return it->second;
        std::vector<Scenario> s;
        for(const auto& m:registry){auto a=infer(h,*m);for(auto& q:a)s.push_back(std::move(q));}
        return memo.emplace(std::move(k),std::move(s)).first->second;
    }
    Result choose(const std::vector<Observation>& h){
        auto t=reconstruct(base.x,h);const auto old=oldMove(t,base.arm);
        Result out{old,old};
        if(!t.p[0].raised)return out; // F scope, first response frozen
        if(t.price(0)<=0||t.live()!=2||t.deck[2*base.v]!=-1||t.deck[2*base.v+1]!=-1)
            throw std::runtime_error("invalid terminal counterraise state");
        const auto start=Clock::now();++queries;
        const auto& s=scenarios(h);
        for(const auto& q:s){
            if(q.supported()){if(q.coarse)++out.coarse;else {++out.exact;out.informativeExact+=q.informative;}}
            else ++out.unknown;
        }
        // A zero likelihood is model-relative, not a fact about poker.
        // If only ignorance can explain the event, don't depart from
        // baseline. Include all supported exact AND action-only scenarios.
        if(!out.informativeExact){out.fallback=true;}
        else{
            Table alt=t,ref=t;
            const Move alternative=old.action==Action::Call?Move{Action::Fold,0,1}:Move{Action::Call,t.price(0),1};
            apply(alt,0,alternative);apply(ref,0,old);
            const auto a=base.payoff(alt),b=base.payoff(ref);
            double worst=std::numeric_limits<double>::infinity();
            for(const auto& q:s)if(q.supported()){
                long double delta=0,weight=0;
                for(size_t i=0;i<a.size();++i)if(q.logWeight[i]!=impossible){
                    const long double w=std::exp((long double)q.logWeight[i]-q.logEvidence);
                    delta+=w*(a[i]-b[i]);weight+=w;
                }
                if(!(weight>0))throw std::runtime_error("normalized posterior vanished");
                worst=std::min(worst,double(delta/weight));
            }
            out.robustGain=worst;
            // Existing numerical tie tolerance, not a fitted EV margin.
            if(worst>1e-10)out.action=alternative;
        }
        const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        computeMs+=ms;maxMs=std::max(maxMs,ms);return out;
    }
};
}
