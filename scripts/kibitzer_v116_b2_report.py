"""B2 conditional payoff and public observation budget; diagnostic only."""
import csv,glob,json,math,statistics as st,sys,collections
from pathlib import Path
from kibitzer_v116_factorial_report import stats,emit
N=64; MODELS=(0,7,8)
def plan():
    x=json.load(open("local-plan.json"))
    cases=[r for r in x["cases"] if r["phase"]=="B"]
    assert len(cases)==54 and len({(r["seed"],r["ordinal"]) for r in cases})==54
    ids={r["id"] for r in cases};lines=[]
    for line in Path("local-plan.txt").read_text().splitlines():
        phase,draws,profiles,tail=line.split(maxsplit=3)
        if int(tail.split()[0]) in ids:
            assert phase=="B";lines.append(tail)
    assert len(lines)==54
    for r in cases:
        r["actions"]={"minraise":r["minraise"]}
        pot=min(r["stack"],max(r["minraise"],r["pot"]+2*r["price"]))
        if pot!=r["minraise"]:r["actions"]["potraise"]=pot
    Path("b2-plan.txt").write_text("\n".join(lines)+"\n")
    Path("b2-plan.json").write_text(json.dumps(cases,indent=2))
    emit("PLAN",dict(states=len(cases),distinct_completions=len(cases)*N,executions=N*len(MODELS)*sum(len(r["actions"]) for r in cases)))
def threshold(fold,w):
    assert fold>0
    return 0. if w>=0 else -w/(fold-w)
def branch(v,lower,upper):
    if not v:return dict(n=0,mean=None,se=None,lo=lower,hi=upper)
    q=stats(v)
    return dict(n=len(v),mean=q["mean"],se=q["se"] if len(v)>1 else None,lo=q["mean"],hi=q["mean"])
def response():
    cases={r["id"]:r for r in json.load(open("b2-plan.json"))}
    d={}
    for path in glob.glob("response-*.csv"):
        for row in csv.reader(open(path)):
            i,j,m=map(int,row[:3]);a=row[3];paid=int(row[4]);resp=row[5];ev=float(row[6])
            sf,sc,sr=map(int,row[7:]);r=cases[i];k=i,j,m,a
            assert k not in d and 0<=j<N and m in MODELS and a in r["actions"] and paid==r["actions"][a]
            assert resp in "FCR" and len(resp)==1 and math.isfinite(ev)
            if m==0:assert sf==sc==sr==0
            else:
                assert {"F":sf,"C":sc,"R":sr}[resp]>0
                if m==7:assert sr==0
            if resp=="F":assert abs(ev-r["pot"]/r["bb"])<1e-10
            d[k]=(resp,ev)
    assert set(d)=={(i,j,m,a) for i,r in cases.items() for j in range(N) for m in MODELS for a in r["actions"]}
    result=[]
    for i,r in cases.items():
        lower=-r["stack"]/r["bb"];upper=50000/r["bb"];vf=r["pot"]/r["bb"]
        for a in r["actions"]:
            for m in MODELS:
                z=[d[i,j,m,a] for j in range(N)]
                q=stats([ev for resp,ev in z]);b={k:branch([ev for resp,ev in z if resp==k],lower,upper) for k in "FCR"}
                b["F"].update(mean=vf,lo=vf,hi=vf,se=0.)
                freq={k:b[k]["n"]/N for k in "FCR"}
                assert abs(sum(freq[k]*b[k]["mean"] for k in "FCR" if freq[k])-q["mean"])<1e-10
                surface=[]
                for rer in (0.,.25,.5,.75,1.):
                    wlo=(1-rer)*b["C"]["lo"]+rer*b["R"]["lo"]
                    whi=(1-rer)*b["C"]["hi"]+rer*b["R"]["hi"]
                    surface.append(dict(reraises_given_continue=rer,fold_min_optimistic=threshold(vf,whi),fold_min_pessimistic=threshold(vf,wlo)))
                # Fixed supported-branch point means (unknown branches use
                # physical lower/upper bounds). Illustrative sufficient IID
                # sample size, NOT necessary information or a confidence
                # bound on unknown conditional payoffs.
                span=max(b[k]["hi"] for k in "FCR")-min(b[k]["lo"] for k in "FCR")
                need=math.ceil(span*span*math.log(20)/(2*q["mean"]**2)) if q["mean"]>0 else None
                result.append(dict(id=i,action=a,model=m,stratum=r["stratum"],hand=r["handclass"],**q,
                    branches=b,probabilities=freq,break_even=surface,illustrative_n_hoeffding=need))
    idx={(z["id"],z["action"],z["model"]):z for z in result}
    for arm in ("minraise","potraise"):
        def get(i,m):
            return idx[i,arm if arm in cases[i]["actions"] else "minraise",m]
        for m in MODELS:
            z=[get(i,m) for i in cases];q=stats([x["mean"] for x in z])
            emit("RESPONSE",dict(action=arm,model=m,states=len(z),**q,
                positive_states=sum(x["mean"]>0 for x in z),
                fold_rate=st.mean(x["probabilities"]["F"] for x in z),
                call_rate=st.mean(x["probabilities"]["C"] for x in z),
                reraise_rate=st.mean(x["probabilities"]["R"] for x in z),
                zero_call=sum(not x["branches"]["C"]["n"] for x in z),
                zero_reraise=sum(not x["branches"]["R"]["n"] for x in z),
                worst_draw=min(x["worst"] for x in z)))
            for g in sorted({x["stratum"] for x in z}):
                zz=[x for x in z if x["stratum"]==g]
                emit("STRATUM",dict(action=arm,model=m,stratum=g,**stats([x["mean"] for x in zz]),
                    fold=st.mean(x["probabilities"]["F"] for x in zz),reraise=st.mean(x["probabilities"]["R"] for x in zz)))
        native=[get(i,0) for i in cases if get(i,0)["mean"]>0]
        if native:
            for m in (7,8):
                target=[get(z["id"],m) for z in native];bad=[x for x in target if x["mean"]<0]
                emit("MISCLASSIFICATION",dict(action=arm,model=m,native_positive=len(native),target_negative=len(bad),
                    clearly_reversed=sum(x["lo3"]>0 and y["hi3"]<0 for x,y in zip(native,target)),
                    mean_target=st.mean(x["mean"] for x in target),worst_target=min(x["mean"] for x in target),
                    worst_draw=min(x["worst"] for x in target)))
            needed=[x["illustrative_n_hoeffding"] for x in native]
            emit("ILLUSTRATIVE_INFORMATION",dict(action=arm,n=len(needed),minimum=min(needed),median=st.median(needed),maximum=max(needed),
                n_le_5=sum(x<=5 for x in needed),n_le_20=sum(x<=20 for x in needed),n_le_100=sum(x<=100 for x in needed)))
    Path("b2-surfaces.json").write_text(json.dumps(result,indent=2))
    emit("RESPONSE_COVERAGE",dict(states=len(cases),distinct_completions=N*len(cases),executions=len(d)))
def journal():
    # Match the saved A1 baseline rows. All decisions public; no future
    # observations enter the history at a target opportunity.
    ref={}
    for path in glob.glob("reference/**/paired-tournaments.csv",recursive=True):
        for r in csv.DictReader(open(path)):
            if int(r["mode"])==0:ref[int(r["seed"])]=r
    assert len(ref)==128
    baseline={}
    for path in glob.glob("baseline-*.csv"):
        for row in csv.reader(open(path)):
            seed=int(row[0]);r=ref[seed]
            assert seed not in baseline
            assert [int(x) for x in row[1:4]]==[int(r[k]) for k in ("model","place","hands")]
            assert float(row[4])==float(r["bb"])
            assert [int(x) for x in row[5:]]==[int(r[k]) for k in ("root_eligible","root_selected","lead","forced_call","forced_raise","raise_unavailable")]
            baseline[seed]=int(row[3])
    assert set(baseline)==set(ref)
    hands={};obs=collections.defaultdict(list);opp={}
    for path in glob.glob("journal-*.csv"):
        for row in csv.reader(open(path)):
            tag=row[0];seed,hand=map(int,row[1:3]);k=seed,hand
            assert seed in baseline and 1<=hand<=baseline[seed]
            if tag=="H":
                assert k not in hands;hands[k]=tuple(map(int,row[3:]))
            elif tag=="P":obs[k].append(tuple(map(int,row[3:])))
            elif tag=="O":
                assert k not in opp;opp[k]=tuple(map(int,row[3:]))
            else:raise ValueError(tag)
    assert set(hands)=={(s,h) for s,n in baseline.items() for h in range(1,n+1)}
    records=[]
    for seed,n in sorted(baseline.items()):
        direct=collections.Counter();broad=collections.Counter();all_actions=collections.Counter()
        for h in range(1,n+1):
            k=seed,h;bb,sb,bbi=hands[k];a=obs[k]
            if k in opp:
                v,prefix=opp[k]
                assert v==bbi and sb==0 and prefix<len(a)
                assert a[prefix][0]==0 and a[prefix][1]==1
                records.append(dict(seed=seed,hand=h,seat=v,prior_direct=direct[v],prior_priced_bb=broad[v],prior_preflop_actions=all_actions[v]))
            # Count direct first BB response to an unopened SB raise,
            # even if the hero was not in the hand. All earlier acts folds.
            for j,o in enumerate(a):
                seat,act,paid,pot,high,committed,cash,players=o
                if seat==bbi and high>committed and cash>0:
                    broad[seat]+=1
                all_actions[seat]+=1
                if seat==sb and players==2 and high==bb and committed==bb//2 and committed+paid>high and all(x[1]==1 and x[2]==0 for x in a[:j]):
                    if j+1<len(a) and a[j+1][0]==bbi and a[j+1][4]>a[j+1][5]:
                        direct[bbi]+=1
    assert records
    for field in ("prior_direct","prior_priced_bb","prior_preflop_actions"):
        v=[r[field] for r in records]
        emit("OBSERVATION_BUDGET",dict(field=field,n=len(v),mean=st.mean(v),median=st.median(v),maximum=max(v),
            zero=sum(x==0 for x in v),at_least_1=sum(x>=1 for x in v),at_least_5=sum(x>=5 for x in v),at_least_20=sum(x>=20 for x in v)))
    Path("b2-observation-budget.json").write_text(json.dumps(records,indent=2))
    emit("JOURNAL_COVERAGE",dict(tournaments=len(baseline),hands=len(hands),opportunities=len(records),preflop_actions=sum(map(len,obs.values()))))
if __name__=="__main__":
    {"plan":plan,"response":response,"journal":journal}[sys.argv[1]]()
