#!/usr/bin/env python3
"""Aggregate predetermined conditional state sample; no selection on outcomes."""
import csv,glob,math,statistics,collections
from pathlib import Path
rows=[]
for f in glob.glob('results/**/results.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            rows.append({k:float(v) if k=='ev' else int(v) for k,v in r.items()})
assert len(rows)==105600 and len({(r['cell'],r['trial']) for r in rows})==len(rows)
assert all(sum(r[k] for k in ('fold','call','raise'))==1 for r in rows)
assert all(r['ev']>=-r['depth']-1e-8 for r in rows)
assert all(not r['squeeze'] for r in rows if r['kind']==0)
assert len({r['cell'] for r in rows})==880
print('TOTAL',len(rows),'FOLD',sum(r['fold'] for r in rows),'CALL',sum(r['call'] for r in rows),'RAISE',sum(r['raise'] for r in rows))
def stats(rr):
    x=[r['ev'] for r in rr];n=len(x)
    if not n:return (0,None,None,None,None,None,None)
    m=statistics.mean(x);se=statistics.stdev(x)/math.sqrt(n) if n>1 else float('nan')
    return n,m,se,m-3*se,m+3*se,sum(r['squeeze'] for r in rr)/n,sum(r['ev']>0 for r in rr)/n
def emit(label,rr):
    print(label,*stats(rr))
folds=[r for r in rows if r['fold']]
calls=[r for r in rows if r['call']]
for kind in (0,1):
    for suited in (0,1):
        for profile in (0,1):
            emit(('FOLD',kind,suited,profile),[r for r in folds if (r['kind'],r['suited'],r['profile'])==(kind,suited,profile)])
            emit(('CALL_CONTROL',kind,suited,profile),[r for r in calls if (r['kind'],r['suited'],r['profile'])==(kind,suited,profile)])
        for depth in (10,30,60,100):
            emit(('DEPTH',kind,suited,depth),[r for r in folds if (r['kind'],r['suited'],r['depth'])==(kind,suited,depth)])
        for rank in range(4,9):
            emit(('HAND',kind,suited,rank),[r for r in folds if (r['kind'],r['suited'],r['rank'])==(kind,suited,rank)])
for open2 in (4,5,6):
    for n in (1,3,5):
        for suited in (0,1):
            emit(('BB_PRICE_N',open2,n,suited),[r for r in folds if r['kind']==0 and (r['open2'],r['n'],r['suited'])==(open2,n,suited)])
for n in (2,4):
    for suited in (0,1):
        emit(('LIMP_N',n,suited),[r for r in folds if r['kind']==1 and (r['n'],r['suited'])==(n,suited)])
# Fixed strata for candidate qualification; both profiles must clear zero
# by 3 SE. This is exploratory multiple testing, not familywise proof.
group=collections.defaultdict(list)
for r in folds:group[(r['kind'],r['rank'],r['suited'],r['depth'],r['open2'],r['n'],r['profile'])].append(r)
keys=sorted({k[:-1] for k in group})
with open('cell_summary.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['kind','rank','suited','depth','open2','opponents_or_limpers','profile','n','mean','se','lo3','hi3','squeeze','win'])
    for k in keys:
        for p in (0,1):w.writerow([*k,p,*stats(group[k+(p,)])])
    good=[]
    for k in keys:
        a,b=[stats(group[k+(p,)]) for p in (0,1)]
        if a[0]>1 and b[0]>1 and min(a[3],b[3])>0:good.append((k,a,b))
    print('EXPLORATORY_BOTH_PROFILES_POSITIVE',len(good))
    for k,a,b in good:print('CANDIDATE',k,'profile0',a[:5],'profile1',b[:5])
with open('all_results.csv','w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(sorted(rows,key=lambda r:(r['cell'],r['trial'])))
