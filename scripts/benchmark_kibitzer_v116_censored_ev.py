"""Censored EV / showdown calibration, paired fixed logging policy."""
import json
import random
import statistics
from kibitzer_v116_censored_ev import *
from kibitzer_v116_change_calibration import GridBayes,weighted_gain
from benchmark_kibitzer_v116_calibration import MODELS,OOD,PRIORS,POTS,PRICES,BASE_CALL,L,D,OBS,draw,truth,hand_probs,marginal,conditional_delta
from benchmark_kibitzer_v116_change_calibration import alias_probs,alias_delta

GAINS=[tuple((-1 if b else 1)*x for x in (p,(p-c)/2,-c))
       for p,c,b in zip(POTS,PRICES,BASE_CALL)]
MODES=("none","settlement","strong-only","weak-only","full")
NAMES=("tight","aggressive","alias","switch")
POLICIES=("G2a","revealed-G2a","naive","gated-G2a","censor-only")

def reveal(mode,c,o,h):
    if o!=3:return None
    if mode=="full" or (mode=="settlement" and BASE_CALL[c]):return h
    if mode=="strong-only" and h==2:return h
    if mode=="weak-only" and h==0:return h
    return None

def known(mode):
    if mode=="full":return [True]*len(PRIORS)
    if mode=="settlement":return BASE_CALL
    if mode=="none":return [False]*len(PRIORS)
    return None

def run(name,mode,seed,n=384):
    rng=random.Random(seed)
    ordinary=GridBayes(12,8,.5)
    revealed=GridBayes(12,8,.5)
    public=PublicCalibration(GAINS,.05)
    out={k:dict(changes=0,ev=0.,negative=0,worst=0.,regret=0.) for k in POLICIES}
    counters=[0]*len(PRIORS);first_positive=[None]*len(PRIORS);first_negative=[None]*len(PRIORS)
    for t in range(n):
        c=t%len(PRIORS)
        w=(1.,0.,0.) if name=="alias" else truth(name,t,n)
        model=MODELS[draw(rng,w)]
        h=draw(rng,PRIORS[c]);o=draw(rng,alias_probs(c,h) if name=="alias" else hand_probs(model,h))
        if o==3:
            counters[c]+=1
            q=public.contexts[c]
            g=weighted_gain(ordinary,L[c][o],D[c])
            r=weighted_gain(revealed,L[c][o],D[c])
            decisions={"G2a":g is not None and g>0,"revealed-G2a":r is not None and r>0,
                "naive":q.naive_gain()>0,"gated-G2a":r is not None and r>0 and q.certified_positive(),
                "censor-only":q.certified_positive()}
            true_delta=alias_delta(c) if name=="alias" else sum(w[i]*L[c][3][i]*D[c][i] for i in range(3))/sum(w[i]*L[c][3][i] for i in range(3))
            for k,change in decisions.items():
                z=out[k];d=GAINS[c][h] if change else 0.
                z["changes"]+=change;z["ev"]+=d;z["negative"]+=d<0;z["worst"]=min(z["worst"],d)
                z["regret"]+=max(0.,true_delta)-(true_delta if change else 0.)
        # Simulator chooses what public baseline logging would actually reveal.
        # Neither the candidate decision nor actual hidden h enters the
        # calibrator except through the public observation itself.
        event=PublicEvent(c,o,reveal(mode,c,o,h))
        ordinary.update(L[c][o])
        revealed.update(joint_likelihood(event,MODELS,PRIORS,hand_probs,L,known(mode)))
        public.observe(event)
        q=public.contexts[c]
        if q.certified_positive() and first_positive[c] is None:first_positive[c]=t+1
        if q.certified_negative() and first_negative[c] is None:first_negative[c]=t+1
    return dict(name=name,mode=mode,seed=seed,hands=n,counters=counters,policies=out,
        revealed=[q.revealed for q in public.contexts],bounds=[q.empirical_bounds() for q in public.contexts],
        first_positive=first_positive,first_negative=first_negative,weights=ordinary.weights(),revealed_weights=revealed.weights())

def aggregate(rows):
    a=rows[0];n=len(rows)
    out={k:a[k] for k in ("name","mode")}
    out["hands"]=sum(x["hands"] for x in rows)
    out["counters"]=[sum(x["counters"][c] for x in rows) for c in range(len(PRIORS))]
    out["revealed"]=[sum(x["revealed"][c] for x in rows) for c in range(len(PRIORS))]
    out["bounds"]=[[statistics.mean(x["bounds"][c][i] for x in rows) for i in range(2)] for c in range(len(PRIORS))]
    out["first_positive"]=[x["first_positive"] for x in rows];out["first_negative"]=[x["first_negative"] for x in rows]
    out["weights"]=[statistics.mean(x["weights"][i] for x in rows) for i in range(3)]
    out["revealed_weights"]=[statistics.mean(x["revealed_weights"][i] for x in rows) for i in range(3)]
    out["policies"]={}
    for k in POLICIES:
        p=[x["policies"][k] for x in rows]
        out["policies"][k]={q:sum(z[q] for z in p) for q in ("changes","ev","negative","regret")}
        out["policies"][k]["worst"]=min(z["worst"] for z in p)
        out["policies"][k]["cluster_se"]=statistics.stdev(z["ev"]/a["hands"] for z in p)/n**.5
    return out

if __name__=="__main__":
    rows=[]
    for i,name in enumerate(NAMES):
        for mode in MODES:
            r=[run(name,mode,2600500000+i*100000+j) for j in range(4)]
            rows+=r;print("CENSOR",json.dumps(aggregate(r),sort_keys=True),flush=True)
    with open("censor-details.json","w") as f:json.dump(rows,f,indent=2)
    print("CENSOR COMPLETE fixed logging, synthetic only",flush=True)
