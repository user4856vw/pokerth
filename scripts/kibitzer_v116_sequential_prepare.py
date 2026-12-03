import csv,sys
# The collection binary is unchanged. Shadow selection is computed before
# the actual action and uses no future observations.
s={};p={}
for line in open('journal.txt'):
    if line.startswith('S '):
        r=line.split();key=tuple(map(int,r[1:4]))
        if int(r[4])==1:
            assert key not in s;s[key]=line
    elif line.startswith('X,'):
        r=line.strip().split(',');assert int(r[2])==115
        key=int(r[1]),int(r[3]),int(r[4]);assert key not in p;p[key]=int(r[5])
assert set(s)==set(p)
with open('selected.txt','w') as f:
    for key in sorted(s):
        if p[key] in (3,4):f.write(str(p[key])+' '+s[key])
with open('coverage.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['seed','hand','ordinal','arm'])
    for k in sorted(p):w.writerow([*k,p[k]])
print('COVERAGE',len(p),'check_plans',sum(a in (3,4) for a in p.values()))
