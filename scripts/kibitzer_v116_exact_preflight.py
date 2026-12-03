#!/usr/bin/env python3
"""Compare original and cached solver on exactly the same saved cases."""
import csv,sys,json,math,glob,statistics,collections
TOL=1e-9 # BB roundoff tolerance, not strategic threshold
def read(f,n):
    out={}
    for r in csv.reader(open(f)):
        assert len(r)==n,(f,len(r))
        k=tuple(map(int,r[:6]));assert k not in out
        v=float(r[6]),int(r[7]),float(r[8]),float(r[9]),*map(int,r[10:])
        assert all(math.isfinite(x) for x in v) and v[3]>=0
        out[k]=v
    return out
if sys.argv[1]=='shard':
    old=read('stored.csv',14);fresh=read('reference.csv',14);new=read('optimized.csv',16)
    assert set(old)==set(fresh)==set(new)
    cases={}
    maxdiff=0.;mismatch=0;bad=0;stored_mismatch=0
    for k,x in fresh.items():
        y=new[k];z=old[k]
        error=max(abs(x[0]-y[0]),abs(x[2]-y[2]))
        maxdiff=max(maxdiff,error);bad+=error>TOL;mismatch+=x[1]!=y[1]
        stored_mismatch+=max(abs(x[0]-z[0]),abs(x[2]-z[2]))>TOL or x[1]!=z[1]
        c=k[:3]
        val=[x[3],y[3],x[1],y[1],y[-2],y[-1]]
        if c in cases:assert cases[c]==val
        cases[c]=val
    assert len(fresh)==75*len(cases)
    ids=[tuple(map(int,r.split()[1:4])) for r in open('snapshots.txt')]
    assert len(ids)==len(set(ids)) and set(ids)==set(cases)
    def timing(path):
        a,b,c,d=map(float,open(path).read().split())
        return {'wall_s':a,'user_s':b,'system_s':c,'peak_rss_kb':d}
    data={'cases':[[*k,*v] for k,v in sorted(cases.items())],'rows':len(fresh),'max_error':maxdiff,
          'ev_mismatches':bad,'arm_mismatches':mismatch,'stored_mismatches':stored_mismatch,
          'reference':timing('reference.time'),'optimized':timing('optimized.time')}
    json.dump(data,open('preflight.json','w'))
    print('SHARD',len(cases),'max_error',maxdiff,'ev_mismatch',bad,'arm_mismatch',mismatch,'stored_mismatch',stored_mismatch)
elif sys.argv[1]=='aggregate':
    files=glob.glob('preflight/**/preflight.json',recursive=True);assert len(files)==16,len(files)
    d=[json.load(open(f)) for f in files]
    rows=[r for x in d for r in x['cases']]
    keys={tuple(r[:3]) for r in rows}
    assert len(rows)==len(keys)==88 and sum(x['rows'] for x in d)==6600
    ref=sum(r[3] for r in rows);opt=sum(r[4] for r in rows)
    print('CASES',len(rows),'max_abs_error_BB',max(x['max_error'] for x in d),'arm_mismatches',sum(x['arm_mismatches'] for x in d),'EV_mismatches',sum(x['ev_mismatches'] for x in d),'persisted_reference_mismatches',sum(x['stored_mismatches'] for x in d))
    print('SOLVER_TIMING','original_total_ms',ref,'optimized_total_ms',opt,'speedup',ref/opt,
          'optimized_median_ms',statistics.median(r[4] for r in rows),'optimized_max_ms',max(r[4] for r in rows),
          'posterior_cache_hits',sum(r[7] for r in rows),'posterior_cache_misses',sum(r[8] for r in rows))
    for k in ('reference','optimized'):
        print('PROCESS_TIMING',k,'wall_s',sum(x[k]['wall_s'] for x in d),'CPU_s',sum(x[k]['user_s']+x[k]['system_s'] for x in d),'peak_RSS_kB',max(x[k]['peak_rss_kb'] for x in d))
    with open('feasibility_cases.csv','w',newline='') as f:
        w=csv.writer(f);w.writerow(['seed','hand','ordinal','reference_ms','optimized_ms','reference_arm','optimized_arm','cache_hits','cache_misses']);w.writerows(rows)
    ok=all(not x['ev_mismatches'] and not x['arm_mismatches'] and not x['stored_mismatches'] for x in d) and opt<=ref
    print('FEASIBILITY_GATE','PASS' if ok else 'NOT_MET')
    if not ok:sys.exit(1)
else:raise ValueError(sys.argv[1])
