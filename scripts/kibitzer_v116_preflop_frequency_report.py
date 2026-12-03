"""Discovery summary; no significance or promotion claim from selected maxima."""
import csv,glob,json,math,statistics as st,collections
M=json.load(open("selection.json"));cases={r["case"]:r for r in M["cases"]}
N=12
data=collections.defaultdict(dict);unsupported=set()
for path in glob.glob("results/**/outcomes.csv",recursive=True):
    for line in csv.reader(open(path)):
        i,p,j,m=map(int,line[:4]);a=line[4];paid=int(line[5]);ev=float(line[6]);attempts=int(line[7])
        assert i in cases and 0<=p<3 and 0<=j<N and m==(0,5,6)[j%3]
        assert math.isfinite(ev) and attempts>0
        k=(i,p,j)
        if a=="unsupported":assert k not in unsupported;unsupported.add(k);continue
        assert a not in data[k] and a in ("call","minraise","potraise")
        data[k][a]=(paid,ev,attempts)
assert set(data).isdisjoint(unsupported)
assert set(data)|unsupported=={(i,p,j) for i in cases for p in range(3) for j in range(N)}
results=[];profiles=[];disagreements=0
for i,r in cases.items():
    expected={"call"}
    if r["maxraise"]>0:
        expected.add("minraise")
        if min(r["stack"],max(r["minraise"],r["pot"]+2*r["price"]))!=r["minraise"]:expected.add("potraise")
    for p in range(3):
        for j in range(N):
            if (i,p,j) in unsupported:continue
            z=data[i,p,j];assert set(z)==expected,(i,p,j,z,expected)
            assert z["call"][0]==r["price"]
            if "minraise" in z:assert z["minraise"][0]==r["minraise"]
            if "potraise" in z:assert z["potraise"][0]==min(r["stack"],max(r["minraise"],r["pot"]+2*r["price"]))
    for a in sorted(expected):
        summaries=[]
        for p in range(3):
            vals=[data[i,p,j][a][1] for j in range(N) if (i,p,j) in data]
            if len(vals)!=N:continue
            mean=st.mean(vals);se=st.stdev(vals)/N**.5
            z=dict(case=i,profile=p,action=a,n=N,mean=mean,se=se,lo3=mean-3*se,hi3=mean+3*se,
                negative=sum(v<0 for v in vals),worst=min(vals),
                models={str(m):st.mean(data[i,p,j][a][1] for j in range(N) if (0,5,6)[j%3]==m) for m in (0,5,6)})
            profiles.append(z);summaries.append(z)
        if len(summaries)!=3:continue
        results.append(dict(case=i,stratum=r["stratum"],hand=r["handclass"],seed=r["seed"],ordinal=r["ordinal"],action=a,
            weight=r["population"]/r["selected"],min_mean=min(z["mean"] for z in summaries),
            max_mean=max(z["mean"] for z in summaries),min_lo3=min(z["lo3"] for z in summaries),
            negative=sum(z["negative"] for z in summaries),worst=min(z["worst"] for z in summaries),
            means=[z["mean"] for z in summaries],model_means=[z["models"] for z in summaries]))
best={}
for r in results:
    if r["case"] not in best or r["min_mean"]>best[r["case"]]["min_mean"]:best[r["case"]]=r
pos=[r for r in best.values() if r["min_mean"]>0]
allpositive=[r for r in results if r["min_mean"]>0]
print("DISCOVERY",json.dumps(dict(cases=len(cases),population=M["population"],deals=len(data),unsupported=len(unsupported),
    executions=sum(map(len,data.values())),actions=len(results),complete_cases=len(best),positive_cases=len(pos),
    positive_actions=len(allpositive),all_three_lo3_positive=sum(r["min_lo3"]>0 for r in pos),
    max_attempts=max(v[2] for z in data.values() for v in z.values()))))
for name in ("0","1"):
    sel=[r for r in best.values() if r["stratum"].startswith(name+"/")];pp=[r for r in sel if r["min_mean"]>0]
    print("FAMILY",json.dumps(dict(aggressions=int(name),cases=len(sel),positive=len(pp),
      positive_lower3=sum(r["min_lo3"]>0 for r in pp),weight=sum(r["weight"] for r in sel),
      # Optimistic selected-action discovery estimate, NOT a forecast:
      # both action choice and EV estimated from the same small samples.
      weighted_selected_gain=sum(r["weight"]*r["min_mean"] for r in pp),
      downside=sum(r["negative"] for r in pp),worst=min((r["worst"] for r in pp),default=0))))
for r in sorted(pos,key=lambda r:r["min_mean"],reverse=True)[:20]:print("LEAD",json.dumps(r,sort_keys=True))
for r in sorted(best.values(),key=lambda r:r["min_mean"])[:5]:print("ADVERSE",json.dumps(r,sort_keys=True))
for g in M["strata"]:
    a=[r for r in best.values() if r["stratum"]==g["stratum"]]
    print("STRATUM",json.dumps(dict(**g,complete=len(a),positive=sum(r["min_mean"]>0 for r in a),
       all_three_lower3=sum(r["min_lo3"]>0 for r in a),best_mean=max((r["min_mean"] for r in a),default=None))))
with open("case-profiles.json","w") as f:json.dump(profiles,f,indent=2)
with open("ranked-cases.json","w") as f:json.dump(sorted(results,key=lambda r:r["min_mean"],reverse=True),f,indent=2)
print("COMPLETE discovery only; selection bias and small draws preclude promotion")
