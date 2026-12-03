"""V11.7 candidate: frozen fixture identity, matched four-arm benchmark."""
import csv,glob,json,math,statistics as st,sys,hashlib
from pathlib import Path
from kibitzer_v116_factorial_report import read,sig,stats,emit
MODELS=(0,1,2,5,6,7,8)
N=256;BEGIN=2601200000
def plan():
    a=Path("a1/a1-plan.txt").read_text().splitlines()
    assert len(a)==5
    b=json.load(open("b4a/b4a-census.json"))
    assert len(b)==17
    assert hashlib.sha256(Path("b4a/b4a_caps_generated.h").read_bytes()).hexdigest()=="5546cdfe773c0020dae130370f0a3a0fcc3b3e5c2fdbeca46472f5937049e475"
    assert Path("tests/kibitzer/b4a_caps_generated.h").read_bytes()==Path("b4a/b4a_caps_generated.h").read_bytes()
    states={}
    for line in Path("census/public-states.txt").read_text().splitlines():
        p=line.split();k=int(p[1]),int(p[3]);assert k not in states;states[k]=p
    lines=["A "+x for x in a]
    for i,r in enumerate(b):
        p=states[r["seed"],r["ordinal"]]
        assert int(p[11])==r["hero_a"] and int(p[12])==r["hero_b"]
        lines.append("B "+str(100+i)+" "+" ".join(p))
    Path("v117-fixtures.txt").write_text("\n".join(lines)+"\n")
    # Old mode-0 A1 signatures on distinct native model configurations.
    rows=[r for r in csv.DictReader(open("reference/paired-tournaments.csv")) if int(r["mode"])==0]
    assert len(rows)==128
    selected=[next(r for r in rows if int(r["model"])==m) for m in (0,1,2,5,6)]
    Path("baseline-plan.txt").write_text("\n".join(r["seed"]+" "+r["model"] for r in selected)+"\n")
    Path("baseline-expected.json").write_text(json.dumps(selected))
    emit("PLAN",dict(A=5,B=17,seeds=N,arms=4,executions=N*4))
def baseline():
    rows=read("baseline.csv");refs=json.load(open("baseline-expected.json"))
    assert len(rows)==len(refs)==5
    for r,q in zip(rows,refs):
        assert r["seed"]==int(q["seed"]) and r["model"]==int(q["model"]) and r["mode"]==r["A"]==r["B"]==0
        assert sig(r)==tuple(float(q[k]) if k=="bb" else int(q[k]) for k in ("place","hands","bb","root_eligible","root_selected","lead","forced_call","forced_raise","raise_unavailable"))
    print("BASELINE PASS five archived V11.6 signatures")
def report():
    rows=[r for p in glob.glob("results/**/tournaments.csv",recursive=True) for r in read(p)]
    d={(r["seed"],r["mode"]):r for r in rows}
    assert len(rows)==len(d)==4*N and set(d)=={(s,m) for s in range(BEGIN,BEGIN+N) for m in range(4)}
    for (s,m),r in d.items():
        assert r["model"]==MODELS[(s-BEGIN)%len(MODELS)] and 1<=r["place"]<=10 and r["hands"]>0
        assert (m&1 or r["A"]==0) and (m&2 or r["B"]==0) and math.isfinite(r["bb"])
        if m==1 and not r["A"]:assert sig(r)==sig(d[s,0]),(s,m)
        if m==2 and not r["B"]:assert sig(r)==sig(d[s,0]),(s,m)
        if m==3:
            if not r["A"]:assert sig(r)==sig(d[s,2]),(s,m,"A no-op")
            if not r["B"]:assert sig(r)==sig(d[s,1]),(s,m,"B no-op")
    with open("v117-paired.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(sorted(rows,key=lambda x:(x["seed"],x["mode"])))
    for cohort in (None,*MODELS):
        seeds=[s for s in range(BEGIN,BEGIN+N) if cohort is None or d[s,0]["model"]==cohort]
        base=[d[s,0] for s in seeds]
        for m in range(4):
            a=[d[s,m] for s in seeds]
            z=stats([r["bb"]-b["bb"] for r,b in zip(a,base)])
            finish=stats([b["place"]-r["place"] for r,b in zip(a,base)])
            emit("ARM",dict(cohort=cohort,mode=m,**z,finish_delta=finish,wins=sum(r["place"]==1 for r in a),top3=sum(r["place"]<=3 for r in a),bottom3=sum(r["place"]>=8 for r in a),
                mean_place=st.mean(r["place"] for r in a),hands=sum(r["hands"] for r in a),
                bb100=100*sum(r["bb"] for r in a)/sum(r["hands"] for r in a),
                changed=sum(r["A"]>0 or r["B"]>0 for r in a),
                **{k:sum(r[k] for r in a) for k in ("A","B","stress_folds","stress_calls","stress_raises","wall_ms")},rss=max(r["rss"] for r in a)))
        for label,coeff in (("A",[-1,1,-1,1]),("B",[-1,-1,1,1]),("interaction",[1,-1,-1,1])):
            scale=.5 if label!="interaction" else 1
            q=[scale*sum(coeff[m]*d[s,m]["bb"] for m in range(4)) for s in seeds]
            z=stats(q);emit("FACTOR",dict(cohort=cohort,factor=label,**z,three_se_at_32768=3*z["se"]*math.sqrt(len(seeds)/32768)))
    emit("COMPLETE",dict(seeds=N,executions=len(rows),A=sum(d[s,1]["A"] for s in range(BEGIN,BEGIN+N)),B=sum(d[s,2]["B"] for s in range(BEGIN,BEGIN+N))))
    print("V117 PILOT COMPLETE; no automatic promotion or larger run")
if __name__=="__main__":{"plan":plan,"baseline":baseline,"report":report}[sys.argv[1]]()
