#!/usr/bin/env python3
# Compare exact conditional EV with the original MC selection on the
# same public cases. Validate each selected policy with independent
# MC draws (including two held-out personalities). No retuning.
import csv,glob,collections,statistics,math
N=64
seeds=set();summary=collections.defaultdict(list);choices=collections.Counter();comparisons=[]
times=[];ref_seconds=0.;exact_seconds=0.
def stat(x):
    m=statistics.mean(x);se=statistics.stdev(x)/math.sqrt(len(x));return m,se,m-3*se,m+3*se
dirs=sorted(glob.glob('results/exact-tree-*'))
assert len(dirs)==16
for d in dirs:
    for r in csv.reader(open(d+'/tournaments.csv')):
        seed=int(r[0]);assert 2550200000<=seed<2550200512 and seed not in seeds;seeds.add(seed)
    tm=open(d+'/timing.txt').read().split()
    ref_seconds+=float(tm[0]);exact_seconds+=float(tm[1])
    exact=collections.defaultdict(dict)
    for r in csv.reader(open(d+'/exact.csv')):
        k=tuple(map(int,r[:3]));p,m,a=map(int,r[3:6])
        assert (p,m,a) not in exact[k]
        exact[k][p,m,a]=(float(r[6]),int(r[7]),float(r[8]),float(r[9]),*map(int,r[10:14]))
    mc=collections.defaultdict(dict)
    for r in csv.reader(open(d+'/outcomes.csv')):
        assert len(r)==24
        seed,h,o,kind,p,m,a,j=map(int,r[:8])
        k=(p,m,a,int(r[21]),j);case=(seed,h,o)
        assert k not in mc[case]
        mc[case][k]=(float(r[23]),bool(int(r[22])))
    assert set(mc)==set(exact)
    for case,q in sorted(mc.items()):
        ex=exact[case];assert len(ex)==75 and len(q)==3*5*12*N
        e=ex[0,0,0][1];assert all(x[1]==e for x in ex.values())
        times.append(ex[0,0,0][3])
        def delta(p,m,a,split):
            if a==0:return [0.]*N
            return [0. if q[p,m,a,split,j][1] else q[p,m,a,split,j][0]-q[p,m,0,split,j][0] for j in range(N)]
        margins={a:min(stat(delta(p,m,a,0))[2] for p in range(3) for m in range(5)) for a in range(1,5)}
        b=max(range(1,5),key=lambda a:(margins[a],-a));b=b if margins[b]>0 else 0
        choices[e,b]+=1
        for p in range(3):
            for m in range(5):
                for a in range(1,5):
                    x=ex[p,m,a][0];mean,se,lo,hi=stat(delta(p,m,a,0))
                    comparisons.append([*case,p,m,a,x,mean,se,x-mean,int(lo<=x<=hi)])
            for m in range(7):
                for tag,a in [('exact',e),('original',b)]:
                    mean,se,lo,hi=stat(delta(p,m,a,1))
                    summary[tag,p,m].append((case[0],mean,hi,a))
    del mc,exact
assert len(seeds)==512
print('CASES',sum(choices.values()),'CHOICES',dict(sorted(choices.items())))
print('AGREEMENT',sum(n for (a,b),n in choices.items() if a==b),'EXACT_CHANGES',sum(n for (a,b),n in choices.items() if a),'ORIGINAL_CHANGES',sum(n for (a,b),n in choices.items() if b))
if times:print('TIMING',len(times),'exact mean_ms',statistics.mean(times),'median_ms',statistics.median(times),'max_ms',max(times),'MC_shard_seconds',ref_seconds,'exact_shard_seconds',exact_seconds)
with open('comparison.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['seed','hand','ordinal','profile','model','arm','exact_delta','mc_mean','mc_se','difference','within_mc_3se']);w.writerows(comparisons)
if comparisons:
    print('DELTA_ERROR','mean_abs',statistics.mean(abs(x[-2]) for x in comparisons),'within_mc_3se',sum(x[-1] for x in comparisons),'total',len(comparisons))
for k,rr in sorted(summary.items()):
    n=len(rr);m=statistics.mean(x[1] for x in rr);sums=collections.defaultdict(float)
    for seed,mean,hi,a in rr:sums[seed]+=mean-m
    c=len(sums);se=math.sqrt(c/(c-1)*sum(x*x for x in sums.values()))/n if c>1 else float('nan')
    print('VALIDATION',*k,'cases',n,'changes',sum(x[3]!=0 for x in rr),'mean',m,'lo3',m-3*se,'hi3',m+3*se,'harm_cases',sum(x[2]<0 for x in rr),'negative_cases',sum(x[1]<0 for x in rr),'worst_case',min(x[1] for x in rr))
print('COMPLETE',len(seeds),'fresh tournaments; model and performance pilot, no release')
