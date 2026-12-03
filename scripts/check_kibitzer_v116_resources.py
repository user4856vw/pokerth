"""Cross-run equality checks; parse exact, grounded diagnostic output."""
import math
import sys
from pathlib import Path
def records(path,prefix):
    return [s.split() for s in Path(path).read_text().splitlines() if s.startswith(prefix+" ")]
def values(row,start):
    return {row[i]:float(row[i+1]) for i in range(start,len(row),2)}
def cache(path):
    rows=records(path,"CACHE")
    assert len(rows)==2,rows
    d={r[1]:values(r,2) for r in rows}
    a,b=d["full"],d["compact"]
    assert a["requests"]==b["requests"] and a["structural_zeros"]==b["structural_zeros"]
    assert math.isclose(a["checksum"],b["checksum"],rel_tol=1e-12,abs_tol=1e-7)
    assert b["scalar_count"]<a["scalar_count"]
    print("CACHE CHECK PASS",path)
def selected(path):
    rows=records(path,"CACHE_EQUIVALENCE")
    assert len(rows)==5
    assert sum(values(r,2)["checks"] for r in rows)==162
    for r in rows:assert values(r,2)["max_log_error"]<=1e-7
    supports=[values(r,4) for r in records(path,"SUPPORT")]
    assert len(supports)==135
    for k in ("sampled_raw_zero","sampled_range_zero","sampled_outcome_zero","generic_zero"):
        assert sum(r[k] for r in supports)==0
    results=records(path,"RESULT")
    expected={"F":(162,22),"sampled":(78,7),"generic":(0,0),"ensemble":(0,0)}
    for label,(changes,negative) in expected.items():
        a=[values(r,5) for r in results if r[4]==label]
        assert len(a)==135
        assert sum(r["changes"] for r in a)==changes
        assert sum(r["negative"] for r in a)==negative
    print("SELECTED FIXTURE REGRESSION PASS identical aggregate interventions/downside")
if __name__=="__main__":
    if len(sys.argv)!=3:raise SystemExit(2)
    {"cache":cache,"selected":selected}[sys.argv[1]](sys.argv[2])
