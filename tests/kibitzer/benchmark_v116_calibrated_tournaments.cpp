// Headless integration smoke only. Production builds do not define the hook macro.
#define KIBITZER_CALIBRATION_SMOKE
#define KIBITZER_SEQUENTIAL_ABLATION_NO_MAIN
#include "benchmark_v116_sequential_ablation.cpp"
#include "kibitzer_river_uncertain_models.h"
#include "kibitzer_calibration_grid.h"
#include <sys/resource.h>
namespace CalibratedTournament {
using namespace Ablation;
using CalibrationGrid::Grid;
using CalibrationGrid::Vec;
using RiverLikelihood::impossible;
using RiverLikelihood::add;
using RiverLikelihood::logp;
using GridBanks=std::array<std::unique_ptr<Grid>,3>;
constexpr double numericalTie=1e-10;
static Snapshot snapshot(const CalibrationPublic& p){
    Snapshot x;auto& t=x.t;
    x.a=p.a;x.b=p.b;t.bb=p.bb;t.dealer=p.dealer;t.sb=p.sb;t.bbi=p.bbi;
    t.high=p.high;t.inc=p.inc;t.hand=p.hand;t.street=3;
    t.board=p.board;t.p=p.p;t.hist=p.hist;t.logging=false;
    t.deck.fill(-1);t.deck[0]=p.a;t.deck[1]=p.b;
    t.expectedChips=0;for(auto q:t.p)t.expectedChips+=q.cash+q.total;
    if(t.live()!=2||!t.p[0].live)throw std::runtime_error("invalid episode root");
    return x;
}
struct Counters{
    int episodes=0,updates=0,empty=0,observations=0,settlements=0,informativeSettlements=0;
    int eligible=0,untracked=0,scopeSkip=0,unsupported=0,priorVeto=0,guardVeto=0,changes=0;
    int callFold=0,foldCall=0,opponents=0,peakCache=0;
    double beginMs=0,observeMs=0,decisionMs=0,endMs=0,maxDecisionMs=0;
};
class Episode{
    Policy base;
    UncertainRiver::Context ctx;
    std::array<std::unique_ptr<UncertainRiver::Model>,3> models;
    // Three separately calibrated root-range hypotheses, three model
    // families. No prior selection from simulator truth.
    std::array<std::array<std::vector<double>,3>,3> weights;
    Table state;
    int observed_=0;
public:
    explicit Episode(const CalibrationPublic& p):base(snapshot(p),4,A),ctx(base.cache),state(publicTable(base.x)){
        models[0]=std::make_unique<UncertainRiver::NativeSampled>(0);
        models[1]=std::make_unique<UncertainRiver::Generic>(true);
        models[2]=std::make_unique<UncertainRiver::Generic>(false);
        for(int r=0;r<3;++r)for(auto& w:weights[r]){
            w.reserve(base.combos.size());for(auto c:base.priors[r])w.push_back(logp(c.weight));
        }
    }
    int seat()const{return base.v;}
    int hand()const{return state.hand;}
    int observed()const{return observed_;}
    int cacheSize()const{return int(ctx.compact.size());}
    const Table& ledger()const{return state;}
    // Caller provides the entire PUBLIC history. Every prefix is verified,
    // each new action consumed exactly once, including no-counter paths.
    void consume(const std::vector<Observation>& h){
        if(h.size()<state.hist.size())throw std::runtime_error("public history shortened");
        for(size_t k=0;k<state.hist.size();++k)if(!equivalent(state.hist[k],h[k]))
            throw std::runtime_error("public history changed");
        for(size_t k=state.hist.size();k<h.size();++k){
            const auto o=h[k];
            if(o.street!=3||(o.seat!=0&&o.seat!=seat()))throw std::runtime_error("non-HU river observation");
            if(o.seat==seat()){
                // Strong boundary: opponent model only receives a table
                // with EVERY hole card absent, including hero's.
                const Table pub=UncertainRiver::publicView(state);
                for(int card:pub.deck)if(card!=-1)throw std::runtime_error("private card crossed model boundary");
                for(int m=0;m<3;++m)for(size_t i=0;i<base.combos.size();++i){
                    const double l=models[m]->likelihood(pub,seat(),base.combos[i],o,ctx).exact;
                    if(std::isnan(l)||l>1e-7)throw std::runtime_error("invalid action log likelihood");
                    for(int r=0;r<3;++r)weights[r][m][i]+=l;
                }
                ++observed_;
            }
            apply(state,o.seat,move(o));
            if(!equivalent(state.hist.back(),o))throw std::runtime_error("public action replay mismatch");
        }
    }
    void verifyProjection(const CalibrationPublic& p)const{
        if(p.hand!=hand()||p.a!=base.x.a||p.b!=base.x.b||p.board!=state.board||
           p.bb!=state.bb||p.high!=state.high||p.inc!=state.inc||p.dealer!=state.dealer||
           p.sb!=state.sb||p.bbi!=state.bbi)throw std::runtime_error("projection ledger mismatch");
        for(int i=0;i<10;++i){
            const auto& a=p.p[i];const auto& b=state.p[i];
            if(std::tie(a.cash,a.set,a.total,a.action,a.actedAt,a.live,a.raised,a.paidRiver)!=
               std::tie(b.cash,b.set,b.total,b.action,b.actedAt,b.live,b.raised,b.paidRiver))
                throw std::runtime_error("projection player mismatch");
        }
    }
    bool terminalCounterScope()const{
        if(state.live()!=2||state.price(0)<=0||!state.p[0].raised||
           state.hist.empty()||state.hist.back().seat!=seat()||
           !KibitzerOpponent::aggression(state.hist.back()))return false;
        int raises=0;bool checked=false;bool bet=false,counter=false;
        for(size_t k=base.x.t.hist.size();k<state.hist.size();++k){
            const auto& o=state.hist[k];
            if(o.seat==0&&o.action==2)checked=true;
            if(o.seat==seat()&&KibitzerOpponent::aggression(o)){
                if(raises==0&&checked)bet=true;
                else if(raises==1&&bet)counter=true;
            }
            if(o.seat==0&&KibitzerOpponent::aggression(o))++raises;
        }
        // Exactly the existing check/minraise/counterraise continuation.
        return checked&&bet&&counter&&raises==1;
    }
    std::vector<double> incremental(const Decision& old,Decision& alt){
        if(old.action!=Action::Call&&old.action!=Action::Fold)throw std::runtime_error("nonterminal baseline");
        alt=old.action==Action::Call?Decision{Action::Fold,0,true,"calibrated-counter-fold"}:
            Decision{Action::Call,state.price(0),true,"calibrated-counter-call"};
        Table u=state,v=state;
        apply(u,0,{alt.action,alt.amount,1});apply(v,0,{old.action,old.amount,1});
        auto a=base.payoff(u),b=base.payoff(v);
        for(size_t i=0;i<a.size();++i)a[i]-=b[i];
        return a;
    }
    Decision choose(const Decision& old,const GridBanks& banks,bool guard,Counters& stats){
        if(!terminalCounterScope()){++stats.scopeSkip;return old;}
        ++stats.eligible;
        Decision alt=old;const auto d=incremental(old,alt);
        double worst=std::numeric_limits<double>::infinity();
        for(int r=0;r<3;++r){
            if(!banks[r]||banks[r]->unsupported()){++stats.unsupported;return old;}
            const auto prior=banks[r]->weights();
            double logDen=impossible;Vec logMass{};
            bool informative=false;
            for(int m=0;m<3;++m){
                const double l=RiverLikelihood::sum(weights[r][m]);
                logMass[m]=l+logp(prior[m]);logDen=add(logDen,logMass[m]);
                informative|=m!=2&&l!=impossible;
            }
            // Ignorance alone cannot justify a change.
            if(!informative||logDen==impossible){++stats.unsupported;return old;}
            long double gain=0,mass=0;
            for(int m=0;m<3;++m)if(prior[m]>0){
                const double lp=logp(prior[m]);
                for(size_t i=0;i<d.size();++i)if(weights[r][m][i]!=impossible){
                    const long double w=std::exp((long double)weights[r][m][i]+lp-logDen);
                    gain+=w*d[i];mass+=w;
                }
            }
            if(!(mass>0))throw std::runtime_error("posterior vanished");
            worst=std::min(worst,double(gain/mass));
        }
        if(!(worst>numericalTie)){++stats.priorVeto;return old;}
        // No validated across-context censor certificate yet. This arm
        // uses the sharp *pointwise* no-assumptions lower bound instead:
        // all board/hero-compatible holdings, not just model support.
        if(guard&&*std::min_element(d.begin(),d.end())<=numericalTie){
            ++stats.guardVeto;return old;
        }
        ++stats.changes;
        if(old.action==Action::Call)++stats.callFold;else ++stats.foldCall;
        return alt;
    }
    void finish(int publicCash,bool settlement,GridBanks& banks,Counters& stats){
        if(!observed_){++stats.empty;return;}
        std::vector<bool> compatible(base.combos.size(),true);
        // Actual result is known from the public hero stack after settlement.
        // Infer *only* what that stack logically reveals; do not read cards.
        // No inference after either player folded, and no imputation.
        if(settlement&&state.live()==2){
            ++stats.settlements;
            const auto payoff=base.payoff(state);
            int supported=0;
            for(size_t i=0;i<payoff.size();++i){
                const auto predicted=base.x.t.p[0].cash+std::llround(payoff[i]*state.bb);
                compatible[i]=predicted==publicCash;supported+=compatible[i];
            }
            if(!supported)throw std::runtime_error("public settlement has no compatible holding");
            stats.informativeSettlements+=supported<int(compatible.size());
        }
        for(int r=0;r<3;++r){
            Vec likelihood{};
            for(int m=0;m<3;++m){
                double z=impossible;
                for(size_t i=0;i<compatible.size();++i)if(compatible[i])z=add(z,weights[r][m][i]);
                likelihood[m]=z;
            }
            // All-zero means model family cannot explain the public path.
            // Grid records sticky unsupported rather than recovering silently.
            if(!banks[r]->updateLog(likelihood))++stats.unsupported;
        }
        ++stats.updates;stats.observations+=observed_;
    }
};
class Session{
    int mode;
    std::array<GridBanks,10> banks;
    std::array<bool,10> seen{};
    std::unique_ptr<Episode> ep;
    int lastHand=0;
public:
    Counters stats;
    explicit Session(int m):mode(m){if(m<0||m>4)throw std::invalid_argument("mode");}
    bool active()const{return bool(ep);}
    std::uint64_t observations(int seat,int prior)const{
        return banks.at(seat).at(prior)?banks.at(seat).at(prior)->observations:0;
    }
    Vec modelWeights(int seat,int prior)const{
        if(!banks.at(seat).at(prior))throw std::runtime_error("no bank");
        return banks.at(seat).at(prior)->weights();
    }
    void begin(const CalibrationPublic& p){
        if(mode==0)return;
        if(ep||p.hand<=lastHand)throw std::runtime_error("overlapping or duplicate river episode");
        lastHand=p.hand;const auto start=Clock::now();
        ep=std::make_unique<Episode>(p);
        int v=ep->seat();if(v<1||v>9)throw std::runtime_error("invalid opponent identity");
        if(!seen[v]){
            for(auto& q:banks[v])q=std::make_unique<Grid>(12,8,mode==1||mode==4?1.:.5);
            seen[v]=true;++stats.opponents;
        }
        ++stats.episodes;stats.beginMs+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    }
    Decision choose(const CalibrationPublic& p,const Decision& old){
        if(mode==0||mode==4)return old;
        if(!ep||p.hand!=ep->hand()){++stats.untracked;return old;}
        const auto start=Clock::now();ep->consume(p.hist);ep->verifyProjection(p);
        auto d=ep->choose(old,banks[ep->seat()],mode==3,stats);
        const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        stats.decisionMs+=ms;stats.maxDecisionMs=std::max(stats.maxDecisionMs,ms);
        stats.peakCache=std::max(stats.peakCache,ep->cacheSize());
        return d;
    }
    void end(const std::vector<Observation>& h,int publicCash){
        if(!ep)return;
        const auto start=Clock::now();
        ep->consume(h);
        ep->finish(publicCash,mode==3,banks[ep->seat()],stats);
        stats.peakCache=std::max(stats.peakCache,ep->cacheSize());
        ep.reset();stats.endMs+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    }
};
static Session* session=nullptr;
static long rss(){rusage r{};if(getrusage(RUSAGE_SELF,&r))throw std::runtime_error("rss");return r.ru_maxrss;}
static void test(const char* path){
    std::ifstream in(path);std::string line;int n=0,tested=0;
    while(std::getline(in,line)){
        const int arm=std::stoi(line.substr(0,line.find(' ')));
        auto x=readSnapshot(line.substr(line.find(' ')+1));
        if(arm!=4)throw std::runtime_error("expected checkraise fixture");
        Table t=publicTable(x);t.hand=1;
        const int v=villain(t);
        const auto start=t.calibrationPublic();
        // Mutating all hidden slots cannot alter the projection. Actual
        // evaluation models only see the deck-free projection.
        Table poison=t;for(size_t i=2;i<poison.deck.size();++i)poison.deck[i]=int(i%52);
        poison.opponentModel=6;poison.seed=777;
        const auto q=poison.calibrationPublic();
        Session a(2),b(2),guard(3),other(2);
        a.begin(start);b.begin(q);guard.begin(start);
        if(a.observations(v,0)||b.observations(v,0))throw std::runtime_error("new opponent not fresh");
        apply(t,0,{Action::Check,0,1});
        if(!t.canRaise(v))continue;
        apply(t,v,{Action::Raise,t.minRaise(v),1});
        if(!t.canRaise(0))continue;
        apply(t,0,{Action::Raise,t.minRaise(0),1});
        if(!t.canRaise(v))continue;
        apply(t,v,{Action::Raise,t.minRaise(v),1});
        if(!t.price(0))continue;
        Decision baseline{Action::Call,t.price(0),true,"fixture baseline"};
        const auto p=t.calibrationPublic();
        const auto d=a.choose(p,baseline),e=b.choose(p,baseline),f=guard.choose(p,baseline);
        if(d.action!=e.action||d.amount!=e.amount||a.stats.eligible!=1||b.stats.eligible!=1||guard.stats.eligible!=1)
            throw std::runtime_error("fixture scope or private-info invariance");
        if(a.observations(v,0)||b.observations(v,0)||guard.observations(v,0))
            throw std::runtime_error("current path trained before decision");
        const auto repeated=a.choose(p,baseline);
        if(repeated.action!=d.action||a.observations(v,0))throw std::runtime_error("duplicate prefix update");
        // Settlement test uses a LEGAL hypothetical completion, never
        // supplied to Session. Build both call/fold end from public ledger.
        Table u=t;apply(u,0,{Action::Call,t.price(0),1});
        auto range=rangeFor(x,v,0,x.t.hist);std::mt19937 rng(123);
        fill(u,x.a,x.b,v,range.front(),rng);u.settle();
        for(auto* s:{&a,&b,&guard}){
            s->end(u.hist,u.p[0].cash);
            if(s->active()||s->stats.updates!=1)throw std::runtime_error("episode lifecycle");
            for(int r=0;r<3;++r)if(s->observations(v,r)!=1)throw std::runtime_error("wrong bank update count");
            for(int seat=1;seat<10;++seat)if(seat!=v&&s->observations(seat,0))throw std::runtime_error("cross-seat leakage");
            s->end(u.hist,u.p[0].cash);
            if(s->stats.updates!=1)throw std::runtime_error("duplicate hand update");
        }
        if(a.modelWeights(v,0)!=b.modelWeights(v,0))throw std::runtime_error("poisoned private-state influence");
        if(guard.stats.settlements!=1)throw std::runtime_error("public settlement unused");
        // Remap opponent seat (all public identities consistently), then
        // verify both new and original identities have independent banks.
        const int w=v==1?2:1;
        auto swapped=start;swapped.hand=2;std::swap(swapped.p[v],swapped.p[w]);
        auto remap=[&](int i){return i==v?w:i==w?v:i;};
        swapped.dealer=remap(swapped.dealer);swapped.sb=remap(swapped.sb);swapped.bbi=remap(swapped.bbi);
        for(auto& o:swapped.hist)o.seat=remap(o.seat);
        a.begin(swapped);
        if(a.observations(v,0)!=1||a.observations(w,0)!=0)throw std::runtime_error("seat bank not isolated");
        a.end(swapped.hist,swapped.p[0].cash);
        if(a.stats.updates!=1||a.stats.empty!=1)throw std::runtime_error("empty episode trained");
        // New tournament object must not retain old seat state.
        other.begin(start);
        if(other.observations(v,0))throw std::runtime_error("tournament reset failure");
        other.end(start.hist,start.p[0].cash);
        ++tested;++n;
        std::cout<<"FIXTURE PASS "<<x.t.seed<<" seat "<<v<<" old "<<int(baseline.action)
            <<" candidate "<<int(d.action)<<" guarded "<<int(f.action)<<"\n";
    }
    if(tested==0)throw std::runtime_error("no reachable fixture counterraises");
    Grid g(6,4,.5),h(6,4,.5);
    if(!g.updateLog({-100000,-100001,impossible})||
       !h.update({1.,std::exp(-1.),0.}))throw std::runtime_error("log marginal unsupported");
    for(int i=0;i<3;++i)if(std::abs(g.weights()[i]-h.weights()[i])>1e-10)throw std::runtime_error("log marginal scale");
    if(std::abs(g.logEvidence+100000-h.logEvidence)>1e-9)throw std::runtime_error("log evidence scale");
    if(g.updateLog({impossible,impossible,impossible})||!g.unsupported())
        throw std::runtime_error("unsupported log evidence not sticky");
    std::cout<<"P1 PASS fixtures "<<tested<<" public-only lifecycle and log marginal checks\n";
}
}
static void calibrationBegin(const CalibrationPublic& p){
    if(CalibratedTournament::session)CalibratedTournament::session->begin(p);
}
static Decision calibrationChoose(const CalibrationPublic& p,const Decision& d){
    return CalibratedTournament::session?CalibratedTournament::session->choose(p,d):d;
}
static void calibrationEnd(const std::vector<Observation>& h,int cash){
    if(CalibratedTournament::session)CalibratedTournament::session->end(h,cash);
}
int main(int argc,char** argv){
    using namespace CalibratedTournament;
    HandEvaluator::init();std::cout<<std::setprecision(17);
    if(argc==3&&std::string(argv[1])=="fixtures"){test(argv[2]);return 0;}
    if(argc!=4)return 2;
    const auto seed=std::uint32_t(std::stoul(argv[1]));const int mode=std::stoi(argv[2]),model=std::stoi(argv[3]);
    if(model!=0&&model!=5&&model!=6)return 2;
    Session s(mode);session=&s;Table t(seed,116);t.applyExactPolicy=true;t.logging=false;t.opponentModel=model;
    const auto start=Clock::now();
    const auto r=t.run();
    const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    session=nullptr;
    if(s.active())throw std::runtime_error("episode not closed");
    const auto& c=s.stats;
    if(c.updates+c.empty!=c.episodes||c.changes!=c.callFold+c.foldCall||
       (mode==0||mode==4)&&c.changes||c.peakCache>1024)
        throw std::runtime_error("session count/scope invariant");
    std::cout<<seed<<','<<mode<<','<<model<<','<<r.place<<','<<r.hands<<','<<r.bb<<','
        <<r.exactEligible<<','<<r.exactSelected<<','<<r.lead<<','<<r.forcedCall<<','<<r.forcedRaise<<','
        <<r.raiseUnavailable<<','<<c.episodes<<','<<c.updates<<','<<c.empty<<','<<c.observations<<','
        <<c.settlements<<','<<c.informativeSettlements<<','<<c.eligible<<','<<c.untracked<<','<<c.scopeSkip<<','
        <<c.unsupported<<','<<c.priorVeto<<','<<c.guardVeto<<','<<c.changes<<','<<c.callFold<<','<<c.foldCall<<','
        <<c.opponents<<','<<c.peakCache<<','<<c.beginMs<<','<<c.decisionMs<<','<<c.endMs<<','<<c.maxDecisionMs<<','
        <<r.exactMs<<','<<ms<<','<<rss()<<'\n';
}
