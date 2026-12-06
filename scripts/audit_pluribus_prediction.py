#!/usr/bin/env python3
"""Exploratory prediction of observed actions, never an optimal-play estimator."""
import collections as C
import itertools as I
import json
import math
import random
import sqlite3
import time
from dataclasses import dataclass
from pathlib import Path
from audit_pluribus_full import DB, hand_class, POSITIONS, RANK, need
from audit_pluribus_matching import features, rank5, base_session, RANKS

SEED=20261206
REPORT=Path("pluribus-prediction-report.json")
CLASSES=("fold","passive","aggressive")
STREETS=("preflop","flop","turn","river")
MODELS=("base","public","cards","combined","detailed","exact_line")
ALPHAS=(10,30)
MIN_HANDS=(10,30,50)
BOOTSTRAPS=1000

def action_class(a):
    return {"fold":0,"check":1,"call":1,"bet":2,"raise":2}[a]

def bucket(x,bounds):
    return sum(x>=b for b in bounds)

def role(pos,opps):
    order=("SB","BB","UTG","HJ","CO","BTN")
    return "IP" if all(order.index(pos)>order.index(x) for x in opps) else "OOP" if all(order.index(pos)<order.index(x) for x in opps) else "middle"

def make_keys(d):
    """Features computed exclusively from the pre-action snapshot."""
    street=d["street"]; facing=d["call_bb"]>0
    prefix=d["public_prefix"]
    lines=[[]]
    for a in prefix:
        if a[0]=="board":lines.append([])
        else:lines[-1].append(a)
    raises=sum(a[1] in ("raise","bet") for a in lines[0])
    pot_type=min(3,raises)
    opps=[o["position"] for o in d["opponents"]]
    position=d["position"]
    inpos=role(position,opps) if street!="preflop" else position
    # Aggressor and pressure from the current and preceding street only.
    aggressive=[a for a in lines[-1] if a[1] in ("raise","bet")]
    prev=[a for a in lines[-2] if a[1] in ("raise","bet")] if len(lines)>1 else []
    last=aggressive[-1][0] if aggressive else None
    old=prev[-1][0] if prev else None
    pressure=min(3,len(aggressive))
    line=(pressure, "self" if last==position else "other" if last else "none",
          "self" if old==position else "other" if old else "none",
          min(2,sum(a[1]=="check" for a in lines[-1])),
          min(2,sum(a[1]=="call" for a in lines[-1])))
    pot=d["pot_committed_bb"]
    call=d["call_bb"]
    odds=call/(pot+call) if pot+call else 0
    spr=max((o["effective_behind_bb"] for o in d["opponents"]),default=0)/max(pot,0.01)
    odds_bin=bucket(odds,(.10,.20,.30,.40))
    spr_bin=bucket(spr,(1,2,4,8,16))
    public0=(inpos,min(4,d["active_count"]),pot_type,pressure)
    public1=public0+(line,odds_bin,spr_bin)
    h=d["hole"];b=d["board"]
    if street=="preflop":
        hc=hand_class(h)
        hi,lo=sorted([RANKS[c[0]] for c in h],reverse=True)
        coarse=(hi==lo,h[0][1]==h[1][1],bucket(hi,(8,11,13,14)),bucket(lo,(6,9,12)),bucket(hi-lo,(1,2,5)))
        fine=(hc,)
    else:
        f=features(h,b)
        best=max(rank5(x) for x in I.combinations(h+b,5))
        # Made hand rank and draw potential, relative board position and nut blockers.
        # This is not range-conditioned equity; no opponent cards used.
        primary=bucket(best[1],(8,11,13,14))
        coarse=(f[0],f[1],bool(f[2]),bucket(f[3],(0,1,2)),f[4],bool(f[5]),bool(f[6]),bool(f[8]))
        fine=(f,primary)
    shape=tuple(("board",len(a[1])) if a[0]=="board" else (a[0],a[1]) for a in prefix)
    return {
        "base":(facing,),
        "public":(facing,public0,public1),
        "cards":(facing,coarse,fine),
        "combined":(facing,public0,coarse,(public0,coarse)),
        "detailed":(facing,public0,coarse,(public0,coarse),(public1,fine)),
        "exact_line":(facing,public0,coarse,(public0,coarse),(public1,fine),(position,tuple(sorted(opps)),shape,fine,odds_bin,spr_bin)),
    }

def path(keys,model):
    # Explicit parent chains (no feature labels or session/actor identity as predictors).
    k=keys[model]
    root=("base",keys["base"])
    if model=="base":return [root]
    if model=="public":return [root,("public0",(k[0],k[1])),("public1",k)]
    if model=="cards":return [root,("card0",(k[0],k[1])),("card1",k)]
    common=[root,("public0",(k[0],k[1])),("combined0",(k[0],k[3]))]
    if model=="combined":return common
    common.append(("combined1",(k[0],k[4])))
    if model=="detailed":return common
    return common+[("exact_line",(k[0],k[5]))]

@dataclass
class Row:
    hand:str
    session:str
    actor:str
    y:int
    keys:dict

class Counts:
    __slots__=("y","sessions","actors","hands","actor_y")
    def __init__(self):
        self.y=[0,0,0];self.sessions=C.Counter();self.actors=C.Counter();self.hands=set();self.actor_y={}
    def add(self,r):
        self.y[r.y]+=1;self.sessions[r.session]+=1;self.actors[r.actor]+=1;self.hands.add(r.hand)
        self.actor_y.setdefault(r.actor,[0,0,0])[r.y]+=1
    def counts(self,excluded=None):
        other=self.actor_y.get(excluded,[0,0,0])
        return [v-o for v,o in zip(self.y,other)]
    def eligible(self,minimum,human):
        n=sum(self.y)
        return bool(n and len(self.hands)>=minimum and len(self.sessions)>=5 and
                    max(self.sessions.values())<=.4*n and
                    (not human or (len(self.actors)>=3 and max(self.actors.values())<=.5*n)))

def train(rows):
    table={}
    for r in rows:
        keys=set(I.chain.from_iterable(path(r.keys,m) for m in MODELS))
        for k in keys:
            if k not in table:table[k]=Counts()
            table[k].add(r)
    return table

def predict(table,r,model,alpha,excluded=None):
    p=[1/3]*3;last=None
    for i,k in enumerate(path(r.keys,model)):
        s=table.get(k)
        if s is None:continue
        y=s.counts(excluded);n=sum(y)
        if n==0:continue
        a=3 if i==0 else alpha
        p=[(v+a*q)/(n+a) for v,q in zip(y,p)]
        last=s
    # Eligibility must refer to the specific terminal context, not a broader parent.
    terminal=table.get(path(r.keys,model)[-1])
    return p,terminal

def scores(p,y):
    return (-math.log(max(p[y],1e-15)),sum((q-(i==y))**2 for i,q in enumerate(p)))

def means(xs):
    if not xs:return {"n":0,"log_loss":None,"brier":None}
    return {"n":len(xs),"log_loss":sum(x[0] for x in xs)/len(xs),"brier":sum(x[1] for x in xs)/len(xs)}

def bootstrap(pairs,seed):
    # Paired session-block bootstrap: resample whole groups; weight by decisions.
    # Conditional on fitted model and selected test groups, not training uncertainty.
    by=C.defaultdict(lambda:[0.,0.,0])
    for session,delta,bdelta in pairs:
        v=by[session];v[0]+=delta;v[1]+=bdelta;v[2]+=1
    values=list(by.values())
    if len(values)<2:return {"groups":len(values),"log_loss_ci":None,"brier_ci":None}
    rng=random.Random(seed);ls=[];bs=[]
    for _ in range(BOOTSTRAPS):
        sample=rng.choices(values,k=len(values));n=sum(v[2] for v in sample)
        ls.append(sum(v[0] for v in sample)/n);bs.append(sum(v[1] for v in sample)/n)
    ls.sort();bs.sort()
    n=sum(v[2] for v in values)
    return {"groups":len(values),"delta_log_loss":sum(v[0] for v in values)/n,
        "delta_brier":sum(v[1] for v in values)/n,
        "log_loss_ci":[ls[24],ls[974]],"brier_ci":[bs[24],bs[974]]}

def evaluate(table,rows,model,alpha,minimum,human,seed,actor_exclusion=False):
    base=[];pred=[];accepted=[];base_accepted=[];paired=[];paired_accepted=[]
    hybrid=[];calibration=C.defaultdict(lambda:[0,0.,0.]);fallback=0
    for r in rows:
        excl=r.actor if actor_exclusion else None
        b,_=predict(table,r,"base",10,excl)
        p,s=predict(table,r,model,alpha,excl)
        bv=scores(b,r.y);pv=scores(p,r.y)
        base.append(bv);pred.append(pv);paired.append((r.session,pv[0]-bv[0],pv[1]-bv[1]))
        ok=(model!="base" and s is not None and s.eligible(minimum,human)) if not actor_exclusion else False
        hybrid.append(pv if ok else bv)
        if ok:
            accepted.append(pv);base_accepted.append(bv);paired_accepted.append(paired[-1])
        else:fallback+=1
        conf=max(p);chosen=max(range(3),key=p.__getitem__)
        v=calibration[min(9,int(conf*10))];v[0]+=1;v[1]+=conf;v[2]+=chosen==r.y
    return {"baseline":means(base),"model":means(pred),"hybrid":means(hybrid),
        "accepted":means(accepted),"baseline_same_accepted":means(base_accepted),
        "coverage":len(accepted)/max(1,len(rows)),"fallback":fallback,
        "paired_all":bootstrap(paired,seed),"paired_accepted":bootstrap(paired_accepted,seed+1),
        "top_label_calibration":[{"bin":k,"n":n,"mean_confidence":s/n,"accuracy":a/n} for k,(n,s,a) in sorted(calibration.items())]}

def select(table,rows,human):
    # Model and smoothing chosen only on validation log loss, including baseline.
    vals=[]
    for model in MODELS:
        for alpha in ((10,) if model=="base" else ALPHAS):
            m=means([scores(predict(table,r,model,alpha)[0],r.y) for r in rows])
            vals.append({"model":model,"alpha":alpha,**m})
    best=min(vals,key=lambda x:(x["log_loss"],MODELS.index(x["model"]),x["alpha"]))
    # Choose the largest coverage threshold with a positive validation improvement
    # on accepted queries, at least 30 accepted validation decisions. Otherwise abstain.
    gates=[]
    for minimum in MIN_HANDS:
        model=best["model"];alpha=best["alpha"]
        deltas=[]
        for r in rows:
            p,s=predict(table,r,model,alpha)
            if model!="base" and s is not None and s.eligible(minimum,human):
                b,_=predict(table,r,"base",10)
                deltas.append(scores(p,r.y)[0]-scores(b,r.y)[0])
        gates.append({"min_hands":minimum,"n":len(deltas),"delta_log_loss":sum(deltas)/len(deltas) if deltas else None})
    good=[g for g in gates if g["n"]>=30 and g["delta_log_loss"]<0]
    minimum=max(good,key=lambda g:(g["n"],g["min_hands"]))["min_hands"] if good else 10**9
    return best,minimum,vals,gates

def selftest():
    d={"street":"flop","position":"BTN","active_count":2,"opponents":[{"position":"BB","effective_behind_bb":50}],
       "public_prefix":[["BTN","raise",2.5],["BB","call",1.5],["board",["Ah","7h","2c"]],["BB","check",0]],
       "pot_committed_bb":5.5,"call_bb":0,"hole":["Kh","Qh"],"board":["Ah","7h","2c"]}
    k=make_keys(d)
    m=dict(zip("cdhs","hscd"))
    tr=lambda cards:[c[0]+m[c[1]] for c in cards]
    mutated=dict(d,hole=tr(d["hole"]),board=tr(d["board"]),public_prefix=[["board",tr(x[1])] if x[0]=="board" else x for x in d["public_prefix"]])
    need(k==make_keys(mutated),"suit invariance")
    need(k==make_keys(dict(d,action="fold",amount_bb=42,opponent_hole=["Ac","Ad"],future_board=["Ts","Jc"])),"label/private/future leakage")
    r=Row("h","s","a",1,k);t=train([r])
    p,_=predict(t,r,"detailed",10)
    need(abs(sum(p)-1)<1e-9 and all(0<x<1 for x in p),"probability normalization")
    p,_=predict(t,r,"detailed",10,"a")
    need(p==[1/3]*3,"actor exclusion")
    need(role("BTN",["BB"])=="IP" and role("BB",["BTN"])=="OOP","position")
    need(base_session("100b")==base_session("100"),"session partition")

def main():
    report={"seed":SEED,"errors":[],"models":MODELS,"classes":CLASSES,"alpha_grid":ALPHAS,
      "min_hands_grid":MIN_HANDS,"bootstrap_replicates":BOOTSTRAPS,
      "limitations":["Exploratory internal validation on previously inspected corpus; no external replication.",
        "Grouped source session split, not necessarily independent sessions or participants.",
        "Predicts observed fold/passive/aggressive action classes, not sizing, legality, EV or optimal strategy.",
        "Public context includes pot odds, approximate max pairwise SPR, position and betting pressure; features are not range equity.",
        "Validation selects model, smoothing and coverage gate; final test used once within this run.",
        "Paired bootstrap conditional on fitted model/test groups; no training uncertainty or multiplicity adjustment.",
        "Actor exclusion uses pseudonyms, not verified human identity; no extrapolation to tournaments."]}
    start=time.monotonic()
    try:
        selftest();report["selftest"]="pass"
        con=sqlite3.connect(DB)
        need(con.execute("PRAGMA integrity_check").fetchone()[0]=="ok","source integrity")
        need(con.execute("SELECT count(DISTINCT source_path) FROM decisions").fetchone()[0]==10000,"source hands incomplete")
        groups=sorted({base_session(x[0]) for x in con.execute("SELECT DISTINCT session FROM decisions")})
        rng=random.Random(SEED);rng.shuffle(groups)
        n=len(groups);a=int(.6*n);b=int(.8*n)
        split={g:i for i,gs in enumerate((groups[:a],groups[a:b],groups[b:])) for g in gs}
        report["split_groups"]={"train":groups[:a],"validation":groups[a:b],"test":groups[b:]}
        buckets=C.defaultdict(lambda:[[],[],[]])
        for h,s,c,street,js,action in con.execute("SELECT source_path,session,cohort,street,state_json,action FROM decisions ORDER BY id"):
            d=json.loads(js)
            need("action" not in d and "amount_bb" not in d,"label leakage")
            g=base_session(s)
            buckets[(c,street)][split[g]].append(Row(h,g,d["actor"],action_class(action),make_keys(d)))
        con.close()
        need(len(buckets)==8,"missing cohort/street")
        report["input_decisions"]=sum(len(x) for v in buckets.values() for x in v)
        report["results"]={}
        for i,((cohort,street),(tr,va,te)) in enumerate(sorted(buckets.items())):
            need(all((tr,va,te)),"empty partition")
            sets=[{r.hand for r in x} for x in (tr,va,te)]
            need(not any(sets[i]&sets[j] for i,j in ((0,1),(0,2),(1,2))),"hand split leakage")
            human=cohort=="human_candidate"
            tab=train(tr)
            best,minimum,vals,gates=select(tab,va,human)
            del tab
            final=train(tr+va)
            model=best["model"];alpha=best["alpha"]
            out={"partition_decisions":[len(tr),len(va),len(te)],"partition_hands":[len(x) for x in sets],
                 "selected_model":model,"alpha":alpha,"min_hands":minimum if minimum<10**9 else None,
                 "validation_models":vals,"validation_gates":gates}
            out["test"]=evaluate(final,te,model,alpha,minimum,human,SEED+i*10)
            # Fixed public/cards ablations are descriptive, not retuning on test.
            out["test_public"]=evaluate(final,te,"public",10,minimum,human,SEED+i*10+2)
            out["test_cards"]=evaluate(final,te,"cards",10,minimum,human,SEED+i*10+4)
            if human:
                out["test_excluding_query_actor"]=evaluate(final,te,model,alpha,minimum,human,SEED+i*10+6,True)
            report["results"][cohort+":"+street]=out
            del final
        need(report["input_decisions"]==91356,"unexpected decision count")
    except Exception as e:
        report["errors"].append(repr(e))
    report["seconds"]=time.monotonic()-start
    REPORT.write_text(json.dumps(report,indent=2)+"\n")
    # Keep logs concise; full validation grid and calibration in artifact.
    compact={k:v for k,v in report.items() if k!="results"}
    compact["results"]={k:{x:y for x,y in v.items() if x not in ("validation_models",)} for k,v in report.get("results",{}).items()}
    print(json.dumps(compact,indent=2),flush=True)
    return int(bool(report["errors"]))

if __name__=="__main__":
    raise SystemExit(main())
