#!/usr/bin/env python3
"""Public-state policy selection using paired terminal cash deltas.
Independent draws and two unseen opponent response personalities
evaluate the selection. No selection using validation outcomes."""
import csv,glob,collections,statistics,math
N=64
# Stream each shard independently: the full raw corpus is large.
# All candidate arms share the same public snapshot and conditional deals.
def stat(x):
    m=statistics.mean(x);se=statistics.stdev(x)/math.sqrt(len(x)) if len(x)>1 else float('nan')
    return m,se,m-3*se,m+3*se
chosen=collections.Counter();results=collections.defaultdict(list);case_rows=[]
for f in sorted(glob.glob('replays/**/outcomes.csv',recursive=True)):
    data=collections.defaultdict(dict)
    for r in csv.reader(open(f)):
        assert len(r)==24
        seed,h,o,kind,profile,model,arm,j=map(int,r[:8])
        split=int(r[21]);k=(profile,model,arm,split,j)
        q=data[seed,h,o];assert k not in q
        q[k]=(float(r[23]),bool(int(r[22])))
    for case,q in sorted(data.items()):
        assert len(q)==3*5*(5+7)*N
        def delta(profile,model,arm,split):
            if arm==0:return [0.0]*N
            return [0.0 if q[profile,model,arm,split,j][1] else q[profile,model,arm,split,j][0]-q[profile,model,0,split,j][0] for j in range(N)]
        # Robust incremental EV: compare the full response tree of
        # each candidate to the original check policy. In every model
        # use its own baseline, so induced bluffs are not lost.
        # 3SE is the existing research standard, not a strategic threshold.
        margins={a:min(stat(delta(p,m,a,0))[2] for p in range(3) for m in range(5)) for a in range(1,5)}
        arm=max(range(1,5),key=lambda a:(margins[a],-a))
        if margins[arm]<=0:arm=0
        chosen[arm]+=1
        for p in range(3):
            for m in range(7):
                d=delta(p,m,arm,1);mean,se,lo,hi=stat(d)
                results[p,m].append((case[0],mean,hi,arm,min(d)))
                case_rows.append([*case,p,m,arm,margins[arm] if arm else 0.,mean,se,lo,hi,min(d)])
with open('selected_policy_cases.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['seed','hand','ordinal','profile','model','selected_arm','training_worst_lo3','validation_mean','validation_se','validation_lo3','validation_hi3','worst_draw']);w.writerows(case_rows)
print('SELECTED',dict(sorted(chosen.items())))
# Cluster by tournament: retain all no-op cases in the denominator.
# Use cluster sums of centered residuals, not pseudo-independent draws.
def cluster_interval(rr):
    n=len(rr);mean=statistics.mean(x[1] for x in rr)
    sums=collections.defaultdict(float)
    for seed,m,hi,arm,minimum in rr:sums[seed]+=m-mean
    c=len(sums);se=math.sqrt(c/(c-1)*sum(x*x for x in sums.values()))/n if c>1 else float('nan')
    return mean,se,mean-3*se,mean+3*se
gate=[]
for k,rr in sorted(results.items()):
    m,se,lo,hi=cluster_interval(rr)
    harm=sum(x[2]<0 for x in rr);changed=sum(x[3]!=0 for x in rr)
    print('VALIDATION',*k,'cases',len(rr),'changes',changed,'mean',m,'cluster_se',se,'lo3',lo,'hi3',hi,'harm_cases',harm,'negative_cases',sum(x[1]<0 for x in rr),'worst_case',min(x[1] for x in rr),'worst_draw',min(x[4] for x in rr))
    gate.append(lo>0 and harm==0 and changed>0)
print('ROBUST_POLICY_GATE','PASS' if len(gate)==21 and all(gate) else 'NOT_MET')
print('COMPLETE',sum(chosen.values()),'public river cases; no Android change')
