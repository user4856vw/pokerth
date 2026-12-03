#!/usr/bin/env python3
# Merge the outputs of the original unchanged selection reducer.
# Identical case-level estimands and cluster standard error formula.
import csv,glob,collections,statistics,math
files=sorted(glob.glob('summaries/**/selected_policy_cases.csv',recursive=True))
assert len(files)==128,len(files)
seeds=set();cases={};groups=collections.defaultdict(list);choices=collections.Counter()
for f in sorted(glob.glob('summaries/**/tournaments.csv',recursive=True)):
    for row in csv.reader(open(f)):
        seed=int(row[0]);assert 2550100000<=seed<2550132768 and int(row[1])==115
        assert seed not in seeds;seeds.add(seed)
assert len(seeds)==32768
with open('selected_policy_cases.csv','w',newline='') as out:
    w=None
    for f in files:
        for r in csv.DictReader(open(f)):
            if w is None:w=csv.DictWriter(out,fieldnames=list(r));w.writeheader()
            w.writerow(r)
            seed,h,o,p,m,a=map(int,[r['seed'],r['hand'],r['ordinal'],r['profile'],r['model'],r['selected_arm']])
            assert seed in seeds
            key=(seed,h,o);e=cases.setdefault(key,[a,set()])
            assert e[0]==a and (p,m) not in e[1]
            e[1].add((p,m))
            groups[p,m].append((seed,float(r['validation_mean']),float(r['validation_hi3']),a,float(r['worst_draw'])))
for a,s in cases.values():assert len(s)==21;choices[a]+=1
print('SELECTED',dict(sorted(choices.items())))
changed=sum(n for a,n in choices.items() if a!=0)
changed_tournaments=len({key[0] for key,(a,_) in cases.items() if a!=0})
print('COVERAGE',len(cases),'cases',changed,'changes',changed_tournaments,'changed_tournaments',len(seeds),'tournaments')
gate=[]
for k,rr in sorted(groups.items()):
    n=len(rr);assert n==len(cases)
    mean=statistics.mean(x[1] for x in rr);sums=collections.defaultdict(float)
    for seed,m,hi,arm,minimum in rr:sums[seed]+=m-mean
    c=len(sums);se=math.sqrt(c/(c-1)*sum(x*x for x in sums.values()))/n if c>1 else float('nan')
    lo=mean-3*se;hi=mean+3*se
    harm=sum(x[2]<0 for x in rr)
    print('VALIDATION',*k,'cases',n,'changes',changed,'mean',mean,'cluster_se',se,'lo3',lo,'hi3',hi,'harm_cases',harm,'negative_cases',sum(x[1]<0 for x in rr),'worst_case',min(x[1] for x in rr),'worst_draw',min(x[4] for x in rr),'BB_per_selected',mean*n/changed if changed else None)
    gate.append(lo>0 and harm==0 and changed>0)
print('ROBUST_POLICY_GATE','PASS' if len(gate)==21 and all(gate) else 'NOT_MET')
print('COMPLETE',len(seeds),'fresh tournaments',len(cases),'cases')
