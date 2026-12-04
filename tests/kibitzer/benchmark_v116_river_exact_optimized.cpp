// Standalone tournament experiment, not the Android game-state adapter.
// Actual PokerTH AI4 and V9/V10 policy headers. Deterministic test RNG only.
#include "kibitzer_fourbet_v115.h"
#include "kibitzer_consistency_v10.h"
#include <iomanip>
#include <chrono>
#include <tuple>
#include <limits>
#include "holecardsrange.h"
#include <sstream>
#include <fstream>
#include "kibitzer_aggression_logic.h"
#include "aiengine4.h"
#include "equitycalculator.h"
#include "tools.h"
#include <cassert>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
using namespace KibitzerAutoplay;
using KibitzerBoard::Board;
using KibitzerOpponent::Observation;
static std::mt19937 botRng;
void Tools::GetRand(int lo,int hi,unsigned n,int* out){
    std::uniform_int_distribution<int> d(lo,hi);for(unsigned i=0;i<n;++i)out[i]=d(botRng);
}
void Tools::ShuffleArrayNonDeterministic(int* a,unsigned n){std::shuffle(a,a+n,botRng);}
#ifdef KIBITZER_FACTORIAL_AB
#include "kibitzer_factorial_ab.h"
#endif
#ifdef KIBITZER_V117
#include "kibitzer_b4a_hu_shove.h"
#include "b4a_caps_generated.h"
#endif
struct Player{int cash=5000,set=0,total=0,action=0,actedAt=-1;bool live=true,raised=false,paidRiver=false;};
// The solver boundary accepts only public betting state and the hero's
// private cards. No live Table or deck crosses this interface.
struct RiverPick {int arm=0;double margin=0,ms=0;};
static RiverPick choosePublicRiver(int a,int b,const Board& board,
    const std::array<Player,10>& players,const std::vector<Observation>& history,
    int bb,int dealer,int sb,int bbi,int high,int inc,uint32_t seed,int hand,int ordinal);
#ifdef KIBITZER_CALIBRATION_SMOKE
// Only public data and the hero's own hole cards cross the hook boundary.
// Neither Table, dealt deck, future board, nor bot model ID is passed.
struct CalibrationPublic{
    int a,b,bb,dealer,sb,bbi,high,inc,hand;
    Board board;std::array<Player,10> p;std::vector<Observation> hist;
};
static void calibrationBegin(const CalibrationPublic&);
static Decision calibrationChoose(const CalibrationPublic&,const Decision&);
static void calibrationEnd(const std::vector<Observation>&,int publicHeroCash);
#endif
#ifdef KIBITZER_FREQUENCY_AUDIT
// All inputs are public (plus hero cards), captured before the legal
// action is executed. No live Table/deck, bot personality or RNG.
struct FrequencyPublic{
    uint32_t seed;
    int ordinal,hand,street,a,b,bb,dealer,sb,bbi,high,inc,price,minRaise,maxRaise,role;
    Board board;std::array<Player,10> p;std::vector<Observation> hist;
    Action action;int paid;
};
static void frequencyRecord(const FrequencyPublic&);
#endif
#ifdef KIBITZER_B2_JOURNAL
static void b2Journal(uint32_t seed,int hand,int bb,int sb,int bbi,const std::vector<Observation>& hist);
#endif
struct Result{int place=0,hands=0,turn=0,river=0,bbV11=0,fourEligible=0,fourVeto=0,decisions=0;
    int exactEligible=0,exactSelected=0,lead=0,forcedCall=0,forcedRaise=0,raiseUnavailable=0;
    double bb=0,exactMs=0,maxExactMs=0;
};
struct Table{
    std::array<Player,10> p;std::array<int,52> deck;
    Board board;std::vector<Observation> hist;
    int dealer=0,sb=1,bbi=2,bb=20,street=0,high=0,inc=20,hand=0;
    uint32_t seed;bool v10=true;int version;Result result;int expectedChips=50000;
    Decision lastLegacy{Action::Fold,0,true,"uninitialized"},lastV7=lastLegacy;
    bool logging=true;
#ifdef KIBITZER_FREQUENCY_AUDIT
    int frequencyOrdinal=0;
#endif
    bool exactHeroRiver=false;
    bool shadowExactPolicy=false,applyExactPolicy=false;
    int opponentModel=0;
#ifdef KIBITZER_FACTORIAL_AB
    int abMode=0,abA=0,abB=0,stressFolds=0,stressCalls=0,stressRaises=0;
    FactorialAB::Public abPublic()const{
        int opponents=0;bool all=false,bbOnly=false;
        for(int i=1;i<10;++i)if(p[i].live){++opponents;all|=p[i].cash==0;bbOnly=i==bbi;}
        const bool unopened=std::all_of(hist.begin(),hist.end(),[](const auto& o){
            return o.street==0&&o.action==1&&o.paid==0;});
        return {deck[0],deck[1],bb,price(0),p[0].cash,p[0].set,high,pot(),minRaise(0),
            canRaise(0)?p[0].cash:0,opponents,KibitzerStrategy::preflopPriceIncreases(hist),
            all,p[0].raised,sb==0,bbOnly&&opponents==1,unopened};
    }
#endif
#ifdef KIBITZER_V117
    int scriptedBB=0; // 0 native; 1 fold, 2 call, fixture-only.
    B4A::Public b4Public(const Decision& old)const{
        return {deck[0],deck[1],bb,pot(),p[0].set,p[bbi].set,p[0].cash,p[bbi].cash,
            price(0),minRaise(0),canRaise(0)?p[0].cash:0,live(),alive(),street,int(hist.size()),
            sb==0,bbi!=0&&p[bbi].live&&live()==2,p[0].raised,p[bbi].cash==0,old.action==Action::Fold};
    }
#endif
    bool forcePending=false,checkRaisePending=false,checkCallPending=false;
#ifdef KIBITZER_CALIBRATION_SMOKE
    bool calibrationCheckRaise=false;
    CalibrationPublic calibrationPublic()const{
        if(street!=3)throw std::runtime_error("nonriver calibration projection");
        return {deck[0],deck[1],bb,dealer,sb,bbi,high,inc,hand,board,p,hist};
    }
#endif
    Decision forced{Action::Check,0,true,"counterfactual"};
    // Serialize only cards actually visible at the decision, not the
    // true villain holding or future community cards. Ledger is public.
    void snapshot(int kind,const Decision& d,const Board& bd,int ordinal)const{
        std::cerr<<"S "<<seed<<' '<<hand<<' '<<ordinal<<' '<<kind<<' '<<street<<' '<<bb<<' '<<dealer<<' '<<sb<<' '<<bbi<<' '<<high<<' '<<inc
            <<' '<<deck[0]<<' '<<deck[1];
        for(int c:bd)std::cerr<<' '<<c;
        for(auto q:p)std::cerr<<' '<<q.cash<<' '<<q.set<<' '<<q.total<<' '<<q.action<<' '<<q.actedAt
            <<' '<<q.live<<' '<<q.raised<<' '<<q.paidRiver;
        std::cerr<<' '<<hist.size();
        for(auto o:hist)std::cerr<<' '<<o.seat<<' '<<o.street<<' '<<o.action<<' '<<o.paid<<' '<<o.potBefore
            <<' '<<o.highestBefore<<' '<<o.committedBefore<<' '<<o.stackBefore<<' '<<o.players;
        std::cerr<<' '<<static_cast<int>(d.action)<<' '<<d.amount<<'\n';
    }
    Table(uint32_t s,int v):seed(s),version(v){}
    int pot()const{int x=0;for(auto q:p)x+=q.total;return x;}
    int alive()const{int x=0;for(auto q:p)x+=q.cash+q.total>0;return x;}
    int live()const{int x=0;for(auto q:p)x+=q.live;return x;}
    int next(int i)const{for(int j=1;j<=10;++j){int k=(i+j)%10;if(p[k].cash+p[k].total>0)return k;}throw std::runtime_error("no seat");}
    int role(int i)const{int k=dealer,r=0;while(k!=i){k=next(k);++r;if(r>9)throw std::runtime_error("role");}return r;}
    void pay(int i,int n){auto& q=p[i];if(n<0||n>q.cash)throw std::runtime_error("illegal debit");q.cash-=n;q.set+=n;q.total+=n;}
    bool canRaise(int i)const{
        auto q=p[i];if(q.cash<=high-q.set)return false;
        int other=0;for(int j=0;j<10;++j)if(j!=i&&p[j].live&&p[j].cash>0)++other;
        return other>0&&(q.actedAt<0||high-q.actedAt>=inc);
    }
    int price(int i)const{return std::min(p[i].cash,std::max(0,high-p[i].set));}
    int minRaise(int i)const{return canRaise(i)?std::min(p[i].cash,high-p[i].set+inc):0;}
    Decision hero(uint32_t rngSeed){
        int n=street?street+2:0,a=deck[0],b=deck[1];auto q=p[0];
        Board bd{{-1,-1,-1,-1,-1}};for(int i=0;i<n;++i)bd[i]=board[i];
        std::vector<int> villains,others;std::vector<KibitzerV9::Seat> response;
        std::map<int,long long> ledger;std::vector<Observation> obs;
        for(auto x:hist)if(x.seat!=0)obs.push_back(x);
        bool all=false;int limpers=0;
        for(int i=0;i<10;++i){ledger[i]=p[i].total;if(i==0)continue;others.push_back(p[i].set);
            if(p[i].live){villains.push_back(i);response.push_back({i,p[i].set,p[i].cash});
                all|=p[i].cash==0;limpers+=p[i].action==3;}}
        int count=int(villains.size());if(count==0)return {Action::Check,0,true,"no opponent"};
        const int pr=price(0),P=pot(),eligible=count==1?P-std::max(0,high-q.set-q.cash):P;
        const bool uncertain=count>1&&(all||pr>=q.cash);
        const int cards[2]={a,b};constexpr int samples=5000;
        EquityCalculator::Result eq{};
        if(exactHeroRiver&&n==5&&count==1){
            auto u=KibitzerOpponent::uniform(a,b,bd,5);
            auto ex=KibitzerOpponent::exactHU(a,b,bd,5,u,{});
            if(!ex.valid||ex.samples!=990)throw std::runtime_error("invalid exact hero equity");
            eq.equity=ex.equity;eq.samples=ex.samples;eq.standardError=0;
        }else eq=EquityCalculator::equity(cards,bd.data(),n,count,nullptr,samples,rngSeed);
        Input in;in.adviceReady=exactHeroRiver&&n==5&&count==1?eq.samples==990:eq.samples>=1000;in.price=pr;in.minRaise=minRaise(0);in.maxRaise=canRaise(0)?q.cash:0;
        in.equity=eq.equity;in.required=P+pr?double(pr)/(P+pr):0;in.margin=.12;
        in.pot=P;in.opponents=count;in.stack=q.cash;in.alreadyBetThisStreet=q.raised;
        in.riverFacingCounterraise=street==3&&q.raised&&pr>0;in.paidRiverCallAlreadyMade=q.paidRiver;
        in.hero0=a;in.hero1=b;in.riverBoard=bd;
        KibitzerAggression::Input ai;
        ai.hero[0]=a;ai.hero[1]=b;std::copy(bd.begin(),bd.end(),ai.board);ai.boardSize=n;
        ai.opponents=count;ai.price=pr;ai.minRaise=in.minRaise;ai.maxRaise=in.maxRaise;
        ai.allInPresent=all;ai.equity=eq.equity;ai.standardError=eq.standardError;ai.samples=eq.samples;
        in.aggressionCandidate=KibitzerAggression::assess(ai).signal!=KibitzerAggression::Signal::None;
        auto analysis=KibitzerBoard::analyze(a,b,bd,n);
        KibitzerOpponent::Assessment inf;
        if(in.adviceReady&&(pr>0||street))inf=KibitzerOpponent::assess(a,b,bd,n,villains,obs,bb,samples,rngSeed,analysis);
        Decision legacy=choose(in),d=legacy;
        int increases=KibitzerStrategy::preflopPriceIncreases(hist);
        if(!street){
            KibitzerPreflop::Input x;x.card0=a;x.card1=b;x.alive=alive();x.roleIndex=role(0);
            x.button=0==bbi?3:0==sb?2:0==dealer?1:0;x.bigBlind=bb;x.highestSet=high;
            x.price=pr;x.stack=q.cash;x.heroCommitted=q.set;x.pot=P;x.minRaise=in.minRaise;x.maxRaise=in.maxRaise;
            x.limpers=limpers;x.opponentAllIns=0;for(int j:villains)x.opponentAllIns+=p[j].cash==0;
            x.hasRaise=high>bb||pr>bb;x.heroPreviouslyRaised=q.raised;
            legacy=KibitzerPreflop::choose(x);
            d=KibitzerStrategy::preflopV7(x,legacy,inf,count,eq.equity,eligible,uncertain,
                KibitzerStrategy::preflopPriceIncreases(obs),KibitzerStrategy::preflopPotBound(P,q.set,pr,others));
        }else d=KibitzerStrategy::postflopV7(in,legacy,analysis,inf,n,eligible,uncertain,false);
        const auto v7=d;
        KibitzerEmpirical::Assessment empirical;KibitzerEmpirical::Probe probe;
        auto assess=[&](){auto plan=uncertain?KibitzerEmpirical::tierPlan(P,pr,0,ledger,villains):
            KibitzerEmpirical::singlePot(eligible,pr,villains.size());
            return KibitzerEmpirical::assess(a,b,bd,n,villains,obs,bb,plan,samples,rngSeed,analysis);};
        if(in.adviceReady&&pr>0&&d.action==Action::Call){empirical=assess();d=KibitzerEmpirical::applyCall(d,empirical,!street,a,b);}
        if(in.adviceReady&&street&&pr==0&&count==1&&!uncertain&&legacy.action==Action::Raise&&
           legacy.provisional&&legacy.amount<=p[villains[0]].cash)
            probe=KibitzerEmpirical::probe(a,b,bd,n,villains[0],obs,bb,P,legacy.amount,samples,rngSeed,analysis);
        if(in.adviceReady&&!street&&d.action==Action::Raise&&d.amount==q.cash&&!increases&&!limpers&&!all&&!q.raised){
            KibitzerV9::ShoveInput si{a,b,bb,P,q.set,q.cash,response,{}};
            for(int j=1;j<10;++j)if(!p[j].live)si.folded.push_back(p[j].set);
            d=KibitzerV9::applyShove(d,KibitzerV9::assessShove(si,samples,rngSeed),a,b);
        }
        if(in.adviceReady&&!street&&count==1&&pr>0&&(all||pr==q.cash)&&increases>=3&&
           (d.action==Action::Call||d.action==Action::Fold)){
            if(!empirical.valid)empirical=assess();
            d=KibitzerV9::applyClosedCall(d,KibitzerV9::fourBetCall(a,b,eligible,pr,samples,rngSeed),empirical,pr,a,b);
        }
        if(in.adviceReady&&n==5&&count==1&&pr==0&&!q.raised&&!all&&d.action==Action::Check&&
           std::any_of(obs.begin(),obs.end(),[&](auto o){return o.seat==villains[0]&&o.street==3&&o.action==2;})){
            auto rv=[&](int size){if(size<=0||size<in.minRaise||size>in.maxRaise||size>p[villains[0]].cash||in.minRaise<=0)
                return KibitzerV9::RiverCandidate{};
                return KibitzerV9::riverProbe(a,b,bd,villains[0],obs,bb,P,size);};
            d=KibitzerV9::applyRiver(d,rv(P/3),rv(P/2));
        }
        if(v10&&in.adviceReady&&street&&count==1&&!uncertain){
            if(d.amount==legacy.amount){auto z=KibitzerV10::suppressUnsupportedTurnBet(d,n,pr,probe);
                result.turn+=z.action!=d.action;d=z;}
            if(n==5&&pr>0&&all&&d.action==Action::Fold&&v7.action==Action::Call){
                auto x=KibitzerV10::riverStress(a,b,bd,villains[0],obs,bb,eligible,pr,empirical);
                auto z=KibitzerV10::reconsiderRiver(d,v7,pr,x);result.river+=z.action!=d.action;d=z;
            }
        }
        const auto v10Decision=d;
        if(!street){
            KibitzerV11::BBInput x;
            x.a=a;x.b=b;x.bb=bb;x.pot=P;x.committed=q.set;x.stack=q.cash;x.price=pr;
            x.playersAlive=alive();x.button=0==bbi?BUTTON_BIG_BLIND:0==sb?BUTTON_SMALL_BLIND:0==dealer?BUTTON_DEALER:BUTTON_NONE;
            x.dealer=dealer;x.comparable=in.adviceReady;x.sidePot=uncertain;x.allIn=all;x.previousRaise=q.raised;
            x.opponents=response;x.history=hist;
            for(int j=0;j<10;++j)x.commitments.emplace_back(j,p[j].set);
            d=KibitzerV11::apply(d,legacy,v7,x);
            result.bbV11+=d.action!=v10Decision.action||d.amount!=v10Decision.amount;
            const auto v115=KibitzerV115::apply(d,x);
            result.fourEligible+=std::string_view(KibitzerV115::eligibility(x))=="eligible";
            if(logging){
                const auto cards=KibitzerPreflop::cards(a,b);
                const bool bbHand=cards.hi==14&&cards.suited&&(cards.lo==8||cards.lo==9);
                const bool fourHand=!cards.suited&&((cards.hi==14&&cards.lo==10)||(cards.hi==13&&cards.lo==12));
                const auto v=x.opponents.size()==1?x.opponents.front():KibitzerV9::Seat{-1,0,0};
                std::cerr<<"G,"<<seed<<','<<hand<<','<<bbHand<<','<<fourHand<<','<<x.playersAlive<<','<<x.button<<','<<x.dealer<<','<<x.opponents.size()<<','<<v.id
                    <<','<<bb<<','<<x.committed<<','<<x.stack<<','<<x.price<<','<<v.committed<<','<<v.stack<<','<<x.pot<<','<<x.comparable<<','<<x.sidePot<<','<<x.allIn<<','<<x.previousRaise
                    <<','<<increases<<','<<KibitzerV11::eligibility(x)<<','<<KibitzerV115::eligibility(x)<<'\n';
                // Capture unequal-stack/late-field BB opportunities even
                // if the chart folds; no conditioning on subsequent outcome.
                if(bbHand&&x.button==3&&x.opponents.size()==1&&v.id==dealer&&pr>0&&!all&&
                   2LL*x.committed==2LL*bb&&v.committed==2LL*bb&&pr==bb&&
                   2LL*x.pot==7LL*bb&&increases==1&&!q.raised)
                    snapshot(4,d,bd,result.decisions+1);
            }
            result.fourVeto+=v115.action!=d.action||v115.amount!=d.amount;
            if(version==115||version==116)d=v115;
        }
#ifdef KIBITZER_FACTORIAL_AB
        if(!street&&abMode){
            auto z=FactorialAB::choose(abPublic(),legacy,d,abMode);
#ifdef KIBITZER_V117
            if(abMode&2){
                int paid=B4A::raiseAmount(b4Public(d),B4A::caps);
                if(paid){
                    if(z.action!=d.action||z.amount!=d.amount)throw std::runtime_error("A1/B4a scope overlap");
                    z={Action::Raise,paid,true,"V117-B4a-HU-effective-shove"};
                }
            }
#endif
            if(z.action!=d.action||z.amount!=d.amount){
                if(z.action!=Action::Raise||!canRaise(0)||z.amount<minRaise(0)||z.amount>p[0].cash)
                    throw std::runtime_error("AB illegal candidate");
                if(std::string_view(z.reason)=="AB-A-geometry-minraise")++abA;
                else if(std::string_view(z.reason)=="AB-B-unopened-SB-potraise")++abB;
#ifdef KIBITZER_V117
                else if(std::string_view(z.reason)=="V117-B4a-HU-effective-shove")++abB;
#endif
                else throw std::runtime_error("AB unknown intervention");
                d=z;
            }
        }
#endif
        // Every hero decision recorded using only the public snapshot.
        // No unseen board cards or villain hole cards in policy inputs.
        // Flag diagnostic opportunities, not proven mistakes.
        ++result.decisions;
        const bool costly=!street&&d.action==Action::Call&&pr>0&&(q.raised||increases>=2);
        const bool strong=street&&pr==0&&d.action==Action::Check&&analysis.valid&&
            analysis.privateHand&&analysis.madeCategory>=3;
        const bool premiumFold=!street&&d.action==Action::Fold&&a%13==12&&b%13==12;
        const bool freeFold=d.action==Action::Fold&&pr==0;
        const bool adverseCall=d.action==Action::Call&&empirical.valid&&empirical.hi<0;
        const bool adverseProbe=d.action==Action::Raise&&probe.valid&&probe.hi<0&&d.amount==legacy.amount;
        if(logging&&(version==115||version==116)){
            if(strong&&n==5&&count==1&&!all&&!q.raised&&in.minRaise>0)
                snapshot(1,d,bd,result.decisions);
            // Exploratory subsample of costly HU calls, fixed public key
            // independent of subsequent cards/actions or realized outcome.
            if(costly&&count==1&&!all&&pr<q.cash&&
               (uint64_t(seed)*2654435761ULL+uint64_t(hand)*100003ULL+result.decisions)%4==0)
                snapshot(2,d,bd,result.decisions);
            if(adverseCall&&n==5&&count==1)
                snapshot(3,d,bd,result.decisions);
        }
        // Frozen exact-tree scope, identical to the discovery capture.
        // Shadow selection in the baseline is logged but never executed.
        if((shadowExactPolicy||applyExactPolicy)&&!exactHeroRiver&&strong&&
           n==5&&count==1&&!all&&!q.raised&&in.minRaise>0){
            ++result.exactEligible;
            const auto pick=choosePublicRiver(a,b,bd,p,hist,bb,dealer,sb,bbi,high,inc,
                                               seed,hand,result.decisions);
            result.exactMs+=pick.ms;result.maxExactMs=std::max(result.maxExactMs,pick.ms);
            result.exactSelected+=pick.arm!=0;
            if(logging)std::cerr<<"X,"<<seed<<','<<version<<','<<hand<<','<<result.decisions<<','
                <<pick.arm<<','<<std::setprecision(17)<<pick.margin<<','<<pick.ms<<'\n';
            if(applyExactPolicy&&pick.arm){
                exactHeroRiver=true; // match the solver's continuation, only in this hand
                if(pick.arm==1||pick.arm==2){
                    int cap=std::min(q.cash,p[villains[0]].cash);
                    int size=std::min(cap,pick.arm==1?P/2:3*P/4);
                    if(size<in.minRaise||size<=0||!canRaise(0))throw std::runtime_error("selected illegal lead");
                    d={Action::Raise,size,true,"v116-exact-response-lead"};
                    ++result.lead;
                }else if(pick.arm==3)checkCallPending=true;
                else if(pick.arm==4){
                    checkRaisePending=true;
#ifdef KIBITZER_CALIBRATION_SMOKE
                    calibrationCheckRaise=true;
#endif
                }
                else throw std::runtime_error("unknown exact arm");
            }
        }
        if(logging)std::cerr<<"D,"<<seed<<','<<version<<','<<hand<<','<<street<<','<<bb<<','<<q.cash<<','<<q.set<<','<<P<<','<<pr<<','<<count<<','
            <<a<<','<<b<<','<<bd[0]<<','<<bd[1]<<','<<bd[2]<<','<<bd[3]<<','<<bd[4]<<','
            <<(d.action==Action::Fold?"FOLD":d.action==Action::Call?"CALL":d.action==Action::Check?"CHECK":"RAISE")<<','<<d.amount<<','<<d.reason<<','<<costly<<','<<strong<<','
            <<premiumFold<<','<<freeFold<<','<<adverseCall<<','<<adverseProbe<<'\n';
#ifdef KIBITZER_PAIR_CENSUS
        // Existing calculations only; no new policy inputs, simulations or RNG.
        if(street&&a%13==b%13){
            std::cerr<<"E "<<seed<<' '<<frequencyOrdinal+1<<' '<<hand<<' '<<street<<' '
                <<std::setprecision(17)<<eq.equity<<' '<<eq.standardError<<' '<<analysis.madeCategory<<' '
                <<analysis.privateHand<<' '<<analysis.currentAhead<<' '<<analysis.currentTie<<' '
                <<analysis.nominalDrawOuts<<' '<<analysis.unbeatableDrawOuts<<' '
                <<inf.valid<<' '<<inf.balanced.equity<<' '<<inf.valueHeavy.equity<<' '<<inf.bluffHeavy.equity<<' '
                <<inf.aggressiveActions<<' '<<inf.aggressiveStreets<<' '<<empirical.valid<<' '
                <<empirical.lo<<' '<<empirical.hi<<' '<<uncertain<<' '<<eligible<<' '
                <<int(legacy.action)<<' '<<int(v7.action)<<' '<<int(d.action)<<' '<<d.amount<<' '<<d.reason<<'\n';
        }
#endif
        lastLegacy=legacy;lastV7=v7;
        return d;
    }
    AiDecision bot(int i){
#ifdef KIBITZER_V117
        if(scriptedBB){
            if(i!=bbi||street!=0||price(i)<=0)throw std::runtime_error("unexpected scripted continuation");
            AiDecision d{};d.action=scriptedBB==1?PLAYER_ACTION_FOLD:PLAYER_ACTION_CALL;return d;
        }
#endif
        AiSituation s{};auto q=p[i];s.holeCards[0]=deck[2*i];s.holeCards[1]=deck[2*i+1];
        s.boardSize=street?street+2:0;for(int k=0;k<5;++k)s.boardCards[k]=k<s.boardSize?board[k]:-1;
        s.round=street;s.myCash=q.cash;s.mySet=q.set;s.highestSet=high;s.minimumRaise=inc;
        s.smallBlind=bb/2;s.opponents=live()-1;s.amBigBlind=i==bbi;s.opponentVpipPercent=-1;s.opponentAggressionPercent=-1;
        for(int j=0;j<10;++j){s.setsThisRound+=p[j].set;if(j==i||!p[j].live)continue;
            s.effectiveOpponentCash=std::max(s.effectiveOpponentCash,p[j].cash+p[j].set);
            s.opponentsBehind+=p[j].cash>0&&p[j].action==0;
            s.raisesThisRound+=p[j].action==4||p[j].action==5;}
        s.potBefore=pot()-s.setsThisRound;
        // Default native AI personality, held fixed in both arms.
        // Source-derived native extremes: LocalPlayer samples myDude 3..5
        // and myDude4 -7..7. The extremes are deliberate stress cases.
        AiPersonality personality;
        if(opponentModel==1||opponentModel==2||opponentModel==5||opponentModel==6){
            const int dude=(opponentModel==1||opponentModel==5)?3:5,dude4=(opponentModel==1||opponentModel==6)?-7:7;
            personality.looseness=1.0+dude4/40.0;
            personality.aggression=1.0+(dude-4)/8.0;
            personality.bluffRate=1.0+dude4/30.0;
        }
        // Terminal price-aware stress model. Infer HERO range from the
        // hypothetical opponent's own cards and PUBLIC hero history only.
        // No actual hero cards in this decision. No priced bluffs/raises:
        // intentionally conservative alternative, not a GTO solver.
        if((opponentModel==3||opponentModel==4)&&i!=0&&street==3&&live()==2&&price(i)>0){
            auto range=KibitzerEmpirical::posterior(s.holeCards[0],s.holeCards[1],board,5,0,hist,bb,
                opponentModel==3?KibitzerEmpirical::Shape::Power:KibitzerEmpirical::Shape::TopTail).range;
            const auto eq=KibitzerOpponent::exactHU(s.holeCards[0],s.holeCards[1],board,5,range,{});
            if(!eq.valid)throw std::runtime_error("invalid priced response stress model");
            // Remove unmatched excess before odds calculation, including
            // if the opposing native bet or raise is not stack-capped.
            int eligible=pot()-std::max(0,high-p[i].set-p[i].cash);
            AiDecision d;d.action=eq.equity*(double(eligible)+price(i))>=price(i)?PLAYER_ACTION_CALL:PLAYER_ACTION_FOLD;
            return d;
        }
#ifdef KIBITZER_FACTORIAL_AB
        // Independent, deliberately simple opponent RESPONSE hypotheses.
        // Own cards and public price only. The old HU rank table is an
        // equity proxy versus uniformly random cards, NOT a known hero hand.
        // Apply to BB vs hero SB preflop; otherwise ordinary native policy.
        if((opponentModel==7||opponentModel==8)&&street==0&&sb==0&&i==bbi&&live()==2&&
           p[0].live&&(
#ifdef KIBITZER_B3_STRESS_LIMP
           price(i)>=0
#else
           price(i)>0
#endif
           )){
            const int pr=price(i),eligible=pot()-std::max(0,high-p[i].set-p[i].cash);
            const double e=KibitzerEmpirical::preflopRank(s.holeCards[0],s.holeCards[1])/10000.;
            AiDecision d{};
            // Equal additional matched contributions break even at 50%
            // showdown equity; aggressive stress ignores future realization.
            if(opponentModel==8&&e>.5&&canRaise(i)){
                d.action=PLAYER_ACTION_RAISE;d.raise=std::max(0,minRaise(i)-pr);++stressRaises;
            }else if(!pr){d.action=PLAYER_ACTION_CHECK;
            }else if(e*(eligible+pr)>=pr){d.action=PLAYER_ACTION_CALL;++stressCalls;}
            else{d.action=PLAYER_ACTION_FOLD;++stressFolds;}
            return d;
        }
#endif
#ifdef KIBITZER_PAIR_P3
        // Selective priced response: own cards and public hero history.
        // No opponent-private cards or undisclosed board. Passive when free.
        if(opponentModel==11&&street>0&&live()==2){
            AiDecision d{};
            const int pr=price(i);
            if(!pr){d.action=PLAYER_ACTION_CHECK;return d;}
            Board visible{{-1,-1,-1,-1,-1}};
            for(int k=0;k<s.boardSize;++k)visible[k]=s.boardCards[k];
            const int a=s.holeCards[0],b=s.holeCards[1],n=s.boardSize;
            const auto prior=KibitzerOpponent::uniform(a,b,visible,n);
            const auto range=KibitzerOpponent::posterior(prior,visible,n,0,hist,bb,KibitzerOpponent::Profile::ValueHeavy);
            uint32_t key=uint32_t(seed)^uint32_t(i*100003+street*1009+hist.size()*17);
            if(!key)key=1;
            const auto eq=n==5?KibitzerOpponent::exactHU(a,b,visible,n,range,{}):
                KibitzerOpponent::monteCarlo(a,b,visible,n,{range},512,key);
            if(!eq.valid||!std::isfinite(eq.equity))throw std::runtime_error("P3 selective equity");
            const int cap=p[i].total+pr;
            int eligible=0;for(auto z:p)eligible+=std::min(z.total,cap);
            d.action=eq.equity*(eligible+pr)>=pr?PLAYER_ACTION_CALL:PLAYER_ACTION_FOLD;
            return d;
        }
#endif
#ifdef KIBITZER_PAIR_P2
        // Explicit independent stress hypotheses, not a proposed player
        // policy. Inputs limited to actor's OWN cards, masked public board,
        // public prices/stacks and actor count. No hero private card access.
        if(street>0&&(opponentModel==9||opponentModel==10)){
            uint32_t key=uint32_t(seed)^uint32_t(i*100003+street*1009+hist.size()*17);
            if(!key)key=1;
            const auto eq=EquityCalculator::equity(s.holeCards,s.boardCards,s.boardSize,s.opponents,nullptr,512,key);
            if(eq.samples!=512||!std::isfinite(eq.equity))throw std::runtime_error("P2 stress equity");
            int pr=price(i);
            // Lower eligible-pot approximation: cap each contribution
            // at actor's final call contribution. No credit for side pots
            // actor cannot win. Multiway equity is a conservative proxy.
            int cap=p[i].total+pr,eligible=0;
            for(auto z:p)eligible+=std::min(z.total,cap);
            AiDecision d{};
            if(pr){d.action=eq.equity*(eligible+pr)>=pr?PLAYER_ACTION_CALL:PLAYER_ACTION_FOLD;return d;}
            // Model 9: no voluntary postflop bets; model 10: value-pressure
            // probe when equal additional stakes would have positive EV.
            // Half pot is a declared experimental size, not calibrated.
            if(opponentModel==10&&canRaise(i)&&eq.equity>1.0/(s.opponents+1)){
                int paid=std::min(p[i].cash,std::max(minRaise(i),pot()/2));
                d.action=high?PLAYER_ACTION_RAISE:PLAYER_ACTION_BET;
                d.bet=paid;d.raise=paid;return d;
            }
            d.action=PLAYER_ACTION_CHECK;return d;
        }
#endif
        return AiEngine4::decide(s,personality);
    }
    void betting(int first){
        for(int i=first,steps=0;;i=(i+1)%10){
            if(live()<=1)return;
            bool pending=false;int actors=0;for(auto q:p)if(q.live&&q.cash>0){++actors;pending|=q.actedAt<0||q.set<high;}
            if(!pending)return;
            auto& q=p[i];if(!q.live||q.cash==0||(q.actedAt>=0&&q.set>=high))continue;
            int pr=price(i);if(actors==1&&pr==0)return;
            if(++steps>400)throw std::runtime_error("betting loop");
            Action a;int amount=0;
            if(i==0&&version!=0){
                Decision d;
                if(forcePending){d=forced;forcePending=false;}
                else if(checkCallPending&&pr>0){checkCallPending=false;if(applyExactPolicy)++result.forcedCall;d={Action::Call,pr,true,"research-check-call"};}
                else if(checkRaisePending&&pr>0){
                    checkRaisePending=false;
                    if(applyExactPolicy){if(canRaise(0))++result.forcedRaise;else ++result.raiseUnavailable;}
                    d=canRaise(0)?Decision{Action::Raise,minRaise(0),true,"research-check-minraise"}:
                        hero(seed^uint32_t(hand*100003+street*1009+steps*17));
                }else d=hero(seed^uint32_t(hand*100003+street*1009+steps*17));
#ifdef KIBITZER_CALIBRATION_SMOKE
                // The baseline action has already been calculated, including
                // the frozen root and its forced first minraise. No other
                // street or continuation is changed by the candidate.
                if(calibrationCheckRaise&&street==3&&live()==2&&q.raised&&pr>0&&
                   (d.action==Action::Fold||d.action==Action::Call))
                    d=calibrationChoose(calibrationPublic(),d);
#endif
                a=d.action;amount=d.amount;
            }
            else{auto d=bot(i);
                a=d.action==PLAYER_ACTION_FOLD?Action::Fold:d.action==PLAYER_ACTION_CHECK?Action::Check:
                    d.action==PLAYER_ACTION_CALL?Action::Call:Action::Raise;
                amount=d.action==PLAYER_ACTION_ALLIN?q.cash:d.action==PLAYER_ACTION_BET?d.bet:high-q.set+d.raise;}
            int oldSet=q.set,oldHigh=high,oldPot=pot(),oldCash=q.cash,players=live(),paid=0,act=0;
            if(a==Action::Raise&&!canRaise(i))a=Action::Call;
            if(a==Action::Fold&&pr==0)a=Action::Check;
            if(a==Action::Check&&pr>0)throw std::runtime_error("priced check");
#ifdef KIBITZER_FREQUENCY_AUDIT
            if(i==0){
                Board visible{{-1,-1,-1,-1,-1}};
                const int n=street?street+2:0;
                for(int k=0;k<n;++k)visible[k]=board[k];
                const int actual=a==Action::Call?pr:
                    a==Action::Raise?std::min(q.cash,std::max(minRaise(i),amount)):0;
                frequencyRecord({seed,++frequencyOrdinal,hand,street,deck[0],deck[1],bb,dealer,sb,bbi,high,inc,
                    pr,minRaise(0),canRaise(0)?q.cash:0,role(0),visible,p,hist,a,actual});
            }
#endif
            if(a==Action::Fold){q.live=false;act=1;}
            else if(a==Action::Check){act=2;}
            else if(a==Action::Call){paid=pr;pay(i,paid);act=q.cash==0?6:pr?3:2;if(street==3&&pr)q.paidRiver=true;}
            else {
                paid=std::min(q.cash,std::max(minRaise(i),amount));pay(i,paid);
                if(q.set<=high)throw std::runtime_error("raise without price increase");
                int delta=q.set-high;if(delta>=inc)inc=delta;high=q.set;q.raised=true;
                act=q.cash==0?6:oldHigh?5:4;
            }
            q.action=act;q.actedAt=high;
            hist.push_back({i,street,act,paid,oldPot,oldHigh,oldSet,oldCash,players});
            if(logging&&applyExactPolicy&&exactHeroRiver&&i==0)
                std::cerr<<"Y,"<<seed<<','<<version<<','<<hand<<','<<street<<','<<act<<','<<paid
                    <<','<<oldPot<<','<<oldHigh<<','<<oldSet<<','<<oldCash<<'\n';
        }
    }
    void settle(){
        // Layered pot settlement: folded money counts, unmatched excess is returned.
        std::set<int> levels;for(auto q:p)if(q.total>0)levels.insert(q.total);
        int prev=0;
        for(int level:levels){
            int count=0;for(auto q:p)count+=q.total>=level;
            int money=(level-prev)*count;prev=level;
            std::vector<int> winners;unsigned best=0;
            for(int j=1;j<=10;++j){int i=(dealer+j)%10;if(p[i].total<level||!p[i].live)continue;
                int c[7]={deck[2*i],deck[2*i+1],board[0],board[1],board[2],board[3],board[4]};
                unsigned rank=HandEvaluator::value(c);
                if(winners.empty()||rank>best){winners.clear();best=rank;}
                if(rank==best)winners.push_back(i);
            }
            if(winners.empty()){
                // Only an uncalled contribution may lack an eligible live claimant.
                if(count!=1)throw std::runtime_error("empty contested tier");
                for(int i=0;i<10;++i)if(p[i].total>=level)p[i].cash+=money;
            }else{
                int k=int(winners.size());for(int j=0;j<k;++j)p[winners[j]].cash+=money/k+(j<money%k);
            }
        }
        int sum=0;for(auto& q:p){q.total=q.set=0;sum+=q.cash;}
        if(sum!=expectedChips)throw std::runtime_error("chip conservation");
    }
    Result run(){
        botRng.seed(seed^0x9e3779b9U);
        for(hand=1;hand<=160&&p[0].cash>0&&alive()>1;++hand){
            int before=p[0].cash,field=alive();
            // The journal uses 20 BB, doubling every eight hands. Cap at 50000.
            bb=std::min(50000,20*(1<<std::min(12,(hand-1)/8)));
            if(hand>1)dealer=next(dealer);
            sb=field==2?dealer:next(dealer);bbi=next(sb);
            std::mt19937 dealRng(seed^uint32_t(hand*2654435761U));
            std::iota(deck.begin(),deck.end(),0);std::shuffle(deck.begin(),deck.end(),dealRng);
            for(int j=0;j<5;++j)board[j]=deck[20+j];
            hist.clear();
            exactHeroRiver=false;checkRaisePending=false;checkCallPending=false;forcePending=false;
#ifdef KIBITZER_CALIBRATION_SMOKE
            calibrationCheckRaise=false;
#endif
            for(auto& q:p){q.live=q.cash>0;q.set=q.total=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
            pay(sb,std::min(bb/2,p[sb].cash));pay(bbi,std::min(bb,p[bbi].cash));
            high=bb;inc=bb;street=0;betting(next(bbi));
            for(street=1;street<=3&&live()>1;++street){
                high=0;inc=bb;for(auto& q:p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
#ifdef KIBITZER_CALIBRATION_SMOKE
                if(street==3&&live()==2&&p[0].live&&p[0].cash>0){
                    bool opponentCanAct=false;
                    for(int i=1;i<10;++i)opponentCanAct|=p[i].live&&p[i].cash>0;
                    if(opponentCanAct)calibrationBegin(calibrationPublic());
                }
#endif
                betting(next(dealer));
            }
            settle();
#ifdef KIBITZER_B2_JOURNAL
            b2Journal(seed,hand,bb,sb,bbi,hist);
#endif
#ifdef KIBITZER_CALIBRATION_SMOKE
            calibrationEnd(hist,p[0].cash);
#endif
#ifdef KIBITZER_PAIR_CENSUS
            if(deck[0]%13==deck[1]%13)
                std::cerr<<"H "<<seed<<' '<<hand<<' '<<bb<<' '<<field<<' '<<deck[0]<<' '<<deck[1]<<' '
                    <<before<<' '<<p[0].cash<<'\n';
#endif
            result.hands++;result.bb+=double(p[0].cash-before)/bb;
            if(logging)std::cerr<<"H,"<<seed<<','<<version<<','<<hand<<','<<bb<<','<<before<<','<<p[0].cash<<','<<field<<','<<alive()<<'\n';
            if(p[0].cash==0){result.place=alive()+1;break;}
        }
        if(!result.place&&alive()==1&&p[0].cash>0)result.place=1;
        if(!result.place)throw std::runtime_error("tournament did not finish");
        return result;
    }
};
// Read a public-information snapshot and complete all unobserved
// cards independently. This is a research table, never the live engine.
struct Snapshot{
    Table t{0,115};
    int ordinal=0,kind=0,a=-1,b=-1;
    Decision baseline{Action::Fold,0,true,"recorded"};
};
static Snapshot readSnapshot(const std::string& line){
    std::istringstream s(line);Snapshot x;auto& t=x.t;char tag;
    s>>tag>>t.seed>>t.hand>>x.ordinal>>x.kind>>t.street>>t.bb>>t.dealer>>t.sb>>t.bbi>>t.high>>t.inc>>x.a>>x.b;
    if(tag!='S')throw std::runtime_error("invalid snapshot tag");
    for(int& c:t.board)s>>c;
    for(auto& q:t.p)s>>q.cash>>q.set>>q.total>>q.action>>q.actedAt>>q.live>>q.raised>>q.paidRiver;
    size_t n;s>>n;if(n>400)throw std::runtime_error("invalid journal length");
    for(size_t i=0;i<n;++i){Observation o;s>>o.seat>>o.street>>o.action>>o.paid>>o.potBefore>>o.highestBefore>>o.committedBefore>>o.stackBefore>>o.players;t.hist.push_back(o);}
    int act;s>>act>>x.baseline.amount;x.baseline.action=static_cast<Action>(act);
    if(!s||t.live()!=2||!t.p[0].live)throw std::runtime_error("invalid HU snapshot");
    t.expectedChips=0;for(auto q:t.p)t.expectedChips+=q.cash+q.total;
    t.logging=false;
    return x;
}
static int villain(const Table& t){for(int i=1;i<10;++i)if(t.p[i].live)return i;throw std::runtime_error("missing opponent");}
static void fill(Table& t,int a,int b,int v,const KibitzerOpponent::Combo& c,std::mt19937& rng){
    const int n=t.street?t.street+2:0;
    uint64_t used=KibitzerBoard::mask(a,b,t.board,n);
    if(c.a==c.b||(used&(1ULL<<c.a))||(used&(1ULL<<c.b)))throw std::runtime_error("overlapping cards");
    used|=(1ULL<<c.a)|(1ULL<<c.b);
    t.deck[0]=a;t.deck[1]=b;t.deck[2*v]=c.a;t.deck[2*v+1]=c.b;
    std::vector<int> rest;for(int j=0;j<52;++j)if(!(used&(1ULL<<j)))rest.push_back(j);
    std::shuffle(rest.begin(),rest.end(),rng);size_t pos=0;
    for(int j=1;j<10;++j)if(j!=v){t.deck[2*j]=rest.at(pos++);t.deck[2*j+1]=rest.at(pos++);}
    for(int j=0;j<5;++j){if(j>=n)t.board[j]=rest.at(pos++);t.deck[20+j]=t.board[j];}
    for(int j=25;j<52;++j)t.deck[j]=rest.at(pos++);
    auto check=t.deck;std::sort(check.begin(),check.end());for(int j=0;j<52;++j)assert(check[j]==j);
}
static KibitzerOpponent::Range rangeFor(const Snapshot& x,int v,int profile,const std::vector<Observation>& hist){
    auto& t=x.t;int n=t.street?t.street+2:0;
    auto r=profile==0?KibitzerOpponent::uniform(x.a,x.b,t.board,n):
        KibitzerEmpirical::posterior(x.a,x.b,t.board,n,v,hist,t.bb,
            profile==1?KibitzerEmpirical::Shape::Power:KibitzerEmpirical::Shape::TopTail).range;
    if(!KibitzerOpponent::normalize(r))throw std::runtime_error("invalid conditional range");
    return r;
}
static uint32_t replaySeed(const Snapshot& x,int profile,int rep){
    // Hash of public case identity and sample number, not of outcomes.
    uint64_t z=(uint64_t(x.t.seed)<<32)^uint64_t(x.t.hand*100003+x.ordinal*17+profile*1000003+rep);
    z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;z=(z^(z>>27))*0x94d049bb133111ebULL;z^=z>>31;
    return uint32_t(z)|1U;
}
static void replay(const Snapshot& x,int profile,int arm,int model,int split){
    const int v=villain(x.t);auto r=rangeFor(x,v,profile,x.t.hist);
    std::vector<double> weights;for(auto c:r)weights.push_back(c.weight);
    std::discrete_distribution<size_t> draw(weights.begin(),weights.end());
    // Public, exact classification: no compatible holding beats hero.
    // Ties permitted; a privately improved strong hand required by capture.
    bool unbeatable=false;
    if(x.kind==1){
        unbeatable=true;auto hero=KibitzerBoard::value(x.a,x.b,x.t.board,5);
        for(auto c:KibitzerOpponent::uniform(x.a,x.b,x.t.board,5))
            if(KibitzerBoard::value(c.a,c.b,x.t.board,5)>hero){unbeatable=false;break;}
    }
    const auto cls=KibitzerPreflop::cards(x.a,x.b);
    // Same public case, same deal across arm AND opponent response model.
    // AI4 thread-local RNG persists within each process, so post-divergence
    // response draws are not guaranteed common; cards remain paired.
    for(int j=0;j<64;++j){
        auto t=x.t;t.opponentModel=model;
        uint32_t seed=replaySeed(x,profile,j+split*1000);std::mt19937 rng(seed);
        fill(t,x.a,x.b,v,r[draw(rng)],rng);
        botRng.seed(seed^0x9e3779b9U);
        int before=t.p[0].cash,amount=0;
        Action a=Action::Check;
        if(x.kind==1){
            int cap=std::min(t.p[0].cash,t.p[v].cash);
            if(arm>=1&&arm<=2){
                int desired=arm==1?t.pot()/2:3*t.pot()/4;
                amount=std::min(cap,desired);
                if(amount>=t.minRaise(0)&&amount>0&&t.canRaise(0))a=Action::Raise;
                else amount=0;
            }else if(arm==3)t.checkCallPending=true;
            else if(arm==4)t.checkRaisePending=true;
        }else{
            a=arm==0?Action::Fold:Action::Call;amount=a==Action::Call?t.price(0):0;
        }
        // Fold/call comparison is at the original decision snapshot.
        const int P=t.pot(),initialPrice=t.price(0),stack=t.p[0].cash;
        const bool noop=(arm==1||arm==2)?amount==0:(arm>=3&&t.p[v].actedAt>=0&&t.p[v].set==t.high);
        const auto count=t.hist.size();
        t.forcePending=true;t.forced={a,amount,true,"research-first-action"};
        t.betting(0);
        if(t.forcePending)throw std::runtime_error("forced action not exercised");
        int reply=0,replyPaid=0;
        for(size_t k=count;k<t.hist.size();++k)if(t.hist[k].seat==v){reply=t.hist[k].action;replyPaid=t.hist[k].paid;break;}
        for(++t.street;t.street<=3&&t.live()>1;++t.street){
            t.high=0;t.inc=t.bb;
            for(auto& q:t.p){q.set=q.action=0;q.actedAt=-1;q.raised=q.paidRiver=false;}
            t.betting(t.next(t.dealer));
        }
        t.settle();
        double ev=double(t.p[0].cash-before)/t.bb;
        if(t.p[0].cash<0||ev< -double(before)/t.bb-1e-8)throw std::runtime_error("impossible payoff");
        std::cout<<x.t.seed<<','<<x.t.hand<<','<<x.ordinal<<','<<x.kind<<','<<profile<<','<<model<<','<<arm<<','<<j<<','
          <<unbeatable<<','<<cls.hi<<','<<cls.lo<<','<<cls.suited<<','<<x.t.alive()<<','<<x.t.bb<<','<<P<<','<<initialPrice<<','<<stack<<','<<x.t.p[v].cash<<','
          <<amount<<','<<reply<<','<<replyPaid<<','<<split<<','<<noop<<','<<std::setprecision(17)<<ev<<'\n';
    }
}
// First blocker/action-likelihood experiment: enumerate each compatible
// river holding and estimate the native bot's likelihood of the actually
// observed first capped bet. Report support, not a posterior if none.
// The opponent's snapshot contains its hypothetical cards, not hero's.
static void riverLikelihood(const Snapshot& x){
    int v=villain(x.t);auto prior=x.t.hist;
    if(prior.empty())return;
    auto o=prior.back();if(o.seat!=v||o.street!=3||o.action!=6||o.highestBefore!=0||
        o.committedBefore!=0||o.paid!=o.stackBefore||o.paid!=x.t.price(0)){
        std::cout<<"UNSUPPORTED,"<<x.t.seed<<','<<x.t.hand<<','<<x.ordinal<<'\n';return;
    }
    prior.pop_back();auto u=rangeFor(x,v,0,prior),p=rangeFor(x,v,1,prior),r=rangeFor(x,v,2,prior);
    if(u.size()!=990||p.size()!=u.size()||r.size()!=u.size())throw std::runtime_error("invalid river enumerations");
    for(size_t i=0;i<u.size();++i){
        auto c=u[i];assert(p[i].a==c.a&&p[i].b==c.b&&r[i].a==c.a&&r[i].b==c.b);
        int matches=0;
        for(int j=0;j<8;++j){
            auto t=x.t;t.hist=prior;t.high=0;t.inc=t.bb;
            auto& q=t.p[v];q.cash+=o.paid;q.set-=o.paid;q.total-=o.paid;q.action=0;q.actedAt=-1;q.raised=false;
            uint32_t seed=replaySeed(x,int(i),j);std::mt19937 rng(seed);fill(t,x.a,x.b,v,c,rng);
            botRng.seed(seed^0x9e3779b9U);
            auto d=t.bot(v);
            bool raise=d.action!=PLAYER_ACTION_FOLD&&d.action!=PLAYER_ACTION_CHECK&&d.action!=PLAYER_ACTION_CALL;
            if(raise&&t.canRaise(v)){
                int amount=d.action==PLAYER_ACTION_ALLIN?q.cash:d.action==PLAYER_ACTION_BET?d.bet:t.high-q.set+d.raise;
                int paid=std::min(q.cash,std::max(t.minRaise(v),amount));
                matches+=paid==o.paid&&paid==q.cash;
            }
        }
        unsigned hero=KibitzerBoard::value(x.a,x.b,x.t.board,5),other=KibitzerBoard::value(c.a,c.b,x.t.board,5);
        double eq=hero>other?1.:hero==other?.5:0.;
        std::cout<<"L,"<<x.t.seed<<','<<x.t.hand<<','<<x.ordinal<<','<<c.a<<','<<c.b<<','<<matches<<','<<eq<<','
            <<std::setprecision(17)<<u[i].weight<<','<<p[i].weight<<','<<r[i].weight<<','<<x.t.pot()<<','<<x.t.price(0)<<','<<x.t.bb<<'\n';
    }
}
// Research-only finite public-state response tree. No simulated villain
// holding or response RNG. Exact *within the specified models*, not GTO.
// Original V11.5 priced hero continuation with exact uniform HU equity
// replacing its 5000 draw estimate (990 combinations are not 5000 samples).
namespace ExactRiver {
using Clock=std::chrono::steady_clock;
using Combo=KibitzerOpponent::Combo;
using Range=KibitzerOpponent::Range;
struct Ranked {int a,b;unsigned value;uint64_t mask;};
struct RankIndex {
    std::vector<unsigned> all;
    std::array<std::vector<unsigned>,52> byCard;
    std::array<std::array<bool,52>,52> included{};
    void add(const Ranked& c){
        all.push_back(c.value);byCard[c.a].push_back(c.value);byCard[c.b].push_back(c.value);
        included[c.a][c.b]=included[c.b][c.a]=true;
    }
    void sort(){std::sort(all.begin(),all.end());for(auto& x:byCard)std::sort(x.begin(),x.end());}
    // Inclusion-exclusion removes the hypothetical villain's own cards,
    // NEVER the actual hero hole cards. Count ties with both blockers.
    double equity(const Ranked& c)const{
        auto less=[&](const auto& x){return int(std::lower_bound(x.begin(),x.end(),c.value)-x.begin());};
        auto le=[&](const auto& x){return int(std::upper_bound(x.begin(),x.end(),c.value)-x.begin());};
        int both=included[c.a][c.b]?1:0;
        int n=int(all.size())-int(byCard[c.a].size())-int(byCard[c.b].size())+both;
        int w=less(all)-less(byCard[c.a])-less(byCard[c.b]);
        int e=le(all)-le(byCard[c.a])-le(byCard[c.b])+both-w;
        if(!n)return -1;
        if(w<0||e<0||w+e>n)throw std::runtime_error("rank index error");
        return (w+.5*e)/n;
    }
};
struct BoardCache{
    std::vector<Ranked> all;
    RankIndex uniform,raised,limped;
    // All possible board-compatible pairs, not conditioned on actual hero.
    // Rank once per street. Stable order equals original pair enumeration
    // followed by the empirical model's stable_sort.
    std::array<std::vector<unsigned>,4> scores;
    std::array<std::vector<size_t>,4> ordered;
    std::array<std::array<size_t,52>,52> pairIndex{};
    mutable std::map<std::vector<int>,std::vector<double>> posteriorCache;
    mutable long long posteriorHits=0,posteriorMisses=0;
    explicit BoardCache(const Board& b){
        // Exactly the two AI4 unknown-VPIP chart strings.
        static const HoleCardsRange r("44+, A8s+, KTs+, QTs+, JTs, ATo+, KJo+, QJo");
        static const HoleCardsRange l("22+, A2s+, K5s+, Q7s+, J7s+, T7s+, 96s+, 86s+, 75s+, 64s+, 54s, A2o+, K8o+, Q9o+, J9o+, T9o, 98o");
        for(int a=0;a<52;++a)for(int c=a+1;c<52;++c)if(KibitzerBoard::valid(a,c,b,5)){
            Ranked x{a,c,KibitzerBoard::value(a,c,b,5),(1ULL<<a)|(1ULL<<c)};
            all.push_back(x);uniform.add(x);if(r.contains(a,c))raised.add(x);if(l.contains(a,c))limped.add(x);
        }
        if(all.size()!=1081)throw std::runtime_error("invalid public river");
        uniform.sort();raised.sort();limped.sort();
        for(size_t i=0;i<all.size();++i){
            const auto& c=all[i];pairIndex[c.a][c.b]=pairIndex[c.b][c.a]=i;
            scores[0].push_back(KibitzerEmpirical::preflopRank(c.a,c.b));
            scores[1].push_back(KibitzerBoard::value(c.a,c.b,b,3));
            scores[2].push_back(KibitzerBoard::value(c.a,c.b,b,4));
            scores[3].push_back(c.value);
        }
        for(int street=0;street<4;++street){
            auto& o=ordered[street];o.resize(all.size());std::iota(o.begin(),o.end(),size_t{0});
            std::stable_sort(o.begin(),o.end(),[&](size_t a,size_t b){return scores[street][a]<scores[street][b];});
        }
    }
    // Same likelihood family and marginal rate as the existing posterior.
    // The full journal is reduced to its sufficient event sequence:
    // street, training context, aggression/continuation. No bet-size
    // information is removed that the inherited model actually used.
    double stress(const Ranked& c,int model,const std::vector<Observation>& hist,int bb)const{
        struct Event{int street;double q;};
        std::vector<Event> events;std::vector<int> key{model};
        bool previous=false;
        for(const auto& x:hist){
            if(x.seat!=0||x.street<0||x.street>3)continue;
            const bool ag=KibitzerOpponent::aggression(x),cont=(x.action==3||x.action==6)&&!ag;
            const int context=KibitzerEmpirical::context(x,bb,previous);
            if(x.street==0&&ag)previous=true;
            if(context<0||(!ag&&!cont)||(!ag&&context==0))continue;
            const auto z=KibitzerEmpirical::training[static_cast<size_t>(context)];
            const auto f=ag?KibitzerEmpirical::rate(z.raises,z.raiseOpportunities):KibitzerEmpirical::rate(z.continues,z.opportunities);
            if(!f.valid||f.hi>=1)continue;
            key.push_back(x.street);key.push_back(context);key.push_back(ag?1:0);
            events.push_back({x.street,f.hi});
        }
        auto it=posteriorCache.find(key);
        if(it==posteriorCache.end())it=posteriorCache.emplace(key,std::vector<double>(all.size(),-1.)).first;
        double& saved=it->second[pairIndex[c.a][c.b]];
        if(saved>=0){++posteriorHits;return saved;}
        ++posteriorMisses;
        std::vector<double> weights(all.size());
        for(size_t i=0;i<all.size();++i)if(!(all[i].mask&c.mask))weights[i]=1;
        auto normalize=[&](){
            double total=0;for(double w:weights)total+=w;
            if(!std::isfinite(total)||total<=0)throw std::runtime_error("empty cached posterior");
            for(double& w:weights)w/=total;
        };
        normalize();
        for(auto event:events){
            // Preserve the original select() normalization, tie integration,
            // floating-point summation order and likelihood formulas.
            normalize();const double q=event.q;
            if(q==1)continue;
            const auto& order=ordered[event.street];const auto& rank=scores[event.street];
            double low=0;
            for(size_t i=0;i<order.size();){
                size_t j=i+1;while(j<order.size()&&rank[order[j]]==rank[order[i]])++j;
                double mass=0;for(size_t k=i;k<j;++k)mass+=weights[order[k]];
                const double high=std::min(1.0,low+mass);
                const double selected=model==4?std::max(0.0,high-std::max(low,1-q)):
                    q*(std::pow(high,1/q)-std::pow(low,1/q));
                const double likelihood=mass>0?std::clamp(selected/mass,0.0,1.0):0.0;
                for(size_t k=i;k<j;++k)weights[order[k]]*=likelihood;
                low=high;i=j;
            }
            normalize();
        }
        double mass=0,share=0;
        for(size_t i=0;i<all.size();++i){
            mass+=weights[i];share+=weights[i]*(c.value>all[i].value?1.:c.value==all[i].value?.5:0.);
        }
        if(mass<=0)throw std::runtime_error("empty cached response posterior");
        saved=share/mass;
        if(!std::isfinite(saved)||saved<0||saved>1)throw std::runtime_error("invalid cached response equity");
        return saved;
    }
    double native(const Ranked& c,int pot,int bb)const{
        double q=(pot>6LL*bb?raised:limped).equity(c);
        return q<0?uniform.equity(c):q; // original empty-range fallback
    }
    // Brute-force oracle for every board-compatible hypothetical holding
    // and both fixed range charts. Not included in solver timing.
    void verify()const{
        for(auto& c:all)for(auto index:{&uniform,&raised,&limped}){
            int n=0,w=0,e=0;
            for(auto& z:all)if(!(z.mask&c.mask)&&index->included[z.a][z.b]){
                ++n;w+=z.value<c.value;e+=z.value==c.value;
            }
            double expected=n?(w+.5*e)/n:-1;
            if(std::abs(index->equity(c)-expected)>1e-12)throw std::runtime_error("rank index oracle mismatch");
        }
    }
};
struct Move{Action action;int amount;double probability;};
struct Item{size_t i;double probability;};
struct Cost{long long nodes=0,heroNodes=0,terminalNodes=0,responseQueries=0,stressQueries=0;};
static AiPersonality personality(int model){
    AiPersonality p;
    if(model==1||model==2||model==5||model==6){
        int dude=(model==1||model==5)?3:5,dude4=(model==1||model==6)?-7:7;
        p.looseness=1.0+dude4/40.0;p.aggression=1.0+(dude-4)/8.0;p.bluffRate=1.0+dude4/30.0;
    }
    return p;
}
static Move raiseTo(const Table& t,int i,int target,double prob=1){
    const auto& q=t.p[i];target=std::min(target,q.cash+q.set);
    int amount=t.high==0?std::max(t.bb,target):t.high-q.set+std::max(t.inc,target-t.high);
    return {Action::Raise,amount,prob};
}
static std::vector<Move> reply(const Table& t,int v,const Ranked& c,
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
static void apply(Table& t,int i,Move m){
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
    const Snapshot& x;const BoardCache& cache;const int v;
    std::vector<Ranked> combos;
    std::vector<double> mass,payoff;
    Cost cost;
    Solver(const Snapshot& s,const BoardCache& b):x(s),cache(b),v(villain(s.t)){
        uint64_t hero=(1ULL<<x.a)|(1ULL<<x.b);
        for(auto c:cache.all)if(!(c.mask&hero))combos.push_back(c);
        if(combos.size()!=990)throw std::runtime_error("not 990 legal opponent holdings");
    }
    void terminal(Table t,const std::vector<Item>& items){
        ++cost.terminalNodes;
        const auto own=KibitzerBoard::value(x.a,x.b,t.board,5);
        std::array<double,3> results{};
        std::array<bool,3> ready{};
        for(auto item:items){
            const auto& c=combos[item.i];int outcome=c.value<own?0:c.value==own?1:2;
            if(!ready[outcome]){
                Table leaf=t;leaf.deck[2*v]=c.a;leaf.deck[2*v+1]=c.b;
                leaf.settle();results[outcome]=double(leaf.p[0].cash-x.t.p[0].cash)/t.bb;
                ready[outcome]=true;
            }
            mass[item.i]+=item.probability;payoff[item.i]+=item.probability*results[outcome];
        }
    }
    void visit(Table t,const std::vector<Item>& items,int first,int model,int pending,int steps){
        ++cost.nodes;if(steps>400)throw std::runtime_error("finite tree exceeded adapter safety limit");
        if(t.live()<=1){terminal(t,items);return;}
        int actors=0;bool any=false;
        for(auto q:t.p)if(q.live&&q.cash>0){++actors;any|=q.actedAt<0||q.set<t.high;}
        if(!any){terminal(t,items);return;}
        int i=first;
        for(int z=0;z<10;++z,i=(i+1)%10){
            auto q=t.p[i];if(q.live&&q.cash>0&&(q.actedAt<0||q.set<t.high))break;
        }
        if(actors==1&&t.price(i)==0){terminal(t,items);return;}
        if(i==0){
            ++cost.heroNodes;Decision d;
            if(pending==3&&t.price(0)>0){d={Action::Call,t.price(0),true,"exact-check-call"};pending=0;}
            else if(pending==4&&t.price(0)>0){
                pending=0;d=t.canRaise(0)?Decision{Action::Raise,t.minRaise(0),true,"exact-check-minraise"}:t.hero(1);
            }else d=t.hero(1);
            // Hero's deck contains no hypothetical villain cards.
            if(t.deck[2*v]!=-1||t.deck[2*v+1]!=-1)throw std::runtime_error("private info leaked");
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
            if(std::abs(sum-1)>1e-12)throw std::runtime_error("response probability mass");
        }
        for(auto& [key,items2]:branches){
            Table next=t;apply(next,v,{Action(key.first),key.second,1});
            visit(next,items2,(v+1)%10,model,pending,steps+1);
        }
    }
    std::array<double,3> run(int model,int arm,const std::array<Range,3>& priors){
        mass.assign(combos.size(),0);payoff.assign(combos.size(),0);
        Table t=x.t;t.deck.fill(-1);t.deck[0]=x.a;t.deck[1]=x.b;t.exactHeroRiver=true;t.logging=false;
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
            if(std::abs(mass[i]-1)>1e-10||!std::isfinite(payoff[i]))throw std::runtime_error("terminal mass conservation");
            for(int p=0;p<3;++p){
                const auto c=priors[p][i];
                if(c.a!=combos[i].a||c.b!=combos[i].b)throw std::runtime_error("range order mismatch");
                ev[p]+=c.weight*payoff[i];
            }
        }
        return ev;
    }
};
static RiverPick solve(const Snapshot& x,bool oracle,bool emit){
    if(x.kind!=1||x.t.street!=3||x.t.live()!=2||x.t.price(0)!=0)throw std::runtime_error("unsupported exact snapshot");
    auto start=Clock::now();
    BoardCache cache(x.t.board);
    auto built=Clock::now();
    if(oracle)cache.verify();
    auto begin=Clock::now();
    std::array<Range,3> priors;for(int p=0;p<3;++p)priors[p]=rangeFor(x,villain(x.t),p,x.t.hist);
    Solver s(x,cache);std::array<std::array<std::array<double,3>,5>,5> ev{};
    for(int model=0;model<5;++model)for(int arm=0;arm<5;++arm)ev[model][arm]=s.run(model,arm,priors);
    int chosen=0;double best=0;
    std::array<double,5> margin{};
    for(int a=1;a<5;++a){
        double lower=std::numeric_limits<double>::infinity();
        for(int m=0;m<5;++m)for(int p=0;p<3;++p)lower=std::min(lower,ev[m][a][p]-ev[m][0][p]);
        margin[a]=lower;
        // Numerical tolerance only, not a learned strategic EV cutoff.
        if(lower>best+1e-10){best=lower;chosen=a;}
    }
    const double ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count()+
        std::chrono::duration<double,std::milli>(built-start).count();
    if(emit)for(int p=0;p<3;++p)for(int m=0;m<5;++m)for(int a=0;a<5;++a)
        std::cout<<x.t.seed<<','<<x.t.hand<<','<<x.ordinal<<','<<p<<','<<m<<','<<a<<','<<std::setprecision(17)<<ev[m][a][p]-ev[m][0][p]<<','<<chosen<<','<<margin[a]<<','<<ms<<','<<s.cost.nodes<<','<<s.cost.heroNodes<<','<<s.cost.responseQueries<<','<<s.cost.stressQueries<<','<<cache.posteriorHits<<','<<cache.posteriorMisses<<'\n';
    return {chosen,best,ms};
}
}
static RiverPick choosePublicRiver(int a,int b,const Board& board,
    const std::array<Player,10>& players,const std::vector<Observation>& history,
    int bb,int dealer,int sb,int bbi,int high,int inc,uint32_t seed,int hand,int ordinal){
    Snapshot x;auto& t=x.t;
    x.a=a;x.b=b;x.kind=1;x.ordinal=ordinal;
    t.board=board;t.p=players;t.hist=history;t.bb=bb;t.dealer=dealer;t.sb=sb;t.bbi=bbi;
    t.high=high;t.inc=inc;t.seed=seed;t.hand=hand;t.street=3;
    t.deck.fill(-1);t.deck[0]=a;t.deck[1]=b;t.logging=false;
    t.expectedChips=0;for(auto q:t.p)t.expectedChips+=q.cash+q.total;
    return ExactRiver::solve(x,false,false);
}
int main(int argc,char** argv){
    HandEvaluator::init();
    if(argc==2){
        std::ifstream stream(argv[1]);if(!stream)throw std::runtime_error("snapshot file missing");
        std::string line;bool first=true;
        while(std::getline(stream,line)){auto x=readSnapshot(line);if(x.kind!=1)continue;ExactRiver::solve(x,first,true);first=false;}
        return 0;
    }
    if(argc!=4||std::string(argv[1])!="tournament")return 2;
    uint32_t seed=2600000000U+uint32_t(std::stoul(argv[2]));
    int version=std::stoi(argv[3]);if(version!=115&&version!=116)return 2;
    Table t(seed,version);t.shadowExactPolicy=version==115;t.applyExactPolicy=version==116;
    auto r=t.run();
    std::cout<<seed<<','<<version<<','<<r.place<<','<<r.hands<<','<<std::setprecision(17)<<r.bb<<','
        <<r.exactEligible<<','<<r.exactSelected<<','<<r.lead<<','<<r.forcedCall<<','<<r.forcedRaise<<','
        <<r.raiseUnavailable<<','<<r.exactMs<<','<<r.maxExactMs<<'\n';
}
