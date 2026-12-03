"""Synthetic, independent hidden-holding sequence benchmark. No full games."""
import argparse
import collections
import json
import math
import random
import statistics
import time
from kibitzer_v116_calibration import *

# Each model has P(initial bet|hidden holding) and conditional probabilities
# P(fold,call,counterraise|bet,hidden holding). Holding 0=hero wins,
# 1=ties, 2=hero loses. The values below define transparent synthetic
# hypotheses and test opponents, NOT calibrated poker decision constants.
# Tight value-oriented, aggressive/bluff-oriented, uninformative.
MODELS=[
    ((.10,.30,.90),((.80,.15,.05),(.30,.60,.10),(.05,.25,.70))),
    ((.75,.65,.90),((.20,.20,.60),(.20,.35,.45),(.05,.25,.70))),
    ((.50,.50,.50),((1/3,1/3,1/3),)*3),
]
# Out-of-family observations: very frequent bets and counterraises on
# hands where hero is ahead. Never used in model selection.
OOD=((.98,.98,.98),((.01,.01,.98),(.01,.01,.98),(.01,.01,.98)))
PRIORS=[(.50,.10,.40),(.20,.15,.65)]
# Toy call costs and effective pot before call. Two baseline decisions:
# call with 3:1 odds, fold with 1:1 odds. These are scenario definitions.
POTS=[6.,2.]
PRICES=[2.,2.]
BASE_CALL=[True,False]
OBS=4 # check, bet/fold, bet/call, bet/counterraise

def hand_probs(model,h):
    bet,continuation=model
    return (1-bet[h],*(bet[h]*x for x in continuation[h]))

def marginal(model,c,o):
    return sum(p*hand_probs(model,h)[o] for h,p in enumerate(PRIORS[c]))

def conditional_delta(model,c):
    # EV(call)-EV(fold) using pot inclusive of opponent payment;
    # if tie, half of pot+price minus price. Baseline fixed per context.
    P,C=POTS[c],PRICES[c]
    gains=(P,(P-C)/2,-C)
    ev=sum(p*hand_probs(model,h)[3]*gains[h] for h,p in enumerate(PRIORS[c]))/marginal(model,c,3)
    return -ev if BASE_CALL[c] else ev

L=[ [tuple(marginal(m,c,o) for m in MODELS) for o in range(OBS)] for c in range(len(PRIORS))]
D=[tuple(conditional_delta(m,c) for m in MODELS) for c in range(len(PRIORS))]

def draw(r,p):
    u=r.random()
    for i,x in enumerate(p):
        u-=x
        if u<0:return i
    return len(p)-1

def truth(name,t,n):
    if name=="tight":return (1.,0.,0.)
    if name=="aggressive":return (0.,1.,0.)
    if name=="mixed":return (.25,.60,.15)
    if name=="ignorance":return (0.,0.,1.)
    if name=="switch":return (1.,0.,0.) if t<n//2 else (0.,1.,0.)
    if name=="misleading":return (0.,1.,0.) if t<n//8 else (1.,0.,0.)
    if name=="outside":return None
    raise ValueError(name)

def run(name,seed,n,alpha):
    rng=random.Random(seed)
    hist=History(L)
    out={s:dict(changes=0,ev=0.,negative=0,worst=0.,regret=0.,oracle_gain=0.) for s in ("G0","G1","G2","G3")}
    logloss=0.;brier=0.;uniform_loss=0.;oracle_loss=0.;g3_status=collections.Counter()
    covered=0;missed=0;counter=0;max_cuts=0;weight_checkpoints={};t_g2=0.;t_g3=0.
    for t in range(n):
        c=t%len(PRIORS)
        w=truth(name,t,n)
        true_model=OOD if w is None else MODELS[draw(rng,w)]
        # Simulation-only hidden information; not passed into calibrator.
        h=draw(rng,PRIORS[c]);o=draw(rng,hand_probs(true_model,h))
        predicted_w=hist.bayes.weights()
        predictive=[dot(predicted_w,L[c][j]) for j in range(OBS)]
        if abs(sum(predictive)-1)>1e-9:raise ArithmeticError("bad predictive distribution")
        logloss-=math.log(predictive[o]);brier+=sum((p-(i==o))**2 for i,p in enumerate(predictive))
        uniform_loss-=math.log(sum(L[c][o])/K)
        true_probs=[marginal(OOD,c,j) if w is None else dot(w,L[c][j]) for j in range(OBS)]
        oracle_loss-=math.log(true_probs[o])
        if name in ("tight","aggressive","mixed","ignorance"):
            if hist.likelihood(w)>=hist.threshold(alpha):covered+=1
            else:missed+=1
        if t in (0,n//8,n//2,n-1):weight_checkpoints[str(t)]=predicted_w
        if o==3:
            counter+=1
            lik=L[c][o];delta=D[c]
            st=time.perf_counter();bayes=g2(hist,lik,delta);t_g2+=time.perf_counter()-st
            st=time.perf_counter();b=robust(hist,lik,delta,alpha);t_g3+=time.perf_counter()-st
            max_cuts=max(max_cuts,b.cuts);g3_status[b.status]+=1
            # Lower bound alone not enough if confidence set may be empty.
            decisions={"G0":False,"G1":min(delta)>EPS,
                "G2":bayes is not None and bayes>EPS,
                "G3":b.status in ("certified","positive-certified") and b.lower>EPS}
            # True expected conditional EV for oracle regret (simulation
            # scoring only); latent component is marginalized, not revealed.
            true_delta=conditional_delta(OOD,c) if w is None else dot(w,[x*y for x,y in zip(lik,delta)])/dot(w,lik)
            call_pay=(POTS[c],(POTS[c]-PRICES[c])/2,-PRICES[c])[h]
            realized=-call_pay if BASE_CALL[c] else call_pay
            for k,change in decisions.items():
                z=out[k];d=realized if change else 0.
                z["changes"]+=change;z["ev"]+=d;z["negative"]+=d<0;z["worst"]=min(z["worst"],d)
                z["regret"]+=max(0.,true_delta)-(true_delta if change else 0.)
                z["oracle_gain"]+=max(0.,true_delta)
        # Exactly once per completed hand. No hidden cards/true type input.
        hist.update(c,o)
    return dict(name=name,seed=seed,hands=n,counter=counter,policies=out,
        logloss=logloss/n,brier=brier/n,uniform_loss=uniform_loss/n,oracle_loss=oracle_loss/n,
        coverage=covered,missed=missed,weights=weight_checkpoints,final_weights=hist.bayes.weights(),
        g3_status=dict(g3_status),max_cuts=max_cuts,g2_ms=1000*t_g2,g3_ms=1000*t_g3)

def aggregate(rows):
    n=len(rows)
    out={"name":rows[0]["name"],"replications":n,"hands":sum(x["hands"] for x in rows),
         "counter":sum(x["counter"] for x in rows),
         "coverage":sum(x["coverage"] for x in rows),"missed":sum(x["missed"] for x in rows),
         "sequences_with_miss":sum(x["missed"]>0 for x in rows),
         "g3_status":dict(sum((collections.Counter(x["g3_status"]) for x in rows),collections.Counter())),
         "max_cuts":max(x["max_cuts"] for x in rows),
         "g2_ms":sum(x["g2_ms"] for x in rows),"g3_ms":sum(x["g3_ms"] for x in rows)}
    for k in ("logloss","uniform_loss","oracle_loss","brier"):out[k]=statistics.mean(x[k] for x in rows)
    out["weights"]={t:[statistics.mean(x["weights"][t][i] for x in rows) for i in range(K)] for t in rows[0]["weights"]}
    out["final_weights"]=[statistics.mean(x["final_weights"][i] for x in rows) for i in range(K)]
    out["policies"]={}
    for k in rows[0]["policies"]:
        a=[x["policies"][k] for x in rows]
        out["policies"][k]={q:sum(z[q] for z in a) for q in ("changes","ev","negative","regret","oracle_gain")}
        out["policies"][k]["worst"]=min(z["worst"] for z in a)
        per=[z["ev"]/r["hands"] for z,r in zip(a,rows)]
        out["policies"][k]["ev_per_hand"]=statistics.mean(per)
        out["policies"][k]["cluster_se"]=statistics.stdev(per)/math.sqrt(n) if n>1 else None
    return out

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--hands",type=int,default=96)
    p.add_argument("--replications",type=int,default=8)
    p.add_argument("--alpha",type=float,default=.05)
    args=p.parse_args()
    if args.hands<8 or args.replications<2 or not 0<args.alpha<1:raise ValueError("invalid diagnostic config")
    names=("tight","aggressive","mixed","ignorance","switch","misleading","outside")
    print("CONFIG",json.dumps(vars(args)),flush=True)
    print("MARGINAL",json.dumps(L),"DELTA",json.dumps(D),flush=True)
    rows=[]
    for i,name in enumerate(names):
        r=[run(name,2600300000+i*100000+j,args.hands,args.alpha) for j in range(args.replications)]
        rows+=r
        print("SUMMARY",json.dumps(aggregate(r),sort_keys=True),flush=True)
    with open("calibration-details.json","w") as f:json.dump(rows,f,indent=2)
    print("COMPLETE synthetic diagnostic only, no promotion",flush=True)
if __name__=="__main__":main()
