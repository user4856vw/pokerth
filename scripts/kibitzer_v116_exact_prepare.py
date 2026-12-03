#!/usr/bin/env python3
"""Select shadow cases for independent replay; preserve bottom-three journals."""
import csv,collections
rows={(int(r['seed']),int(r['version'])):r for r in csv.DictReader(open('tournaments.csv'))}
assert len(rows)==512
seeds={s for s,v in rows};assert len(seeds)==256
for s in seeds:assert (s,115) in rows and (s,116) in rows
picks={};snapshots={};observations=collections.Counter();chosen=collections.Counter()
with open('bottom3_journal.txt','w') as bottom,open('selection.csv','w',newline='') as output:
    w=csv.writer(output);w.writerow(['seed','version','hand','ordinal','arm','margin','ms'])
    for version,filename in [(115,'baseline.txt'),(116,'candidate.txt')]:
        for line in open(filename):
            if line.startswith('S '):
                r=line.split();s,h,o,kind=map(int,r[1:5])
                if version==115 and kind==1:
                    k=s,h,o;assert k not in snapshots;snapshots[k]=line
                if int(rows[s,version]['place'])>=8:bottom.write(str(version)+' '+line)
            elif line.startswith(('D,','H,','G,','X,','Y,')):
                r=line.rstrip('\n').split(',');s,v=map(int,r[1:3])
                assert v==version and (s,v) in rows
                if r[0]=='X':
                    assert len(r)==8
                    h,o,a=map(int,r[3:6]);assert 0<=a<=4
                    observations[s,v]+=1;chosen[s,v]+=a!=0
                    w.writerow(r[1:])
                    if version==115:
                        k=s,h,o;assert k not in picks;picks[k]=a
                if int(rows[s,version]['place'])>=8:bottom.write(line)
for k,r in rows.items():
    assert observations[k]==int(r['eligible']) and chosen[k]==int(r['selected'])
assert set(picks)==set(snapshots)
for a in range(1,5):
    with open(f'arm{a}.txt','w') as f:
        for k,selected in picks.items():
            if selected==a:f.write(snapshots[k])
with open('public_river_snapshots.txt','w') as f:
    for s in snapshots.values():f.write(s)
print('SHADOW',len(picks),'selected',sum(a!=0 for a in picks.values()))
