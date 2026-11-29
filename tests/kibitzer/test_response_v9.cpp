#include "kibitzer_response_v9.h"
#include <cassert>
#include <iostream>
#include <tuple>
#include <string>
using namespace KibitzerV9;
static constexpr int N=20000; // worst-case equity SE <=0.354 percentage points
static constexpr uint32_t Seed=20261129;
static ShoveInput firstIn(int a,int b,int depth,int count){
    ShoveInput s{a,b,100,150,0,depth*100,{},{}};
    for(int i=0;i<count;++i)s.opponents.push_back({i+1,i==0?50:i==1?100:0,
        depth*100-(i==0?50:i==1?100:0)});
    return s;
}
int main(){
    assert(shoveCounts[0].continued==11&&shoveCounts[2].observations==58);
    assert(shoveBucket(200,100)==0&&shoveBucket(201,100)==1&&shoveBucket(501,100)==2);
    assert(shoveBucket(1001,100)==-1);
    for(auto shape:{Shape::Power,Shape::TopTail})for(double q:{.10,.20,.55}){
        double sum=0;
        for(int a=0;a<51;++a)for(int b=a+1;b<52;++b)sum+=continueProbability(a,b,q,shape);
        assert(std::abs(sum/1326-q)<1e-10);
    }
    // Side-pot arithmetic and return of unmatched excess: hero 1000,
    // short 250, deep 1000. All fold -> original pot. Hero wins side only.
    ShoveInput s{9,22,100,150,0,1000,{{1,50,200},{2,100,900}},{}};
    assert(valid(s));
    assert(shovePayoff(s,{false,false},10,{0,0})==150);
    assert(shovePayoff(s,{true,false},10,{9,0})==350);
    assert(shovePayoff(s,{true,true},10,{11,9})==500);
    assert(shovePayoff(s,{true,true},10,{11,12})==-1000);
    assert(shovePayoff(s,{true,true},10,{9,9})==1250);
    auto invalid=s;invalid.pot++;assert(!assessShove(invalid,N,Seed).valid);
    invalid=s;invalid.folded={1};assert(!assessShove(invalid,N,Seed).valid);
    // Exact wheel and comparison to a six-high straight. No wheel-specific
    // policy exceptions; simulations use the engine's full evaluator.
    Board wheel{{1,15,29,44,23}}; // 3d 4h 5s 7c Qh? last card is Qh
    assert(KibitzerBoard::category(KibitzerBoard::value(12,0,wheel,5))==4);
    assert(KibitzerBoard::value(12,0,wheel,5)<KibitzerBoard::value(4,17,wheel,5));
    assert(KibitzerEmpirical::preflopRank(12,0)>KibitzerEmpirical::preflopRank(12,13));
    // Independent controlled stress: explicit fourbet ranges from JJ-KJ
    // investigation; closed 20/40/80/120 BB calls, hero sunk 8 BB.
    for(auto [name,a,b]:{std::tuple<const char*,int,int>{"JJ",9,22},{"TT",8,21},
         {"KJs",11,9},{"KJo",11,22},{"AQs",12,10},{"A2s",12,0},
         {"A2o",12,13},{"A5s",12,3}}){
        for(int depth:{20,40,80,120}){
            auto x=fourBetCall(a,b,(depth+8)*100,(depth-8)*100,N,Seed);
            assert(x.valid);
            std::cout<<name<<" fourbet "<<depth<<" BB: "<<x.lo/100<<" to "<<x.hi/100<<" BB\n";
            if(std::string(name)=="JJ"&&depth==20)assert(x.lo>0);
            if(std::string(name)=="KJo"&&depth==80)assert(x.hi<0);
        }
    }
    // Research matrix: different players remaining, effective stacks and
    // suited/offsuit wheel and connected cards. Print model sensitivity;
    // do not hardcode old reported EVs for different ranges.
    for(auto [name,a,b]:{std::tuple<const char*,int,int>{"JJ",9,22},{"TT",8,21},
        {"KJs",11,9},{"KJo",11,22},{"A2s",12,0},{"A2o",12,13},
        {"A5s",12,3},{"T9s",8,7},{"A9s",12,7}}){
        for(int n:{2,5,9})for(int depth:{5,10}){
            const auto x=assessShove(firstIn(a,b,depth,n),N,Seed);
            assert(x.valid);
            std::cout<<name<<" shove "<<depth<<"BB "<<n<<" opponents: "<<x.lo/100<<" to "<<x.hi/100<<" BB\n";
        }
    }
    // Controlled opening/threebet strength stress: the exact previous
    // hand lists were not stored, so reproduce the stated widths with the
    // independent equity ranking, not old conversation numbers.
    for(auto [name,a,b]:{std::tuple<const char*,int,int>{"QQ",10,23},{"JJ",9,22},
        {"TT",8,21},{"AQs",12,10},{"AQo",12,23},{"AJs",12,9},{"AJo",12,22},
        {"KQs",11,10},{"KQo",11,23},{"KJs",11,9},{"KJo",11,22},
        {"QJs",10,9},{"QJo",10,22},{"A2s",12,0},{"A2o",12,13},
        {"A3s",12,1},{"A4s",12,2},{"A5s",12,3}}){
        for(int width:{258,94})for(int count:{1,2,3}){
            Board b0{};auto range=KibitzerOpponent::uniform(a,b,b0,0);
            for(auto& c:range)c.weight=continueProbability(c.a,c.b,width/1326.0,Shape::TopTail);
            assert(KibitzerOpponent::normalize(range));
            const auto e=KibitzerOpponent::monteCarlo(a,b,b0,0,
                std::vector<Range>(static_cast<size_t>(count),range),N,Seed);
            assert(e.valid);
            std::cout<<name<<" reference "<<width<<"/1326 "<<count<<" opponents equity "<<e.equity
                     <<" SE "<<e.standardError<<"\n";
        }
    }
    // Five real V8 shove snapshots. Public seat stacks at response time
    // reconstructed from the complete journal; no actual outcomes used.
    const ShoveInput t9short{34,7,1280,1920,0,3950,{{6,640,16228},{9,1280,27902}},{}};
    const ShoveInput a9{51,46,640,960,0,6110,{{3,0,8099},{4,320,14513},{5,640,398}},{}};
    const ShoveInput t9suited{46,47,640,960,0,4720,{{1,320,5305},{2,640,3656}},{}};
    const ShoveInput hu{46,34,5120,7680,2560,35875,{{8,5120,6445}},{}};
    const ShoveInput marginal{8,7,640,960,0,5252,{{1,0,3930},{2,320,5005},{3,640,6112}},{}};
    for(const auto& input:{t9short,a9,t9suited,hu,marginal}){
        auto x=assessShove(input,N,Seed);assert(x.valid);
        std::cout<<"historical shove "<<input.a<<","<<input.b<<" EV "<<x.lo/input.bb<<" to "<<x.hi/input.bb<<" BB\n";
    }
    auto h=assessShove(hu,N,Seed);assert(h.lo>0);
    Decision shove{Action::Raise,hu.stack,true,"old"};
    assert(applyShove(shove,h,hu.a,hu.b).action==Action::Raise);
    ShoveAssessment neg;neg.valid=true;neg.lo=-100;neg.hi=-10;
    assert(applyShove(shove,neg,8,7).action==Action::Fold);
    assert(applyShove(shove,neg,12,25).action==Action::Raise);
    neg.lo=-100;neg.hi=40;
    assert(applyShove(shove,neg,8,7).action==Action::Fold);
    neg.hi=140;
    assert(applyShove(shove,neg,8,7).action==Action::Raise);
    auto kjEarly=assessShove(firstIn(11,22,10,9),N,Seed);
    assert(applyShove({Action::Raise,1000,true,"old"},kjEarly,11,22).action==Action::Fold);
    auto kjLate=assessShove(firstIn(11,22,10,2),N,Seed);
    assert(applyShove({Action::Raise,1000,true,"old"},kjLate,11,22).action==Action::Raise);
    // Terminal river candidates: exact, response uncertainty and re-raise
    // stress; synthetic positive/negative policy branch tests.
    Board river{{28,48,18,11,0}};
    auto small=riverProbe(37,35,river,1,{},100,3000,1000);
    auto half=riverProbe(37,35,river,1,{},100,3000,1500);
    assert(small.valid&&half.valid&&half.lo>0&&small.lo<0);
    assert(applyRiver({Action::Check,0,true,"old"},small,half).amount==1500);
    std::cout<<"KJs two-pair river probe: third "<<small.lo<<".."<<small.hi<<" half "<<half.lo<<".."<<half.hi<<"\n";
    Decision check{Action::Check,0,true,"old"};
    assert(applyRiver(check,{true,100,10,20},{true,150,5,30}).amount==100);
    assert(applyRiver(check,{true,100,-1,20},{true,150,-5,30}).action==Action::Check);
    // River nuts: no automatic betting when conservative uncertainty
    // prevents a demonstrated improvement. Tests exercise both paths.
    assert(applyRiver(check,{},{}).action==Action::Check);
    std::cout<<"V9 response, wheel, historical and simulation regressions passed\n";
}
