import csv,glob,collections,statistics,math
rows={}
for f in glob.glob('results/**/results.csv',recursive=True):
    with open(f) as stream:
        for r in csv.DictReader(stream):
            k=tuple(int(r[x]) for x in ('fixture','arm','rep','combo'))
            assert k not in rows
            rows[k]=r
assert len(rows)==2*5*8*990
out=[]
for case in range(2):
    for arm in range(1,5):
        for profile in ('uniform','power','tail'):
            paired=[]
            for rep in range(8):
                delta=0.;mass=0.;check=0.;bet=0.;response=collections.defaultdict(float)
                for j in range(990):
                    a,b=rows[case,0,rep,j],rows[case,arm,rep,j]
                    w=float(a[profile]);assert abs(w-float(b[profile]))<1e-12
                    delta+=w*(float(b['ev'])-float(a['ev']))
                    check+=w*float(a['ev']);bet+=w*float(b['ev'])
                    response[int(b['reply'])]+=w;mass+=w
                assert abs(mass-1)<1e-9
                paired.append(delta)
                out.append([case,arm,profile,rep,check,bet,delta,*[response[i] for i in range(1,7)]])
            m=statistics.mean(paired);se=statistics.stdev(paired)/math.sqrt(len(paired))
            print('PAIR',case,arm,profile,'delta_chips',m,'replicate_se',se,'lo3',m-3*se,'hi3',m+3*se)
with open('paired.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['fixture','arm','prior','rep','check_ev','bet_ev','delta','fold','check','call','bet','raise','allin']);w.writerows(out)
print('COMPLETE',len(rows),'arm outcomes; exact holdings, exploratory response noise, not independent policy validation')
