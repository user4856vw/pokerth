#!/usr/bin/env python3
"""Run from pinned research checkout after reconstructing the validated corpus.
No observed label, opponent cards, or future board enters the study-state asset.
Selection intentionally includes abstentions; not a coverage or accuracy sample.
"""
import hashlib
import json
import random
import sqlite3
import sys
from pathlib import Path
from freeze_pluribus_policy import BinaryLookup, expected, DIGEST
from build_pluribus_compact import project, canonical_state, raw_lookup, select_level, STREETS, DB, need

out=Path(sys.argv[1]).resolve()
database=out/"pluribus-compact-v2.sqlite"
policyfile=out/"pluribus-policy-v1.json"
need(hashlib.sha256(database.read_bytes()).hexdigest()==DIGEST,"database digest")
need(hashlib.sha256(policyfile.read_bytes()).hexdigest()=="6997c7da8dc8cdfec907d6d3eed9c1b80f582d798cac7d8f6151b513dceb0b74","policy digest")
policy=json.loads(policyfile.read_text())
src=sqlite3.connect(DB)
db=sqlite3.connect(database.resolve().as_uri()+"?mode=ro",uri=True)
need(src.execute("SELECT count(*) FROM decisions").fetchone()[0]==91356,"corpus count")
cases=[];results=[];rng=random.Random(20261211)
for street in STREETS:
    rows=src.execute("SELECT id,state_json FROM decisions WHERE cohort='human_candidate' AND street=? ORDER BY id",(street,)).fetchall()
    pid,n=db.execute("SELECT id,n FROM partition WHERE cohort='human_candidate' AND street=?",(street,)).fetchone()
    need(n==len(rows),"partition mismatch")
    lookup=BinaryLookup(db,pid,n);profile=policy["profiles"][street]
    ids=list(range(n));rng.shuffle(ids)
    chosen=[];counts={"available":0,"insufficient_evidence":0}
    # Limit work: preflop abstention can be very rare in full-fit corpus.
    for i in ids[:min(n,2000)]:
        id,js=rows[i];d=project(json.loads(js));nodes=lookup.load(canonical_state(d))
        raw=raw_lookup(nodes,tuple(d["legal_mask"]))
        status="available" if profile["enabled"] and select_level(raw[2],profile["thresholds"])!="abstain" else "insufficient_evidence"
        if counts[status]>=(6 if status=="available" else 2):continue
        chosen.append((id,d));counts[status]+=1
        if len(chosen)==8:break
    if len(chosen)<8:
        used={id for id,_ in chosen}
        for i in ids:
            id,js=rows[i]
            if id in used:continue
            chosen.append((id,project(json.loads(js))))
            if len(chosen)==8:break
    need(len(chosen)==8,"case count")
    for id,d in chosen:
        canonical_state(d)
        index=len(cases);cases.append({"source_id":id,"state":d})
        r=expected(lookup,d,profile)
        r.update(study_only=True,index=index,case_count=32,source_id=id,state=d)
        results.append(r)
    print(street,counts)
need(len(cases)==32 and len({c["source_id"] for c in cases})==32,"case uniqueness")
for name,content in (("recorded-cases.json",cases),("expected-results.json",results)):
    (out/name).write_text(json.dumps(content,separators=(",",":"))+"\n")
print("Prepared 32 recorded cases; selected for engineering coverage, not statistical inference.")
