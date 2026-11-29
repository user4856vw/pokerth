#!/usr/bin/env python3
"""Read one JSON export. No hidden cards; flags are review candidates.
Use one non-overlapping export per invocation to avoid duplicated hands.
"""
import argparse
import collections
import json
from pathlib import Path

def audit(data):
    flags=[]; coverage=collections.Counter()
    for hand in data.get("hands",[]):
        for i,e in enumerate(hand.get("entries",[])):
            a=e.get("autoplay",{});s=a.get("strategyP0",{})
            v=s.get("empiricalV8",{});p=v.get("probe",{})
            if not a:continue
            coverage["decisions"]+=1
            if p.get("valid"):coverage["valid_probe"]+=1
            if v.get("valid"):coverage["valid_empirical"]+=1
            def flag(kind,detail):
                flags.append(dict(kind=kind,session=hand.get("session"),hand=hand.get("hand"),
                    completedAt=hand.get("completedAt"),entry=i,phase=e.get("phase"),
                    cards=e.get("cards"),amount=e.get("amount"),price=e.get("price"),
                    pot=e.get("pot"),reason=a.get("reason"),detail=detail))
            if e.get("action")=="BET/RAISE" and p.get("valid") and p.get("deltaHigh") is not None and p["deltaHigh"]<0:
                flag("negative-probe-bet",{"lo":p.get("deltaLow"),"hi":p["deltaHigh"]})
            vh=s.get("valueHeavy",{})
            if (e.get("phase")=="River" and e.get("action")=="FOLD" and v.get("valid")
                and e.get("snapshot",{}).get("opponents")==1 and vh.get("valid")
                and vh.get("equity") is not None and s.get("required") is not None
                and vh["equity"]>s["required"] and v.get("topTail",{}).get("globalEquity")==0):
                flag("zero-tail-model-conflict",{"required":s["required"],"valueHeavy":vh["equity"],
                     "power":v.get("power",{}).get("globalEquity"),"tail":0})
            if e.get("phase")=="Preflop" and e.get("action")=="FOLD" and a.get("reason") in (
                "preflop-raise-fold-outside-range","preflop-limp-no-random-multiway-equity"):
                # A candidate for review, not evidence that a call is +EV.
                flag("legacy-preflop-fold-review",{"required":e.get("required"),
                      "uniformEquity":e.get("equity")})
    finishes=collections.Counter(t.get("place") for t in data.get("tournaments",[])
                                if isinstance(t.get("place"),int) and t["place"]>0)
    return dict(coverage=dict(coverage),flags=flags,completedPlaces=dict(finishes),
                lowFinishCount=sum(finishes[p] for p in (8,9,10)))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("export",type=Path);args=p.parse_args()
    print(json.dumps(audit(json.loads(args.export.read_text(encoding="utf-8"))),indent=2,ensure_ascii=False))
