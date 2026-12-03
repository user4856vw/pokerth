import csv,glob,collections,statistics,math
N=4096
rows={}
for f in glob.glob('results/**/tournaments.csv',recursive=True):
    for r in csv.DictReader(open(f)):
        k=int(r['seed']),int(r['version']);assert k not in rows
        rows[k]={k:float(v) if k=='bb' else int(v) for k,v in r.items()}
assert len(rows)==2*N
seeds=sorted({s for s,v in rows})
def interval(a):
    m=statistics.mean(a);se=statistics.stdev(a)/math.sqrt(len(a));return m,se,m-3*se,m+3*se
for v in (115,116):
    r=[rows[s,v] for s in seeds];d=collections.Counter(x['place'] for x in r)
    print('VERSION',v,'ranks',dict(sorted(d.items())),'hands',sum(x['hands'] for x in r),'BB100',100*sum(x['bb'] for x in r)/sum(x['hands'] for x in r),'eligible',sum(x['eligible'] for x in r),'potential_changes',sum(x['changes'] for x in r))
for name,fn in [('rank',lambda x:-x['place']),('wins',lambda x:x['place']==1),('top3',lambda x:x['place']<=3),('avoid_bottom3',lambda x:x['place']<8),('bb',lambda x:x['bb'])]:
    d=[fn(rows[s,116])-fn(rows[s,115]) for s in seeds];print('PAIRED',name,interval(d),'positive',sum(x>0 for x in d),'negative',sum(x<0 for x in d))
gates=collections.Counter()
with open('coverage.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['kind','seed','version','hand','field','bb','hero_depth_chips','villain_depth_chips','price','pot','eligibility','would_change'])
    for p in glob.glob('results/**/coverage.csv',recursive=True):
        for r in csv.reader(open(p)):
            assert len(r)==12
            gates[int(r[2]),r[10]]+=1;w.writerow(r)
for k,n in sorted(gates.items()):print('GATE',*k,n)
print('COMPLETE',len(rows),'tournaments; no release claim if coverage is zero')
