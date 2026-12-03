"""Census of frozen V11.6 P2 seeds; public snapshots, not candidate outcomes."""
import csv,collections,hashlib,json,math,statistics as st
from pathlib import Path
import sys
T="seed model place hands bb root_eligible root_selected lead forced_call forced_raise raise_unavailable decisions screened screen_ms".split()
D="seed ordinal hand street bb stack committed pot price minraise maxraise opponents allin field role button sb bbi effective_stack aggressions previously_raised action paid family hu_closed river_terminal canraise".split()
S="seed ordinal hand action ev_uniform ev_power ev_toptail pointwise_min pointwise_max ms".split()
EXPECTED="598d6d45dd03c4e0ceba96912184d54467e6f4e12ae2b7a7a0b2498490f01143"
def read(path,fields,strings=(),floats=()):
    out=[]
    with open(path) as f:
        for row in csv.reader(f):
            assert len(row)==len(fields),(path,row)
            out.append({k:v if k in strings else float(v) if k in floats else int(v) for k,v in zip(fields,row)})
    return out
def key(r):return r["seed"],r["ordinal"]
def describe(label,rs,hands):
    return dict(group=label,n=len(rs),per100=100*len(rs)/hands,
        price_bb=sum(r["price"]/r["bb"] for r in rs),
        paid_bb=sum(r["paid"]/r["bb"] for r in rs),
        pot_bb=sum(r["pot"]/r["bb"] for r in rs),
        price_mean=st.mean(r["price"]/r["bb"] for r in rs) if rs else 0,
        price_median=st.median(r["price"]/r["bb"] for r in rs) if rs else 0,
        actions=dict(collections.Counter(r["action"] for r in rs)),
        hu=sum(r["opponents"]==1 for r in rs),
        allin=sum(r["allin"]>0 for r in rs),
        legal_raise=sum(r["canraise"] for r in rs),
        tournaments=len({r["seed"] for r in rs}))
def emit(tag,obj):print(tag,json.dumps(obj,sort_keys=True),flush=True)
def main(directory):
    p=Path(directory)
    ts=read(p/"tournaments.csv",T,floats=("bb","screen_ms"))
    ds=read(p/"decisions.csv",D,strings=("action","family"))
    ss=read(p/"river-screen.csv",S,strings=("action",),floats=tuple(S[4:]))
    assert len(ts)==128
    ts.sort(key=lambda r:r["seed"])
    assert [r["seed"] for r in ts]==list(range(2600700000,2600700128))
    # Exact same signature as previously saved baseline P2 artifact.
    signature="\n".join(",".join(float(r[k]).hex() if k=="bb" else str(r[k]) for k in T[:11]) for r in ts)+"\n"
    actual=hashlib.sha256(signature.encode()).hexdigest()
    assert actual==EXPECTED,("baseline drift",actual)
    byseed={r["seed"]:r for r in ts}
    assert len({key(r) for r in ds})==len(ds)==sum(r["decisions"] for r in ts)
    assert len({key(r) for r in ss})==len(ss)==sum(r["screened"] for r in ts)
    dmap={key(r):r for r in ds}
    assert {key(r) for r in ss}=={key(r) for r in ds if r["river_terminal"] and r["action"] in ("call","fold")}
    ords=collections.defaultdict(list)
    for r in ds:
        ords[r["seed"]].append(r["ordinal"])
        assert r["bb"]>0 and 1<=r["hand"]<=byseed[r["seed"]]["hands"]
        assert 0<=r["price"]<=r["stack"] and 0<=r["paid"]<=r["stack"]
        assert r["action"] in ("call","fold","check","raise")
        if r["action"]=="call":assert r["price"]==r["paid"]>0
        if r["action"]=="fold":assert r["price"]>0 and not r["paid"]
        if r["action"]=="check":assert not r["price"] and not r["paid"]
        if r["action"]=="raise":assert r["canraise"] and r["paid"]>=r["minraise"]
    for s,ord in ords.items():assert ord==list(range(1,byseed[s]["decisions"]+1))
    # Verify complete journal coverage and mask all unrevealed board cards.
    seen=set()
    with open(p/"public-states.txt") as f:
        for line in f:
            a=line.split()
            assert a[0]=="F"
            s,h,o,street,bb=map(int,a[1:6])
            r=dmap[s,o]
            assert (s,o) not in seen;seen.add((s,o))
            assert (h,street,bb)==(r["hand"],r["street"],r["bb"])
            hero=list(map(int,a[11:13]));board=list(map(int,a[13:18]))
            n=street+2 if street else 0
            assert all(x==-1 for x in board[n:])
            cards=hero+board[:n]
            assert len(cards)==len(set(cards)) and all(0<=x<52 for x in cards)
            nh=int(a[98]);assert len(a)==101+9*nh
            assert a[-2]==r["action"] and int(a[-1])==r["paid"]
    assert seen==set(dmap)
    print("CENSUS PASS original P2 signature identical, every public decision unique, future board masked")
    hands=sum(r["hands"] for r in ts)
    emit("TOTAL",dict(tournaments=len(ts),hands=hands,decisions=len(ds),screened=len(ss),
        screen_ms=sum(r["screen_ms"] for r in ts),signature=actual))
    names=("preflop","flop","turn","river")
    for street,name in enumerate(names):
        r=[x for x in ds if x["street"]==street]
        emit("STREET",describe(name,r,hands))
        for priced in (False,True):
            emit("STREET_PRICE",describe(name+("_priced" if priced else "_free"),[x for x in r if bool(x["price"])==priced],hands))
        for family in sorted({x["family"] for x in r}):
            emit("FAMILY",describe(name+":"+family,[x for x in r if x["family"]==family],hands))
    for model in (0,5,6):
        seeds={x["seed"] for x in ts if x["model"]==model}
        h=sum(byseed[s]["hands"] for s in seeds)
        for street,name in enumerate(names):
            emit("COHORT",dict(model=model,**describe(name,[r for r in ds if r["seed"] in seeds and r["street"]==street],h)))
    # Descriptive bins ONLY; not strategy rules.
    for low,high in ((0,5),(5,10),(10,20),(20,40),(40,math.inf)):
        r=[x for x in ds if x["street"]==0 and low<=x["stack"]/x["bb"]<high]
        emit("STACK",describe(str(low)+"-"+str(high),r,hands))
    for action in ("fold","call","raise","check"):
        for street,name in enumerate(names):
            r=[x for x in ds if x["street"]==street and x["action"]==action]
            emit("ACTION",describe(name+":"+action,r,hands))
    for label,fn in (
        ("preflop first priced big blind",lambda r:r["street"]==0 and r["bbi"] and r["price"]>0 and not r["previously_raised"]),
        ("preflop blind defence both blinds",lambda r:r["street"]==0 and (r["bbi"] or r["sb"]) and r["price"]>0 and not r["previously_raised"]),
        ("preflop unopened or limped price",lambda r:r["street"]==0 and r["aggressions"]==0 and r["price"]>0),
        ("preflop facing aggression",lambda r:r["street"]==0 and r["aggressions"]>0 and r["price"]>0),
        ("preflop first price increase",lambda r:r["street"]==0 and r["aggressions"]==1 and r["price"]>0),
        ("preflop multiple price increases",lambda r:r["street"]==0 and r["aggressions"]>=2 and r["price"]>0),
        ("heads-up locked all-in",lambda r:r["hu_closed"]),
        ("flop/turn priced heads-up",lambda r:r["street"] in (1,2) and r["price"]>0 and r["opponents"]==1),
        ("flop/turn free heads-up legal bet",lambda r:r["street"] in (1,2) and not r["price"] and r["opponents"]==1 and r["canraise"]),
        ("river terminal call/fold",lambda r:r["river_terminal"] and r["action"] in ("call","fold")),
        ("river free heads-up legal bet",lambda r:r["street"]==3 and not r["price"] and r["opponents"]==1 and r["canraise"]),
        ("all priced multiway",lambda r:r["price"]>0 and r["opponents"]>1),
    ):
        emit("TARGET",describe(label,[r for r in ds if fn(r)],hands))
    # All support is model-relative. Three EV estimates of the same
    # alternate action vs baseline; no policy selection or held-out claim.
    evs=("ev_uniform","ev_power","ev_toptail")
    for r in ss:
        assert all(math.isfinite(r[k]) for k in S[4:])
        assert all(r["pointwise_min"]-1e-8<=r[k]<=r["pointwise_max"]+1e-8 for k in evs)
        assert r["action"]==dmap[key(r)]["action"]
        r["min_ev"]=min(r[k] for k in evs);r["max_ev"]=max(r[k] for k in evs)
    for action in ("all","fold","call"):
        r=[x for x in ss if action=="all" or x["action"]==action]
        pos=[x for x in r if x["min_ev"]>1e-10]
        mixed=[x for x in r if x["min_ev"]<=1e-10 and x["max_ev"]>1e-10]
        emit("SCREEN",dict(action=action,n=len(r),all_three_positive=len(pos),
            disagreement=len(mixed),none_positive=len(r)-len(pos)-len(mixed),
            pointwise_positive=sum(x["pointwise_min"]>1e-10 for x in r),
            sum_positive_min_ev=sum(x["min_ev"] for x in pos),
            mean_positive_min_ev=st.mean(x["min_ev"] for x in pos) if pos else 0,
            screened_local_bb100=100*sum(x["min_ev"] for x in pos)/hands,
            max_positive_min_ev=max((x["min_ev"] for x in pos),default=0),
            worst_possible=sum(x["pointwise_min"] for x in pos),
            cohorts=dict(collections.Counter(byseed[x["seed"]]["model"] for x in pos))))
    out=sorted(ss,key=lambda r:r["min_ev"],reverse=True)
    with open(p/"river-screen-ranked.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=S+["min_ev","max_ev"]);w.writeheader();w.writerows(out)
    print("COMPLETE census plus model-dependent terminal screen; no strategy change or promotion")
if __name__=="__main__":main(sys.argv[1])
