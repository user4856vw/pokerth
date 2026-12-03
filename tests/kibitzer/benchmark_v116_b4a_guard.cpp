// Independent integer boundary and public-input guard tests.
#include "kibitzer_b4a_hu_shove.h"
#include "b4a_caps_generated.h"
#include <iostream>
#include <limits>
#include <stdexcept>
using B4A::Public;
static void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int main(){
    std::array<int,169> counts{};
    for(int a=0;a<52;++a)for(int b=a+1;b<52;++b){
        int i=B4A::handClass(a,b);check(i>=0&&i<169,"class range");
        check(i==B4A::handClass(b,a),"card order");
        ++counts[i];
        for(int p=0;p<4;++p)for(int q=0;q<4;++q)if((a/13==b/13)==(p==q)){
            int aa=a%13+13*p,bb=b%13+13*q;
            if(aa!=bb)check(i==B4A::handClass(aa,bb),"suit invariance");
        }
    }
    for(int hi=0;hi<13;++hi)for(int lo=0;lo<=hi;++lo){
        if(hi==lo)check(counts[hi*hi+2*hi]==6,"pair coverage");
        else {check(counts[hi*hi+2*lo]==4,"suited coverage");check(counts[hi*hi+2*lo+1]==12,"offsuit coverage");}
    }
    check(B4A::handClass(-1,1)<0&&B4A::handClass(52,1)<0&&B4A::handClass(1,1)<0,"invalid cards");
    int n=0,accepted=0;
    for(int hi=0;hi<13;++hi)for(int lo=0;lo<=hi;++lo)for(bool suited:{false,true}){
        if(hi==lo&&suited)continue;
        int a=hi,b=lo+(suited?0:13),cap=B4A::caps[B4A::handClass(a,b)];
        check(cap==0||(cap>=4&&cap<=80),"cap range");
        for(int bb:{2,4,6,10,20,100,640,5120,100000000}){
            const int64_t edge=int64_t(cap)*bb/8;
            for(int64_t S:{int64_t(bb/2),int64_t(bb/2+1),std::max<int64_t>(1,edge-1),std::max<int64_t>(1,edge),std::max<int64_t>(1,edge+1),int64_t(10)*bb+1}){
                if(S>std::numeric_limits<int>::max()-2LL*bb)continue;
                for(bool heroShort:{false,true}){
                    int hc=heroShort?int(S):int(S+bb),vc=heroShort?int(S+bb):int(S-bb/2);
                    if(vc<=0||hc<=0)continue;
                    Public x{a,b,bb,bb+bb/2,bb/2,bb,hc,vc,std::min(hc,bb/2),std::min(hc,3*bb/2),hc,2,2,0,0,true,true,false,false,true};
                    int expected=(cap>=4&&S>bb/2&&8*S<=int64_t(cap)*bb)?int(std::max<int64_t>(S,x.minRaise)):0;
                    check(B4A::raiseAmount(x,B4A::caps)==expected,"stack boundary");
                    ++n;
                    if(expected){
                        ++accepted;
                        // Independent ledger identities: exact matching at
                        // showdown, no odd chip, excess refunded.
                        int64_t V=S-bb/2,called=int64_t(x.pot)+S+V;
                        check(V>0&&V<=vc&&expected<=hc&&called%2==0,"effective payment");
                        check(called-S==S+bb&&called/2-S==bb/2,"call payoff");
                        check(expected>=S&&expected>=x.minRaise,"raise legality");
                    }
                    auto y=x;y.baselineFold=false;check(!B4A::raiseAmount(y,B4A::caps),"baseline");
                    y=x;y.tablePlayers=3;check(!B4A::raiseAmount(y,B4A::caps),"OOP");
                    y=x;y.livePlayers=3;check(!B4A::raiseAmount(y,B4A::caps),"live");
                    y=x;y.priorActions=1;check(!B4A::raiseAmount(y,B4A::caps),"prior action");
                    y=x;y.street=1;check(!B4A::raiseAmount(y,B4A::caps),"street");
                    y=x;y.heroSB=false;check(!B4A::raiseAmount(y,B4A::caps),"position");
                    y=x;y.onlyBB=false;check(!B4A::raiseAmount(y,B4A::caps),"opponent");
                    y=x;y.heroRaised=true;check(!B4A::raiseAmount(y,B4A::caps),"raise");
                    y=x;y.opponentAllIn=true;check(!B4A::raiseAmount(y,B4A::caps),"allin");
                    y=x;y.bb|=1;check(!B4A::raiseAmount(y,B4A::caps),"odd BB");
                    y=x;y.pot++;check(!B4A::raiseAmount(y,B4A::caps),"dead money");
                    y=x;y.heroSet++;check(!B4A::raiseAmount(y,B4A::caps),"short SB");
                    y=x;y.bbSet--;check(!B4A::raiseAmount(y,B4A::caps),"short BB");
                    y=x;y.minRaise=0;check(!B4A::raiseAmount(y,B4A::caps),"no raise");
                    y=x;y.maxRaise=x.minRaise-1;check(!B4A::raiseAmount(y,B4A::caps),"illegal max");
                }
            }
        }
    }
    check(accepted>0,"empty table");
    std::cout<<"B4A GUARD PASS "<<n<<" boundary fixtures; "<<accepted<<" accepted; 1326 card pairs\n";
}
