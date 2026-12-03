"""Freeze local validation plan before payoffs. Reuse public census only."""
import csv,hashlib,json,re
from pathlib import Path
from collections import defaultdict,Counter
D="seed ordinal hand street bb stack committed pot price minraise maxraise opponents allin field role button sb bbi effective_stack aggressions previously_raised action paid family hu_closed river_terminal canraise".split()
def key(r):return r["seed"],r["ordinal"]
def h(r):return hashlib.sha256(("AB-local-v1:"+str(key(r))).encode()).hexdigest()
states={}
for line in Path("census/public-states.txt").read_text().splitlines():
    a=line.split();states[int(a[1]),int(a[3])]=a
old=json.load(open("p0/p0-plan.json"))
disc=json.load(open("discovery/selection.json"))
exclude={key(r) for r in old["cases"]}|{key(r) for r in disc["cases"]}
s=Path("src/gui/qt6-qml/cpp/kibitzer_empirical_model.h").read_text()
v=list(map(int,re.findall(r"\d+",re.search(r"equityRank\[13\]\[13\]=\{(.*?)\};",s,re.S).group(1))));assert len(v)==169
plan=[];lines=[];groups=defaultdict(list)
def add(phase,r,a,draws,profiles,synthetic=False):
    i=len(plan)
    plan.append(dict(id=i,phase=phase,draws=draws,profiles=profiles,synthetic=synthetic,**r))
    lines.append(f"{phase} {draws} {profiles} {i} "+" ".join(a))
for row in csv.DictReader(open("census/decisions.csv"),fieldnames=D):
    if row["street"]!="0" or row["action"]!="fold":continue
    r={k:x if k in ("action","family") else int(x) for k,x in row.items()}
    a=states[key(r)];c,d=map(int,a[11:13]);lo,hi=sorted((c%13,d%13))
    r["rank"]=v[13*lo+hi] if c//13==d//13 else v[13*hi+lo]
    ranks="23456789TJQKA";r["handclass"]=ranks[hi]+ranks[lo]+("" if lo==hi else "s" if c//13==d//13 else "o")
    premium=lo==hi and hi in (10,11) or hi==12 and lo==11
    if premium and r["aggressions"]==1 and not r["allin"] and not r["previously_raised"] and r["stack"]+r["committed"]>10*r["bb"] and r["price"]<=r["stack"]//4 and r["price"]>r["stack"]//5 and r["price"]+2*max(r["bb"],r["price"]+r["committed"])>r["stack"]//2 and 0<r["minraise"]<=r["stack"]//2:
        add("A",r,a,96,3)
    if r["sb"] and r["opponents"]==1 and not r["aggressions"] and not r["allin"] and r["canraise"]:
        if all(int(a[99+9*i+2])==1 and int(a[99+9*i+3])==0 for i in range(int(a[98]))):
            dep=r["effective_stack"]/r["bb"];depth="0-10" if dep<10 else "10-20" if dep<20 else "20+"
            groups[depth].append(r)
assert sum(map(len,groups.values()))==288
assert len(plan)==3,plan
# Construct nearby counterfactual public geometries from the known KK root.
# Keep total chips constant, update public raiser ledger and journal. These
# deliberately constructed states are not empirical-frequency observations.
base=next(r for r in plan if r["handclass"]=="KK")
root=states[key(base)]
assert list(map(int,root[1:11]))==[2600700045,34,48,0,320,3,4,5,960,640]
for hand,c,d,stack,price in (("QQ",10,23,4216,960),("AKs",12,11,4216,960),
    ("AKo",12,24,4216,960),("KK",11,24,3840,800),("KK",11,24,4800,1120)):
    a=root.copy();a[11:13]=map(str,(c,d));a[9:11]=map(str,(price,price-320))
    delta=stack-4216;a[18]=str(stack)
    a[18+8*7]=str(int(a[18+8*7])-delta)
    change=price-960;v6=18+8*6
    a[v6]=str(int(a[v6])-change);a[v6+1]=a[v6+2]=a[v6+4]=str(price)
    a[99+3]=str(price)
    for k in range(1,4):
        off=99+9*k;seat=int(a[off]);a[off+4]=str(480+price);a[off+5]=str(price)
        a[off+7]=a[18+8*seat];a[18+8*seat+4]=str(price)
    r={k:v for k,v in base.items() if k not in ("id","phase","draws","profiles","synthetic")}
    r.update(handclass=hand,stack=stack,price=price,minraise=2*price-320,pot=480+price)
    add("A",r,a,96,3,True)
strata=[]
for depth,rs in sorted(groups.items()):
    rs.sort(key=lambda r:(r["rank"],h(r)));n=len(rs)
    for q in range(3):
        part=rs[q*n//3:(q+1)*n//3]
        available=sorted([r for r in part if key(r) not in exclude],key=h)
        chosen=available[:6];label=depth+"/"+str(q)
        strata.append(dict(stratum=label,population=len(part),available=len(available),sample=len(chosen)))
        for r in chosen:
            r=dict(r,stratum=label,population=len(part),sample=len(chosen))
            add("B",r,states[key(r)],108,1)
assert len({key(r) for r in plan if not r["synthetic"]})==sum(not r["synthetic"] for r in plan)
assert all(r["sample"]==6 for r in strata)
Path("local-plan.txt").write_text("\n".join(lines)+"\n")
Path("local-plan.json").write_text(json.dumps(dict(cases=plan,strata=strata),indent=2))
print("PLAN",json.dumps(dict(cases=len(plan),phase=dict(Counter(r["phase"] for r in plan)),draws=sum(r["draws"]*r["profiles"] for r in plan))))
