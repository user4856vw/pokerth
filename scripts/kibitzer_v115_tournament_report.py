import csv,glob,statistics,math,collections,os
rows={}
for f in glob.glob('results/**/summary.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            k=int(r['seed']),int(r['version'])
            assert k not in rows
            rows[k]={x:float(v) if x=='bb' else int(v) for x,v in r.items()}
assert len(rows)==8192
seeds=sorted({k[0] for k in rows})
assert len(seeds)==4096 and seeds==list(range(3100000000,3100004096))
for version in (11,115):
    rr=[rows[s,version] for s in seeds]
    print('VERSION',version,'N',len(rr),'WIN',sum(r['place']==1 for r in rr),'PODIUM',sum(r['place']<=3 for r in rr),'BOTTOM3',sum(r['place']>=8 for r in rr),'MEAN_PLACE',statistics.mean(r['place'] for r in rr),'BB100',100*sum(r['bb'] for r in rr)/sum(r['hands'] for r in rr),'BB_CHANGES',sum(r['bbChanges'] for r in rr),'FOUR_CHANGES',sum(r['fourChanges'] for r in rr),'OPPORTUNITIES',sum(r['eligible115'] for r in rr))
for label,fn in [('rank',lambda r:-r['place']),('win',lambda r:int(r['place']==1)),('podium',lambda r:int(r['place']<=3)),('avoid_bottom3',lambda r:int(r['place']<8)),('net_bb_per_tournament',lambda r:r['bb'])]:
    d=[fn(rows[s,115])-fn(rows[s,11]) for s in seeds]
    m=statistics.mean(d);se=statistics.stdev(d)/math.sqrt(len(d))
    print('PAIRED',label,'mean',m,'se',se,'lo3',m-3*se,'hi3',m+3*se,'positive',sum(x>0 for x in d),'negative',sum(x<0 for x in d))
# Check causal consistency: if neither arm encountered a veto, the
# deterministic replay should have identical results and public journals.
bottom=[]
for seed in seeds:
    a,b=rows[seed,11],rows[seed,115]
    if not b['fourChanges']:
        assert all(a[k]==b[k] for k in ('place','hands','bb','turn','river','bbChanges','eligible115')), (seed,a,b)
    for version in (11,115):
        r=rows[seed,version]
        if r['place']>=8:bottom.append((seed,version,r['place']))
with open('bottom_three.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['seed','version','place','hand','start','end','bb','delta_bb','alive'])
    for seed,version,place in bottom:
        paths=glob.glob(f'results/**/journals/{seed-3100000000}-{version}.csv',recursive=True)
        assert len(paths)==1,(seed,version)
        with open(paths[0]) as stream:
            for r in csv.reader(stream):
                if r[0]=='H':
                    _,hand,start,end,bb,alive=r
                    w.writerow([seed,version,place,hand,start,end,bb,(int(end)-int(start))/int(bb),alive])
print('BOTTOM3_AUDITED',len(bottom),'all hand stack trajectories exported')
print('NOTE: adapter-only chip EV, paired seeds, not Android equivalence or phone performance. Zero or rare vetoes cannot establish strategy improvement.')
