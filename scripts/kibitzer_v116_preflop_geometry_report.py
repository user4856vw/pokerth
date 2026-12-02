import csv,glob,collections,statistics,math
data=collections.defaultdict(dict)
for f in glob.glob('results/**/results.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            cell,trial,arm=map(int,(r['cell'],r['trial'],r['arm']))
            k=(trial,arm);assert k not in data[cell];data[cell][k]=r
assert len(data)==720
def stat(a):
    m=statistics.mean(a);se=statistics.stdev(a)/math.sqrt(len(a));return m,se,m-3*se,m+3*se
out=[]
for cell,rr in sorted(data.items()):
    x=rr[0,0];kind=int(x['kind']);base=5 if kind==1 else 2
    assert len(rr)==500*(base+1)
    for trial in range(500):
        r=rr[trial,0];assert all(rr[trial,a]['seed']==r['seed'] and rr[trial,a]['baseline']==r['baseline'] and rr[trial,a]['baseline_amount']==r['baseline_amount'] for a in range(base+1))
    for arm in range(base):
        vals=[float(rr[t,arm]['ev'])-float(rr[t,base]['ev']) for t in range(500)]
        fold=[float(rr[t,arm]['ev']) for t in range(500)]
        m,se,lo,hi=stat(vals);f,fs,fl,fh=stat(fold)
        out.append({**{k:x[k] for k in ('cell','kind','hand','heroDepth','villainDepth','field','ip','profile')},'arm':arm,'delta_vs_baseline':m,'se':se,'lo3':lo,'hi3':hi,'ev_vs_fold':f,'ev_lo3':fl,'ev_hi3':fh,'negative_paired':sum(v<0 for v in vals),'worst_draw':min(vals)})
with open('cells.csv','w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=out[0].keys());w.writeheader();w.writerows(out)
for kind in ('1','2'):
    for profile in ('0','1','2'):
        for arm in range(5 if kind=='1' else 2):
            rows=[r for r in out if r['kind']==kind and r['profile']==profile and r['arm']==arm]
            print('GRID',kind,profile,arm,'cells',len(rows),'mean_delta',statistics.mean(r['delta_vs_baseline'] for r in rows),
                  'positive_3se',sum(r['lo3']>0 for r in rows),'negative_3se',sum(r['hi3']<0 for r in rows),'worst_cell',min(r['delta_vs_baseline'] for r in rows))
print('COMPLETE',sum(len(r) for r in data.values()),'paired arm outcomes; exploratory fixed cells, no adoption gate')
