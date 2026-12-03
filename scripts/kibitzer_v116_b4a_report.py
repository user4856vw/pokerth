"""B4a continuous confidence intervals; strict integer arithmetic."""
import csv,glob,json,math,sys
from pathlib import Path
from fractions import Fraction
from kibitzer_v116_b3_report import D
from kibitzer_v116_factorial_report import emit
N=1225*8;BOARDS=32;DEN=1000*8*BOARDS*N
CLASSES=[]
for hi in range(13):
    for lo in range(hi+1):
        for suited in ([False] if hi==lo else [True,False]):
            name="23456789TJQKA"[hi]+"23456789TJQKA"[lo]+("" if hi==lo else "s" if suited else "o")
            CLASSES.append((hi,lo+(0 if suited else 13),name,6 if hi==lo else 4 if suited else 12))
assert len(CLASSES)==169 and sum(c[3] for c in CLASSES)==1326
def cls(a,b):
    assert 0<=a<52 and 0<=b<52 and a!=b
    hi,lo=max(a%13,b%13),min(a%13,b%13)
    return hi*hi+(2*hi if hi==lo else 2*lo+int(a//13!=b//13))
def tables():
    assert 2*N*(.028**2)>=math.log(169*77*2/.01)
    d={}
    for path in glob.glob("bounds-*.csv"):
        for row in csv.reader(open(path)):
            i,a,b,r,k,n,s,L=map(int,row);key=i,r,k
            assert key not in d and 0<=i<169 and r in (0,1) and 4<=k<=80 and n==N
            assert (a,b)==CLASSES[i][:2] and cls(a,b)==i
            assert -k*BOARDS*N<=s<=12*BOARDS*N
            assert L==1000*s-28*(k+12)*BOARDS*N
            d[key]=L
    assert set(d)=={(i,r,k) for i in range(169) for r in (0,1) for k in range(4,81)}
    caps=[];out=[]
    for i,(_,_,hand,combos) in enumerate(CLASSES):
        limits=[]
        for r in (0,1):
            v=[d[i,r,k] for k in range(4,81)]
            assert all(v[j+1]-v[j]<=v[j]-v[j-1] for j in range(1,len(v)-1)),(i,r)
            lim=max((k for k in range(4,81) if d[i,r,k]>0),default=0) if v[0]>0 else 0
            assert not lim or all(d[i,r,k]>0 for k in range(4,lim+1))
            limits.append(lim)
        cap=min(limits);caps.append(cap)
        o=dict(id=i,hand=hand,combos=combos,replicate_caps=limits,cap_eighths=cap,cap_bb=cap/8,
               endpoint_lower_bb=min(d[i,r,cap] for r in (0,1))/DEN if cap else None,
               lower0_bb=min(d[i,r,4] for r in (0,1))/DEN,
               lower_numerators=[[d[i,r,k] for k in range(4,81)] for r in (0,1)])
        out.append(o)
        emit("HAND", {k:v for k,v in o.items() if k!="lower_numerators"})
    Path("b4a-caps.json").write_text(json.dumps(out,indent=2))
    Path("b4a_caps_generated.h").write_text("#pragma once\n#include <array>\nnamespace B4A {\ninline constexpr std::array<int,169> caps={"+",".join(map(str,caps))+"};\n}\n")
    for k in (8,12,16,20,24,32,40,48,64,80):
        a=[x for x in out if x["cap_eighths"]>=k]
        emit("DEPTH",dict(depth=k/8,classes=len(a),combos=sum(x["combos"] for x in a),fraction=sum(x["combos"] for x in a)/1326))
    emit("TABLE",dict(classes=len(caps),positive_interval=sum(x>4 for x in caps),zero=sum(x==0 for x in caps),
        disagreement=sum(x["replicate_caps"][0]!=x["replicate_caps"][1] for x in out),
        maximum_replication_difference_eighths=max(abs(x["replicate_caps"][0]-x["replicate_caps"][1]) for x in out),
        endpoints=len(d),board_draws=169*1225*8*32*2,confidence_family=.99))
def census():
    cap=json.load(open("b4a-caps.json"));states={}
    for line in Path("census/public-states.txt").read_text().splitlines():
        a=line.split();key=int(a[1]),int(a[3]);assert key not in states;states[key]=a
    rows=[];scope=0;scope_short=0
    for row in csv.DictReader(open("census/decisions.csv"),fieldnames=D):
        if (row["street"],row["action"],row["sb"],row["opponents"],row["aggressions"],row["allin"],row["canraise"],row["field"])!=("0","fold","1","1","0","0","1","2"):continue
        r={k:v if k in ("action","family") else int(v) for k,v in row.items()}
        a=states[r["seed"],r["ordinal"]]
        bb=r["bb"];S=r["effective_stack"]
        # Actual HU before any action, full blinds, no extra money.
        assert int(a[98])==0
        if bb%2 or r["pot"]!=bb+bb//2 or r["committed"]!=bb//2 or r["price"]!=bb//2:continue
        if r["maxraise"]!=r["stack"] or r["minraise"]!=min(r["stack"],r["price"]+bb):continue
        if S<=r["price"]:continue
        scope+=1;scope_short+=S<10*bb
        i=cls(int(a[11]),int(a[12]));t=cap[i]
        if 8*S>t["cap_eighths"]*bb or t["cap_eighths"]<=4:continue
        # Exact linear interpolation between adjacent predeclared endpoints;
        # both replicate curves individually lower-bound the true EV by concavity.
        k=8*S//bb;frac=Fraction(8*S,bb)-k
        bounds=[]
        for rr in t["lower_numerators"]:
            L=Fraction(rr[k-4],DEN)
            if frac:L=(1-frac)*L+frac*Fraction(rr[k-3],DEN)
            bounds.append(L)
        L=max(bounds);assert L>0
        paid=max(S,r["minraise"]);assert paid<=r["maxraise"]
        rows.append(dict(seed=r["seed"],ordinal=r["ordinal"],hand=t["hand"],bb=bb,depth=S/bb,paid=paid,
            lower_bb=float(L),cap_bb=t["cap_bb"],hero_a=int(a[11]),hero_b=int(a[12])))
    hands=6920;assert scope_short==60,(scope,scope_short)
    emit("CENSUS",dict(hands=hands,eligible_geometry=scope,short_geometry=scope_short,interventions=len(rows),
        tournaments=len({r["seed"] for r in rows}),interventions_per100=100*len(rows)/hands,
        sum_local_lower_bb=sum(r["lower_bb"] for r in rows),static_local_lower_per100=100*sum(r["lower_bb"] for r in rows)/hands,
        mean_lower_bb=sum(r["lower_bb"] for r in rows)/len(rows) if rows else None))
    Path("b4a-census.json").write_text(json.dumps(rows,indent=2))
    print("CENSUS is retrospective fixed-state opportunity count, not a tournament-level EV guarantee")
if __name__=="__main__":{"table":tables,"census":census}[sys.argv[1]]()
