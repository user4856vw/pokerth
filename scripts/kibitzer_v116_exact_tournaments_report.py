#!/usr/bin/env python3
import csv,glob,collections,statistics,math
N=32768
dirs=sorted(glob.glob('results/exact-tournament-*'))
assert len(dirs)==128
rows={};groups=collections.defaultdict(list);cases={};picks={};candidate_intents=collections.Counter()
times={115:[],116:[]}
for d in dirs:
    for r in csv.DictReader(open(d+'/tournaments.csv')):
        k=int(r['seed']),int(r['version']);assert k not in rows
        rows[k]={k:float(v) if k in ('bb','ms','max_ms') else int(v) for k,v in r.items()}
    for r in csv.DictReader(open(d+'/selection.csv')):
        s,v,h,o,a=map(int,[r['seed'],r['version'],r['hand'],r['ordinal'],r['arm']])
        assert (s,v) in rows
        times[v].append(float(r['ms']))
        if v==115:
            k=s,h,o;assert k not in picks;picks[k]=a
        else:candidate_intents[a]+=1
    for r in csv.DictReader(open(d+'/case_validation.csv')):
        s,h,o,p,m,a=map(int,[r['seed'],r['hand'],r['ordinal'],r['profile'],r['model'],r['arm']])
        k=s,h,o;assert picks[k]==a
        seen=cases.setdefault(k,set());assert (p,m) not in seen;seen.add((p,m))
        groups[p,m].append((s,float(r['mean']),float(r['hi3']),a,float(r['worst_draw'])))
assert len(rows)==2*N
seeds=sorted({s for s,v in rows});assert seeds==list(range(2600000000,2600000000+N))
assert set(cases)==set(picks) and all(len(x)==21 for x in cases.values())
assert len(picks)==sum(rows[s,115]['eligible'] for s in seeds)
assert sum(candidate_intents.values())==sum(rows[s,116]['eligible'] for s in seeds)
def interval(a):
    m=statistics.mean(a);se=statistics.stdev(a)/math.sqrt(len(a));return m,se,m-3*se,m+3*se
for v in (115,116):
    r=[rows[s,v] for s in seeds];rank=collections.Counter(x['place'] for x in r)
    print('VERSION',v,'ranks',dict(sorted(rank.items())),'hands',sum(x['hands'] for x in r),'BB100',100*sum(x['bb'] for x in r)/sum(x['hands'] for x in r),
          'eligible',sum(x['eligible'] for x in r),'selected',sum(x['selected'] for x in r),'selected_tournaments',sum(x['selected']>0 for x in r),
          'leads',sum(x['lead'] for x in r),'forced_calls',sum(x['forced_call'] for x in r),'forced_raises',sum(x['forced_raise'] for x in r),'raise_unavailable',sum(x['raise_unavailable'] for x in r))
    if times[v]:
        t=sorted(times[v]);print('SOLVER_TIME',v,'count',len(t),'mean_ms',statistics.mean(t),'median_ms',statistics.median(t),'p95_ms',t[math.ceil(.95*len(t))-1],'max_ms',max(t))
for name,fn in [('rank',lambda x:-x['place']),('wins',lambda x:x['place']==1),('top3',lambda x:x['place']<=3),('avoid_bottom3',lambda x:x['place']<8),('bb',lambda x:x['bb'])]:
    d=[fn(rows[s,116])-fn(rows[s,115]) for s in seeds]
    print('PAIRED',name,interval(d),'positive',sum(x>0 for x in d),'negative',sum(x<0 for x in d))
noops=[s for s in seeds if not rows[s,115]['selected'] and not rows[s,116]['selected']]
different=[s for s in noops if any(rows[s,115][k]!=rows[s,116][k] for k in ('place','hands','bb'))]
print('NOOP_PAIRS',len(noops),'different_outcomes',len(different))
print('SHADOW_INTENTS',dict(sorted(collections.Counter(picks.values()).items())),'CANDIDATE_INTENTS',dict(sorted(candidate_intents.items())))
changed=sum(a!=0 for a in picks.values());gate=[]
for k,rr in sorted(groups.items()):
    n=len(rr);assert n==len(cases)
    m=statistics.mean(x[1] for x in rr);sums=collections.defaultdict(float)
    for s,mean,hi,a,minimum in rr:sums[s]+=mean-m
    c=len(sums);se=math.sqrt(c/(c-1)*sum(x*x for x in sums.values()))/n if c>1 else float('nan')
    lo=m-3*se;hi=m+3*se;harm=sum(x[2]<0 for x in rr)
    print('VALIDATION',*k,'cases',n,'selected',changed,'mean',m,'lo3',lo,'hi3',hi,'harm_cases',harm,'negative_cases',sum(x[1]<0 for x in rr),'worst_case',min(x[1] for x in rr),'worst_draw',min(x[4] for x in rr))
    gate.append(lo>0 and harm==0 and changed>0)
print('ROBUST_POLICY_GATE','PASS' if len(gate)==21 and all(gate) else 'NOT_MET')
with open('paired_tournaments.csv','w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=list(next(iter(rows.values()))));w.writeheader()
    for k in sorted(rows):w.writerow(rows[k])
with open('bottom3_changed.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['seed','baseline_rank','candidate_rank','baseline_bb','candidate_bb','baseline_intents','candidate_intents','executed_leads','executed_checkraises'])
    for s in seeds:
        a,b=rows[s,115],rows[s,116]
        if max(a['place'],b['place'])>=8 and a['place']!=b['place']:
            w.writerow([s,a['place'],b['place'],a['bb'],b['bb'],a['selected'],b['selected'],b['lead'],b['forced_raise']])
with open('case_validation.csv','w',newline='') as f:
    w=None
    for d in dirs:
        for r in csv.DictReader(open(d+'/case_validation.csv')):
            if w is None:w=csv.DictWriter(f,fieldnames=list(r));w.writeheader()
            w.writerow(r)
print('COMPLETE',len(rows),'tournaments',len(cases),'baseline river cases; no release promotion')
