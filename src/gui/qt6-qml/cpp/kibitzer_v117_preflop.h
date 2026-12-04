// Staged V11.7 public-input policy. Not yet connected to Android autoplay.
// Frozen rules and caps are byte-identical to the validated experiment;
// keep the parity gate until the live adapter and V11.6 river path pass QA.
#pragma once
#include <string_view>
#include "kibitzer_preflop_policy.h"
#include "kibitzer_v117_a1_frozen.h"
#include "kibitzer_v117_b4a_frozen.h"
#include "kibitzer_v117_b4a_caps_frozen.h"
namespace KibitzerV117 {
using KibitzerAutoplay::Action;
using KibitzerAutoplay::Decision;
struct PublicPreflop {
    FactorialAB::Public a1;
    B4A::Public b4a;
};
struct Result {
    Decision decision;
    bool a1=false,b4a=false,conflict=false;
};
// Match the validated harness order; inconsistent adapter input must
// fail closed rather than silently choose between overlapping interventions.
inline Result apply(const PublicPreflop& p,const Decision& legacy,const Decision& baseline) {
    const auto a=FactorialAB::choose(p.a1,legacy,baseline,1);
    const bool changed=a.action!=baseline.action||a.amount!=baseline.amount;
    auto b=p.b4a;
    b.baselineFold=baseline.action==Action::Fold;
    const int paid=B4A::raiseAmount(b,B4A::caps);
    if(changed&&paid)return {baseline,false,false,true};
    if(changed)return {a,true,false,false};
    if(paid)return {{Action::Raise,paid,true,"V117-B4a-HU-effective-shove"},false,true,false};
    return {baseline,false,false,false};
}
}
