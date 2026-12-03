"""A1 gate and paired smoke. No promotion or full tournament authorization."""
import csv,glob,json,math,statistics as st,sys,os
from pathlib import Path
from kibitzer_v116_factorial_report import read,sig,baseline,stats,emit,output
MODELS=(0,1,2,5,6)
def plan():
    x=json.load(open("local-plan.json"))
    cases=[r for r in x["cases"] if r["phase"]=="A" and r["handclass"] in ("QQ","KK")]
    assert len(cases)==5 and sum(not r["synthetic"] for r in cases)==2
    ids={r["id"] for r in cases}
    lines=[]
    for line in Path("local-plan.txt").read_text().splitlines():
        phase,draws,profiles,tail=line.split(maxsplit=3)
        if int(tail.split()[0]) in ids:
            assert phase=="A";lines.append(tail)
    assert len(lines)==5
    Path("a1-plan.txt").write_text("\n".join(lines)+"\n")
    Path("a1-plan.json").write_text(json.dumps(cases,indent=2))
    print("A1 PLAN five fixed states; 4500 new completions")
def local():
    cases={r["id"]:r for r in json.load(open("a1-plan.json"))}
    d={}
    for row in csv.reader(open("a1-local.csv")):
        i,p,j,m,paid=map(int,row[:5]);ev=float(row[5]);r=cases[i];k=i,p,j
        assert k not in d and 0<=p<3 and 0<=j<300 and m==MODELS[j%5]
        assert paid==r["minraise"] and math.isfinite(ev)
        d[k]=ev
    assert set(d)=={(i,p,j) for i in cases for p in range(3) for j in range(300)}
    result={}
    for i,r in cases.items():
        result[i]={}
        for p in range(3):
            for m,model in enumerate(MODELS):
                q=stats([d[i,p,j] for j in range(m,300,5)]);result[i][p,model]=q
                emit("A1_STATE",dict(id=i,hand=r["handclass"],synthetic=r["synthetic"],profile=p,model=model,**q))
    gate=True
    for hand in ("QQ","KK"):
        ids=[i for i,r in cases.items() if r["handclass"]==hand]
        for p in range(3):
            for model in MODELS:
                means=[result[i][p,model]["mean"] for i in ids]
                q=stats(means)
                emit("A1_HAND",dict(hand=hand,profile=p,model=model,**q))
                gate=gate and q["mean"]>0
    gate=gate and not any(q["hi3"]<0 for z in result.values() for q in z.values())
    emit("A1_GATE",dict(cases=len(cases),draws=len(d),positive_state_cohorts=sum(q["mean"]>0 for z in result.values() for q in z.values()),total_state_cohorts=75,pass_gate=gate))
    output("local_ok",gate)
def smoke():
    n=128;start=2601100000
    rows=[r for p in glob.glob("results/**/tournaments.csv",recursive=True) for r in read(p)]
    d={(r["seed"],r["mode"]):r for r in rows}
    assert len(rows)==len(d)==2*n and set(d)=={(s,m) for s in range(start,start+n) for m in (0,1)}
    for (s,m),r in d.items():
        assert r["model"]==MODELS[(s-start)%5] and r["B"]==0 and (m or r["A"]==0)
        assert 1<=r["place"]<=10 and r["hands"]>0 and math.isfinite(r["bb"])
        if not r["A"]:assert sig(r)==sig(d[s,0]),(s,m)
    for model in (None,*MODELS):
        seeds=[s for s in range(start,start+n) if model is None or d[s,0]["model"]==model]
        a=[d[s,1] for s in seeds];b=[d[s,0] for s in seeds]
        delta=[x["bb"]-y["bb"] for x,y in zip(a,b)]
        z=stats(delta)
        def metrics(a):
            return dict(wins=sum(x["place"]==1 for x in a),top3=sum(x["place"]<=3 for x in a),bottom3=sum(x["place"]>=8 for x in a),mean_place=st.mean(x["place"] for x in a),bb100=100*sum(x["bb"] for x in a)/sum(x["hands"] for x in a),hands=sum(x["hands"] for x in a),wall_ms=sum(x["wall_ms"] for x in a),max_rss=max(x["rss"] for x in a))
        active=sum(x["A"]>0 for x in a)
        emit("A1_SMOKE",dict(model=model,**z,interventions=sum(x["A"] for x in a),changed_tournaments=active,baseline=metrics(b),candidate=metrics(a)))
    with open("paired-tournaments.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(sorted(rows,key=lambda x:(x["seed"],x["mode"])))
    print("A1 SMOKE COMPLETE: no larger pilot automatically authorized")
if __name__=="__main__":
    {"plan":plan,"local":local,"baseline":baseline,"smoke":smoke}[sys.argv[1]]()
