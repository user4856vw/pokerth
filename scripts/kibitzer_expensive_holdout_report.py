import csv,glob,math,statistics,collections
rows=[]
for f in glob.glob('results/**/results.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            rows.append({k:v if k=='hand' else float(v) if k in ('price','committed','pot','ev') else int(v) for k,v in r.items()})
assert len(rows)==1428000 and len({r['seed'] for r in rows})==len(rows)
cells=collections.defaultdict(list)
for r in rows:
    assert r['fold']+r['call']+r['raise']==1
    cells[r['cell']].append(r)
assert len(cells)==714 and all(len(v)==2000 for v in cells.values())
def stat(x):
    m=statistics.mean(x);se=statistics.stdev(x)/math.sqrt(len(x))
    return m,se,m-3*se,m+3*se
# Fixed-grid policy delta: fold replaces baseline call only; no-op otherwise.
summary=[]
for k,rr in sorted(cells.items()):
    r=rr[0];delta=stat([-x['ev'] if x['call'] else 0 for x in rr])
    call=[x['ev'] for x in rr if x['call']]
    summary.append({**{z:r[z] for z in ('cell','hand','depth','level','ip','size','profile')},
                    'calls':len(call),'mean':delta[0],'se':delta[1],'lo3':delta[2],'hi3':delta[3],
                    'call_ev':statistics.mean(call) if call else None})
def pool(rr):
    m=statistics.mean(x['mean'] for x in rr)
    se=math.sqrt(sum(x['se']**2 for x in rr))/len(rr)
    return m,se,m-3*se,m+3*se
gates=[]
for h in ('ATo','AJs','AQo','KQo'):
    for p in (0,1,2,3):
        rr=[r for r in summary if r['hand']==h and r['level']==4 and r['size']==2 and r['profile']==p]
        v=pool(rr);bad=sum(r['hi3']<0 for r in rr)
        print('PRIMARY',h,p,'delta',v,'calls',sum(r['calls'] for r in rr),'significant_harm_cells',bad)
        gates.append(v[2]>0 and bad==0)
print('PRIMARY_GATE','PASS' if all(gates) else 'NOT_MET')
for h in ('ATo','AJs','AQo','KQo','AKo','JJ','AA','KJo'):
    for p in range(4):
        for size in range(3):
            rr=[r for r in summary if r['hand']==h and r['profile']==p and r['size']==size]
            if rr:print('DIAGNOSTIC',h,p,size,pool(rr),'calls',sum(r['calls'] for r in rr))
with open('cells.csv','w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=summary[0].keys());w.writeheader();w.writerows(summary)
