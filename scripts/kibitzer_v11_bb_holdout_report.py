import csv,glob,math,statistics,collections
rows=[]
for f in glob.glob('results/**/results.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            rows.append({k:float(v) if k=='ev' else int(v) for k,v in r.items()})
assert len(rows)==108000 and len({r['seed'] for r in rows})==108000
groups=collections.defaultdict(list)
for r in rows:groups[(r['profile'],r['rank'],r['depth2'])].append(r['ev'])
assert len(groups)==54 and all(len(v)==2000 for v in groups.values())
def stat(x):
    m=statistics.mean(x);se=statistics.stdev(x)/math.sqrt(len(x))
    return m,se,m-3*se,m+3*se
summary={k:stat(v) for k,v in groups.items()}
def gate(p,subset):
    cells=[(k,v) for k,v in summary.items() if k[0]==p and (subset=='all' or (k[2]%2==0)==(subset=='integer'))]
    n=len(cells);m=sum(v[0] for _,v in cells)/n
    se=math.sqrt(sum(v[1]**2 for _,v in cells))/n
    print('HOLDOUT',p,subset,'n',n*2000,'EV',m,'SE',se,'LO3',m-3*se,'HI3',m+3*se)
    return m-3*se>0
gates=[gate(p,s) for p in (0,1,2) for s in ('all','integer','half')]
negative=[(k,v) for k,v in summary.items() if v[3]<0]
print('CELL_SIGNIFICANT_NEGATIVE',negative)
print('PRIMARY_HOLDOUT_GATE','PASS' if all(gates) and not negative else 'NOT_MET')
with open('holdout_cells.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['profile','rank','depth2','mean','se','lo3','hi3'])
    for k,v in sorted(summary.items()):w.writerow([*k,*v])
