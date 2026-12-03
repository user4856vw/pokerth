"""B3a: simultaneous model-conditional shove bound; independent HU replay."""
import csv,glob,json,math,statistics as st,sys,collections
from pathlib import Path
from kibitzer_v116_factorial_report import stats,emit
from kibitzer_v116_b3_report import D,MODELS
N=192; B=8; K=32
def plan():
    original=json.load(open("original/b3-plan.json"))
    assert len(original["cases"])==1014 and len(original["geometries"])==6
    states={}
    for line in Path("census/public-states.txt").read_text().splitlines():
        a=line.split();k=int(a[1]),int(a[3]);assert k not in states;states[k]=a
    pool=[]
    for row in csv.DictReader(open("census/decisions.csv"),fieldnames=D):
        if (row["street"],row["action"],row["sb"],row["opponents"],row["aggressions"],row["allin"],row["canraise"],row["field"])!=("0","fold","1","1","0","0","1","2"):continue
        r={k:v if k in ("action","family") else int(v) for k,v in row.items()}
        a=states[r["seed"],r["ordinal"]]
        if any(int(a[99+9*i+2])!=1 or int(a[99+9*i+3])!=0 for i in range(int(a[98]))):continue
        if r["effective_stack"]>=10*r["bb"]:continue
        pool.append(r)
    assert len(pool)==60
    pool.sort(key=lambda r:(r["effective_stack"]/r["bb"],r["seed"],r["ordinal"]))
    excluded={(r["seed"],r["ordinal"]) for r in original["geometries"]}
    geoms=[];cases=[];lines=[]
    for q in range(3):
        part=pool[20*q:20*(q+1)]
        available=[r for r in part if (r["seed"],r["ordinal"]) not in excluded]
        assert len(available)==19
        # Observed geometry quantiles, fixed before EV. Two per depth group.
        for r in (available[4],available[14]):
            g=len(geoms);a=states[r["seed"],r["ordinal"]]
            geom=dict(r,id=g,depth=r["effective_stack"]/r["bb"],position="HU",tercile=q,holdout=True)
            geoms.append(geom);emit("GEOMETRY",geom)
            for hi in range(13):
                for lo in range(hi+1):
                    for suited in ([False] if hi==lo else [True,False]):
                        b=lo+(0 if suited else 13);ranks="23456789TJQKA"
                        hand=ranks[hi]+ranks[lo]+("" if hi==lo else "s" if suited else "o")
                        combos=6 if hi==lo else 4 if suited else 12
                        i=len(cases);c=a.copy();c[11:13]=[str(hi),str(b)]
                        cases.append(dict(id=i,geometry=g,hand=hand,combos=combos))
                        lines.append(str(i)+" "+" ".join(c))
    assert len(cases)==1014 and len({(g["seed"],g["ordinal"]) for g in geoms})==6
    assert not any((g["seed"],g["ordinal"]) in excluded for g in geoms)
    Path("minraise-plan.txt").write_text("\n".join(lines)+"\n")
    Path("minraise-plan.json").write_text(json.dumps(dict(geometries=geoms,cases=cases),indent=2))
    emit("PLAN",dict(shove_classes=169,shove_geometries=6,holdings=1225,blocks=B,boards_per_block=K,
         showdown_evaluations=169*1225*B*K,replication_geometries=6,replication_cases=72,replication_completions=72*N,
         replication_executions=72*N*3))
def assess():
    original=json.load(open("original/b3-plan.json"));cases={r["id"]:r for r in original["cases"]};geoms=original["geometries"]
    rows={}
    for path in glob.glob("shove-*.csv"):
        for a in csv.reader(open(path)):
            assert a[0]=="SHOVE" and len(a)==13,a
            i,eligible,S,V,P,n=map(int,a[1:7]);mean,rad,lo,plugin,call=map(float,a[7:12]);adverse=int(a[12])
            c=cases[i];g=geoms[c["geometry"]];bb=g["bb"]
            assert i not in rows and eligible in (0,1) and n==1225*B and P==g["pot"]
            assert S==g["effective_stack"] and V==S-bb+g["committed"] and 0<=adverse<=1225
            assert all(math.isfinite(x) for x in (mean,rad,lo,plugin,call))
            assert abs(rad-(S+P)/bb*math.sqrt(math.log(1014/.01)/(2*n)))<1e-10
            assert abs(lo-(mean-rad))<1e-10 and mean<=plugin+1e-10 and plugin<=call+1e-10
            assert -S/bb-1e-10<=mean<=P/bb+1e-10
            rows[i]=dict(**c,eligible=bool(eligible),S=S,V=V,P=P,n=n,mean=mean,radius=rad,lower99=lo,
                plugin=plugin,always_call=call,adverse_holdings=adverse)
    assert set(rows)==set(cases)
    classification=json.load(open("original/b3-classification.json"))
    assert all(r["eligible"]==bool(classification[str(i)]["eligible"]) for i,r in rows.items())
    for g in geoms:
        z=[r for r in rows.values() if r["geometry"]==g["id"] and r["eligible"]]
        positive=[r for r in z if r["lower99"]>0]
        emit("SHOVE_GEOMETRY",dict(geometry=g["id"],position=g["position"],depth=g["effective_stack"]/g["bb"],
            folds=len(z),fold_combos=sum(r["combos"] for r in z),positive_plugin=sum(r["plugin"]>0 for r in z),
            positive_lower99=len(positive),positive_combos=sum(r["combos"] for r in positive),
            worst_lower=min(r["lower99"] for r in z),best_lower=max(r["lower99"] for r in z),
            worst_model_mean=sum(r["combos"]*r["plugin"] for r in z)/sum(r["combos"] for r in z)))
        for r in sorted(positive,key=lambda x:x["lower99"],reverse=True)[:12]:
            emit("SHOVE_LEAD",dict(geometry=g["id"],position=g["position"],hand=r["hand"],lower99=r["lower99"],plugin=r["plugin"],always_call=r["always_call"]))
    emit("SHOVE_COMPLETE",dict(classes=len(rows),stable_folds=sum(r["eligible"] for r in rows.values()),
        lower99_positive_folds=sum(r["eligible"] and r["lower99"]>0 for r in rows.values()),
        HU_lower99_positive_folds=sum(r["eligible"] and r["lower99"]>0 and geoms[r["geometry"]]["position"]=="HU" for r in rows.values()),
        OOP_lower99_positive_folds=sum(r["eligible"] and r["lower99"]>0 and geoms[r["geometry"]]["position"]=="OOP" for r in rows.values())))
    Path("shove-bounds.json").write_text(json.dumps(list(rows.values()),indent=2))
    p=json.load(open("minraise-plan.json"));cases={r["id"]:r for r in p["cases"]};g2=p["geometries"]
    cls={};selected={};d={}
    for path in glob.glob("minraise-*.csv"):
        for a in csv.reader(open(path)):
            i=int(a[1]);c=cases[i]
            if a[0]=="CLASS":
                assert len(a)==3 and i not in cls and a[2] in ("0","1");cls[i]=int(a[2])
            elif a[0]=="SELECT":
                assert len(a)==5 and i not in selected
                q,Nq,n=map(int,a[2:]);assert 0<=q<3 and n==4 and Nq>=n
                selected[i]=(q,Nq,n)
            elif a[0]=="REPLAY":
                assert len(a)==6
                j,m,paid=map(int,a[2:5]);ev=float(a[5]);k=i,j,m
                assert k not in d and 0<=j<N and m in MODELS and paid==g2[c["geometry"]]["minraise"] and math.isfinite(ev)
                d[k]=ev
            else:raise ValueError(a)
    assert set(cls)==set(cases) and len(selected)==72 and all(cls[i] for i in selected)
    assert set(d)=={(i,j,m) for i in selected for j in range(N) for m in MODELS}
    # Independent membership check of hand rank strata.
    import re
    source=Path("src/gui/qt6-qml/cpp/kibitzer_empirical_model.h").read_text()
    v=list(map(int,re.findall(r"\d+",re.search(r"equityRank\[13\]\[13\]=\{(.*?)\};",source,re.S).group(1))));assert len(v)==169
    ranks="23456789TJQKA"
    def rank(i):
        h=cases[i]["hand"];hi,lo=map(ranks.index,h[:2]);return v[13*lo+hi] if h.endswith("s") else v[13*hi+lo]
    results=[]
    for i,(q,Nq,n) in selected.items():
        cohort={m:stats([d[i,j,m] for j in range(N)]) for m in MODELS}
        results.append(dict(**cases[i],tercile=q,stratum_classes=Nq,sample=n,cohorts=cohort,min_mean=min(x["mean"] for x in cohort.values()),
            min_lo3=min(x["lo3"] for x in cohort.values()),worst=min(x["worst"] for x in cohort.values())))
    for g in g2:
        i=g["id"];eligible=sorted((c for c in cls if cls[c] and cases[c]["geometry"]==i),key=lambda c:(rank(c),c))
        z=[r for r in results if r["geometry"]==i];assert len(z)==12
        for q in range(3):
            part=eligible[q*len(eligible)//3:(q+1)*len(eligible)//3]
            a=[r for r in z if r["tercile"]==q]
            assert len(a)==4 and all(r["id"] in part and r["stratum_classes"]==len(part) for r in a)
            emit("MIN_STRATUM",dict(geometry=i,depth=g["depth"],tercile=q,classes=len(part),selected=4,
                model_means={m:st.mean([r["cohorts"][m]["mean"] for r in a]) for m in MODELS},
                positive_states=sum(r["min_mean"]>0 for r in a)))
        # Design-weighted estimate of class-combination mean using known
        # total fold combos and equal class sampling within rank strata.
        # Estimate may be noisy; not a confidence interval or frequency.
        total=sum(cases[c]["combos"] for c in eligible)
        means={m:sum(r["stratum_classes"]/r["sample"]*r["combos"]*r["cohorts"][m]["mean"] for r in z)/total for m in MODELS}
        emit("MIN_GEOMETRY",dict(geometry=i,depth=g["depth"],fold_classes=len(eligible),sample=12,fold_combos=total,
            model_weighted_means=means,min_mean=min(means.values()),positive_states=sum(r["min_mean"]>0 for r in z),
            all_lo3_positive=sum(r["min_lo3"]>0 for r in z),worst_draw=min(r["worst"] for r in z)))
    emit("MIN_COMPLETE",dict(geometries=6,classified=len(cls),selected=len(selected),completions=len(selected)*N,executions=len(d),
        positive_states=sum(r["min_mean"]>0 for r in results),all_lo3_positive=sum(r["min_lo3"]>0 for r in results),
        worst_draw=min(r["worst"] for r in results)))
    Path("minraise-results.json").write_text(json.dumps(results,indent=2))
    print("B3A DIAGNOSTIC COMPLETE; no policy promotion")
if __name__=="__main__":{"plan":plan,"report":assess}[sys.argv[1]]()
