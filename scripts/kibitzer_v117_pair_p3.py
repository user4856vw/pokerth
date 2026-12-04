"""P3 public-state HU value-extraction pilot; no outcome-based selection."""
import csv,glob,json,hashlib,collections,math,statistics as st,sys
from pathlib import Path
from kibitzer_v116_factorial_report import emit
DRAWS=16
MODELS=(0,9,10,11)
def plan():
    rows=list(csv.DictReader(open("recovered/pair-decisions.csv")));assert len(rows)==22049
    pool={(int(r["seed"]),int(r["ordinal"])):r for r in rows if r["pair_class"]=="overpair" and r["action"]=="check"}
    assert len(pool)==4410
    eligible=[];seen=set();paths=glob.glob("raw/pair-census-*/census.log");assert len(paths)==16
    for path in paths:
        for line in open(path):
            if not line.startswith("F "):continue
            p=line.split();s,h,o,street,bb,dealer,sb,bbi,high,inc,a,b=map(int,p[1:13]);key=s,o
            if key not in pool:continue
            r=pool[key];assert key not in seen;seen.add(key)
            assert h==int(r["hand"]) and street==int(r["street"]) and a==int(r["hero_a"]) and b==int(r["hero_b"]) and p[-2:]==["check","0"]
            n=street+2;assert p[13:13+n]==r["board"].split() and p[13+n:18]==["-1"]*(5-n)
            pl=[list(map(int,p[18+8*i:26+8*i])) for i in range(10)]
            nh=int(p[98]);assert len(p)==101+9*nh
            opp=[q for q in pl[1:] if q[5]]
            # Strict HU scope, fresh free action, actual legal bet, both
            # stacks can match at least the minimum (no excess overbet).
            if len(opp)!=1 or high or pl[0][1] or pl[0][6] or pl[0][4]>=0 or inc<=0:continue
            cap=min(pl[0][0],opp[0][0]);mn=min(pl[0][0],inc)
            if mn<=0 or cap<mn:continue
            # Exclude exact-tree strong-river roots (and board-only trips
            # or better on any street), avoiding loss of an already
            # scheduled check-call or check-raise in the check arm.
            if r["diag_available"]!="1" or float(r["category"])>=3 or float(r["proposed_action"])!=0:continue
            if any(int(c)%13>=a%13 for c in p[13:13+n]):continue
            pot=sum(q[2] for q in pl);assert pot==int(r["pot"])>0
            sizes={}
            for arm,target in enumerate((pot//3,pot//2,pot),1):
                paid=min(cap,max(mn,target))
                if paid not in sizes.values():sizes[arm]=paid
            eligible.append((dict({k:v for k,v in r.items() if k!="hand_net_bb"},sizes=sizes),line.strip()))
    assert seen==set(pool)
    groups=collections.defaultdict(list)
    for r,line in eligible:
        rank=int(r["rank"]);band=0 if rank<=4 else 1 if rank<=8 else 2
        groups[(int(r["street"]),r["position"],r["spr_band"],band)].append((r,line))
    for z in groups.values():
        z.sort(key=lambda x:hashlib.sha256(f"P3-3830:{x[0]['seed']}:{x[0]['ordinal']}".encode()).digest())
    chosen=[]
    for street in (1,2,3):
        ks=[k for k in sorted(groups) if k[0]==street]
        target=min(48,sum(len(groups[k]) for k in ks));count=0
        while count<target:
            for k in ks:
                if groups[k] and count<target:chosen.append(groups[k].pop());count+=1
    assert len(chosen)>0 and len(chosen)<=144
    chosen.sort(key=lambda x:(int(x[0]["seed"]),int(x[0]["ordinal"])))
    meta=[];lines=[]
    for i,(r,line) in enumerate(chosen):meta.append(dict(r,id=i));lines.append(f"{i} {line}")
    Path("p3-plan.txt").write_text("\n".join(lines)+"\n")
    Path("p3-meta.json").write_text(json.dumps(meta))
    emit("PLAN",dict(all_checks=len(pool),eligible=len(eligible),states=len(meta),draws=DRAWS,eligible_by_street=dict(collections.Counter(r["street"] for r,line in eligible)),
        selected_by_street=dict(collections.Counter(r["street"] for r in meta)),planned_completions=len(meta)*3*DRAWS,
        planned_comparisons=sum(len(r["sizes"]) for r in meta)*3*DRAWS*len(MODELS)))
def stats(z):
    m=st.mean(z);se=st.stdev(z)/math.sqrt(len(z)) if len(z)>1 else 0
    return dict(n=len(z),mean=m,se=se,lo3=m-3*se,hi3=m+3*se,negative=sum(v<0 for v in z),worst=min(z))
def report():
    meta=json.load(open("p3-meta.json"));N=len(meta);assert 0<N<=144
    d={};unsupported=set();base={}
    for path in glob.glob("results/**/p3-*.csv",recursive=True):
        for row in csv.reader(open(path)):
            i,p,j=map(int,row[:3]);assert 0<=i<N and 0<=p<3 and 0<=j<DRAWS
            if row[3]=="unsupported":
                assert len(row)==5 and (i,p,j) not in unsupported and int(row[4])==4097
                unsupported.add((i,p,j));continue
            assert len(row)==14
            m,arm,paid,attempt=map(int,row[3:7])
            assert m in MODELS and str(arm) in meta[i]["sizes"] and paid==meta[i]["sizes"][str(arm)] and 1<=attempt<=4096
            delta,check,bet=map(float,row[7:10]);after,fold,sd,response=map(int,row[10:])
            assert all(math.isfinite(x) for x in (delta,check,bet)) and abs(delta-(bet-check))<=1e-8 and after>=0
            assert fold in (0,1) and sd in (0,1) and fold+sd<=1 and response in (1,3,4)
            k=i,p,j,m,arm;assert k not in d;d[k]=(delta,check,bet,after,fold,sd,response)
            q=i,p,j,m;assert q not in base or base[q]==check;base[q]=check
    expected={(i,p,j,m,int(a)) for i,r in enumerate(meta) for p in range(3) for j in range(DRAWS) for m in MODELS for a in r["sizes"] if (i,p,j) not in unsupported}
    assert set(d)==expected
    cohorts=[];states=[]
    for i,r in enumerate(meta):
        assert r["id"]==i
        for arm,paid in r["sizes"].items():
            arm=int(arm);z=[]
            for p in range(3):
                for m in MODELS:
                    a=[d[i,p,j,m,arm] for j in range(DRAWS) if (i,p,j) not in unsupported]
                    q=dict(id=i,arm=arm,profile=p,model=m,n=len(a))
                    if a:q.update(stats([x[0] for x in a]),check_ev=st.mean(x[1] for x in a),bet_ev=st.mean(x[2] for x in a),
                        mean_future_paid_bb=st.mean(x[3]/int(r["bb"]) for x in a),hero_fold_rate=st.mean(x[4] for x in a),
                        showdown_rate=st.mean(x[5] for x in a),opponent_fold_rate=st.mean(x[6]==1 for x in a),
                        opponent_call_rate=st.mean(x[6]==3 for x in a),opponent_raise_rate=st.mean(x[6]==4 for x in a))
                    z.append(q);cohorts.append(q)
            complete=all(q["n"]==DRAWS for q in z)
            # Metadata already contains the historical paid/paid_bb fields.
            # Preserve the original input; override these only in the candidate row.
            q=dict(r,arm=arm,paid=paid,paid_bb=paid/int(r["bb"]),complete=int(complete))
            if complete:q.update(min_gain=min(c["mean"] for c in z),max_gain=max(c["mean"] for c in z),min_lo3=min(c["lo3"] for c in z),
                all_positive=int(all(c["mean"]>0 for c in z)),all_lo3_positive=int(all(c["lo3"]>0 for c in z)),
                all_negative=int(all(c["mean"]<0 for c in z)),any_hi3_negative=int(any(c["hi3"]<0 for c in z)),worst=min(c["worst"] for c in z))
            states.append(q)
    Path("p3-cohorts.json").write_text(json.dumps(cohorts))
    Path("p3-states.json").write_text(json.dumps(states))
    for dims in [("arm",),("street","arm"),("position","arm"),("spr_band","arm")]:
        g=collections.defaultdict(list)
        for q in states:g[tuple(q[k] for k in dims)].append(q)
        for key,z in sorted(g.items()):
            ok=[q for q in z if q["complete"]]
            emit("GROUP",dict(dims="|".join(dims),group="|".join(map(str,key)),states=len(z),complete=len(ok),
                all_positive=sum(q["all_positive"] for q in ok),all_lo3_positive=sum(q["all_lo3_positive"] for q in ok),
                all_negative=sum(q["all_negative"] for q in ok),any_hi3_negative=sum(q["any_hi3_negative"] for q in ok),
                mean_min_gain=st.mean(q["min_gain"] for q in ok) if ok else None,
                mean_max_gain=st.mean(q["max_gain"] for q in ok) if ok else None,worst=min((q["worst"] for q in ok),default=None)))
            if dims in (("arm",),("street","arm")):
                ids={(q["id"],q["arm"]) for q in ok}
                for p in range(3):
                    for m in MODELS:
                        a=[c for c in cohorts if (c["id"],c["arm"]) in ids and c["profile"]==p and c["model"]==m]
                        if a:emit("COHORT",dict(dims="|".join(dims),group="|".join(map(str,key)),profile=p,model=m,states=len(a),
                            mean_gain=st.mean(c["mean"] for c in a),negative_draws=sum(c["negative"] for c in a),worst=min(c["worst"] for c in a),
                            mean_opp_fold=st.mean(c["opponent_fold_rate"] for c in a),mean_opp_call=st.mean(c["opponent_call_rate"] for c in a),
                            mean_opp_raise=st.mean(c["opponent_raise_rate"] for c in a)))
    for q in sorted((q for q in states if q["complete"] and q["all_positive"]),key=lambda q:-q["min_gain"])[:30]:
        emit("CANDIDATE",{k:q[k] for k in ("id","seed","hand","ordinal","street","rank","board","arm","paid_bb","min_gain","max_gain","min_lo3","all_lo3_positive")})
    emit("COMPLETE",dict(states=N,state_sizes=len(states),supported_completions=N*3*DRAWS-len(unsupported),unsupported_draws=len(unsupported),paired_comparisons=len(d),
        distinct_states_all_positive=len({q["id"] for q in states if q["complete"] and q["all_positive"]}),distinct_states_all_lo3_positive=len({q["id"] for q in states if q["complete"] and q["all_lo3_positive"]})))
if __name__=="__main__":{"plan":plan,"report":report}[sys.argv[1]]()
