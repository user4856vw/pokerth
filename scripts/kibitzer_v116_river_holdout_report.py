import csv,glob,collections,statistics,math
data=collections.defaultdict(dict)
for f in glob.glob('replays/**/outcomes.csv',recursive=True):
    for r in csv.reader(open(f)):
        assert len(r)==22
        k=tuple(map(int,r[:6]));arm,j=int(r[6]),int(r[7])
        assert (arm,j) not in data[k]
        data[k][arm,j]=r
def stats(v):
    m=statistics.mean(v);se=statistics.stdev(v)/math.sqrt(len(v)) if len(v)>1 else float('nan')
    return m,se,m-3*se,m+3*se
groups=collections.defaultdict(list);case_count=collections.Counter();reply_counts=collections.Counter();cases=[]
for k,rr in sorted(data.items()):
    seed,h,o,kind,profile,model=k
    arms=4 if kind==1 else 2
    assert len(rr)==arms*32
    x=rr[0,0];unbeatable=int(x[8]);hi,lo,suited=map(int,x[9:12])
    case_count[kind,profile,model,unbeatable]+=1
    for arm in range(1,arms):
        delta=[float(rr[arm,j][21])-float(rr[0,j][21]) for j in range(32)]
        # No-op bet size is identical action; use analytic zero rather
        # than differences caused by unrelated native RNG drift.
        if kind==1 and int(rr[arm,0][18])==0:delta=[0.0]*32
        m,se,l,u=stats(delta)
        row=[*k,arm,unbeatable,hi,lo,suited,*map(int,x[12:18]),int(rr[arm,0][18]),m,se,l,u,sum(d<0 for d in delta),min(delta)]
        cases.append(row)
        groups[kind,profile,model,arm,unbeatable].append((m,l,u))
        for j in range(32):reply_counts[kind,profile,model,arm,int(rr[arm,j][19])]+=1
with open('case_deltas.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['seed','hand','ordinal','kind','profile','model','arm','unbeatable','hi','lo','suited','field','bb','pot','price','hero_stack','villain_stack','amount','mean','se','lo3','hi3','negative_draws','worst_draw']);w.writerows(cases)
for k,n in sorted(case_count.items()):print('CASE_COUNT',*k,n)
gates=collections.defaultdict(list)
for k,v in sorted(groups.items()):
    kind,profile,model,arm,unbeatable=k
    m,se,l,u=stats([x[0] for x in v]);bad=sum(x[2]<0 for x in v)
    print('GROUP',*k,'cases',len(v),'mean',m,'case_se',se,'lo3',l,'hi3',u,'negative_cases',sum(x[0]<0 for x in v),'harm_cases',bad,'worst',min(x[0] for x in v))
    if kind==1 and unbeatable and arm in (1,2):gates[arm].append(l>0 and bad==0)
for arm in (1,2):
    # Predeclared exact-unbeatable half/three-quarter candidates.
    # Require every profile and response model, and enough cases to
    # estimate variance (otherwise NaN fails). Do not promote other arms.
    print('UNBEATABLE_GATE',arm,'PASS' if len(gates[arm])==15 and all(gates[arm]) else 'NOT_MET')
for k,n in sorted(reply_counts.items()):print('FIRST_REPLY',*k,n)
print('COMPLETE',sum(len(r) for r in data.values()),'paired outcomes')
