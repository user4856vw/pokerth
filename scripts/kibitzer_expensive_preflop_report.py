#!/usr/bin/env python3
"""Exploratory conditional chip-EV research, not a promotion gate."""
import csv,glob,math,statistics,collections
rows=[]
for f in glob.glob('results/**/results.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            rows.append({k:v if k=='hand' else float(v) if k in ('price','committed','pot','ev') else int(v) for k,v in r.items()})
assert len(rows)==672000 and len({r['seed'] for r in rows})==len(rows)
cells=collections.defaultdict(list)
for r in rows:
    assert r['fold']+r['call']+r['raise']==1
    cells[r['cell']].append(r)
assert len(cells)==1344 and all(len(v)==500 for v in cells.values())
def stat(rr):
    n=len(rr)
    if not n:return (0,None,None,None,None,None,None)
    x=[r['ev'] for r in rr];m=statistics.mean(x)
    se=statistics.stdev(x)/math.sqrt(n) if n>1 else float('inf')
    return n,m,se,m-3*se,m+3*se,sum(r['abandonment']>0 for r in rr)/n,sum(r['flopFold'] for r in rr)/n
print('TOTAL',len(rows),'FOLD',sum(r['fold'] for r in rows),'CALL',sum(r['call'] for r in rows),'RAISE',sum(r['raise'] for r in rows))
# Distinguish the existing call population from the opportunities refused.
for level in (3,4):
    for profile in (0,1,2):
        for act in ('call','fold'):
            rr=[r for r in rows if r['level']==level and r['profile']==profile and r[act]]
            print('BASELINE',level,profile,act,*stat(rr))
            for hand in sorted({r['hand'] for r in rr}):
                print('HAND',level,profile,act,hand,*stat([r for r in rr if r['hand']==hand]))
            for depth in (40,75,125,250):
                print('DEPTH',level,profile,act,depth,*stat([r for r in rr if r['depth']==depth]))
            for ip in (0,1):
                for size in (0,1):
                    print('GEOMETRY',level,profile,act,ip,size,*stat([r for r in rr if r['ip']==ip and r['size']==size]))
with open('cell_summary.csv','w',newline='') as f:
    w=csv.writer(f)
    w.writerow(['cell','hand','depth','level','ip','size','profile','price','committed','pot','baseline','n','ev','se','lo3','hi3','abandonment','flopFold'])
    for k,rr in sorted(cells.items()):
        r=rr[0]
        for act in ('call','fold'):
            w.writerow([k,*[r[z] for z in ('hand','depth','level','ip','size','profile','price','committed','pot')],act,*stat([x for x in rr if x[act]])])
print('NOTE: all intervals exploratory; no threshold selected or production promotion authorized.')
