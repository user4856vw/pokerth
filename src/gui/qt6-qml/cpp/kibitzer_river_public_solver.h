// Public-only V11.6 river tree, ported from the frozen optimized research
// implementation (7f1e69b3bac19f26b249e1d82e9e0bd02a126c0e).
// Release 12 integration: no Qt, live engine, dealt deck or actual villain
// holding may cross this interface. Research parity is a promotion gate.
#pragma once
#include "kibitzer_river_exact_cache.h"
#include "kibitzer_consistency_v10.h"
#include "kibitzer_aggression_logic.h"
#include "aiengine4.h"
#include <limits>
#include <set>
#include <array>
#include <map>
#include <stdexcept>

namespace KibitzerRiverPublic {
using namespace KibitzerAutoplay;
using KibitzerBoard::Board;
using KibitzerOpponent::Observation;
using KibitzerOpponent::Range;
using KibitzerRiverExact::Ranked;
using KibitzerRiverExact::BoardCache;
inline constexpr int seatCount=MAX_NUMBER_OF_PLAYERS;
inline constexpr int riverStreet=3;
inline constexpr int riverCards=5;
inline constexpr int unseenAfterRiver=52-2-riverCards;
inline constexpr int riverHoldings=unseenAfterRiver*(unseenAfterRiver-1)/2;
inline constexpr int maxTreeActions=400; // frozen harness defensive bound, not a decision threshold
inline constexpr int priorCount=3; // uniform, empirical power, empirical top-tail
inline constexpr int modelCount=5; // AI4 neutral/tight/loose, power/top-tail response stress
inline constexpr int armCount=5;   // check, half-pot, 3/4-pot, check-call, check-minraise
inline constexpr double massTolerance=1e-10; // floating point conservation / EV comparison
inline constexpr double probabilityTolerance=1e-12;
inline constexpr double frozenRandomEquityGap=.12; // inherited V11.6 heuristic, not confidence interval
inline constexpr int frozenProjectionBudget=5000; // inherited interface; HU river uses exact path
inline constexpr uint32_t unusedExactSeed=1; // exact HU branches do not sample

struct Seat {
    int cash=0,set=0,total=0,action=0,actedAt=-1;
    bool live=false,raised=false,paidRiver=false;
};
struct State {
    int a=-1,b=-1,bb=0,dealer=-1,high=0,inc=0;
    int street=riverStreet;
    Board board{{-1,-1,-1,-1,-1}};
    std::array<Seat,seatCount> p{};
    std::vector<Observation> hist;
    int live()const{int n=0;for(auto q:p)n+=q.live;return n;}
    int villain()const{for(int i=1;i<seatCount;++i)if(p[i].live)return i;throw std::runtime_error("missing opponent");}
    int pot()const{int n=0;for(auto q:p)n+=q.total;return n;}
    int price(int i)const{return std::min(p[i].cash,std::max(0,high-p[i].set));}
    bool canRaise(int i)const{
        auto q=p[i];
        if(q.cash<=high-q.set)return false;
        int other=0;for(int j=0;j<seatCount;++j)if(j!=i&&p[j].live&&p[j].cash>0)++other;
        return other>0&&(q.actedAt<0||high-q.actedAt>=inc);
    }
    int minRaise(int i)const{return canRaise(i)?int(std::min<long long>(p[i].cash,1LL*high-p[i].set+inc)):0;}
    void pay(int i,int amount){
        auto& q=p[i];if(amount<0||amount>q.cash)throw std::runtime_error("illegal debit");
        q.cash-=amount;q.set+=amount;q.total+=amount;
    }
    // Root validity checks only internal invariants. The engine adapter
    // must independently replay the complete journal and reconcile it.
    bool validRoot()const{
        if(street!=riverStreet||bb<=0||dealer<0||dealer>=seatCount||inc<=0||high<0||
           !KibitzerBoard::valid(a,b,board,riverCards)||live()!=2||!p[0].live||
           p[0].cash<=0||p[villain()].cash<=0||price(0)!=0||!canRaise(0))return false;
        long long chips=0;int maximum=0;
        for(auto q:p){
            if(q.cash<0||q.set<0||q.total<q.set||q.actedAt< -1||q.actedAt>high)return false;
            chips+=1LL*q.cash+q.total;maximum=std::max(maximum,q.set);
        }
        // Frozen arithmetic uses int chip amounts including 3*pot and
        // pot-scaled raises; bound all legal values before evaluating.
        if(chips>std::numeric_limits<int>::max()/3||maximum!=high||pot()<=0)return false;
        for(auto o:hist)if(o.seat<0||o.seat>=seatCount||o.street<0||o.street>riverStreet||
            o.paid<0||o.stackBefore<0||o.paid>o.stackBefore||o.potBefore<0||
            o.highestBefore<0||o.committedBefore<0||o.players<2||o.players>seatCount)return false;
        return true;
    }
    // Exactly the harness's layered settlement, expressed as public
    // rank relation (0 hero wins, 1 ties, 2 loses) instead of a deck.
    // Folded contributions count; unmatched tiers return to their owner;
    // ties distribute odd chips in clockwise order after the dealer.
    int settledHeroCash(int outcome)const{
        std::set<int> levels;for(auto q:p)if(q.total>0)levels.insert(q.total);
        std::array<int,seatCount> cash{};
        for(int i=0;i<seatCount;++i)cash[i]=p[i].cash;
        int prev=0;
        for(int level:levels){
            int count=0;for(auto q:p)count+=q.total>=level;
            int money=(level-prev)*count;prev=level;
            std::vector<int> winners;int best=-1;
            for(int j=1;j<=seatCount;++j){
                int i=(dealer+j)%seatCount;
                if(p[i].total<level||!p[i].live)continue;
                int rank=i==0?(outcome==0?2:outcome==1?1:0):1;
                if(rank>best){winners.clear();best=rank;}
                if(rank==best)winners.push_back(i);
            }
            if(winners.empty()){
                if(count!=1)throw std::runtime_error("empty contested tier");
                for(int i=0;i<seatCount;++i)if(p[i].total>=level)cash[i]+=money;
            }else{
                int k=int(winners.size());
                for(int j=0;j<k;++j)cash[winners[j]]+=money/k+(j<money%k);
            }
        }
        long long before=0,after=0;
        for(int i=0;i<seatCount;++i){before+=1LL*p[i].cash+p[i].total;after+=cash[i];}
        if(before!=after)throw std::runtime_error("chip conservation");
        return cash[0];
    }
    // Exact continuation of frozen V11.6 hero policy, restricted to HU
    // river. No preflop branches or sampling are meaningful in this tree.
    Decision hero()const{
        const int v=villain(),n=riverCards,count=1;
        const auto q=p[0];const bool all=p[v].cash==0;
        const int pr=price(0),P=pot(),eligible=P-std::max(0,high-q.set-q.cash);
        std::vector<int> villains{v};std::vector<Observation> obs;
        for(auto o:hist)if(o.seat!=0)obs.push_back(o);
        const auto uniform=KibitzerOpponent::uniform(a,b,board,n);
        const auto eq=KibitzerOpponent::exactHU(a,b,board,n,uniform,{});
        if(!eq.valid||eq.samples!=riverHoldings)throw std::runtime_error("invalid exact hero equity");
        Input in;in.adviceReady=true;in.price=pr;in.minRaise=minRaise(0);in.maxRaise=canRaise(0)?q.cash:0;
        in.equity=eq.equity;in.required=P+pr?double(pr)/(P+pr):0;in.margin=frozenRandomEquityGap;
        in.pot=P;in.opponents=count;in.stack=q.cash;in.alreadyBetThisStreet=q.raised;
        in.riverFacingCounterraise=q.raised&&pr>0;in.paidRiverCallAlreadyMade=q.paidRiver;
        in.hero0=a;in.hero1=b;in.riverBoard=board;
        KibitzerAggression::Input ai;
        ai.hero[0]=a;ai.hero[1]=b;std::copy(board.begin(),board.end(),ai.board);ai.boardSize=n;
        ai.opponents=count;ai.price=pr;ai.minRaise=in.minRaise;ai.maxRaise=in.maxRaise;
        ai.allInPresent=all;ai.equity=eq.equity;ai.standardError=eq.standardError;ai.samples=eq.samples;
        in.aggressionCandidate=KibitzerAggression::assess(ai).signal!=KibitzerAggression::Signal::None;
        const auto analysis=KibitzerBoard::analyze(a,b,board,n);
        const auto inf=KibitzerOpponent::assess(a,b,board,n,villains,obs,bb,
            frozenProjectionBudget,unusedExactSeed,analysis);
        const Decision legacy=choose(in);
        Decision d=KibitzerStrategy::postflopV7(in,legacy,analysis,inf,n,eligible,false,false);
        const auto v7=d;
        KibitzerEmpirical::Assessment empirical;KibitzerEmpirical::Probe probe;
        if(pr>0&&d.action==Action::Call){
            const auto plan=KibitzerEmpirical::singlePot(eligible,pr,villains.size());
            empirical=KibitzerEmpirical::assess(a,b,board,n,villains,obs,bb,plan,
                frozenProjectionBudget,unusedExactSeed,analysis);
            d=KibitzerEmpirical::applyCall(d,empirical,false,a,b);
        }
        if(pr==0&&legacy.action==Action::Raise&&legacy.provisional&&legacy.amount<=p[v].cash)
            probe=KibitzerEmpirical::probe(a,b,board,n,v,obs,bb,P,legacy.amount,
                frozenProjectionBudget,unusedExactSeed,analysis);
        if(pr==0&&!q.raised&&!all&&d.action==Action::Check&&
           std::any_of(obs.begin(),obs.end(),[&](auto o){return o.seat==v&&o.street==riverStreet&&o.action==2;})){
            auto rv=[&](int size){
                if(size<=0||size<in.minRaise||size>in.maxRaise||size>p[v].cash||in.minRaise<=0)
                    return KibitzerV9::RiverCandidate{};
                return KibitzerV9::riverProbe(a,b,board,v,obs,bb,P,size);
            };
            d=KibitzerV9::applyRiver(d,rv(P/3),rv(P/2));
        }
        if(d.amount==legacy.amount)d=KibitzerV10::suppressUnsupportedTurnBet(d,n,pr,probe);
        if(pr>0&&all&&d.action==Action::Fold&&v7.action==Action::Call){
            const auto stress=KibitzerV10::riverStress(a,b,board,v,obs,bb,eligible,pr,empirical);
            d=KibitzerV10::reconsiderRiver(d,v7,pr,stress);
        }
        return d;
    }
};
struct Move{Action action;int amount;double probability;};
struct Item{size_t i;double probability;};
struct Cost{long long nodes=0,heroNodes=0,terminalNodes=0,responseQueries=0,stressQueries=0;};
inline AiPersonality personality(int model){
    AiPersonality p;
    if(model==1||model==2||model==5||model==6){
        int dude=(model==1||model==5)?3:5,dude4=(model==1||model==6)?-7:7;
        p.looseness=1.0+dude4/40.0;p.aggression=1.0+(dude-4)/8.0;p.bluffRate=1.0+dude4/30.0;
    }
    return p;
}
inline Move raiseTo(const State& t,int i,int target,double prob=1){
    const auto& q=t.p[i];target=std::min(target,q.cash+q.set);
    int amount=t.high==0?std::max(t.bb,target):t.high-q.set+std::max(t.inc,target-t.high);
    return {Action::Raise,amount,prob};
}
inline std::vector<Move> reply(const State& t,int v,const Ranked& c,
                               const BoardCache& cache,int model,Cost& cost){
    ++cost.responseQueries;const int price=t.price(v),pot=t.pot();
    const auto& q=t.p[v];
    if((model==3||model==4)&&price>0){
        ++cost.stressQueries;
        // Exact original action-aware response stress model, still the
        // main bottleneck: no access to the true hero holding.
        const double equity=cache.stress(c,model,t.hist,t.bb);
        int eligible=pot-std::max(0,t.high-q.set-q.cash);
        return {{equity*(double(eligible)+price)>=price?Action::Call:Action::Fold,price,1}};
    }
    // Source-derived AI4 postflop response, restricted to HU river,
    // unknown opponent stats, and exact rather than sampled equity.
    const auto p=personality(model);double e=cache.native(c,pot,t.bb);
    bool ip=!(t.p[0].cash>0&&t.p[0].action==0);
    int raises=t.p[0].action==4||t.p[0].action==5;
    auto randomRaise=[&](int threshold,Move raise,Action fallback){
        double pr=std::clamp(threshold,0,100)/100.0;
        raise.probability=pr;return std::vector<Move>{raise,{fallback,price,1-pr}};
    };
    if(price==0){
        if(e>.5*1.5/p.looseness){
            double fraction=(e>.5*2.2?.75:.55)*p.aggression;
            return {raiseTo(t,v,q.set+std::max(t.bb,int(pot*fraction)))};
        }
        if(ip)return randomRaise(int(18*p.bluffRate),raiseTo(t,v,q.set+std::max(t.bb,int(pot*.5))),Action::Check);
        return {{Action::Check,0,1}};
    }
    double odds=double(price)/(pot+price);
    if(e>=odds){
        if(e>.5*1.9&&raises<3)return {raiseTo(t,v,t.high+std::max(t.inc,int(pot*.7*p.aggression)))};
        return {{Action::Call,price,1}};
    }
    if(ip&&e>.25)return randomRaise(int(12*p.bluffRate),raiseTo(t,v,t.high+std::max(t.inc,int(pot*.6))),Action::Fold);
    return {{Action::Fold,0,1}};
}
// One action copied from the tested headless adapter, including
// legal minimum raise, capped all-in, non-reopening and public ledger.
inline void apply(State& t,int i,Move m){
    auto& q=t.p[i];int pr=t.price(i),paid=0,act=0;
    int oldSet=q.set,oldHigh=t.high,oldPot=t.pot(),oldCash=q.cash,players=t.live();
    if(m.action==Action::Raise&&!t.canRaise(i))m.action=Action::Call;
    if(m.action==Action::Fold&&pr==0)m.action=Action::Check;
    if(m.action==Action::Check&&pr>0)throw std::runtime_error("priced check");
    if(m.action==Action::Fold){q.live=false;act=1;}
    else if(m.action==Action::Check)act=2;
    else if(m.action==Action::Call){paid=pr;t.pay(i,paid);act=q.cash==0?6:pr?3:2;if(pr)q.paidRiver=true;}
    else{
        paid=std::min(q.cash,std::max(t.minRaise(i),m.amount));t.pay(i,paid);
        if(q.set<=t.high)throw std::runtime_error("raise without price increase");
        int delta=q.set-t.high;if(delta>=t.inc)t.inc=delta;t.high=q.set;q.raised=true;
        act=q.cash==0?6:oldHigh?5:4;
    }
    q.action=act;q.actedAt=t.high;
    t.hist.push_back({i,t.street,act,paid,oldPot,oldHigh,oldSet,oldCash,players});
}
struct Solver{
    const State& x;const BoardCache& cache;const int v;
    std::vector<Ranked> combos;
    std::vector<double> mass,payoff;
    Cost cost;
    Solver(const State& s,const BoardCache& b):x(s),cache(b),v(s.villain()){
        uint64_t hero=(1ULL<<x.a)|(1ULL<<x.b);
        for(auto c:cache.all)if(!(c.mask&hero))combos.push_back(c);
        if(combos.size()!=riverHoldings)throw std::runtime_error("not 990 legal opponent holdings");
    }
    void terminal(State t,const std::vector<Item>& items){
        ++cost.terminalNodes;
        const auto own=KibitzerBoard::value(x.a,x.b,t.board,5);
        std::array<double,3> results{};
        std::array<bool,3> ready{};
        for(auto item:items){
            const auto& c=combos[item.i];int outcome=c.value<own?0:c.value==own?1:2;
            if(!ready[outcome]){
                results[outcome]=double(t.settledHeroCash(outcome)-x.p[0].cash)/t.bb;
                ready[outcome]=true;
            }
            mass[item.i]+=item.probability;payoff[item.i]+=item.probability*results[outcome];
        }
    }
    void visit(State t,const std::vector<Item>& items,int first,int model,int pending,int steps){
        ++cost.nodes;if(steps>maxTreeActions)throw std::runtime_error("finite tree exceeded adapter safety limit");
        if(t.live()<=1){terminal(t,items);return;}
        int actors=0;bool any=false;
        for(auto q:t.p)if(q.live&&q.cash>0){++actors;any|=q.actedAt<0||q.set<t.high;}
        if(!any){terminal(t,items);return;}
        int i=first;
        for(int z=0;z<seatCount;++z,i=(i+1)%seatCount){
            auto q=t.p[i];if(q.live&&q.cash>0&&(q.actedAt<0||q.set<t.high))break;
        }
        if(actors==1&&t.price(i)==0){terminal(t,items);return;}
        if(i==0){
            ++cost.heroNodes;Decision d;
            if(pending==3&&t.price(0)>0){d={Action::Call,t.price(0),true,"exact-check-call"};pending=0;}
            else if(pending==4&&t.price(0)>0){
                pending=0;d=t.canRaise(0)?Decision{Action::Raise,t.minRaise(0),true,"exact-check-minraise"}:t.hero();
            }else d=t.hero();
            // State has no opponent hole-card field at all.
            apply(t,0,{d.action,d.amount,1});visit(t,items,1,model,pending,steps+1);
            return;
        }
        if(i!=v)throw std::runtime_error("non-HU tree actor");
        // Group all compatible holdings by public response, carrying
        // probability per holding. Reuse hero decisions at each node.
        std::map<std::pair<int,int>,std::vector<Item>> branches;
        for(auto item:items){
            double sum=0;
            for(auto m:reply(t,v,combos[item.i],cache,model,cost)){
                sum+=m.probability;
                if(m.probability>0)branches[{int(m.action),m.amount}].push_back({item.i,item.probability*m.probability});
            }
            if(std::abs(sum-1)>probabilityTolerance)throw std::runtime_error("response probability mass");
        }
        for(auto& [key,items2]:branches){
            State next=t;apply(next,v,{Action(key.first),key.second,1});
            visit(next,items2,(v+1)%seatCount,model,pending,steps+1);
        }
    }
    std::array<double,3> run(int model,int arm,const std::array<Range,3>& priors){
        mass.assign(combos.size(),0);payoff.assign(combos.size(),0);
        State t=x;
        int cap=std::min(t.p[0].cash,t.p[v].cash),amount=0;
        Action a=Action::Check;
        if(arm==1||arm==2){
            amount=std::min(cap,arm==1?t.pot()/2:3*t.pot()/4);
            if(amount>=t.minRaise(0)&&amount>0&&t.canRaise(0))a=Action::Raise;
            else amount=0;
        }
        std::vector<Item> items;for(size_t i=0;i<combos.size();++i)items.push_back({i,1});
        apply(t,0,{a,amount,1});visit(t,items,1,model,arm>=3?arm:0,1);
        std::array<double,3> ev{};
        for(size_t i=0;i<combos.size();++i){
            if(std::abs(mass[i]-1)>massTolerance||!std::isfinite(payoff[i]))throw std::runtime_error("terminal mass conservation");
            for(int p=0;p<3;++p){
                const auto c=priors[p][i];
                if(c.a!=combos[i].a||c.b!=combos[i].b)throw std::runtime_error("range order mismatch");
                ev[p]+=c.weight*payoff[i];
            }
        }
        return ev;
    }
};

using Matrix=std::array<std::array<std::array<double,priorCount>,armCount>,modelCount>;
struct Pick {int arm=0;double margin=0;Matrix ev{};};
inline std::array<Range,priorCount> priors(const State& x){
    std::array<Range,priorCount> out;
    for(int p=0;p<priorCount;++p){
        auto r=p==0?KibitzerOpponent::uniform(x.a,x.b,x.board,riverCards):
            KibitzerEmpirical::posterior(x.a,x.b,x.board,riverCards,x.villain(),x.hist,x.bb,
                p==1?KibitzerEmpirical::Shape::Power:KibitzerEmpirical::Shape::TopTail).range;
        if(!KibitzerOpponent::normalize(r))throw std::runtime_error("invalid conditional range");
        out[p]=std::move(r);
    }
    return out;
}
inline Pick solve(const State& x){
    if(!x.validRoot())throw std::runtime_error("unsupported public exact river root");
    BoardCache cache(x.board);const auto ranges=priors(x);Solver s(x,cache);Pick pick;
    for(int model=0;model<modelCount;++model)
        for(int arm=0;arm<armCount;++arm)pick.ev[model][arm]=s.run(model,arm,ranges);
    for(int arm=1;arm<armCount;++arm){
        double lower=std::numeric_limits<double>::infinity();
        for(int model=0;model<modelCount;++model)for(int p=0;p<priorCount;++p)
            lower=std::min(lower,pick.ev[model][arm][p]-pick.ev[model][0][p]);
        if(lower>pick.margin+massTolerance){pick.margin=lower;pick.arm=arm;}
    }
    return pick;
}
} // namespace KibitzerRiverPublic
