import csv,glob,collections,statistics,math
N=4096
summ={};gates=collections.Counter();near=collections.Counter()
for f in glob.glob('collected/**/tournaments.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            k=int(r['seed']),int(r['version']);assert k not in summ
            summ[k]={a:float(b) if a=='bb' else int(b) for a,b in r.items()}
assert len(summ)==2*N
seeds=sorted({k[0] for k in summ})
def interval(a):
    m=statistics.mean(a);se=statistics.stdev(a)/math.sqrt(len(a));return m,se,m-3*se,m+3*se
for v in (0,115):
    r=[summ[s,v] for s in seeds];d=collections.Counter(x['place'] for x in r)
    print('CONTROL',v,'rank_counts',dict(sorted(d.items())),'avg_rank',statistics.mean(x['place'] for x in r),'bb100',100*sum(x['bb'] for x in r)/sum(x['hands'] for x in r),'hands',sum(x['hands'] for x in r))
    if v==115:
        # Exact deterministic replay of previous tournament totals.
        assert [d[i] for i in range(1,11)]==[571,415,512,547,615,504,429,283,157,63]
        assert sum(x['hands'] for x in r)==224449
for name,fn in [('rank',lambda x:-x['place']),('win',lambda x:x['place']==1),('top3',lambda x:x['place']<=3),('avoid_bottom3',lambda x:x['place']<8),('bb',lambda x:x['bb'])]:
    print('PAIRED_CONTROL',name,interval([fn(summ[s,115])-fn(summ[s,0]) for s in seeds]))
for f in glob.glob('collected/**/gates.csv',recursive=True):
    for r in csv.reader(open(f)):
        assert len(r)==24 and r[0]=='G'
        # indices after G: seed hand targetBB target4 alive button dealer opponents id bb heroSet heroStack price villainSet villainStack pot comparable sidepot allin raised increases gate11 gate115
        for tag,i,target in [('BB',22,3),('FOUR',23,4)]:
            gates[tag,'all',r[i]]+=1
            if int(r[target]):
                gates[tag,'target',r[i]]+=1
                if int(r[8])==1 and int(r[13])>0:
                    near[tag,'priced_HU']+=1
                    if int(r[5])==10:near[tag,'priced_HU_full']+=1
                    if int(r[11])+int(r[12])==int(r[14])+int(r[15]):near[tag,'equal_stack']+=1
for k,n in sorted(gates.items()):print('GATE',*k,n)
for k,n in sorted(near.items()):print('NEAR',*k,n)
rows={};likelihood=collections.defaultdict(list)
for f in glob.glob('replays/**/outcomes.csv',recursive=True):
    for r in csv.reader(open(f)):
        if not r:continue
        if r[0]=='L':likelihood[tuple(map(int,r[1:4]))].append(r);continue
        if r[0]=='UNSUPPORTED':print('LIKELIHOOD_UNSUPPORTED',r);continue
        assert len(r)==9
        k=tuple(map(int,r[:7]));assert k not in rows
        rows[k]=float(r[8])
groups=collections.defaultdict(list)
case_counts=collections.Counter()
with open('case_deltas.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['seed','hand','ordinal','kind','profile','arm','mean_delta_bb','sample_se','lo3','hi3','negative_draws','min_draw'])
    for k in sorted(rows):
        seed,h,o,kind,profile,arm,j=k
        if arm==0 and j==0:case_counts[kind,profile]+=1
        if arm==0 or j!=0:continue
        d=[rows[seed,h,o,kind,profile,arm,j]-rows[seed,h,o,kind,profile,0,j] for j in range(32)]
        m,se,lo,hi=interval(d);w.writerow([seed,h,o,kind,profile,arm,m,se,lo,hi,sum(x<0 for x in d),min(d)])
        groups[kind,profile,arm].append(m)
for k,n in sorted(case_counts.items()):print('SNAPSHOTS',*k,n)
for k,vs in sorted(groups.items()):
    print('EXPLORATORY_DELTA',*k,'cases',len(vs),'mean',statistics.mean(vs),'case_se',statistics.stdev(vs)/math.sqrt(len(vs)) if len(vs)>1 else None,'downside_cases',sum(v<0 for v in vs),'worst_case_mean',min(vs))
with open('river_action_likelihood.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['seed','hand','ordinal','profile','support_combos','estimated_action_probability','prior_ev_bb','conditional_ev_bb'])
    for k,rr in sorted(likelihood.items()):
        assert len(rr)==990
        for profile in range(3):
            mass=sum(float(r[8+profile])*int(r[6])/8 for r in rr)
            eq0=sum(float(r[8+profile])*float(r[7]) for r in rr)
            eq1=sum(float(r[8+profile])*int(r[6])/8*float(r[7]) for r in rr)/mass if mass>0 else None
            pot,price,bb=map(int,rr[0][11:14]);prior=(eq0*(pot+price)-price)/bb
            post=(eq1*(pot+price)-price)/bb if eq1 is not None else None
            result=[*k,profile,sum(int(r[6])>0 for r in rr),mass,prior,post];w.writerow(result);print('LIKELIHOOD',*result)
print('COMPLETE',len(rows),'paired-action outcomes (excluding likelihood rows); exploratory, no promotion')
