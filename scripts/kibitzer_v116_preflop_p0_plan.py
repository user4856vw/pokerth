"""Freeze selected-action replication plus separate systematic steal sample."""
import csv,hashlib,json,re
from pathlib import Path
from collections import defaultdict,Counter
D="seed ordinal hand street bb stack committed pot price minraise maxraise opponents allin field role button sb bbi effective_stack aggressions previously_raised action paid family hu_closed river_terminal canraise".split()
def hashkey(r):
    return hashlib.sha256(("p0-steal-v1:"+str((r["seed"],r["ordinal"]))).encode()).hexdigest()
def key(r):return r["seed"],r["ordinal"]
def actions(r,shove=False):
    a={"call":r["price"]}
    if r["canraise"]:
        a["minraise"]=r["minraise"]
        pot=min(r["stack"],max(r["minraise"],r["pot"]+2*r["price"]))
        if pot!=r["minraise"]:a["potraise"]=pot
        if shove and r["stack"] not in [v for k,v in a.items() if k!="call"]:a["shove"]=r["stack"]
    return a
def main():
    old=json.load(open("discovery/selection.json"))
    ranks=json.load(open("discovery/ranked-cases.json"))
    oldkeys={key(r) for r in old["cases"]}
    byid={r["case"]:r for r in old["cases"]}
    best={}
    for r in ranks:
        if r["min_mean"]>0 and r["case"] not in best:best[r["case"]]=r
    assert len(best)==26 and 67 in best
    states={}
    for line in Path("census/public-states.txt").read_text().splitlines():
        a=line.split();k=int(a[1]),int(a[3]);assert k not in states;states[k]=line
    planned=[]; lines=[]
    def add(r,phase,draws,profiles,acts,**extra):
        i=len(planned);z=dict(r);z.update(extra);z.update(id=i,phase=phase,draws=draws,profiles=profiles,actions=acts)
        planned.append(z);lines.append(f"{phase} {draws} {profiles} {'+'.join(acts)} {i} {states[key(r)]}")
    for i,lead in sorted(best.items()):
        r=byid[i]
        if i==67:
            assert r["handclass"]=="KK" and r["price"]==960 and r["stack"]==4216
            add(r,"KK",288,3,actions(r,True),discovery=lead)
        else:
            a=actions(r);label=lead["action"]
            add(r,"replicate",96,3,{label:a[label]},discovery=lead)
    table=Path("src/gui/qt6-qml/cpp/kibitzer_empirical_model.h").read_text()
    m=re.search(r"equityRank\[13\]\[13\]=\{(.*?)\};",table,re.S)
    v=list(map(int,re.findall(r"\d+",m.group(1))));assert len(v)==169
    groups=defaultdict(list);counts=Counter()
    for row in csv.DictReader(open("census/decisions.csv"),fieldnames=D):
        if row["street"]!="0" or row["action"]!="fold" or row["aggressions"]!="0":continue
        r={k:x if k in ("action","family") else int(x) for k,x in row.items()}
        pos="SB" if r["sb"] else "BTN" if r["button"] else ""
        if not pos or r["opponents"]!=(1 if pos=="SB" else 2):continue
        s=states[key(r)].split();n=int(s[98])
        if any(int(s[99+9*i+2])!=1 for i in range(n)):continue
        if r["allin"] or not r["canraise"]:continue
        counts[pos]+=1
        a,b=map(int,s[11:13]);lo,hi=sorted((a%13,b%13))
        r["rank"]=v[13*lo+hi] if a//13==b//13 else v[13*hi+lo]
        names="23456789TJQKA";r["handclass"]=names[hi]+names[lo]+("" if lo==hi else "s" if a//13==b//13 else "o")
        dep=r["effective_stack"]/r["bb"];depth="0-10" if dep<10 else "10-20" if dep<20 else "20+"
        groups[pos,depth].append(r)
    assert sum(counts.values())==597,counts
    strata=[]
    for g,rs in sorted(groups.items()):
        rs.sort(key=lambda r:(r["rank"],hashkey(r)));n=len(rs)
        for q in range(3):
            part=rs[q*n//3:(q+1)*n//3]
            # Hold out ALL 84 discovery snapshots, not just winners.
            eligible=sorted([r for r in part if key(r) not in oldkeys],key=hashkey)
            chosen=eligible[:3];label="/".join((*g,str(q)))
            strata.append(dict(stratum=label,population=len(part),available=len(eligible),sample=len(chosen)))
            for r in chosen:
                add(r,"steal",72,1,actions(r,r["stack"]<=10*r["bb"]),
                    stratum=label,population=len(part),available=len(eligible),sample=len(chosen))
    assert len({key(r) for r in planned})==len(planned)
    Path("p0-plan.txt").write_text("\n".join(lines)+"\n")
    Path("p0-plan.json").write_text(json.dumps(dict(cases=planned,strata=strata,steal_population=dict(counts)),indent=2))
    print("PLAN",json.dumps(dict(cases=len(planned),phase=dict(Counter(r["phase"] for r in planned)),
         steals=dict(counts),deals=sum(r["draws"]*r["profiles"] for r in planned),
         action_executions=sum(r["draws"]*r["profiles"]*len(r["actions"]) for r in planned))))
if __name__=="__main__":main()
