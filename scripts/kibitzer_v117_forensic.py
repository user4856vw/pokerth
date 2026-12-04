"""Frozen V11.7 intervention forensics; trace data separate from EV input."""
import csv,glob,json,math,statistics as st,sys
from pathlib import Path
from kibitzer_v116_factorial_report import read,sig,stats,emit
EPS=1e-10
def plan():
    rows=list(csv.DictReader(open("archive/v117-paired.csv")))
    d={(int(r["seed"]),int(r["mode"])):r for r in rows}
    assert len(d)==len(rows)==32768
    seeds=sorted({s for s,m in d})
    assert len(seeds)==8192 and set(d)=={(s,m) for s in seeds for m in range(4)}
    def bb(s,m):return float(d[s,m]["bb"])
    A=[s for s in seeds if int(d[s,1]["A"])]
    B=sorted(seeds,key=lambda s:(bb(s,2)-bb(s,0),s))[:10]
    I=[s for s in seeds if abs(bb(s,3)-bb(s,2)-bb(s,1)+bb(s,0))>EPS]
    assert len(A)==32 and len(B)==10 and len(I)==7
    selected=sorted(set(A+B+I));assert len(selected)==42
    expected=[d[s,m] for s in selected for m in range(4)]
    Path("trace-plan.txt").write_text("".join(f"{r['seed']} {r['mode']} {r['model']}\n" for r in expected))
    Path("trace-expected.json").write_text(json.dumps(expected))
    Path("selection.json").write_text(json.dumps(dict(A=A,B=B,I=I)))
    emit("PLAN",dict(seeds=len(selected),replays=len(expected),A=sum(int(r["A"]) for r in expected),B=sum(int(r["B"]) for r in expected)))
def capture():
    rows=read("trace.csv");expected=json.load(open("trace-expected.json"));assert len(rows)==len(expected)==168
    keys={}
    for r,q in zip(rows,expected):
        k=r["seed"],r["mode"];assert k not in keys
        for f in ("seed","mode","model","place","hands","root_eligible","root_selected","lead","forced_call","forced_raise","raise_unavailable","A","B","stress_folds","stress_calls","stress_raises"):
            assert r[f]==int(q[f]),(f,r,q)
        assert r["bb"]==float(q["bb"])
        keys[k]=r
    roots={};hands={};counts={}
    for line in Path("trace.log").read_text().splitlines():
        p=line.split()
        if p[0]=="ROOT":
            phase,paid,mode,model=p[1],*map(int,p[2:5]);f=p[5:]
            assert phase in ("A","B") and f[0]=="F" and f[-2:]==["fold","0"] and f[13:18]==["-1"]*5
            seed,hand,ordinal,street,bb,dealer,sb,bbi,high,inc,a,b=map(int,f[1:13])
            assert street==0 and 0<=a<52 and 0<=b<52 and a!=b
            assert keys[seed,mode]["model"]==model and mode & (1 if phase=="A" else 2)
            nh=int(f[98]);assert len(f)==101+9*nh
            k=phase,paid,model," ".join(f)
            roots.setdefault(k,[]).append(mode)
            key=seed,mode,phase;counts[key]=counts.get(key,0)+1
        elif p[0]=="HAND":
            seed,mode,model,hand,bb,dealer,sb,bbi,field,before,after=map(int,p[1:12])
            k=seed,mode,hand;assert k not in hands and keys[seed,mode]["model"]==model
            cards=list(map(int,p[12:37]));assert len(set(cards))==25 and all(0<=c<52 for c in cards)
            n=int(p[57]);assert len(p)==58+9*n
            acts=[list(map(int,p[58+9*i:67+9*i])) for i in range(n)]
            hands[k]=dict(seed=seed,mode=mode,model=model,hand=hand,bb=bb,dealer=dealer,sb=sb,bbi=bbi,field=field,before=before,after=after,
                hole_cards=cards[:20],board=cards[20:],final_players=list(map(int,p[37:57])),actions=acts)
        else:raise ValueError(line[:200])
    assert len(hands)==sum(r["hands"] for r in rows)
    for (s,m),r in keys.items():
        for phase in ("A","B"):assert counts.get((s,m,phase),0)==r[phase],(s,m,phase)
        assert abs(sum((h["after"]-h["before"])/h["bb"] for k,h in hands.items() if k[:2]==(s,m))-r["bb"])<1e-8
    plan=[];lines=[]
    ranks="23456789TJQKA"
    for i,((phase,paid,model,f),modes) in enumerate(sorted(roots.items())):
        p=f.split();s,h,o,street,bb,dealer,sb,bbi,high,inc,a,b=map(int,p[1:13])
        pl=[list(map(int,p[18+8*j:26+8*j])) for j in range(10)]
        cash,committed=pl[0][:2];pot=sum(q[2] for q in pl);price=min(cash,high-committed)
        hand=ranks[max(a%13,b%13)]+ranks[min(a%13,b%13)]+("" if a%13==b%13 else "s" if a//13==b//13 else "o")
        assert paid>price and paid<=cash
        q=dict(id=i,phase=phase,paid=paid,model=model,seed=s,hand_number=h,ordinal=o,hand=hand,bb=bb,cash=cash,price=price,pot=pot,
               hero_cards=[a,b],committed=committed,high=high,inc=inc,opponents=sum(q[5] for q in pl[1:]),modes=modes)
        # Compare actual post-hand ledger, not the subsequent tournament path.
        observed=[]
        for m in modes:
            actual=hands[s,m,h];base=hands.get((s,0,h))
            nh=int(p[98]);act=actual["actions"][nh];assert act[0]==0 and act[3]==paid
            same_prefix=bool(base and base["before"]==actual["before"] and base["actions"][:nh]==actual["actions"][:nh])
            observed.append(dict(mode=m,actual_hand_bb=(actual["after"]-actual["before"])/bb,
                baseline_same_prefix=same_prefix,baseline_hand_bb=(base["after"]-base["before"])/bb if same_prefix else None,
                remaining_actions=actual["actions"][nh:],board=actual["board"],
                # Observed cards belong exclusively to post-hand evidence.
                actual_hole_cards=actual["hole_cards"],final_players=actual["final_players"]))
        q["observed"]=observed
        plan.append(q);lines.append(f"{phase} {paid} {model} {i} {f}")
    assert 32<=len(plan)<=99
    Path("eval-plan.txt").write_text("\n".join(lines)+"\n")
    # Keep actual cards out of the public counterfactual input file.
    Path("roots.json").write_text(json.dumps(plan,indent=2))
    emit("TRACE",dict(seeds=42,replays=168,hand_records=len(hands),unique_roots=len(plan),
        A=sum(r["phase"]=="A" for r in plan),B=sum(r["phase"]=="B" for r in plan),all_archived_signatures=True))
def report():
    roots=json.load(open("roots.json"));meta={r["id"]:r for r in roots}
    arms={};d={}
    for path in glob.glob("eval-*.csv"):
        for row in csv.reader(open(path)):
            i=int(row[1]);r=meta[i]
            if row[0]=="ARM":
                assert len(row)==4
                k=i,row[2];assert k not in arms;arms[k]=int(row[3])
            else:
                assert row[0]=="EV" and len(row)==7
                p,j,m=map(int,row[2:5]);label=row[5];v=float(row[6]);k=i,p,j,m,label
                assert k not in d and math.isfinite(v)
                d[k]=v
    output=[]
    for i,r in meta.items():
        labels={label for k,label in arms if k==i}
        assert {"fold","call","selected"}<=labels and arms[i,"fold"]==0 and arms[i,"call"]==r["price"] and arms[i,"selected"]==r["paid"]
        assert all(0<=arms[i,l]<=r["cash"] for l in labels)
        profiles=range(3 if r["phase"]=="A" else 1);draws=48 if r["phase"]=="A" else 96
        models=sorted({0,r["model"]}|({5,6} if r["phase"]=="A" else {7,8}))
        expected={(i,p,j,m,l) for p in profiles for j in range(draws) for m in models for l in labels-{"fold"}}
        assert set(k for k in d if k[0]==i)==expected
        cohorts=[]
        for p in profiles:
            for m in models:
                ss=[d[i,p,j,m,"selected"] for j in range(draws)]
                for l in sorted(labels-{"fold"}):
                    z=[d[i,p,j,m,l] for j in range(draws)]
                    cohorts.append(dict(profile=p,model=m,action=l,paid=arms[i,l],**stats(z),
                        versus_selected=stats([x-y for x,y in zip(z,ss)])))
        sel=[x for x in cohorts if x["action"]=="selected"]
        q=dict(**r,cohorts=cohorts,min_mean=min(x["mean"] for x in sel),max_mean=max(x["mean"] for x in sel),
            min_lo3=min(x["lo3"] for x in sel),negative_cohorts=sum(x["mean"]<0 for x in sel),
            adverse_cohorts=sum(x["hi3"]<0 for x in sel),
            alternatives_better=sum(x["versus_selected"]["lo3"]>0 for x in cohorts if x["action"]!="selected"))
        output.append(q)
        emit("ROOT", {k:v for k,v in q.items() if k not in ("cohorts","observed")})
    for phase in ("A","B"):
        z=[r for r in output if r["phase"]==phase]
        emit("PHASE",dict(phase=phase,roots=len(z),all_positive=sum(r["min_mean"]>0 for r in z),
            negative_some=sum(r["negative_cohorts"]>0 for r in z),adverse_some=sum(r["adverse_cohorts"]>0 for r in z),
            alternatives_better_some=sum(r["alternatives_better"]>0 for r in z)))
    Path("forensic-results.json").write_text(json.dumps(output,indent=2))
    emit("COMPLETE",dict(roots=len(output),paired_action_deltas=len(d)))
if __name__=="__main__":{"plan":plan,"capture":capture,"report":report}[sys.argv[1]]()
