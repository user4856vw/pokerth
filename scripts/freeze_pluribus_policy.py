#!/usr/bin/env python3
"""Development-corpus fit, not independent validation or tournament transfer."""
import collections as C
import hashlib
import itertools as I
import json
import random
import sqlite3
import time
from pathlib import Path
from build_pluribus_compact import (DB, Lookup, NAMES, STREETS, project, canonical_state,
    raw_lookup, select_level, all_estimators, need)
from build_pluribus_binary import encode, BINARY
from audit_pluribus_prediction import action_class
from audit_pluribus_matching import base_session
from audit_pluribus_backoff import Row, grouped, disjoint, tune, STAGES, SEED
from audit_pluribus_evidence import prepare_fold, collect, fit_method, LABELS, names_for
from audit_pluribus_calibration import selected, fit_calibration, calibrated, transform, summary

DIGEST="f44905ad54645e1981fe120b96cfa36d7c775a7bd77e5f739aa6167a4a355d1f"
POLICY=Path("pluribus-policy-v1.json")
GOLD=Path("pluribus-service-golden.jsonl")
REPORT=Path("pluribus-policy-report.json")
DISCLAIMER="Model-derived tendencies in the historical human cash-game cohort against Pluribus; not optimal play, EV, or tournament advice."
SCOPE={"variant":"NLHE","format":"cash","starting_stacks_bb":[100]*6,"ante_bb":0,"small_blind_bb":.5,"big_blind_bb":1,"straddle":False,"cohort":"human_candidate"}

class BinaryLookup(Lookup):
    def load(self,keys):
        result={}
        for name,k in keys.items():
            r=self.db.execute("SELECT fold_n,passive_n,aggressive_n,hands,sessions,actors,max_session_n,max_actor_n,eligible,postings FROM node WHERE partition_id=? AND name=? AND key=?",(self.pid,NAMES.index(name),encode(k))).fetchone()
            if r is not None:result[name]=r
        return result

def expected(lookup,d,profile):
    mask=tuple(d["legal_mask"]);nodes=lookup.load(canonical_state(d));raw=raw_lookup(nodes,mask)
    level=select_level(raw[2],profile["thresholds"])
    if not profile["enabled"] or level=="abstain":return {"status":"insufficient_evidence"}
    method=profile["method_index"]
    if method:
        q=all_estimators(lookup,nodes,mask,level)[method-1]
    else:
        _,t,e,prior=profile["calibration"]
        p=raw_lookup(nodes,mask,prior)[2][STAGES.index(level)][0]
        q=transform(p,mask,t,e)
    need(min(v for v,m in zip(q,mask) if m)>=.001-1e-12,"probability floor")
    row=nodes[level];ids=lookup.ids(row)
    # Exact unique terminal evidence only. No independence or pooled sample-size claim.
    return {"status":"available","level":level,"probabilities":q,"legal_mask":mask,
        "direct_action_counts":row[:3],"direct_decisions":sum(row[:3]),"direct_hands":row[3],
        "direct_sessions":row[4],"direct_actors":row[5],"examples":lookup.provenance(ids),
        "disclaimer":DISCLAIMER}

def main():
    report={"errors":[],"validation":"development corpus cross-fit, used to select policy; NOT independent evaluation","streets":{}}
    t=time.monotonic()
    try:
        need(hashlib.sha256(BINARY.read_bytes()).hexdigest()==DIGEST,"verified v2 database digest")
        src=sqlite3.connect(DB);compact=sqlite3.connect(BINARY)
        need(src.execute("SELECT count(*) FROM decisions").fetchone()[0]==91356,"source count")
        policy={"version":1,"schema":2,"database_sha256":DIGEST,"scope":SCOPE,"disclaimer":DISCLAIMER,
                "status":"frozen_release_candidate_unreplicated","profiles":{}}
        rng=random.Random(20261210)
        with GOLD.open("w") as gold:
            for street in STREETS:
                rows=[];states=[]
                for id,h,s,js,a in src.execute("SELECT id,source_path,session,state_json,action FROM decisions WHERE cohort='human_candidate' AND street=? ORDER BY id",(street,)):
                    d=json.loads(js);state=project(d);k=canonical_state(state);mask=tuple(state["legal_mask"]);y=action_class(a)
                    need(mask[y],"illegal label");rows.append(Row(id,h,base_session(s),d["actor"],y,mask,k));states.append(state)
                parts=grouped(rows,3,SEED);blocks=[];inner=[]
                for i,va in enumerate(parts):
                    fit=list(I.chain.from_iterable(p for j,p in enumerate(parts) if i!=j));disjoint(fit,va)
                    raw,bits,classes=prepare_fold(fit,va,True);blocks.append((raw,bits,classes));inner.extend(raw)
                need(len(inner)==len(rows),"crossfit coverage")
                thresholds,_=tune([(r,s,b,ps) for r,s,b,ps,_ in inner])
                base=selected(inner,thresholds);cfg,_,gate=fit_calibration(base)
                del base,inner
                predictions=[]
                for raw,bits,classes in blocks:predictions.extend(collect(raw,bits,classes,thresholds))
                winner,trials=fit_method(predictions,cfg)
                accepted=[x for x in predictions if x[0][3]!="abstain"]
                enabled=bool(accepted and (winner or gate))
                profile={"thresholds":thresholds,"method_index":winner,"method":LABELS[winner],
                         "calibration":cfg,"enabled":enabled}
                policy["profiles"][street]=profile
                report["streets"][street]={"profile":profile,"n":len(rows),"crossfit_accepted":len(accepted),
                    "crossfit_coverage":len(accepted)/len(rows),"selection_scores":trials}
                del blocks,predictions,accepted,raw,bits,classes
                pid,n=compact.execute("SELECT id,n FROM partition WHERE cohort='human_candidate' AND street=?",(street,)).fetchone()
                need(n==len(rows),"partition mismatch")
                lookup=BinaryLookup(compact,pid,n)
                statuses=C.Counter()
                for i in rng.sample(range(n),200):
                    state=states[i];result=expected(lookup,state,profile);statuses[result["status"]]+=1
                    gold.write(json.dumps({"state":state,"expected":result},separators=(",",":"))+"\n")
                report["streets"][street]["in_sample_parity_statuses"]=dict(statuses)
                print("Frozen "+street,flush=True)
        POLICY.write_text(json.dumps(policy,indent=2)+"\n")
        report["policy_sha256"]=hashlib.sha256(POLICY.read_bytes()).hexdigest()
        report["golden_queries"]=800
        compact.close();src.close()
    except Exception as e:report["errors"].append(repr(e))
    report["seconds"]=time.monotonic()-t
    REPORT.write_text(json.dumps(report,indent=2)+"\n")
    # Report candidate scores, but keep CI logs compact.
    print(json.dumps({**report,"streets":{k:{x:y for x,y in v.items() if x!="selection_scores"} for k,v in report["streets"].items()}},indent=2),flush=True)
    return int(bool(report["errors"]))
if __name__=="__main__":raise SystemExit(main())
