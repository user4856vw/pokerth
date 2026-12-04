"""Exhaustive P1 audit of archived terminal HU pocket-pair states."""
import collections,csv,glob,json,math,sys
from pathlib import Path
from kibitzer_v116_factorial_report import emit
PROFILES=("uniform","balanced","value","bluff","power","top_tail")
CLOSURES={"hu_allin","hu_river_terminal"}
EPS=1e-10
def plan():
    rows=list(csv.DictReader(open("recovered/pair-decisions.csv")))
    assert len(rows)==22049
    meta={(int(r["seed"]),int(r["ordinal"])):r for r in rows if r["closure"] in CLOSURES}
    assert len(meta)==1295 and sum(r["pair_class"] in ("one_overcard","multiple_overcards") for r in meta.values())==591
    roots={}
    paths=glob.glob("raw/pair-census-*/census.log")
    assert len(paths)==16
    for path in paths:
        for line in open(path):
            if not line.startswith("F "):continue
            p=line.split();s,h,o,street,bb,dealer,sb,bbi,high,inc,a,b=map(int,p[1:13]);key=s,o
            if key not in meta:continue
            r=meta[key];assert key not in roots and h==int(r["hand"]) and street==int(r["street"]) and a==int(r["hero_a"]) and b==int(r["hero_b"])
            assert p[-2]==r["action"] and int(p[-1])==int(r["paid"])
            n=street+2;assert p[13:13+n]==r["board"].split() and p[13+n:18]==["-1"]*(5-n)
            pl=[list(map(int,p[18+8*i:26+8*i])) for i in range(10)]
            nh=int(p[98]);assert len(p)==101+9*nh
            opp=[q for q in pl[1:] if q[5]];assert len(opp)==1 and pl[0][5]
            v=opp[0];price=min(pl[0][0],max(0,high-pl[0][1]))
            assert price==int(r["price"])>0 and sum(q[2] for q in pl)==int(r["pot"])
            assert price==pl[0][0] or v[0]==0 or street==3 and v[4]>=0 and v[1]>=high
            roots[key]=line.strip()
    assert set(roots)==set(meta)
    cases=[];lines=[]
    for i,k in enumerate(sorted(roots)):
        r=dict(meta[k],id=i);cases.append(r);lines.append(f"{i} {roots[k]}")
    Path("p1-plan.txt").write_text("\n".join(lines)+"\n")
    # Only public fields enter eval-plan. Outcomes remain in meta artifact,
    # and are deliberately excluded from the final action-EV analysis.
    clean=[{k:v for k,v in r.items() if k not in ("hand_net_bb",)} for r in cases]
    Path("p1-meta.json").write_text(json.dumps(clean))
    emit("PLAN",dict(states=len(cases),by_street=dict(collections.Counter(r["street"] for r in cases)),actions=dict(collections.Counter(r["action"] for r in cases)),vulnerable=591))
def report():
    meta=json.load(open("p1-meta.json"));assert len(meta)==1295
    d={}
    fields=("ev","equity","strong_mass","strong_ev","weak_ev","weak_threshold","min_combo_ev","max_combo_ev","lose_chips","tie_chips","win_chips","fold_credit","combos","runouts")
    for path in glob.glob("results/**/p1-*.csv",recursive=True):
        for row in csv.reader(open(path)):
            assert len(row)==16
            i,p=map(int,row[:2]);assert 0<=i<len(meta) and 0<=p<6 and (i,p) not in d
            z=dict(zip(fields,map(float,row[2:])));assert all(math.isfinite(v) for v in z.values())
            n=int(meta[i]["street"])+2
            c=math.comb(52-n-2,2);b=math.comb(52-n-4,5-n)
            assert z["combos"]==c and z["runouts"]==c*b
            assert -EPS<=z["equity"]<=1+EPS and -EPS<=z["strong_mass"]<=1+EPS
            assert z["min_combo_ev"]-EPS<=z["ev"]<=z["max_combo_ev"]+EPS
            assert z["lose_chips"]<=z["tie_chips"]<=z["win_chips"]
            if z["weak_threshold"]!=-1:assert 0<z["weak_threshold"]<1 and z["strong_ev"]<0<z["weak_ev"]
            d[i,p]=z
    assert set(d)=={(i,p) for i in range(len(meta)) for p in range(6)}
    rows=[]
    for i,r in enumerate(meta):
        assert r["id"]==i
        zz=[d[i,p] for p in range(6)]
        for field in ("min_combo_ev","max_combo_ev","lose_chips","tie_chips","win_chips","fold_credit","combos","runouts"):
            assert len({z[field] for z in zz})==1
        # Uniform is a diagnostic anchor; consensus across conditioned
        # models (1..5) is explicitly separate from including uniform.
        vals=[z["ev"] for z in zz];lo=min(vals[1:]);hi=max(vals[1:])
        action=r["action"]
        gain=[v if action=="fold" else -v if action=="call" else None for v in vals]
        robust=action in ("fold","call") and min(gain[1:])>EPS
        broad=robust and gain[0]>EPS
        # No promotion: a raise baseline is not compared to a call here.
        row=dict(**r,**{f"{name}_{key}":z[key] for name,z in zip(PROFILES,zz) for key in ("ev","equity","strong_mass","strong_ev","weak_ev","weak_threshold")},
                 min_conditioned_ev=lo,max_conditioned_ev=hi,
                 robust_reversal=int(robust),uniform_also_supports=int(broad),
                 min_conditioned_gain=min(gain[1:]) if action!="raise" else "",
                 max_conditioned_gain=max(gain[1:]) if action!="raise" else "",
                 **{k:zz[0][k] for k in ("min_combo_ev","max_combo_ev","lose_chips","tie_chips","win_chips","fold_credit","combos","runouts")})
        rows.append(row)
    with open("p1-state-results.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
    groups=[]
    for dims in [(),("pair_class",),("action",),("pair_class","action"),("pair_class","street"),("pair_class","closure"),("model",),("rank",),("pair_class","model"),("pair_class","higher_ranks")]:
        g=collections.defaultdict(list)
        for r in rows:g[tuple(r[k] for k in dims)].append(r)
        for key,z in sorted(g.items()):
            applicable=[r for r in z if r["action"]!="raise"]
            cand=[r for r in applicable if r["robust_reversal"]]
            q=dict(dims="|".join(dims),group="|".join(map(str,key)),states=len(z),calls=sum(r["action"]=="call" for r in z),
                folds=sum(r["action"]=="fold" for r in z),raises=sum(r["action"]=="raise" for r in z),
                robust_reversals=len(cand),also_uniform=sum(r["uniform_also_supports"] for r in cand),
                mixed=sum(r["min_conditioned_ev"]< -EPS and r["max_conditioned_ev"]>EPS for r in applicable),
                static_min_gain_bb=sum(r["min_conditioned_gain"] for r in cand),
                static_max_gain_bb=sum(r["max_conditioned_gain"] for r in cand))
            groups.append(q)
            if dims in ((),("pair_class",),("pair_class","action"),("pair_class","street")):emit("GROUP",q)
    with open("p1-strata.csv","w") as f:
        w=csv.DictWriter(f,fieldnames=list(groups[0]));w.writeheader();w.writerows(groups)
    for r in sorted((r for r in rows if r["robust_reversal"]),key=lambda r:-r["min_conditioned_gain"])[:30]:
        emit("CANDIDATE",{k:r[k] for k in ("id","seed","hand","ordinal","rank","board","street","action","price_bb","pair_class","min_conditioned_ev","max_conditioned_ev","min_conditioned_gain","uniform_ev")})
    emit("COMPLETE",dict(states=len(rows),evaluations=len(d),distinct_runouts=sum(int(r["runouts"]) for r in rows),raises_not_compared=sum(r["action"]=="raise" for r in rows)))
    print("P1 COMPLETE; no strategic changes; exact conditional EV is not a calibrated range guarantee")
if __name__=="__main__":{"plan":plan,"report":report}[sys.argv[1]]()
