#!/usr/bin/env python3
"""Reproduce the frozen response counts from the V8 range export."""
import json, sys
from collections import Counter
d=json.load(open(sys.argv[1],encoding="utf-8"))
shoves=Counter(); rivers=Counter()
for h in d["hands"]:
    hist=h.get("settlement",{}).get("publicActionJournal")
    if hist is None: continue
    for a in hist:
        if a["street"]!=3 or a["players"]!=2 or a["committedBefore"]!=0 or a["highestBefore"]<=0: continue
        b=a["highestBefore"]; p=a["potBefore"]-b
        if p<=0 or a["stackBefore"]<b: continue
        k=0 if 3*b<=p else 1 if 2*b<=p else 2
        rivers[k,"n"]+=1
        rivers[k,"continued"]+=a["action"] in (3,4,5,6)
        rivers[k,"raised"]+=a["action"] in (4,5) or (a["action"]==6 and a["paid"]>b)
    for e in h["entries"]:
        a=e.get("autoplay",{});p=a.get("preflopReference",{});s=a.get("strategyP0",{})
        if e["phase"]!="Preflop" or a.get("choice")!="BET/RAISE" or e["amount"]!=a.get("remainingStack") or p.get("facingRaise") or p.get("limpers") or p.get("opponentAllIns"):continue
        bb=p["bigBlind"]; target=p["heroCommitted"]+a["remainingStack"]
        prefix=s["publicOpponentActions"]
        ids={v["seatId"] for v in e["snapshot"]["activeRanges"]};seen=set()
        # Current export's engine journal contains opponent actions only.
        if hist[:len(prefix)]!=prefix:continue
        for x in hist[len(prefix):]:
            if x["street"]!=0:break
            if x["seat"] not in ids or x["seat"] in seen:continue
            if x["highestBefore"]!=target:break
            seen.add(x["seat"]);price=min(x["stackBefore"],max(0,target-x["committedBefore"]))
            if price<=0:continue
            k=0 if price<=2*bb else 1 if price<=5*bb else 2 if price<=10*bb else 3
            shoves[k,"n"]+=1;shoves[k,"continued"]+=x["action"] in (3,4,5,6)
print("Shove:",sorted(shoves.items()))
print("River:",sorted(rivers.items()))
