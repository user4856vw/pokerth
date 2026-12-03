"""B3 discovery grid, never a policy generator."""
import csv,glob,json,math,statistics as st,sys,collections
from pathlib import Path
from kibitzer_v116_factorial_report import stats,emit
D="seed ordinal hand street bb stack committed pot price minraise maxraise opponents allin field role button sb bbi effective_stack aggressions previously_raised action paid family hu_closed river_terminal canraise".split()
MODELS=(0,7,8)
N=12
def plan():
    states={}
    for line in Path("census/public-states.txt").read_text().splitlines():
        a=line.split();k=int(a[1]),int(a[3]);assert k not in states;states[k]=a
    groups=collections.defaultdict(list)
    for row in csv.DictReader(open("census/decisions.csv"),fieldnames=D):
        if (row["street"],row["action"],row["sb"],row["opponents"],row["aggressions"],row["allin"],row["canraise"])!=("0","fold","1","1","0","0","1"):continue
        r={k:v if k in ("action","family") else int(v) for k,v in row.items()}
        a=states[r["seed"],r["ordinal"]]
        if any(int(a[99+9*i+2])!=1 or int(a[99+9*i+3])!=0 for i in range(int(a[98]))):continue
        if r["effective_stack"]>=10*r["bb"]:continue
        groups["HU" if r["field"]==2 else "OOP"].append(r)
    assert {k:len(v) for k,v in groups.items()}=={"HU":60,"OOP":103}
    geoms=[];cases=[];lines=[];ranks="23456789TJQKA"
    for pos in ("HU","OOP"):
        rs=sorted(groups[pos],key=lambda r:(r["effective_stack"]/r["bb"],r["seed"],r["ordinal"]))
        for q in range(3):
            part=rs[q*len(rs)//3:(q+1)*len(rs)//3]
            r=part[len(part)//2];a=states[r["seed"],r["ordinal"]];g=len(geoms)
            mn=r["minraise"];cap=max(mn,r["effective_stack"])
            pot=min(cap,max(mn,r["pot"]+2*r["price"]))
            actions={"limp":r["price"],"minraise":mn}
            if pot!=mn:actions["potraise"]=pot
            if cap not in (mn,pot):actions["effective_shove"]=cap
            geom=dict(id=g,position=pos,tercile=q,population=len(part),depth=r["effective_stack"]/r["bb"],stack_bb=r["stack"]/r["bb"],actions=actions,**r)
            geoms.append(geom);emit("GEOMETRY",geom)
            for hi in range(13):
                for lo in range(hi+1):
                    for suited in ([False] if hi==lo else [True,False]):
                        b=lo+(0 if suited else 13)
                        hand=ranks[hi]+ranks[lo]+("" if hi==lo else "s" if suited else "o")
                        combos=6 if hi==lo else 4 if suited else 12
                        i=len(cases);c=a.copy();c[11:13]=[str(hi),str(b)]
                        cases.append(dict(id=i,geometry=g,hand=hand,combos=combos,actions=actions))
                        lines.append(str(i)+" "+" ".join(c))
    assert len(cases)==1014
    for g in range(6):assert sum(c["combos"] for c in cases if c["geometry"]==g)==1326
    Path("b3-plan.txt").write_text("\n".join(lines)+"\n")
    Path("b3-plan.json").write_text(json.dumps(dict(geometries=geoms,cases=cases),indent=2))
    emit("PLAN",dict(geometries=6,classes=len(cases),draws_per_fold_class=N,max_executions=N*3*sum(len(c["actions"]) for c in cases)))
def report():
    p=json.load(open("b3-plan.json"));cases={r["id"]:r for r in p["cases"]};geoms=p["geometries"]
    cls={};data={}
    for path in glob.glob("grid-*.csv"):
        for row in csv.reader(open(path)):
            i=int(row[1]);c=cases[i]
            if row[0]=="CLASS":
                assert i not in cls and len(row)==7
                a,b=row[2],row[4];paid0,paid1=int(row[3]),int(row[5]);eligible=int(row[6])
                assert a in ("fold","call","check","raise") and b in ("fold","call","check","raise")
                assert eligible==int(a==b=="fold")
                cls[i]=dict(a=a,b=b,paid0=paid0,paid1=paid1,eligible=eligible)
            elif row[0]=="EV":
                j,m=int(row[2]),int(row[3]);a=row[4];paid=int(row[5]);ev=float(row[6]);k=i,j,m,a
                assert k not in data and 0<=j<N and m in MODELS and a in c["actions"] and paid==c["actions"][a] and math.isfinite(ev)
                data[k]=ev
            else:raise ValueError(row)
    assert set(cls)==set(cases)
    assert set(data)=={(i,j,m,a) for i,c in cases.items() if cls[i]["eligible"] for j in range(N) for m in MODELS for a in c["actions"]}
    results=[];best={}
    for i,c in cases.items():
        if not cls[i]["eligible"]:continue
        for a in c["actions"]:
            cohort={m:stats([data[i,j,m,a] for j in range(N)]) for m in MODELS}
            z=dict(id=i,geometry=c["geometry"],hand=c["hand"],combos=c["combos"],action=a,paid=c["actions"][a],cohorts=cohort,min_mean=min(x["mean"] for x in cohort.values()),min_lo3=min(x["lo3"] for x in cohort.values()),worst=min(x["worst"] for x in cohort.values()),negative=sum(x["negative"] for x in cohort.values()))
            results.append(z)
            if i not in best or z["min_mean"]>best[i]["min_mean"]:best[i]=z
    for g in geoms:
        k=g["id"];cs=[c for c in cases.values() if c["geometry"]==k];b=[z for z in best.values() if z["geometry"]==k]
        emit("GRID",dict(geometry=k,position=g["position"],depth=g["depth"],population=g["population"],classes=len(cs),stable_fold=len(b),fold_combos=sum(z["combos"] for z in b),unstable=sum(cls[c["id"]]["a"]!=cls[c["id"]]["b"] or cls[c["id"]]["paid0"]!=cls[c["id"]]["paid1"] for c in cs),positive_classes=sum(z["min_mean"]>0 for z in b),positive_combos=sum(z["combos"] for z in b if z["min_mean"]>0),selected_lo3_positive=sum(z["min_lo3"]>0 for z in b)))
        for a in g["actions"]:
            z=[x for x in results if x["geometry"]==k and x["action"]==a]
            if not z:continue
            emit("ARM",dict(geometry=k,action=a,classes=len(z),positive=sum(x["min_mean"]>0 for x in z),all_lo3_positive=sum(x["min_lo3"]>0 for x in z),worst_draw=min(x["worst"] for x in z),model_weighted_means={m:sum(x["combos"]*x["cohorts"][m]["mean"] for x in z)/sum(x["combos"] for x in z) for m in MODELS}))
        for z in sorted(b,key=lambda x:x["min_mean"],reverse=True)[:6]:
            emit("LEAD",dict(geometry=k,hand=z["hand"],action=z["action"],min_mean=z["min_mean"],min_lo3=z["min_lo3"],worst=z["worst"]))
    emit("COMPLETE",dict(classes=len(cls),stable_folds=len(best),completions=len(best)*N,executions=len(data),state_actions=len(results),positive_classes=sum(z["min_mean"]>0 for z in best.values()),selected_lo3_positive=sum(z["min_lo3"]>0 for z in best.values())))
    Path("b3-classification.json").write_text(json.dumps(cls,indent=2))
    Path("b3-ranked-actions.json").write_text(json.dumps(sorted(results,key=lambda z:z["min_mean"],reverse=True),indent=2))
    print("B3 DISCOVERY ONLY; selected maxima and unadjusted 3SE are not promotion evidence")
if __name__=="__main__":{"plan":plan,"report":report}[sys.argv[1]]()
