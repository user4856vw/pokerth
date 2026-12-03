"""P0 replicate separately by model; no policy promotion or fitted action."""
import csv,glob,json,math,statistics as st,collections
M=json.load(open("p0-plan.json"));cases={r["id"]:r for r in M["cases"]}
d=collections.defaultdict(dict);unsupported=set()
for path in glob.glob("results/**/p0-outcomes.csv",recursive=True):
    for line in csv.reader(open(path)):
        i,p,j,m=map(int,line[:4]);a=line[4];paid=int(line[5]);ev=float(line[6]);attempts=int(line[7])
        r=cases[i];k=i,p,j
        assert 0<=p<r["profiles"] and 0<=j<r["draws"] and m==(0,5,6)[j%3]
        assert math.isfinite(ev) and attempts>0
        if a=="unsupported":assert k not in unsupported;unsupported.add(k);continue
        assert a in r["actions"] and paid==r["actions"][a] and a not in d[k]
        d[k][a]=ev
assert set(d).isdisjoint(unsupported)
assert set(d)|unsupported=={(i,p,j) for i,r in cases.items() for p in range(r["profiles"]) for j in range(r["draws"])}
for k,z in d.items():assert set(z)==set(cases[k[0]]["actions"])
def stats(a):
    n=len(a);mu=st.mean(a);se=st.stdev(a)/n**.5 if n>1 else float("inf")
    return dict(n=n,mean=mu,se=se,lo3=mu-3*se,hi3=mu+3*se,negative=sum(x<0 for x in a),worst=min(a))
records=[]
for i,r in cases.items():
    for a in r["actions"]:
        q=[]
        for p in range(r["profiles"]):
            for m in (0,5,6):
                vals=[d[i,p,j][a] for j in range(r["draws"]) if (0,5,6)[j%3]==m and (i,p,j) in d]
                if len(vals)!=r["draws"]//3:continue
                q.append(dict(profile=p,model=m,**stats(vals)))
        if len(q)!=3*r["profiles"]:continue
        z=dict(id=i,phase=r["phase"],hand=r["handclass"],action=a,seed=r["seed"],ordinal=r["ordinal"],
            stratum=r["stratum"],min_mean=min(x["mean"] for x in q),max_mean=max(x["mean"] for x in q),
            min_lo3=min(x["lo3"] for x in q),negative=sum(x["negative"] for x in q),worst=min(x["worst"] for x in q),cohorts=q)
        if "discovery" in r:z["discovery_min_mean"]=r["discovery"]["min_mean"]
        records.append(z)
        if r["phase"]!="steal":print("REPLICATE",json.dumps(z,sort_keys=True))
for phase in ("KK","replicate","steal"):
    a=[z for z in records if z["phase"]==phase]
    print("PHASE",json.dumps(dict(phase=phase,cases=len({z["id"] for z in a}),actions=len(a),
        all_cohort_positive=sum(z["min_mean"]>0 for z in a),
        all_cohort_lo3_positive=sum(z["min_lo3"]>0 for z in a),
        worst=min((z["worst"] for z in a),default=0))))
# Fixed action per stratum (never maximize per-state). Descriptive cluster
# uncertainty across distinct census states; not an independent population CI.
for g in M["strata"]:
    ids={i for i,r in cases.items() if r["phase"]=="steal" and r["stratum"]==g["stratum"]}
    for a in ("call","minraise","potraise","shove"):
        z=[x for x in records if x["id"] in ids and x["action"]==a]
        if not z:continue
        means=[dict(model=m,mean=st.mean([next(q["mean"] for q in x["cohorts"] if q["model"]==m) for x in z])) for m in (0,5,6)]
        print("STEAL",json.dumps(dict(stratum=g["stratum"],population=g["population"],available=g["available"],
            selected=len(ids),complete=len(z),action=a,model_means=means,min_model_mean=min(x["mean"] for x in means),
            positive_states=sum(x["min_mean"]>0 for x in z),worst=min(x["worst"] for x in z))))
print("COVERAGE",json.dumps(dict(cases=len(cases),deals=len(d),unsupported=len(unsupported),executions=sum(map(len,d.values())))))
with open("p0-results.json","w") as f:json.dump(records,f,indent=2)
print("COMPLETE P0; descriptive 3SE only, no policy promotion")
