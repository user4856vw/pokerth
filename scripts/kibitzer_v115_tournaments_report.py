#!/usr/bin/env python3
"""Paired tournament EV/rank and automatic diagnostic postmortems.
All outcomes are headless adapter evidence, not Android parity evidence."""
import csv,glob,collections,statistics,math,os
N=4096
summ={}
for f in glob.glob('results/**/tournaments.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            k=(int(r['seed']),int(r['version']));assert k not in summ
            summ[k]={a:float(b) if a=='bb' else int(b) for a,b in r.items()}
assert len(summ)==2*N
seeds=sorted({k[0] for k in summ})
assert len(seeds)==N and all((s,v) in summ for s in seeds for v in (11,115))
def interval(a):
    m=statistics.mean(a);se=statistics.stdev(a)/math.sqrt(len(a));return m,se,m-3*se,m+3*se
for v in (11,115):
    r=[summ[s,v] for s in seeds]
    d=collections.Counter(x['place'] for x in r)
    print('VERSION',v,'tournaments',len(r),'hands',sum(x['hands'] for x in r),'wins',d[1],
          'top3',sum(d[i] for i in (1,2,3)),'bottom3',sum(d[i] for i in (8,9,10)),
          'avg_rank',statistics.mean(x['place'] for x in r),
          'bb100',100*sum(x['bb'] for x in r)/sum(x['hands'] for x in r),
          'distribution',dict(sorted(d.items())),
          'V11_changes',sum(x['bbV11'] for x in r),
          'V115_eligible',sum(x['fourEligible'] for x in r),
          'V115_potential_veto',sum(x['fourVeto'] for x in r))
for name,fn in [('rank',lambda x:-x['place']),('win',lambda x:int(x['place']==1)),
                ('top3',lambda x:int(x['place']<=3)),('avoid_bottom3',lambda x:int(x['place']<8)),
                ('total_bb',lambda x:x['bb'])]:
    a=[fn(summ[s,115])-fn(summ[s,11]) for s in seeds]
    print('PAIRED',name,interval(a),'positive',sum(x>0 for x in a),'negative',sum(x<0 for x in a))
print('NOTE: all intervals descriptive; no automatic promotion. Zero interventions means no exercised change.')
hfields='kind seed version hand bb start end players_before players_after'.split()
dfields='kind seed version hand street bb stack committed pot price opponents card0 card1 b0 b1 b2 b3 b4 action amount reason expensive_call strong_check aa_fold free_fold adverse_call adverse_probe'.split()
flags=dfields[-6:]
counts=collections.Counter();hands_seen=collections.Counter();decisions_seen=collections.Counter()
# Export every bottom-three hand and decision, plus all diagnostic flags,
# not just realized losses. Link expensive calls to later folds and result.
with open('bottom3_hands.csv','w',newline='') as h,open('bottom3_decisions.csv','w',newline='') as d,open('flagged_decisions.csv','w',newline='') as q,open('expensive_calls.csv','w',newline='') as e:
    hw,dw,qw,ew=map(csv.writer,(h,d,q,e))
    hw.writerow(hfields);dw.writerow(dfields);qw.writerow(dfields)
    ew.writerow(dfields+['hand_bb','postflop_fold'])
    for f in glob.glob('results/**/journal.csv',recursive=True):
        hand_decisions=[]
        with open(f) as stream:
            for r in csv.reader(stream):
                if not r or r[0] not in ('D','H'):continue
                k=int(r[1]),int(r[2]);assert k in summ
                bottom=summ[k]['place']>=8
                if r[0]=='D':
                    assert len(r)==len(dfields)
                    decisions_seen[k]+=1
                    if bottom:dw.writerow(r)
                    hand_decisions.append(r)
                    if any(int(x) for x in r[-6:]):qw.writerow(r)
                    for n,v in zip(flags,r[-6:]):counts[k[1],n]+=int(v)
                else:
                    assert len(r)==len(hfields)
                    hands_seen[k]+=1
                    if bottom:hw.writerow(r)
                    assert all(x[1:4]==r[1:4] for x in hand_decisions)
                    # Action values are emitted as native enum ordinals;
                    # derive fold from the stable named decision below.
                    for x in hand_decisions:
                        if int(x[21]):
                            abandoned=any(int(y[4])>0 and y[18]=='FOLD' for y in hand_decisions)
                            ew.writerow(x+[(int(r[6])-int(r[5]))/int(r[4]),int(abandoned)])
                    hand_decisions=[]
        assert not hand_decisions
assert all(hands_seen[k]==v['hands'] and decisions_seen[k]==v['decisions'] for k,v in summ.items())
for k,v in sorted(counts.items()):print('DIAGNOSTIC',*k,v)
print('COMPLETE',len(summ),'tournaments',sum(hands_seen.values()),'hands',sum(decisions_seen.values()),'decisions')
