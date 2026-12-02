import csv,glob,collections,statistics,math
data=collections.defaultdict(dict)
for f in glob.glob('results/**/results.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            cell,trial,arm=map(int,(r['cell'],r['trial'],r['arm']))
            k=(trial,arm);assert k not in data[cell];data[cell][k]=r
assert len(data)==1024
def stats(a):
    m=statistics.mean(a);se=statistics.stdev(a)/math.sqrt(len(a));return m,se,m-3*se,m+3*se
out=[]
for cell,rr in sorted(data.items()):
    x=rr[0,0];assert len(rr)==2000
    vals=[];changes=0;changed=[]
    for t in range(1000):
        a,b=rr[t,0],rr[t,1]
        assert a['seed']==b['seed'] and a['baseline']==b['baseline'] and a['baseline_amount']==b['baseline_amount']
        d=float(b['ev'])-float(a['ev']) if int(b['changed']) else 0.0
        vals.append(d)
        if int(b['changed']):changes+=1;changed.append(d)
    m,se,lo,hi=stats(vals)
    out.append({**{k:x[k] for k in ('cell','kind','hand','heroDepth','villainDepth','field','ip','profile')},'mean':m,'se':se,'lo3':lo,'hi3':hi,'changes':changes,'conditional_mean':statistics.mean(changed) if changed else None,'negative_draws':sum(d<0 for d in vals),'worst_draw':min(vals)})
def pool(rr):
    m=statistics.mean(r['mean'] for r in rr);se=math.sqrt(sum(r['se']**2 for r in rr))/len(rr)
    return m,se,m-3*se,m+3*se
for hand in ('AJs','AQo','A8s','A9s'):
    gate=[]
    for p in range(4):
        rr=[r for r in out if r['hand']==hand and int(r['profile'])==p]
        m,se,lo,hi=pool(rr);bad=sum(r['hi3']<0 for r in rr)
        print('PRIMARY',hand,p,'mean',m,'se',se,'lo3',lo,'hi3',hi,'harm_cells',bad,'changes',sum(r['changes'] for r in rr),'negative_mean_cells',sum(r['mean']<0 for r in rr),'worst_cell',min(r['mean'] for r in rr))
        gate.append(lo>0 and bad==0)
    print('HAND_GATE',hand,'PASS' if all(gate) else 'NOT_MET')
    for field in sorted({int(r['field']) for r in out if r['hand']==hand}):
        for p in range(4):
            rr=[r for r in out if r['hand']==hand and int(r['field'])==field and int(r['profile'])==p]
            print('FIELD',hand,field,p,pool(rr),'changes',sum(r['changes'] for r in rr),'harm_cells',sum(r['hi3']<0 for r in rr))
with open('cells.csv','w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=out[0].keys());w.writeheader();w.writerows(out)
print('COMPLETE',len(data),'cells',sum(len(r) for r in data.values()),'paired arm outcomes')
