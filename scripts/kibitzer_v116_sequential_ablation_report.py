import csv,glob,collections,statistics,math
N=4096
dirs=sorted(glob.glob('results/ablation-*'))
assert len(dirs)==32,len(dirs)
seeds=set();coverage={};cases=collections.defaultdict(dict);cost=collections.defaultdict(list)
for d in dirs:
    for r in csv.reader(open(d+'/tournaments.csv')):
        seed=int(r[0]);assert 2600200000<=seed<2600204096 and seed not in seeds and int(r[1])==115
        seeds.add(seed)
    for r in csv.DictReader(open(d+'/coverage.csv')):
        k=tuple(map(int,[r['seed'],r['hand'],r['ordinal']]))
        assert k not in coverage;coverage[k]=int(r['arm'])
    for r in csv.DictReader(open(d+'/conditional.csv')):
        k=tuple(map(int,[r['seed'],r['hand'],r['ordinal']]))
        a,p,m=map(int,[r['variant'],r['profile'],r['model']])
        assert 1<=a<=5 and 0<=p<3 and 0<=m<7 and (a,p,m) not in cases[k]
        assert int(r['arm'])==coverage[k] and coverage[k] in (3,4)
        cases[k][a,p,m]=r
        if a==1:assert int(r['first_changes'])==0
        if a==2:assert int(r['counter_changes'])==0
    for line in open(d+'/cost.txt'):
        if line.startswith('COST '):
            _,s,h,o,a,miss,hit,ms,maximum=line.split();cost[int(a)].append((int(miss),int(hit),float(ms),float(maximum)))
assert len(seeds)==N and all(k[0] in seeds for k in coverage)
assert set(cases)=={k for k,a in coverage.items() if a in (3,4)}
assert all(len(q)==105 for q in cases.values())
print('COVERAGE',len(seeds),'tournaments',len(coverage),'public river cases',dict(collections.Counter(coverage.values())),'tested_check_plans',len(cases))
labels={1:'B-counter-only',2:'C-first-only',3:'D-incremental',4:'E-full-maximin',5:'E-B-C-interaction'}
fields=('first_changes','counter_changes','bets','counter_events','unsupported','negative_draws','first_raise_to_call','first_raise_to_fold','first_call_to_raise','counter_call_to_fold','counter_fold_to_call')
for a in range(1,6):
    gate=[]
    for p in range(3):
        for m in range(7):
            rr=[(k[0],float(cases[k][a,p,m]['mean']) if k in cases else 0.) for k in coverage]
            n=len(rr);mean=statistics.mean(v for _,v in rr);sums=collections.defaultdict(float)
            for seed,v in rr:sums[seed]+=v-mean
            c=len(sums);se=math.sqrt(c/(c-1)*sum(v*v for v in sums.values()))/n
            z=[q[a,p,m] for q in cases.values()]
            harm=sum(float(r['hi3'])<0 for r in z);negative=sum(float(r['mean'])<0 for r in z)
            counts={key:sum(int(r[key]) for r in z) for key in fields}
            print('VALIDATION',labels[a],p,m,'mean_per_eligible',mean,'lo3',mean-3*se,'hi3',mean+3*se,'harm_cases',harm,'negative_cases',negative,'worst_case',min(float(r['mean']) for r in z),'worst_draw',min(float(r['worst_draw']) for r in z),counts)
            gate.append(mean-3*se>0 and harm==0 and counts['first_changes']+counts['counter_changes']>0)
    if a!=5:
        print('ROBUST_POLICY_GATE',labels[a],'PASS' if all(gate) else 'NOT_MET','passed',sum(gate),'of',len(gate))
        c=cost[a]
        print('COST',labels[a],'unique_queries',sum(x[0] for x in c),'cache_hits',sum(x[1] for x in c),'cumulative_ms_including_nested',sum(x[2] for x in c),'max_query_ms',max((x[3] for x in c),default=0))
with open('case_validation.csv','w',newline='') as f:
    w=None
    for k,q in sorted(cases.items()):
        for _,r in sorted(q.items()):
            if w is None:w=csv.DictWriter(f,fieldnames=list(r));w.writeheader()
            w.writerow(r)
print('COMPLETE',len(seeds),'independent tournaments; prospective ablation, no release')
