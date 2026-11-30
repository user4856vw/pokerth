#!/usr/bin/env python3
"""Predeclared policy tests, with fixed-grid stratification and validation separation."""
import csv,glob,math,statistics,collections
from pathlib import Path
rows=[]
for f in glob.glob('results/**/results.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            rows.append({k:float(v) if k=='ev' else int(v) for k,v in r.items()})
assert len(rows)==825000 and len({r['seed'] for r in rows})==len(rows)
assert len({(r['cell'],r['split'],r['trial']) for r in rows})==len(rows)
assert all(sum(r[k] for k in ('fold','call','raise'))==1 for r in rows)
assert all(r['profile']!=2 or r['split']==1 for r in rows)
groups=collections.defaultdict(list)
for r in rows:
    groups[(r['split'],r['profile'],r['rank'],r['depth'],r['open2'])].append(r)
assert len(groups)==825 and all(len(rr)==1000 for rr in groups.values())
def stat(x):
    n=len(x)
    if n==0:return (0,0.,0.,0.,0.)
    m=statistics.mean(x)
    se=statistics.stdev(x)/math.sqrt(n) if n>1 else float('inf')
    return n,m,se,m-3*se,m+3*se
# Stratify by fixed design cell: no between-cell variation added to SE,
# and every state contributes equal weight (including no-op actions).
# Conditional call EV is a different estimand: use pooled fold outcomes.
def policy_test(name,selector):
    endpoints=[]
    for split in (0,1):
        for profile in (0,1,2):
            strata=[rr for k,rr in groups.items() if k[:2]==(split,profile) and selector(*k[2:])]
            if not strata:continue
            n=sum(len(rr) for rr in strata)
            x=[r['ev'] for rr in strata for r in rr if r['fold']]
            means=[stat([r['ev'] if r['fold'] else 0. for r in rr]) for rr in strata]
            mean=sum(m[0]*m[1] for m in means)/n
            se=math.sqrt(sum((m[0]*m[2]/n)**2 for m in means))
            endpoints.append((split,profile,mean-3*se))
            print('POLICY',name,'split',split,'profile',profile,'states',n,'overrides',len(x),
                'delta_per_state',mean,'se',se,'lo3',mean-3*se,'hi3',mean+3*se,
                'conditional_call',stat(x))
    return endpoints
# Primary: chosen from previous experiment, not from this data.
# This is a fixed policy test over the specified grid, not a proof of
# positive EV at every individual depth or against every opponent.
primary=policy_test('PRIMARY_A8s_A9s_5_10BB_2_2p5open',lambda r,d,o:r in (6,7) and 5<=d<=10 and o in (4,5))
assert len(primary)==5
print('PRIMARY_AGGREGATE_GATE', 'PASS' if all(lo>0 for _,_,lo in primary) else 'NOT_MET')
# Predeclared negative / boundary comparisons, exploratory not used to
# silently expand the primary policy after seeing validation data.
policy_test('LOWER_ACE_A6s_A7s',lambda r,d,o:r in (4,5) and d<=10 and o in (4,5))
policy_test('LARGER_3BB_OPEN',lambda r,d,o:r in (6,7) and d<=10 and o==6)
policy_test('ABOVE_10BB',lambda r,d,o:r in (6,7) and d>=11 and o in (4,5))
policy_test('ATs_CONTROL',lambda r,d,o:r==8 and d<=10 and o in (4,5))
with open('cell_summary.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['split','profile','rank','depth','open2','n','fold','call','raise','fold_ev','fold_se','fold_lo3','fold_hi3','call_ev','call_se','call_lo3','call_hi3','policy_delta','policy_se','policy_lo3','policy_hi3'])
    for k,rr in sorted(groups.items()):
        fold=stat([r['ev'] for r in rr if r['fold']])
        call=stat([r['ev'] for r in rr if r['call']])
        delta=stat([r['ev'] if r['fold'] else 0. for r in rr])
        w.writerow([*k,len(rr),fold[0],call[0],sum(r['raise'] for r in rr),*fold[1:],*call[1:],*delta[1:]])
# Depth profile (predeclared) for the primary ranks at 2-2.5BB opens.
# Include depths 11-15, even if no folds: absence of intervention is not
# an estimate of profitability of calls in those cells.
for split in (0,1):
    for profile in (0,1,2):
        for depth in range(5,16):
            rr=[r for k,v in groups.items() if k[:2]==(split,profile) and k[2] in (6,7)
                and k[3]==depth and k[4] in (4,5) for r in v]
            if rr:
                print('DEPTH',split,profile,depth,'fold',stat([r['ev'] for r in rr if r['fold']]),
                    'call',stat([r['ev'] for r in rr if r['call']]),'raise',sum(r['raise'] for r in rr))
# No fit to validation. A positive aggregate policy is eligible only
# for a subsequent prospective experiment, not automatic production.
# Require positive lower 3-SE endpoint on all independent profile/split
# tests; no per-cell threshold learning from the validation data.
print('TOTAL',len(rows),'FOLD',sum(r['fold'] for r in rows),'CALL',sum(r['call'] for r in rows),'RAISE',sum(r['raise'] for r in rows))
