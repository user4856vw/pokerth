// Experimental research lookup only; no API capable of changing Decision.
// Source CSV SHA256 f140bd438b49c56fbfb2fd45867a457547a55446cb7cdbe8b7f9d89c23de07af.
// Each cell: floor(1000*min(lo95_sampling)), ceil(1000*max(hi95_sampling))
// across the three profiles. Integer milli-BB preserves conservative rounding.
// Cards indexed A6o,A6s,...,ATo,ATs. Grid restricted to BB/BBmin,
// one opener, all other active players have matched raise, dead SB,
// no future preflop action. No extrapolation or interpolation of EV.
#pragma once
#include "kibitzer_response_v9.h"
namespace KibitzerV10 {
struct ReferenceRow {int openTwiceBB,depth,n;std::array<std::array<int,2>,10> band;};
inline constexpr ReferenceRow callGrid[]={
{5,10,1,{{{-152,126},{47,382},{-163,287},{26,486},{-160,268},{98,530},{-110,427},{188,693},{-25,682},{303,955}}}},
{5,10,3,{{{-708,-427},{-362,320},{-740,-369},{-236,333},{-701,-339},{-153,399},{-496,-44},{-18,527},{-307,196},{291,1047}}}},
{5,10,5,{{{-1036,-740},{-450,294},{-973,-668},{-376,179},{-982,-630},{-399,445},{-878,-504},{-111,621},{-758,-112},{-119,1017}}}},
{5,30,1,{{{-167,168},{95,478},{-148,312},{-17,457},{-151,353},{57,700},{-196,468},{152,806},{-20,830},{373,1203}}}},
{5,30,3,{{{-732,-206},{-123,409},{-718,-351},{-70,591},{-593,-175},{-101,777},{-720,-8},{119,816},{-423,194},{486,1539}}}},
{5,30,5,{{{-1222,-791},{-436,397},{-1009,-650},{-409,407},{-1022,-595},{-256,700},{-966,-526},{-313,484},{-874,-373},{-409,1288}}}},
{5,60,1,{{{-239,168},{107,487},{-138,315},{-50,556},{-151,333},{78,970},{-282,563},{22,976},{-17,919},{290,1433}}}},
{5,60,3,{{{-901,-187},{69,905},{-922,-300},{-47,804},{-906,-350},{-50,1307},{-692,-13},{106,1386},{-455,44},{250,1868}}}},
{5,60,5,{{{-1153,-396},{84,987},{-1077,-141},{-5,1573},{-917,-289},{76,1708},{-1185,-634},{297,1360},{-861,151},{101,2532}}}},
{5,100,1,{{{-239,168},{107,487},{-138,315},{-50,556},{-151,333},{78,970},{-282,563},{22,976},{-17,919},{290,1433}}}},
{5,100,3,{{{-952,34},{-69,1550},{-1136,-337},{-219,1598},{-1025,-430},{-23,1719},{-825,50},{148,2027},{-399,388},{210,1878}}}},
{5,100,5,{{{-1302,249},{545,2295},{-1312,-33},{136,2458},{-969,-160},{307,2636},{-1270,-788},{518,1677},{-1125,-660},{265,3355}}}},
{4,60,1,{{{31,365},{315,626},{114,485},{187,682},{104,500},{291,1021},{-3,688},{245,1026},{213,979},{465,1400}}}},
{4,60,3,{{{-438,153},{8,1165},{-693,-58},{101,1287},{-557,-134},{196,1272},{-495,255},{310,1332},{-159,380},{471,1697}}}},
{4,60,5,{{{-841,91},{558,1305},{-704,144},{329,1683},{-607,-38},{398,2060},{-800,-258},{434,1325},{-594,123},{316,2794}}}}
};
struct CallReference {
    bool valid=false,exactDepth=false;
    int depthLow=0,depthHigh=0;
    double effectiveMin=0,effectiveMax=0,lo=0,hi=0;
};
inline CallReference callReference(int a,int b,int bb,int pot,int committed,int stack,int price,
                        const std::vector<KibitzerV9::Seat>& seats){
    if(!KibitzerBoard::valid(a,b,KibitzerBoard::Board{},0)||bb<=0||committed!=bb||
       price<=0||stack<=price||seats.empty())return {};
    const int high=std::max(a%13,b%13),low=std::min(a%13,b%13);
    if(high!=12||low<4||low>8)return {};
    const int index=2*(low-4)+(a/13==b/13?1:0);
    const long long raise=static_cast<long long>(committed)+price;
    const int open=2*raise==4LL*bb?4:2*raise==5LL*bb?5:0;
    if(!open||2LL*pot!=3LL*bb+2*raise*static_cast<long long>(seats.size()))return {};
    long long hero=static_cast<long long>(stack)+committed,minDepth=hero,maxDepth=0;
    std::set<int> ids;
    for(const auto& q:seats){
        if(q.id==0||!ids.insert(q.id).second||q.committed!=raise||q.stack<=0)return {};
        long long eff=std::min(hero,static_cast<long long>(q.stack)+q.committed);
        minDepth=std::min(minDepth,eff);maxDepth=std::max(maxDepth,eff);
    }
    int floorDepth=0,ceilDepth=std::numeric_limits<int>::max();
    for(const auto& r:callGrid)if(r.openTwiceBB==open&&r.n==static_cast<int>(seats.size())){
        const long long chips=static_cast<long long>(r.depth)*bb;
        if(chips<=minDepth)floorDepth=std::max(floorDepth,r.depth);
        if(chips>=maxDepth)ceilDepth=std::min(ceilDepth,r.depth);
    }
    if(floorDepth==0||ceilDepth==std::numeric_limits<int>::max())return {};
    int lo=std::numeric_limits<int>::max(),hi=std::numeric_limits<int>::min();
    for(const auto& r:callGrid)if(r.openTwiceBB==open&&r.n==static_cast<int>(seats.size())&&
        r.depth>=floorDepth&&r.depth<=ceilDepth){
        lo=std::min(lo,r.band[index][0]);hi=std::max(hi,r.band[index][1]);
    }
    if(lo>hi)return {};
    return {true,floorDepth==ceilDepth,floorDepth,ceilDepth,
        double(minDepth)/bb,double(maxDepth)/bb,lo/1000.0,hi/1000.0};
}
inline const char* referenceVerdict(const CallReference& x){
    if(!x.valid)return "outside-tested-grid";
    if(x.lo>0)return "positive-grid-reference";
    if(x.hi<0)return "negative-grid-reference";
    return "range-sensitive-grid-reference";
}
} // namespace KibitzerV10
