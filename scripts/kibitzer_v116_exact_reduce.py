#!/usr/bin/env python3
"""Validate the exact policy using the original MC split 1 only."""
import csv,collections,statistics,math
N=64
picks={}
for r in csv.DictReader(open('selection.csv')):
    if int(r['version'])==115:
        k=tuple(map(int,[r['seed'],r['hand'],r['ordinal']]))
        assert k not in picks;picks[k]=int(r['arm'])
q=collections.defaultdict(dict)
for r in csv.reader(open('validation.csv')):
    assert len(r)==24 and int(r[21])==1
    seed,h,o,kind,p,m,a,j=map(int,r[:8])
    k=seed,h,o;assert picks[k]!=0 and a in (0,picks[k])
    key=p,m,a,j;assert key not in q[k]
    q[k][key]=(float(r[23]),bool(int(r[22])))
assert set(q)=={k for k,a in picks.items() if a}
with open('case_validation.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['seed','hand','ordinal','profile','model','arm','mean','se','hi3','worst_draw'])
    for k,a in sorted(picks.items()):
        if a:assert len(q[k])==3*7*2*N
        for p in range(3):
            for m in range(7):
                d=[0. if q[k][p,m,a,j][1] else q[k][p,m,a,j][0]-q[k][p,m,0,j][0] for j in range(N)] if a else [0.]*N
                mean=statistics.mean(d);se=statistics.stdev(d)/math.sqrt(N)
                w.writerow([*k,p,m,a,mean,se,mean+3*se,min(d)])
print('VALIDATED',len(picks),'cases',sum(a!=0 for a in picks.values()),'selected')
