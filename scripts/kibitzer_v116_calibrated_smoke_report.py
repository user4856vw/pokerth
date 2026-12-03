"""Integration smoke, not a population test or promotion gate."""
import csv, glob, math, statistics as st, sys, json
FIELDS="seed,mode,model,place,hands,bb,root_eligible,root_selected,lead,forced_call,forced_raise,raise_unavailable,episodes,updates,empty,observations,settlements,informative_settlements,eligible,untracked,scope_skip,unsupported,prior_veto,guard_veto,changes,call_fold,fold_call,opponents,peak_cache,begin_ms,decision_ms,end_ms,max_decision_ms,root_ms,wall_ms,rss_kib".split(",")
def rows(path):
    with open(path) as f:
        return [{k:(float(v) if k in ("bb","begin_ms","decision_ms","end_ms","max_decision_ms","root_ms","wall_ms") else int(v)) for k,v in x.items()} for x in csv.DictReader(f,fieldnames=FIELDS)]
def signature(x):
    return tuple(x[k] for k in ("place","hands","bb","root_eligible","root_selected","lead","forced_call","forced_raise","raise_unavailable"))
def check(x):
    assert set(x)==set(FIELDS),x
    assert 1<=x["place"]<=10 and x["hands"]>0
    assert x["updates"]+x["empty"]==x["episodes"]
    assert x["changes"]==x["call_fold"]+x["fold_call"]
    assert x["changes"]<=x["eligible"] and x["peak_cache"]<=1024 and x["opponents"]<=9
    assert x["settlements"]<=x["updates"] and x["informative_settlements"]<=x["settlements"]
    assert x["observations"]>=x["updates"]
    assert all(math.isfinite(x[k]) for k in ("bb","wall_ms","begin_ms","decision_ms","end_ms","root_ms"))
    assert not x["changes"] or x["mode"] in (1,2,3)
    assert not x["settlements"] or x["mode"]==3
def preflight(path,reference):
    r=rows(path);original=list(csv.reader(open(reference)))
    assert len(r)==8 and len(original)==4
    ref={int(x[0]):x for x in original}
    assert len(ref)==4
    for x in r:check(x)
    for seed in ref:
        a=[x for x in r if x["seed"]==seed]
        assert {x["mode"] for x in a}=={0,4}
        assert signature(a[0])==signature(a[1]),a
        z=ref[seed]
        expect=(int(z[2]),int(z[3]),float(z[4]),*(int(v) for v in z[5:11]))
        assert signature(a[0])==expect,(a,expect)
    print("PREFLIGHT PASS original V11.6 / hooked baseline / observer-only identical on four seeds")
def aggregate():
    allrows=[x for p in sorted(glob.glob("results/**/tournaments.csv",recursive=True)) for x in rows(p)]
    assert len(allrows)==512,len(allrows)
    d={(x["seed"],x["mode"]):x for x in allrows}
    assert len(d)==512
    assert set(d)=={(2600700000+i,m) for i in range(128) for m in range(4)}
    for x in allrows:
        check(x)
        assert x["model"]==(0 if (x["seed"]-2600700000)%4<2 else 5 if (x["seed"]-2600700000)%4==2 else 6)
    for i in range(128):
        seed=2600700000+i
        base=d[seed,0]
        for m in range(1,4):
            q=d[seed,m]
            if not q["changes"]:assert signature(q)==signature(base),("no-op path diverged",seed,m)
    with open("paired-tournaments.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=FIELDS);w.writeheader()
        w.writerows(sorted(allrows,key=lambda x:(x["seed"],x["mode"])))
    print("MATCHED 128 seeds, 512 full tournament executions; no-op paths identical")
    for cohort in (None,0,5,6):
        seeds=[s for s,m in d if m==0 and (cohort is None or d[s,0]["model"]==cohort)]
        print("COHORT",cohort,"pairs",len(seeds))
        for mode in range(4):
            a=[d[s,mode] for s in seeds];base=[d[s,0] for s in seeds]
            dif=[x["bb"]-b["bb"] for x,b in zip(a,base)]
            se=st.stdev(dif)/len(dif)**.5 if len(dif)>1 else 0
            def su(k):return sum(x[k] for x in a)
            print("SUMMARY",json.dumps(dict(cohort=cohort,mode=mode,n=len(a),hands=su("hands"),
                wins=sum(x["place"]==1 for x in a),top3=sum(x["place"]<=3 for x in a),
                bottom3=sum(x["place"]>=8 for x in a),mean_place=st.mean([x["place"] for x in a]),
                bb100=100*su("bb")/su("hands"),paired_bb=st.mean(dif),lo3=st.mean(dif)-3*se,hi3=st.mean(dif)+3*se,
                negative_pairs=sum(x<0 for x in dif),positive_pairs=sum(x>0 for x in dif),worst_pair=min(dif),
                changed_tournaments=sum(x["changes"]>0 for x in a),
                **{k:su(k) for k in ("root_eligible","root_selected","forced_raise","episodes","updates","empty","observations",
                   "settlements","informative_settlements","eligible","untracked","scope_skip","unsupported","prior_veto","guard_veto",
                   "changes","call_fold","fold_call","begin_ms","decision_ms","end_ms","root_ms","wall_ms")},
                max_decision_ms=max(x["max_decision_ms"] for x in a),max_rss_kib=max(x["rss_kib"] for x in a),
                max_cache=max(x["peak_cache"] for x in a),max_opponents=max(x["opponents"] for x in a)),sort_keys=True))
    print("SMOKE PASS integration invariants only; no strategic acceptance")
if __name__=="__main__":
    if len(sys.argv)==4 and sys.argv[1]=="preflight":preflight(sys.argv[2],sys.argv[3])
    elif len(sys.argv)==2 and sys.argv[1]=="aggregate":aggregate()
    else:raise SystemExit(2)
