#!/usr/bin/env python3
"""Paired internal calibration audit; all reported probabilities describe observed actions, not optimal play."""
import collections as C
import itertools as I
import json
import math
import sqlite3
import time
from pathlib import Path
from audit_pluribus_full import DB, need
from audit_pluribus_prediction import action_class, scores, bootstrap
from audit_pluribus_matching import base_session
from audit_pluribus_backoff import (Row, keys_for, train, prepare, tune, choose, grouped,
    disjoint, selftest as backoff_selftest, STAGES, SEED, OUTER, INNER, ALPHA, update)

REPORT=Path("pluribus-calibration-report.json")
CLASSES=("fold","passive","aggressive")
# (name, temperature, final uniform mixture, prior uniform mixture per node)
GRID=[("raw",1.,0.,0.)]
GRID += [("mix_"+str(e),1.,e,0.) for e in (.003,.01,.03,.06)]
GRID += [("temp_"+str(t),t,0.,0.) for t in (1.1,1.25,1.5,2.)]
GRID += [("temp_"+str(t)+"_mix_"+str(e),t,e,0.) for t in (1.1,1.25,1.5) for e in (.003,.01)]
GRID += [("prior_"+str(e)+"_mix_0.003",1.,.003,e) for e in (.01,.05,.15)]
PRIOR_GRID=(.01,.05,.15)
FLOOR=.001
MEAN_BUDGET=.005
BRIER_BUDGET=.005

def uniform(mask):
    return tuple(float(x)/sum(mask) for x in mask)

def mix(p,mask,e):
    return tuple((1-e)*x+e*u for x,u in zip(p,uniform(mask)))

def transform(p,mask,t,e):
    if t!=1:
        v=[x**(1/t) if m else 0. for x,m in zip(p,mask)]
        z=sum(v);p=tuple(x/z for x in v)
    if e:p=mix(p,mask,e)
    return p

def alternative(table,r,prior):
    # Recompute exactly the P0-007 hierarchy, with uniform mass restored
    # to the input prior at each refinement. Never use observed action.
    p=uniform(r.mask)
    p,_=update(table,r,"base",p,3)
    for name in ("public0","public1","public_board"):
        p,_=update(table,r,name,mix(p,r.mask,prior))
    baseline=p
    out=[]
    for chain in (("card0","card1"),("combined0","combined1","exact_line")):
        p=baseline
        for name in chain:
            p,_=update(table,r,name,mix(p,r.mask,prior))
            out.append(p)
    return baseline,out

def raw_records(tab,rows,human):
    out=[]
    for r,s,b,ps in prepare(tab,rows,human):
        alts={e:alternative(tab,r,e) for e in PRIOR_GRID}
        out.append((r,s,b,ps,alts))
    return out

def selected(records,policy):
    out=[]
    for r,s,b,ps,alts in records:
        name,p=choose(b,ps,policy)
        i=STAGES.index(name) if name!="abstain" else None
        out.append((r,b,p,name,{e:(a[0],a[1][i] if i is not None else a[0]) for e,a in alts.items()}))
    return out

def calibrated(rec,cfg,baseline=False):
    r,b,p,name,alts=rec
    _,t,e,prior=cfg
    if baseline:
        p=b if not prior else alts[prior][0]
    elif prior:
        p=alts[prior][1]
    q=transform(p,r.mask,t,e)
    need(abs(sum(q)-1)<1e-8 and all((v>0)==m for v,m in zip(q,r.mask)),"invalid calibrated legal mask")
    return q

def quantile(xs,p):
    return xs[max(0,math.ceil(p*len(xs))-1)]

def summary(probs,rows,calibration=False):
    if not rows:return {"n":0}
    losses=[];bs=0.;small=0;minp=1.;bins=C.defaultdict(lambda:[0,0.,0.])
    top=C.defaultdict(lambda:[0,0.,0.]);below=C.Counter()
    for q,r in zip(probs,rows):
        l,b=scores(q,r.y);losses.append(l);bs+=b
        minp=min(minp,min(v for v,m in zip(q,r.mask) if m))
        small+=q[r.y]<.001
        for t in (.001,.01,.05):below[str(t)]+=q[r.y]<t
        if calibration:
            for i,(p,m) in enumerate(zip(q,r.mask)):
                if not m:continue
                v=bins[(i,min(9,int(p*10)))];v[0]+=1;v[1]+=p;v[2]+=i==r.y
            c=max(q);v=top[min(9,int(c*10))];v[0]+=1;v[1]+=c;v[2]+=max(range(3),key=q.__getitem__)==r.y
    losses.sort();n=len(rows);tail=losses[-max(1,math.ceil(.01*n)):]
    o={"n":n,"log_loss":sum(losses)/n,"brier":bs/n,"p95_loss":quantile(losses,.95),
       "p99_loss":quantile(losses,.99),"worst_loss":losses[-1],"tail_1pct_mean_loss":sum(tail)/len(tail),
       "min_legal_probability":minp,"observed_below_threshold":dict(below)}
    if calibration:
        o["class_calibration"]={}
        for i,k in enumerate(CLASSES):
            v=[{"bin":j,"n":n,"mean_prediction":p/n,"observed_frequency":a/n} for (ii,j),(n,p,a) in sorted(bins.items()) if ii==i]
            total=sum(x["n"] for x in v)
            o["class_calibration"][k]={"legal_n":total,"bins":v,"ece":sum(x["n"]*abs(x["mean_prediction"]-x["observed_frequency"]) for x in v)/total if total else None}
        o["top_label_calibration"]=[{"bin":k,"n":n,"confidence":p/n,"accuracy":a/n} for k,(n,p,a) in sorted(top.items())]
    return o

def fit_calibration(records,baseline=False):
    subset=records if baseline else [x for x in records if x[3]!="abstain"]
    rows=[x[0] for x in subset]
    if not rows:return GRID[0],[],False
    trials=[]
    for cfg in GRID:
        s=summary([calibrated(x,cfg,baseline) for x in subset],rows)
        trials.append({"config":cfg,**s})
    raw=trials[0]
    # Predeclared engineering gate, not a significance test:
    # allow at most .005 absolute mean loss and Brier cost, require
    # legal floor >= .001, and reduce the top 1% mean loss.
    viable=[x for x in trials[1:] if x["config"][2]/3>=FLOOR-1e-12
            and x["min_legal_probability"]>=FLOOR-1e-12
            and x["log_loss"]<=raw["log_loss"]+MEAN_BUDGET
            and x["brier"]<=raw["brier"]+BRIER_BUDGET
            and x["tail_1pct_mean_loss"]<raw["tail_1pct_mean_loss"]]
    if not viable:return GRID[0],trials,False
    best=min(viable,key=lambda x:(x["tail_1pct_mean_loss"],x["log_loss"],x["config"][0]))
    return best["config"],trials,True

def trace(tab,r,level):
    names=["base","public0","public1","public_board"]
    if level in ("card0","card1"):names+=["card0","card1"][:1+("card0","card1").index(level)]
    elif level in ("combined0","combined1","exact_line"):names+=["combined0","combined1","exact_line"][:1+("combined0","combined1","exact_line").index(level)]
    p=uniform(r.mask);out=[]
    for name in names:
        before=p;p,node=update(tab,r,name,p,3 if name=="base" else ALPHA)
        out.append({"node":name,"prior":before,"posterior":p,
          "counts":list(node.y) if node else None,"hands":len(node.hands) if node else 0,
          "sessions":len(node.sessions) if node else 0,"actors":len(node.actors) if node else 0})
    return out

def evaluate(records,seed):
    # (row, selected level, raw public, calibrated public, raw reference, calibrated reference)
    accepted=[x for x in records if x[1]!="abstain"]
    def stats(rr):
        if not rr:return {}
        rows=[x[0] for x in rr]
        ans={}
        for idx,name in ((2,"public_raw"),(3,"public_calibrated"),(4,"reference_raw"),(5,"reference_calibrated")):
            ans[name]=summary([x[idx] for x in rr],rows,True)
        for a,b,name in ((5,4,"calibrated_vs_raw"),(5,3,"calibrated_vs_calibrated_public"),(4,2,"raw_vs_raw_public")):
            pairs=[]
            for x in rr:
                r=x[0];sa=scores(x[a],r.y);sb=scores(x[b],r.y)
                pairs.append((r.session,sa[0]-sb[0],sa[1]-sb[1]))
            ans[name]=bootstrap(pairs,seed)
        return ans
    # All-query hybrid uses same calibrated public fallback for rejected queries;
    # raw hybrid uses raw public fallback. Reference coverage remains unchanged.
    return {"n":len(records),"accepted":len(accepted),"coverage":len(accepted)/len(records),
            "all":stats(records),"accepted_only":stats(accepted),"levels":dict(C.Counter(x[1] for x in records))}

def selftest():
    backoff_selftest()
    for mask,p in (((True,True,True),(.999,.0009,.0001)),((True,True,False),(.999,.001,0.))):
        for cfg in GRID:
            q=transform(p,mask,cfg[1],cfg[2])
            need(abs(sum(q)-1)<1e-9 and all((v>0)==m for v,m in zip(q,mask)),"transform normalization")
            if cfg[2]:need(min(v for v,m in zip(q,mask) if m)>=cfg[2]/sum(mask)-1e-12,"uniform floor")
    need(transform((.7,.2,.1),(True,True,True),1,0)==(.7,.2,.1),"raw identity")

def main():
    report={"seed":SEED,"errors":[],"grid":GRID,"floor":FLOOR,"mean_loss_budget":MEAN_BUDGET,
      "brier_budget":BRIER_BUDGET,"outer_folds":OUTER,"inner_folds":INNER,
      "limitations":["Same previously inspected corpus and P0-007 splits: paired internal diagnostic, not new independent confirmation.",
        "Backoff eligibility fixed per outer fold from original inner predictions; calibration fitted on those same inner predictions, outer test excluded.",
        "Engineering floor and absolute cost budgets are provisional; tail optimization does not imply true rare-event frequencies.",
        "PokerKit action legality, three classes only; fold may be technically permitted without facing a wager.",
        "Session-block intervals conditional on overlapping fitted models and shared participants.",
        "Direct node counts and recursive priors are not independent samples; probabilities describe behaviour, not optimality.",
        "No phone benchmark or compact production database."]}
    start=time.monotonic()
    try:
        selftest();report["selftest"]="pass"
        con=sqlite3.connect(DB)
        need(con.execute("PRAGMA integrity_check").fetchone()[0]=="ok","source integrity")
        need(con.execute("SELECT count(DISTINCT source_path) FROM decisions").fetchone()[0]==10000,"source hands incomplete")
        buckets=C.defaultdict(list)
        for id,h,s,c,street,js,a in con.execute("SELECT id,source_path,session,cohort,street,state_json,action FROM decisions ORDER BY id"):
            d=json.loads(js);mask=tuple(d["legal_mask"]);y=action_class(a)
            need(mask[y] and "action" not in d and "amount_bb" not in d,"legal mask or label leakage")
            buckets[(c,street)].append(Row(id,h,base_session(s),d["actor"],y,mask,keys_for(d)))
        report["input_decisions"]=sum(map(len,buckets.values()))
        need(report["input_decisions"]==91356 and len(buckets)==8,"unexpected corpus")
        report["results"]={}
        for bi,((cohort,street),rows) in enumerate(sorted(buckets.items())):
            human=cohort=="human_candidate";parts=grouped(rows,OUTER,SEED)
            records=[];fold_reports=[];seen=set();worst_candidates=[]
            for fi,te in enumerate(parts):
                tr=list(I.chain.from_iterable(p for j,p in enumerate(parts) if j!=fi));disjoint(tr,te)
                ip=grouped(tr,INNER,SEED+fi+1);inner=[]
                for ii,va in enumerate(ip):
                    fit=list(I.chain.from_iterable(p for j,p in enumerate(ip) if j!=ii))
                    disjoint(fit,va);disjoint(fit,te);disjoint(va,te)
                    tab=train(fit);inner.extend(raw_records(tab,va,human));del tab
                need(len(inner)==len(tr),"inner coverage mismatch")
                policy,_=tune([(r,s,b,ps) for r,s,b,ps,_ in inner])
                inner_sel=selected(inner,policy);del inner
                cfg,trials,passed=fit_calibration(inner_sel)
                bcfg,btrials,bpassed=fit_calibration(inner_sel,True)
                del inner_sel
                tab=train(tr);fold_records=[]
                for rec in selected(raw_records(tab,te,human),policy):
                    r,b,p,name,_=rec
                    need(r.id not in seen,"duplicate outer prediction");seen.add(r.id)
                    cb=calibrated(rec,bcfg,True)
                    cp=calibrated(rec,cfg) if name!="abstain" else cb
                    if passed and name!="abstain":need(min(v for v,m in zip(cp,r.mask) if m)>=FLOOR-1e-12,"selected legal floor violated")
                    fold_records.append((r,name,b,cb,p,cp))
                # Diagnose the five raw worst cases per fold, then take five globally.
                cases=sorted((x for x in fold_records if x[1]!="abstain"),key=lambda x:scores(x[4],x[0].y)[0],reverse=True)[:5]
                for r,name,b,cb,p,cp in cases:
                    state,action,amount=con.execute("SELECT state_json,action,amount_bb FROM decisions WHERE id=?",(r.id,)).fetchone()
                    worst_candidates.append({"id":r.id,"fold":fi,"level":name,"observed_action":action,"observed_amount_bb":amount,
                        "state":json.loads(state),"raw":p,"calibrated":cp,"raw_loss":scores(p,r.y)[0],
                        "calibrated_loss":scores(cp,r.y)[0],"raw_prior_trace":trace(tab,r,name)})
                del tab
                records.extend(fold_records)
                fold_reports.append({"fold":fi,"policy":policy,"reference_config":cfg,"reference_gate_pass":passed,
                    "public_config":bcfg,"public_gate_pass":bpassed,"inner_reference_grid":trials,"inner_public_grid":btrials,
                    "test_n":len(fold_records),"test_accepted":sum(x[1]!="abstain" for x in fold_records)})
            need(len(seen)==len(rows),"outer coverage mismatch")
            report["results"][cohort+":"+street]={"aggregate":evaluate(records,SEED+bi*100),
               "folds":fold_reports,"worst_raw_cases":sorted(worst_candidates,key=lambda x:x["raw_loss"],reverse=True)[:5]}
            print("Finished "+cohort+":"+street,flush=True)
        con.close()
    except Exception as e:
        report["errors"].append(repr(e))
    report["seconds"]=time.monotonic()-start
    REPORT.write_text(json.dumps(report,indent=2)+"\n")
    compact={k:v for k,v in report.items() if k!="results"}
    compact["results"]={}
    for k,v in report.get("results",{}).items():
        a=v["aggregate"]
        def slim(s):
            return {k:{x:y for x,y in v.items() if x not in ("class_calibration","top_label_calibration")} for k,v in s.items()}
        compact["results"][k]={"coverage":a["coverage"],"n":a["n"],"accepted":a["accepted"],"levels":a["levels"],
          "all":slim(a["all"]),"accepted_only":slim(a["accepted_only"]),
          "folds":[{x:y for x,y in f.items() if not x.startswith("inner_")} for f in v["folds"]],
          "worst_raw_cases":[{x:y for x,y in w.items() if x not in ("state","raw_prior_trace")} for w in v["worst_raw_cases"]],
          "worst_raw_case_trace":v["worst_raw_cases"][:1]}
    print(json.dumps(compact,indent=2),flush=True)
    return int(bool(report["errors"]))

if __name__=="__main__":
    raise SystemExit(main())
