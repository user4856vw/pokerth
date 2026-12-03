"""Paired synthetic experiment. Same original seeds; independent long cohort.
No tournament collection, no production or phone performance claims."""
import argparse
import collections
import json
import math
import random
import statistics
import time
import tracemalloc
from kibitzer_v116_calibration import History, BayesMixture, g2, robust, EPS
from kibitzer_v116_change_calibration import *
from benchmark_kibitzer_v116_calibration import (MODELS,OOD,PRIORS,POTS,PRICES,BASE_CALL,L,D,
    OBS,draw,truth,hand_probs,marginal,conditional_delta)

NAMES=("tight","aggressive","mixed","ignorance","switch","misleading","outside","alias")
def alias_probs(c,h):
    """Observationally identical to tight in each public context, yet
    deliberately different hidden correlation. Maximize hero wins on
    counterraise, distribute remaining mass over other public outcomes.
    No public-data-only calibrator can distinguish this alias."""
    p=PRIORS[c];m=[marginal(MODELS[0],c,o) for o in range(OBS)]
    remain=m[3];counter=[]
    for a in p:
        q=min(a,remain);counter.append(q/a);remain-=q
    q=counter[h]
    return tuple((1-q)*m[o]/(1-m[3]) for o in range(3))+(q,)

def alias_delta(c):
    P,C=POTS[c],PRICES[c];gains=(P,(P-C)/2,-C)
    ev=sum(p*alias_probs(c,h)[3]*gains[h] for h,p in enumerate(PRIORS[c]))/L[c][3][0]
    return -ev if BASE_CALL[c] else ev

def ok(b):
    return b.status in ("certified","positive-certified") and b.lower>EPS

def run(name,seed,n,alpha,order,nodes,exact):
    rng=random.Random(seed)
    old=History(L) if exact else None
    fast=GridHistory(L,order)
    a=GridBayes(order,nodes,.5)
    b=ChangeRobust(L,alpha,order,nodes,.5)
    policies=("G0","G1","G2","G3","G2fast","G3fast","G2a","G3a") if exact else ("G0","G1","G2fast","G3fast","G2a","G3a")
    out={s:dict(changes=0,ev=0.,negative=0,worst=0.,regret=0.,oracle_gain=0.) for s in policies}
    predictors={"G2fast":fast.bayes,"G2a":a}
    if old:predictors["G2"]=old.bayes
    loss={k:0. for k in predictors};brier={k:0. for k in predictors}
    update_ms={k:0. for k in ("G2/G3","G2fast/G3fast","G2a","G3a")}
    decision_ms={k:0. for k in policies if k not in ("G0","G1")}
    status={k:collections.Counter() for k in ("G3","G3fast","G3a")}
    counter=0;weight_error=0.;weight_checkpoints={};weight_abs_sum=0.;grid_disagreements=0;robust_disagreements=0
    true_loss=0.;uniform_loss=0.;covered=missed=0
    for t in range(n):
        c=t%len(PRIORS);w=(1.,0.,0.) if name=="alias" else truth(name,t,n)
        model=OOD if w is None else MODELS[draw(rng,w)]
        h=draw(rng,PRIORS[c]);o=draw(rng,alias_probs(c,h) if name=="alias" else hand_probs(model,h))
        for k,pred in predictors.items():
            weights=pred.weights()
            probs=[dot(weights,L[c][j]) for j in range(OBS)]
            if abs(sum(probs)-1)>1e-9:raise ArithmeticError("bad predictions")
            loss[k]-=math.log(probs[o]);brier[k]+=sum((v-(j==o))**2 for j,v in enumerate(probs))
        true_probs=[marginal(OOD,c,j) if w is None else dot(w,L[c][j]) for j in range(OBS)]
        true_loss-=math.log(true_probs[o]);uniform_loss-=math.log(sum(L[c][o])/K)
        if old:
            err=max(abs(x-y) for x,y in zip(old.bayes.weights(),fast.bayes.weights()))
            weight_error=max(weight_error,err);weight_abs_sum+=err
        if name in ("tight","aggressive","mixed","ignorance"):
            if b.history.likelihood(w)>=b.history.threshold(b.epoch_alpha):covered+=1
            else:missed+=1
        if t in (0,n//8,n//2,n//2+n//8,n-1):
            weight_checkpoints[str(t)]={"G2fast":fast.bayes.weights(),"G2a":a.weights(),
                "G3a_epoch":b.epoch,"hazard":a.hazard_mean(),"stationary_mass":a.stationary_probability()}
        if o==3:
            counter+=1;lik=L[c][o];delta=D[c]
            decisions={"G0":False,"G1":min(delta)>EPS}
            def timed(k,fn):
                s=time.perf_counter();v=fn();decision_ms[k]+=1000*(time.perf_counter()-s);return v
            if old:
                v=timed("G2",lambda:g2(old,lik,delta))
                decisions["G2"]=v is not None and v>EPS
                bound=timed("G3",lambda:robust(old,lik,delta,alpha))
                status["G3"][bound.status]+=1;decisions["G3"]=ok(bound)
            v=timed("G2fast",lambda:g2(fast,lik,delta))
            decisions["G2fast"]=v is not None and v>EPS
            bound=timed("G3fast",lambda:robust(fast,lik,delta,alpha))
            status["G3fast"][bound.status]+=1;decisions["G3fast"]=ok(bound)
            v=timed("G2a",lambda:weighted_gain(a,lik,delta))
            decisions["G2a"]=v is not None and v>EPS
            bound=timed("G3a",lambda:b.choose(lik,delta))
            status["G3a"][bound.status]+=1;decisions["G3a"]=ok(bound)
            if old:
                grid_disagreements+=decisions["G2"]!=decisions["G2fast"]
                robust_disagreements+=decisions["G3"]!=decisions["G3fast"]
            true_delta=alias_delta(c) if name=="alias" else conditional_delta(OOD,c) if w is None else dot(w,[x*y for x,y in zip(lik,delta)])/dot(w,lik)
            call_pay=(POTS[c],(POTS[c]-PRICES[c])/2,-PRICES[c])[h]
            realized=-call_pay if BASE_CALL[c] else call_pay
            for k,change in decisions.items():
                z=out[k];d=realized if change else 0.
                z["changes"]+=change;z["ev"]+=d;z["negative"]+=d<0;z["worst"]=min(z["worst"],d)
                z["regret"]+=max(0.,true_delta)-(true_delta if change else 0.)
                z["oracle_gain"]+=max(0.,true_delta)
        # Public complete sequence enters each posterior once, AFTER decision.
        for key,obj in (("G2/G3",old),("G2fast/G3fast",fast),("G2a",a),("G3a",b)):
            if obj is None:continue
            s=time.perf_counter()
            if key=="G2a":obj.update(L[c][o])
            else:obj.update(c,o)
            update_ms[key]+=1000*(time.perf_counter()-s)
    return dict(name=name,seed=seed,hands=n,counter=counter,policies=out,
        logloss={k:v/n for k,v in loss.items()},brier={k:v/n for k,v in brier.items()},
        uniform_loss=uniform_loss/n,oracle_loss=true_loss/n,
        weight_error=weight_error,weight_abs_sum=weight_abs_sum,
        grid_disagreements=grid_disagreements,robust_disagreements=robust_disagreements,
        final_weights={k:p.weights() for k,p in predictors.items()},weights=weight_checkpoints,
        final_hazard=a.hazard_mean(),resets=b.resets,covered=covered,missed=missed,
        status={k:dict(v) for k,v in status.items()},update_ms=update_ms,decision_ms=decision_ms)
def aggregate(rows):
    n=len(rows);out=dict(name=rows[0]["name"],replications=n,
        hands=sum(x["hands"] for x in rows),counter=sum(x["counter"] for x in rows))
    for k in ("uniform_loss","oracle_loss","final_hazard"):out[k]=statistics.mean(x[k] for x in rows)
    out["resets"]=[r["resets"] for r in rows]
    for k in ("covered","missed","grid_disagreements","robust_disagreements","weight_abs_sum"):
        out[k]=sum(x[k] for x in rows)
    out["weight_error"]=max(x["weight_error"] for x in rows)
    for k in ("logloss","brier"):
        out[k]={p:statistics.mean(r[k][p] for r in rows) for p in rows[0][k]}
    out["final_weights"]={p:[statistics.mean(r["final_weights"][p][i] for r in rows) for i in range(K)] for p in rows[0]["final_weights"]}
    out["weights"]={t:{p:[statistics.mean(r["weights"][t][p][i] for r in rows) for i in range(K)] for p in ("G2fast","G2a")} for t in rows[0]["weights"]}
    out["status"]={p:dict(sum((collections.Counter(r["status"][p]) for r in rows),collections.Counter())) for p in rows[0]["status"]}
    for k in ("update_ms","decision_ms"):out[k]={p:sum(r[k][p] for r in rows) for p in rows[0][k]}
    out["policies"]={}
    for k in rows[0]["policies"]:
        a=[r["policies"][k] for r in rows]
        out["policies"][k]={q:sum(z[q] for z in a) for q in ("changes","ev","negative","regret","oracle_gain")}
        out["policies"][k]["worst"]=min(z["worst"] for z in a)
        per=[z["ev"]/r["hands"] for z,r in zip(a,rows)]
        out["policies"][k]["cluster_se"]=statistics.stdev(per)/math.sqrt(n)
    return out

def scaling(order,nodes):
    # Fixed sequence, separate trace-memory and wall-clock measurements.
    rng=random.Random(2600320000)
    seq=[(i%2,draw(rng,[marginal(MODELS[0],i%2,o) for o in range(OBS)])) for i in range(256)]
    for n in (32,64,128,256):
        for label,make in (("exact",lambda:BayesMixture()),("grid",lambda:GridBayes(order)),
                           ("adaptive",lambda:GridBayes(order,nodes,.5))):
            def execute():
                p=make()
                for c,o in seq[:n]:p.update(L[c][o])
                return p
            st=time.perf_counter();p=execute();ms=(time.perf_counter()-st)*1000
            tracemalloc.start();q=execute();cur,peak=tracemalloc.get_traced_memory();tracemalloc.stop()
            states=len(p.mass) if label=="exact" else p.states
            print("SCALING",json.dumps(dict(n=n,kind=label,ms=ms,states=states,peak_bytes=peak,
                weights=p.weights())),flush=True)
    ref=BayesMixture()
    for c,o in seq[:96]:ref.update(L[c][o])
    for m in (6,12,24):
        st=time.perf_counter();p=GridBayes(m)
        for c,o in seq[:96]:p.update(L[c][o])
        print("QUADRATURE",json.dumps(dict(order=m,states=p.states,ms=(time.perf_counter()-st)*1000,
             max_weight_error=max(abs(x-y) for x,y in zip(p.weights(),ref.weights())),
             log_evidence_error=p.log_evidence-ref.log_evidence)),flush=True)

def main():
    p=argparse.ArgumentParser();p.add_argument("--order",type=int,default=12);p.add_argument("--hazard-nodes",type=int,default=8)
    p.add_argument("--alpha",type=float,default=.05);args=p.parse_args()
    print("CONFIG",json.dumps(vars(args)),flush=True)
    print("ALIAS",json.dumps({"delta":[alias_delta(c) for c in range(len(PRIORS))],
        "tight_delta":[d[0] for d in D]}),flush=True)
    for c in range(len(PRIORS)):
        for o in range(OBS):
            if abs(sum(p*alias_probs(c,h)[o] for h,p in enumerate(PRIORS[c]))-L[c][o][0])>1e-12:
                raise ArithmeticError("alias marginal mismatch")
    rows=[]
    for cohort,n,reps,exact in (("paired",96,8,True),("long",384,4,False)):
        for i,name in enumerate(NAMES):
            start=2600300000 if cohort=="paired" else 2600400000
            r=[run(name,start+i*100000+j,n,args.alpha,args.order,args.hazard_nodes,exact) for j in range(reps)]
            rows+=r;z=aggregate(r);z["cohort"]=cohort
            print("SUMMARY",json.dumps(z,sort_keys=True),flush=True)
    scaling(args.order,args.hazard_nodes)
    with open("change-calibration-details.json","w") as f:json.dump(rows,f,indent=2)
    print("COMPLETE synthetic diagnostic; no promotion",flush=True)
if __name__=="__main__":main()
