"""Frozen local gate and paired tournament report. No production acceptance."""
import csv,glob,json,math,statistics as st,sys,collections,os
from pathlib import Path
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
    n=len(a);mu=st.mean(a);se=st.stdev(a)/n**.5 if n>1 else 0
    return dict(n=n,mean=mu,se=se,lo3=mu-3*se,hi3=mu+3*se,negative=sum(x<0 for x in a),worst=min(a))
def output(name,value):
    if os.getenv("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"],"a") as f:print(f"{name}={str(value).lower()}",file=f)
def local():
    plan=json.load(open("local-plan.json"));cases={r["id"]:r for r in plan["cases"]};d={}
    for path in glob.glob("local-results*.csv"):
        for row in csv.reader(open(path)):
            if not row or row[0]!="LOCAL_RESULT":continue
            i=int(row[1]);phase=row[2];p,j,model,paid=map(int,row[3:7]);ev=float(row[7])
            r=cases[i];k=i,p,j
            assert phase==r["phase"] and k not in d and 0<=p<r["profiles"] and 0<=j<r["draws"]
            assert model==((0,5,6) if phase=="A" else (0,7,8))[j%3]
            expected=r["minraise"] if phase=="A" else min(r["stack"],max(r["minraise"],r["pot"]+2*r["price"]))
            assert paid==expected and math.isfinite(ev),(r,paid,expected)
            d[k]=ev
    assert set(d)=={(i,p,j) for i,r in cases.items() for p in range(r["profiles"]) for j in range(r["draws"])}
    results={}
    for i,r in cases.items():
        q={}
        for p in range(r["profiles"]):
            for m in range(3):
                model=((0,5,6) if r["phase"]=="A" else (0,7,8))[m]
                q[p,model]=stats([d[i,p,j] for j in range(m,r["draws"],3)])
        results[i]=q
        if r["phase"]=="A":emit("A_STATE",dict(id=i,hand=r["handclass"],synthetic=r["synthetic"],
            stack=r["stack"]/r["bb"],price=r["price"]/r["bb"],
            min_mean=min(x["mean"] for x in q.values()),min_lo3=min(x["lo3"] for x in q.values()),
            worst=min(x["worst"] for x in q.values()),cohorts=[dict(profile=p,model=m,**z) for (p,m),z in q.items()]))
    gates={}
    for phase in ("A","B"):
        ids=[i for i,r in cases.items() if r["phase"]==phase]
        qs=[]
        for p,m in results[ids[0]]:
            # States, not draws, are the units for across-context summaries.
            # Synthetic A states not independent: this is a descriptive gate.
            q=stats([results[i][p,m]["mean"] for i in ids]);qs.append(q)
            emit("LOCAL_COHORT",dict(phase=phase,profile=p,model=m,**q))
        # Gate a costly pilot on positive descriptive mean in every cohort
        # and no clearly adverse individual case. Not a promotion test.
        gates[phase]=all(x["mean"]>0 for x in qs) and not any(z["hi3"]<0 for i in ids for z in results[i].values())
    for g in plan["strata"]:
        ids=[i for i,r in cases.items() if r["phase"]=="B" and r["stratum"]==g["stratum"]]
        for model in (0,7,8):
            emit("B_STRATUM",dict(**g,model=model,**stats([results[i][0,model]["mean"] for i in ids])))
    emit("LOCAL_GATE",dict(cases=len(cases),draws=len(d),A=gates["A"],B=gates["B"]))
    output("local_ok",all(gates.values()))
    Path("local-gate.json").write_text(json.dumps(gates))
F="seed mode model place hands bb root_eligible root_selected lead forced_call forced_raise raise_unavailable A B stress_folds stress_calls stress_raises root_ms wall_ms rss".split()
def read(path):
    out=[]
    for a in csv.reader(open(path)):
        assert len(a)==len(F)
        out.append({k:float(v) if k in ("bb","root_ms","wall_ms") else int(v) for k,v in zip(F,a)})
    return out
def sig(r):return tuple(r[k] for k in ("place","hands","bb","root_eligible","root_selected","lead","forced_call","forced_raise","raise_unavailable"))
def baseline():
    old=list(csv.reader(open("original.csv")));new=read("hooked.csv")
    assert len(old)==len(new)==4
    for a,b in zip(old,new):
        assert int(a[0])==b["seed"] and b["mode"]==b["model"]==0 and sig(b)==(int(a[2]),int(a[3]),float(a[4]),*(int(x) for x in a[5:11]))
    print("BASELINE PASS original and instrumented identical")
def tournament(stage):
    n,begin=(128,2600900000) if stage=="smoke" else (1024,2601000000)
    rows=[r for p in glob.glob("results/**/tournaments.csv",recursive=True) for r in read(p)]
    d={(r["seed"],r["mode"]):r for r in rows}
    assert len(rows)==len(d)==4*n and set(d)=={(s,m) for s in range(begin,begin+n) for m in range(4)}
    for (s,m),r in d.items():
        assert r["model"]==(0,5,6,7,8,0,7,8)[(s-begin)%8] and 1<=r["place"]<=10 and r["hands"]>0
        assert (m&1 or r["A"]==0) and (m&2 or r["B"]==0) and math.isfinite(r["bb"])
        if not r["A"] and not r["B"]:assert sig(r)==sig(d[s,0]),(s,m)
    with open("paired-tournaments.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=F);w.writeheader();w.writerows(sorted(rows,key=lambda x:(x["seed"],x["mode"])))
    gate=True
    for cohort in (None,0,5,6,7,8):
        seeds=[s for s in range(begin,begin+n) if cohort is None or d[s,0]["model"]==cohort]
        for m in range(4):
            a=[d[s,m] for s in seeds];base=[d[s,0] for s in seeds]
            dif=[r["bb"]-b["bb"] for r,b in zip(a,base)]
            z=stats(dif)
            emit("ARM",dict(cohort=cohort,mode=m,**z,wins=sum(r["place"]==1 for r in a),
                top3=sum(r["place"]<=3 for r in a),bottom3=sum(r["place"]>=8 for r in a),
                place=st.mean(r["place"] for r in a),bb100=100*sum(r["bb"] for r in a)/sum(r["hands"] for r in a),
                hands=sum(r["hands"] for r in a),**{k:sum(r[k] for r in a) for k in ("A","B","stress_folds","stress_calls","stress_raises","wall_ms")},
                rss=max(r["rss"] for r in a)))
            if m and z["hi3"]<0:gate=False
        for label,coeff in (("A",[-1,1,-1,1]),("B",[-1,-1,1,1]),("interaction",[1,-1,-1,1])):
            scale=.5 if label!="interaction" else 1
            q=[scale*sum(coeff[m]*d[s,m]["bb"] for m in range(4)) for s in seeds]
            z=stats(q);emit("FACTOR",dict(cohort=cohort,factor=label,**z,three_se_at_32768=3*z["se"]*math.sqrt(len(seeds)/32768)))
    gate=gate and sum(d[s,1]["A"] for s in range(begin,begin+n))>0 and sum(d[s,2]["B"] for s in range(begin,begin+n))>0
    emit("TOURNAMENT_GATE",dict(stage=stage,seeds=n,executions=len(rows),pass_gate=gate))
    output("smoke_ok",gate)
if __name__=="__main__":
    {"local":local,"baseline":baseline,"smoke":lambda:tournament("smoke"),"pilot":lambda:tournament("pilot")}[sys.argv[1]]()
