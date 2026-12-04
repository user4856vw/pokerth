"""P2 public-state continuation pilot, selection independent of outcomes."""
import csv,glob,json,hashlib,collections,math,statistics as st,sys
from pathlib import Path
from kibitzer_v116_factorial_report import emit
DRAWS=24
def select(pool,n):
    # Round-robin across street, opponent count and SPR strata, then
    # stable independent hash within stratum. No outcome or EV selection.
    g=collections.defaultdict(list)
    for r in pool:
        g[(int(r["street"]),min(3,int(r["opponents"])),r["spr_band"])].append(r)
    for z in g.values():
        z.sort(key=lambda r:hashlib.sha256(f"P2-3820:{r['seed']}:{r['ordinal']}".encode()).digest())
    out=[]
    while len(out)<n:
        for k in sorted(g):
            if g[k] and len(out)<n:out.append(g[k].pop())
        assert any(g.values()) or len(out)==n
    return out
def plan():
    rows=list(csv.DictReader(open("recovered/pair-decisions.csv")));assert len(rows)==22049
    pool=[r for r in rows if r["closure"]=="future_or_open" and r["action"] in ("call","fold")]
    cases=[]
    for cls,ncall,nfold in [("one_overcard",72,72),("multiple_overcards",34,34),("overpair",128,64)]:
        calls=[r for r in pool if r["pair_class"]==cls and r["action"]=="call"]
        folds=[r for r in pool if r["pair_class"]==cls and r["action"]=="fold"]
        if cls!="overpair":assert len(calls)==ncall
        else:assert len(calls)==613
        for action,z,n in [("call",calls,ncall),("fold",folds,nfold)]:
            picked=select(z,n)
            for r in picked:cases.append(dict(r,cohort_population=len(z),cohort_sample=n))
    assert len(cases)==404
    meta={(int(r["seed"]),int(r["ordinal"])):r for r in cases};assert len(meta)==404
    roots={}
    paths=glob.glob("raw/pair-census-*/census.log");assert len(paths)==16
    for path in paths:
        for line in open(path):
            if not line.startswith("F "):continue
            p=line.split();s,h,o,street,bb,dealer,sb,bbi,high,inc,a,b=map(int,p[1:13]);key=s,o
            if key not in meta:continue
            r=meta[key];assert key not in roots and h==int(r["hand"]) and street==int(r["street"]) and a==int(r["hero_a"]) and b==int(r["hero_b"])
            assert p[-2]==r["action"] and int(p[-1])==int(r["paid"])
            n=street+2;assert p[13:13+n]==r["board"].split() and p[13+n:18]==["-1"]*(5-n)
            roots[key]=line.strip()
    assert set(roots)==set(meta)
    out=[];lines=[]
    for i,k in enumerate(sorted(roots)):
        out.append(dict({k:v for k,v in meta[k].items() if k!="hand_net_bb"},id=i))
        lines.append(f"{i} {roots[k]}")
    Path("p2-plan.txt").write_text("\n".join(lines)+"\n")
    Path("p2-meta.json").write_text(json.dumps(out))
    emit("PLAN",dict(states=404,draws=DRAWS,by_class_action={f"{k[0]}|{k[1]}":v for k,v in collections.Counter((r["pair_class"],r["action"]) for r in out).items()},by_street=dict(collections.Counter(r["street"] for r in out))))
def stats(z):
    if not z:return dict(n=0)
    m=st.mean(z);se=st.stdev(z)/math.sqrt(len(z)) if len(z)>1 else 0
    return dict(n=len(z),mean=m,se=se,lo3=m-3*se,hi3=m+3*se,negative=sum(v<0 for v in z),worst=min(z))
def report():
    meta=json.load(open("p2-meta.json"));assert len(meta)==404
    d={};unsupported=set()
    for path in glob.glob("results/**/p2-*.csv",recursive=True):
        for row in csv.reader(open(path)):
            i,p,j=map(int,row[:3]);assert 0<=i<404 and 0<=p<3 and 0<=j<DRAWS
            if row[3]=="unsupported":
                assert len(row)==5 and (i,p,j) not in unsupported and int(row[4])==4097
                unsupported.add((i,p,j));continue
            assert len(row)==11
            m,attempts=map(int,row[3:5]);assert m in (0,9,10) and 1<=attempts<=4096
            v,static=map(float,row[5:7]);paid,dec,fold,sd=map(int,row[7:])
            assert all(math.isfinite(x) for x in (v,static)) and min(paid,dec)>=0 and fold in (0,1) and sd in (0,1) and fold+sd<=1
            k=i,p,j,m;assert k not in d;d[k]=(v,static,paid,dec,fold,sd)
    assert set(d)=={(i,p,j,m) for i in range(404) for p in range(3) for j in range(DRAWS) for m in (0,9,10) if (i,p,j) not in unsupported}
    out=[];summ=[]
    for i,r in enumerate(meta):
        assert r["id"]==i
        sign=1 if r["action"]=="fold" else -1
        cohorts=[]
        for p in range(3):
            for m in (0,9,10):
                a=[d[i,p,j,m] for j in range(DRAWS) if (i,p,j) not in unsupported]
                for j in range(DRAWS):
                    if (i,p,j) not in unsupported:assert d[i,p,j,m][1]==d[i,p,j,0][1]
                q=dict(id=i,profile=p,model=m,**stats([sign*x[0] for x in a]))
                if a:q.update(static_ev=st.mean(x[1] for x in a),call_ev=st.mean(x[0] for x in a),realization=stats([x[0]-x[1] for x in a]),
                    mean_future_paid_bb=st.mean(x[2]/int(r["bb"]) for x in a),future_fold_rate=st.mean(x[4] for x in a),showdown_rate=st.mean(x[5] for x in a))
                cohorts.append(q);out.append(q)
        complete=all(q["n"]==DRAWS for q in cohorts)
        q=dict(**r,complete=int(complete),supported_draws=sum(z["n"] for z in cohorts)//3)
        if complete:
            q.update(min_gain=min(z["mean"] for z in cohorts),max_gain=max(z["mean"] for z in cohorts),
                min_lo3=min(z["lo3"] for z in cohorts),max_hi3=max(z["hi3"] for z in cohorts),
                all_positive=int(all(z["mean"]>0 for z in cohorts)),all_lo3_positive=int(all(z["lo3"]>0 for z in cohorts)),
                all_negative=int(all(z["mean"]<0 for z in cohorts)),worst_draw=min(z["worst"] for z in cohorts),
                min_realization=min(z["realization"]["mean"] for z in cohorts),max_realization=max(z["realization"]["mean"] for z in cohorts))
        summ.append(q)
    Path("p2-cohorts.json").write_text(json.dumps(out))
    Path("p2-states.json").write_text(json.dumps(summ))
    for k,z in sorted(collections.defaultdict(list, {k:[r for r in summ if (r["pair_class"],r["action"])==k] for k in {(r["pair_class"],r["action"]) for r in summ}}).items()):
        ok=[r for r in z if r["complete"]]
        emit("GROUP",dict(pair_class=k[0],baseline=k[1],states=len(z),complete=len(ok),all_positive=sum(r["all_positive"] for r in ok),
            all_lo3_positive=sum(r["all_lo3_positive"] for r in ok),all_negative=sum(r["all_negative"] for r in ok),
            mean_min_gain=st.mean(r["min_gain"] for r in ok) if ok else None,
            mean_max_gain=st.mean(r["max_gain"] for r in ok) if ok else None,
            worst_draw=min((r["worst_draw"] for r in ok),default=None)))
        for p in range(3):
            for m in (0,9,10):
                a=[q for q in out if q["id"] in {r["id"] for r in ok} and q["profile"]==p and q["model"]==m]
                if a:emit("COHORT",dict(pair_class=k[0],baseline=k[1],profile=p,model=m,states=len(a),
                    mean_gain=st.mean(q["mean"] for q in a),mean_static_call_ev=st.mean(q["static_ev"] for q in a),
                    mean_continuation_call_ev=st.mean(q["call_ev"] for q in a),mean_realization_delta=st.mean(q["realization"]["mean"] for q in a),
                    mean_future_paid_bb=st.mean(q["mean_future_paid_bb"] for q in a),mean_future_fold_rate=st.mean(q["future_fold_rate"] for q in a)))
    for r in sorted((r for r in summ if r["complete"] and r["all_positive"]),key=lambda r:-r["min_gain"])[:30]:
        emit("CANDIDATE",{k:r[k] for k in ("id","seed","hand","ordinal","rank","board","street","action","price_bb","pair_class","min_gain","max_gain","min_lo3","all_lo3_positive")})
    emit("COMPLETE",dict(states=len(summ),paired_continuations=len(d),unsupported_draws=len(unsupported),distinct_completions=len(d)//3))
if __name__=="__main__":{"plan":plan,"report":report}[sys.argv[1]]()
