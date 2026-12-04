"""Read-only, exhaustive pocket-pair census on 8192 archived baseline seeds."""
import csv,glob,json,math,sys,collections,statistics as st
from pathlib import Path
from kibitzer_v116_factorial_report import read,emit
N=8192;BEGIN=2601300000
MODELS=(0,1,2,5,6,7,8)
FIELDS=("seed","mode","model","place","hands","root_eligible","root_selected","lead","forced_call","forced_raise","raise_unavailable","A","B","stress_folds","stress_calls","stress_raises")
def plan():
    rows=list(csv.DictReader(open("archive/v117-paired.csv")))
    d={(int(r["seed"]),int(r["mode"])):r for r in rows}
    assert len(d)==len(rows)==4*N and set(d)=={(s,m) for s in range(BEGIN,BEGIN+N) for m in range(4)}
    Path("plan").mkdir(exist_ok=True)
    for shard in range(16):
        a=[d[s,0] for s in range(BEGIN+512*shard,BEGIN+512*(shard+1))]
        assert all(int(r["model"])==MODELS[(int(r["seed"])-BEGIN)%7] for r in a)
        Path(f"plan/seeds-{shard}.txt").write_text("".join(f"{r['seed']} {r['model']}\n" for r in a))
        Path(f"plan/expected-{shard}.json").write_text(json.dumps(a))
    emit("PLAN",dict(seeds=N,arms=1,shards=16))
def verify(shard,base):
    a=read(str(base/"tournaments.csv"));b=json.load(open(f"plan/expected-{shard}.json"))
    assert len(a)==len(b)==512
    for r,q in zip(a,b):
        for k in FIELDS:assert r[k]==int(q[k]),(k,r,q)
        assert r["bb"]==float(q["bb"])
    return a
def aggregate():
    allrows=[];hands={};totals={};snapshots={};diagnostics={};shadow=0
    for shard in range(16):
        base=Path(f"results/pair-census-{shard}")
        allrows+=verify(shard,base)
        pending=None
        for line in (base/"census.log").open():
            p=line.split();tag=p[0]
            if tag in ("T","H"):assert pending is None,(shard,tag,pending)
            if tag=="T":
                seed,model,dec,post,pair=map(int,p[1:]);assert seed not in totals and 0<=pair<=post<=dec
                totals[seed]=(model,dec,post,pair)
            elif tag=="H":
                seed,h,bb,field,a,b,before,after=map(int,p[1:]);k=seed,h
                assert k not in hands and a%13==b%13 and a!=b and bb>0
                hands[k]=dict(seed=seed,hand=h,bb=bb,field=field,rank=a%13,before=before,after=after,net_bb=(after-before)/bb)
            elif tag=="E":
                seed,o,h,street=map(int,p[1:5]);k=seed,o;assert len(p)==29
                # Hypothetical exact-river Table copies start frequencyOrdinal at 0.
                # They produce E records, never actual F records. Keep only the
                # immediately preceding E whose identity matches a real F.
                if pending is not None:
                    assert pending[0][1]==1,("unexpected unpaired diagnostic",pending)
                    shadow+=1
                keys="equity se category private ahead tie outs unbeatable model_valid balanced value bluff agg_actions agg_streets empirical_valid empirical_lo empirical_hi sidepot_uncertain eligible legacy_action v7_action proposed_action proposed_amount".split()
                vals=list(map(float,p[5:28]));assert all(math.isfinite(x) for x in vals)
                pending=(k,dict(zip(keys,vals),reason=p[28],diag_hand=h,diag_street=street))
            elif tag=="F":
                seed,h,o,street,bb,dealer,sb,bbi,high,inc,a,b=map(int,p[1:13]);k=seed,o
                assert k not in snapshots and street in (1,2,3) and a%13==b%13 and a!=b and bb>0
                if pending is not None:
                    assert pending[0]==k and pending[1]["diag_hand"]==h and pending[1]["diag_street"]==street and k not in diagnostics,(k,pending)
                    diagnostics[k]=pending[1];pending=None
                board=list(map(int,p[13:18]));n=street+2
                assert board[n:]==[-1]*(5-n) and len(set(board[:n]+[a,b]))==n+2 and all(0<=c<52 for c in board[:n]+[a,b])
                pl=[list(map(int,p[18+8*i:26+8*i])) for i in range(10)]
                nh=int(p[98]);assert len(p)==101+9*nh
                hist=[list(map(int,p[99+9*i:108+9*i])) for i in range(nh)]
                action=p[-2];paid=int(p[-1]);cash,committed=pl[0][:2];pot=sum(q[2] for q in pl)
                price=min(cash,max(0,high-committed));assert pot>0 and cash>0 and pl[0][5] and 0<=paid<=cash
                assert action in ("check","fold","call","raise")
                assert action!="call" or paid==price
                assert action not in ("fold","check") or paid==0
                assert action!="fold" or price>0
                assert action!="check" or price==0
                opp=[(i,q) for i,q in enumerate(pl[1:],1) if q[5]];assert opp
                active=[(i,q) for i,q in opp if q[0]>0]
                close=all(q[4]>=0 and q[1]>=high for i,q in active)
                # Does a hypothetical call leave any subsequent hero action?
                if not price:closure="free"
                elif len(opp)==1 and (price==cash or not active):closure="hu_allin"
                elif street==3 and close and len(opp)==1:closure="hu_river_terminal"
                elif price==cash:closure="hero_allin_multiway"
                elif not active:closure="opponents_allin"
                elif street==3 and close:closure="multiway_river_closed"
                else:closure="future_or_open"
                r=a%13;ranks=[c%13 for c in board[:n]];higher=len({v for v in ranks if v>r});hit=ranks.count(r)
                paired=len(set(ranks))<n;maxs=max(collections.Counter(c//13 for c in board[:n]).values())
                connected=any(len(set(ranks)&w)>=3 for w in [{12,0,1,2,3}]+[set(range(i,i+5)) for i in range(9)])
                cover=max(q[0]+q[1]-committed for i,q in opp)
                eff=max(0,min(cash,cover));spr=eff/pot
                previous=[x for x in hist if x[0]!=0 and any(i==x[0] for i,q in opp)]
                ag=[x for x in previous if x[2] in (4,5) or x[2]==6 and x[6]+x[3]>x[5]]
                cls="rank_hit" if hit else "overpair" if higher==0 else "one_overcard" if higher==1 else "multiple_overcards"
                snapshots[k]=dict(seed=seed,hand=h,ordinal=o,street=street,bb=bb,rank=r,hero_a=a,hero_b=b,board=" ".join(map(str,board[:n])),
                    higher_ranks=higher,higher_cards=sum(v>r for v in ranks),rank_hits=hit,pair_class=cls,paired=int(paired),max_suit=maxs,connected=int(connected),
                    opponents=len(opp),field=sum(q[0]+q[2]>0 for q in pl),dealer=dealer,sb=sb,bbi=bbi,position=("HU_IP" if (0-dealer-1)%10>(opp[0][0]-dealer-1)%10 else "HU_OOP") if len(opp)==1 else "multiway",
                    cash=cash,committed=committed,pot=pot,price=price,paid=paid,action=action,closure=closure,street_closes=int(close),
                    effective=eff,remaining_spr=spr,exposure=price/cash,price_bb=price/bb,paid_bb=paid/bb,
                    effective_bb=eff/bb,required_naive=price/(pot+price),aggressive_streets=len({x[1] for x in ag}),
                    aggressive_actions=len(ag),current_aggression=sum(x[1]==street for x in ag))
            else:raise ValueError(line[:200])
        assert pending is None,(shard,pending)
    assert len(allrows)==N and len(totals)==N
    sig={r["seed"]:r for r in allrows};assert set(sig)==set(totals)
    assert set(diagnostics)<=set(snapshots)
    ct=collections.Counter(s for s,o in snapshots);hc=collections.Counter(s for s,h in hands)
    for s,(model,dec,post,pair) in totals.items():
        assert sig[s]["model"]==model and ct[s]==pair and hc[s]<=sig[s]["hands"]
    rows=[]
    for k,r in sorted(snapshots.items()):
        h=hands[r["seed"],r["hand"]];assert h["bb"]==r["bb"] and h["rank"]==r["rank"]
        d=diagnostics.get(k)
        if d:
            assert d["diag_hand"]==r["hand"] and d["diag_street"]==r["street"]
            assert 0<=d["equity"]<=1 and d["se"]>=0
        # A forced exact-river continuation can bypass hero(), so retain
        # its action even when no new diagnostic estimate was calculated.
        row=dict(**r,model=sig[r["seed"]]["model"],hand_net_bb=h["net_bb"],diag_available=int(d is not None))
        if d:row.update(d)
        row["depth_band"]=next((f"<={x}" for x in (5,10,20,40,80,150) if r["effective_bb"]<=x),">150")
        row["spr_band"]=next((f"<={x}" for x in (1,2,4,8) if r["remaining_spr"]<=x),">8")
        rows.append(row)
    keys=sorted(set().union(*(r.keys() for r in rows)))
    with open("pair-decisions.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=keys);w.writeheader();w.writerows(rows)
    with open("pair-hands.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=list(next(iter(hands.values()))));w.writeheader();w.writerows(hands.values())
    emit("CENSUS",dict(seeds=N,hands=sum(r["hands"] for r in allrows),all_decisions=sum(x[1] for x in totals.values()),
        postflop_decisions=sum(x[2] for x in totals.values()),dealt_pair_hands=len(hands),pair_decisions=len(rows),
        pair_postflop_hands=len({(r["seed"],r["hand"]) for r in rows}),missing_diagnostics=sum(not r["diag_available"] for r in rows),
        excluded_hypothetical_diagnostics=shadow,baseline_bb100=100*sum(r["bb"] for r in allrows)/sum(r["hands"] for r in allrows)))
    groups=[]
    for dims in [("pair_class",),("higher_ranks",),("rank",),("street",),("model",),("pair_class","street"),("pair_class","closure"),("pair_class","opponents"),
                 ("pair_class","paired"),("pair_class","max_suit"),("pair_class","connected"),("pair_class","depth_band"),("pair_class","spr_band"),
                 ("pair_class","position"),("pair_class","aggressive_streets"),("pair_class","model"),("rank","higher_ranks")]:
        g=collections.defaultdict(list)
        for r in rows:g[tuple(r[k] for k in dims)].append(r)
        for key,z in sorted(g.items()):
            priced=[r for r in z if r["price"]>0];calls=[r for r in priced if r["action"]=="call"];free=[r for r in z if r["price"]==0]
            # Hand outcomes descriptive, counted once within each stratum.
            hs={(r["seed"],r["hand"]):r["hand_net_bb"] for r in z}
            g0=dict(dims="|".join(dims),group="|".join(map(str,key)),decisions=len(z),hands=len(hs),priced=len(priced),
                calls=len(calls),folds=sum(r["action"]=="fold" for r in priced),priced_raises=sum(r["action"]=="raise" for r in priced),
                free=len(free),checks=sum(r["action"]=="check" for r in free),free_raises=sum(r["action"]=="raise" for r in free),
                call_bb=sum(r["paid_bb"] for r in calls),raise_bb=sum(r["paid_bb"] for r in z if r["action"]=="raise"),
                future_open_call_bb=sum(r["paid_bb"] for r in calls if r["closure"]=="future_or_open"),
                net_hand_bb=sum(hs.values()),negative_hand_count=sum(v<0 for v in hs.values()))
            groups.append(g0)
            if dims in (("pair_class",),("pair_class","closure"),("pair_class","street")):emit("GROUP",g0)
    with open("pair-strata.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=list(groups[0]));w.writeheader();w.writerows(groups)
    # Exposure shortlist, not a mistake ranking. Keep all states in raw census.
    for cls in ("overpair","one_overcard","multiple_overcards","rank_hit"):
        z=[r for r in rows if r["pair_class"]==cls and r["action"]=="call" and r["closure"]=="future_or_open"]
        for r in sorted(z,key=lambda r:-r["paid_bb"])[:10]:
            emit("EXPOSURE",{k:r.get(k) for k in ("seed","hand","ordinal","rank","board","street","opponents","paid_bb","exposure","remaining_spr","equity","balanced","value","bluff","reason","hand_net_bb")})
    print("PAIR CENSUS COMPLETE; no action changes, no EV conclusions from realized outcomes")
if __name__=="__main__":
    if sys.argv[1]=="plan":plan()
    elif sys.argv[1]=="verify":verify(int(sys.argv[2]),Path("."))
    elif sys.argv[1]=="aggregate":aggregate()
